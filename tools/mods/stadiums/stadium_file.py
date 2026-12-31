"""Writes a stadium file: the layouts, models, textures and collision that initStadiumFile in
src/game/stadium/stadium_draw.c loads. The game's y points down, so y is turned around here."""

import math
import struct

import numpy as np
from PIL import Image

from rig import LIVE_BITS

HEADER_SIZE = 0x40
CI8, CMPR = 9, 14
GETS_SHADOWS = 0x60  # the players' shadows fall on it, during plays and while they bat (DO_TEV_SHADOW_PLAY and _AT_BAT)
RGB565, RGB5A3 = 1, 2
CELL = 32.0  # size of a collision box on the ground
FOUL = 0x80
GRASS, WALL, STRUCTURE, FOUL_LINE, UNCLIMBABLE, DIRT = 1, 2, 3, 4, 5, 6


def align(data, size=32):
    data.extend(bytes(-len(data) % size))
    return len(data)


# Textures

def rgb565(c):
    c = np.asarray(c).astype(int)
    return (c[..., 0] * 31 + 127) // 255 << 11 | (c[..., 1] * 63 + 127) // 255 << 5 | (c[..., 2] * 31 + 127) // 255


def from565(v):
    v = np.asarray(v)
    return np.stack([(v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31], -1)


def encode_cmpr(img):
    """DXT1 in the GameCube's order. Pixels under half alpha become clear."""
    a = np.asarray(img.convert("RGBA")).astype(np.float32)
    h, w = a.shape[:2]
    blocks = a.reshape(h // 4, 4, w // 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4)
    rgb, clear = blocks[..., :3], blocks[..., 3] < 128
    keep = (~clear).astype(np.float32)[..., None]
    count = np.maximum(keep.sum(1), 1)
    mean = (rgb * keep).sum(1) / count
    d = (rgb - mean[:, None]) * keep
    cov = np.einsum("nki,nkj->nij", d, d)
    axis = np.linalg.eigh(cov)[1][..., -1]
    along = np.einsum("nki,ni->nk", d, axis)
    low, high = along.min(1), along.max(1)
    best = None
    for inset in (0.0, 1 / 16, 1 / 8):
        span = (high - low) * inset
        e0 = rgb565(np.clip(mean + axis * (high - span)[:, None], 0, 255))
        e1 = rgb565(np.clip(mean + axis * (low + span)[:, None], 0, 255))
        big, small = np.maximum(e0, e1), np.minimum(e0, e1)
        cut = clear.any(1)
        c0, c1 = np.where(cut, small, big), np.where(cut, big, small)  # c0 > c1 picks four colors, else three and clear
        p0, p1 = from565(c0).astype(np.float32), from565(c1).astype(np.float32)
        three = (c0 <= c1)[:, None]
        palette = np.stack([p0, p1, np.where(three, (p0 + p1) / 2, (2 * p0 + p1) / 3), np.where(three, 1e6, (p0 + 2 * p1) / 3)], 1)
        dist = ((rgb[:, :, None] - palette[:, None]) ** 2).sum(-1)
        index = dist.argmin(-1)
        error = (dist.min(-1) * keep[..., 0]).sum(-1)
        index = np.where(clear, 3, index)
        if best is None:
            best = [c0, c1, index, error]
        else:
            better = error < best[3]
            best = [np.where(better if v.ndim == 1 else better[:, None], v, o) for v, o in zip((c0, c1, index, error), best)]
    c0, c1, index, _ = best
    bits = (index.astype(np.uint64) << np.arange(30, -2, -2, dtype=np.uint64)).sum(1)
    out = np.zeros(len(c0), np.dtype([("a", ">u2"), ("b", ">u2"), ("i", ">u4")]))
    out["a"], out["b"], out["i"] = c0, c1, bits
    return out.reshape(h // 8, 2, w // 8, 2).transpose(0, 2, 1, 3).tobytes()


def encode_ci8(img):
    """256 colors. Pictures with see-through parts use RGB5A3 colors, the others RGB565."""
    img = img.convert("RGBA")
    a = np.asarray(img).astype(int)
    solid = a[..., 3].min() == 255
    if solid:
        colors = rgb565(a)
    else:
        opaque = 0x8000 | (a[..., 0] * 31 + 127) // 255 << 10 | (a[..., 1] * 31 + 127) // 255 << 5 | (a[..., 2] * 31 + 127) // 255
        see = (a[..., 3] * 7 + 127) // 255 << 12 | (a[..., 0] * 15 + 127) // 255 << 8 | (a[..., 1] * 15 + 127) // 255 << 4 | (a[..., 2] * 15 + 127) // 255
        colors = np.where(a[..., 3] >= 240, opaque, see)
    palette, index = np.unique(colors, return_inverse=True)
    index = index.reshape(colors.shape)
    if len(palette) > 256:
        # Colors first, then alpha on its own, so that edges keep their shape.
        levels = np.zeros(a.shape[:2], int) if solid else np.round(a[..., 3] / 255 * 7).astype(int)
        flat = img.convert("RGB")
        share = {v: (levels == v).sum() for v in np.unique(levels)}
        edge = [v for v in share if 0 < v < 7]
        budget = 256 - 1 - 12 * len(edge) if not solid else 256
        palette, index = [], np.zeros(a.shape[:2], int)
        rgb = np.asarray(flat)
        for v in share:
            mask = levels == v
            n = 1 if (v == 0 and not solid) else 12 if v in edge else budget
            # Each color counts by the root of its pixels, so that small things such as lamps keep theirs.
            found, where, counts = np.unique(rgb[mask], axis=0, return_inverse=True, return_counts=True)
            shares = np.ceil(np.sqrt(counts)).astype(int)
            q = Image.fromarray(np.repeat(found, shares, axis=0)[None]).quantize(n, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
            colors = np.array(q.getpalette()).reshape(-1, 3)[:n]
            index[mask] = np.asarray(q)[0][np.cumsum(shares) - 1][where.ravel()] + len(palette)
            if solid:
                palette += rgb565(colors).tolist()
            elif v == 7:
                palette += [int(0x8000 | r * 31 // 255 << 10 | g * 31 // 255 << 5 | b * 31 // 255) for r, g, b in colors]
            else:
                palette += [int(v << 12 | r * 15 // 255 << 8 | g * 15 // 255 << 4 | b * 15 // 255) for r, g, b in colors]
    h, w = index.shape
    tiles = index.astype(np.uint8).reshape(h // 4, 4, w // 8, 8).transpose(0, 2, 1, 3).tobytes()
    return tiles, struct.pack(">%dH" % len(palette), *[int(v) for v in palette]), RGB565 if solid else RGB5A3, len(palette)


def encode_together(images):
    """encode_ci8 for pictures of one width that share their colors."""
    whole = Image.new("RGBA", (images[0].width, sum(img.height for img in images)))
    y = 0
    for img in images:
        whole.paste(img, (0, y))
        y += img.height
    data, tlut, tlut_format, entries = encode_ci8(whole)
    # pinthouse.c counts on this: color 0 is clear, and the others are not.
    colors = struct.unpack(">%dH" % entries, tlut)
    assert colors[0] >> 12 == 0 and all(v >> 15 for v in colors[1:])
    out, at = [], 0
    for img in images:
        size = img.width * img.height
        out.append((data[at:at + size], tlut, tlut_format, entries))
        at += size
    return out


def write_textures(images, together=0):
    """images: a list of (picture, format, mipmaps). The first ones, as many as together says, share their colors."""
    shared = encode_together([img for img, _, _ in images[:together]]) if together else []
    out = bytearray(struct.pack(">HH", len(images), 0) + bytes(32 * len(images)))
    for i, (img, fmt, mipmaps) in enumerate(images):
        w, h = img.size
        levels = 0
        tlut_at = entries = tlut_format = 0
        at = align(out)
        if fmt == CMPR:
            while True:
                out += encode_cmpr(img)
                if not mipmaps or min(img.size) <= 16 or levels == 4:
                    break
                img = img.resize((img.width // 2, img.height // 2), Image.BOX)
                levels += 1
        else:
            data, tlut, tlut_format, entries = shared[i] if i < together else encode_ci8(img)
            out += data
            tlut_at = align(out)
            out += tlut
        # Wrap modes come from the model. Filter 5 blends between the smaller copies.
        struct.pack_into(">IIHHBBBBfBBBBHB", out, 4 + 32 * i, at, tlut_at, h, w, 1, 1, 5 if levels else 1, 1,
                         -0.5 if levels else 0.0, 0, 0, levels, fmt, entries, tlut_format)
    align(out)
    return bytes(out)


# Models

def find_strips(corners):
    """Joins triangles that share a side to strips, which need only one more corner for each. What is left stays as it was."""
    triangles = [tuple(corners[i:i + 3]) for i in range(0, len(corners), 3)]
    beside = {}
    for k, (a, b, c) in enumerate(triangles):
        for one, two, last in ((a, b, c), (b, c, a), (c, a, b)):
            beside.setdefault((one, two), []).append((k, last))
    done = set()

    def follow(k, start):
        strip, used = list(start), {k}
        while True:
            side = (strip[-1], strip[-2]) if len(strip) % 2 else (strip[-2], strip[-1])
            step = next(((n, last) for n, last in beside.get(side, ()) if n not in done and n not in used), None)
            if step is None or len(strip) > 60000:
                return strip, used
            used.add(step[0])
            strip.append(step[1])
    strips, quads, single = [], [], []
    for k, (a, b, c) in enumerate(triangles):
        if k in done:
            continue
        strip, used = max((follow(k, v) for v in ((a, b, c), (b, c, a), (c, a, b))), key=lambda v: len(v[0]))
        done |= used
        if len(strip) == 3:
            single += strip
        elif len(strip) == 4:
            quads += [strip[0], strip[1], strip[3], strip[2]]
        else:
            strips.append(strip)
    return strips, quads, single


def write_layout(part, texture_ids, strips=False):
    """One model, where its middle is, and its points as they were built."""
    vertices = [v for group in part.groups.values() for v in group]
    if part.turning:
        vertices = [((x + turn, y, z + turn), None, None) for (x, y, z), _, _ in vertices for turn in (-part.turning, part.turning)]
    points = np.array([v[0] for v in vertices], float) * (1, -1, 1)
    middle = np.round((points.min(0) + points.max(0)) / 2, 3) if part.origin is None else np.array(part.origin, float) * (1, -1, 1)
    reach = np.abs(points - middle).max(0)
    frac = min(12, int(math.floor(math.log2(32767 / max(reach.max(), 0.01)))))
    tables = [{}, {}, {}]

    def index(table, key):
        return tables[table].setdefault(key, len(tables[table]))
    lists, built = [], {}
    for (tex, wrap_s, wrap_t), group in part.groups.items():
        corners = []
        places = [tuple(int(round((v - m) * (1 << frac))) for v, m in zip((p[0], -p[1], p[2]), middle)) for p, _, _ in group]
        for i, (q, (_, uv, c)) in enumerate(zip(places, group)):
            if part.turning:
                # The game moves these: four of their own for each shape, first the two on the left.
                q = (i // 6, q)
                if i % 6 == 0:
                    four = sorted({(i // 6, p) for p in places[i:i + 6]}, key=lambda v: v[1][0])
                    assert len(four) == 4 and four[0][1][0] == four[1][1][0] < four[2][1][0] == four[3][1][0]
                    for v in four:
                        index(0, (tex, *v))
                q = (tex, *q)
            built.setdefault(q, group[i][0])
            corners.append((index(0, q), index(1, c), index(2, (round(float(uv[0]), 5), round(float(uv[1]), 5)))))
        quads, triangles, i = [], [], 0
        joined = []
        if strips and not part.turning and not part.rig:
            joined, quads, triangles = find_strips(corners)
            i = len(corners)
        while i < len(corners):
            t, n = corners[i:i + 3], corners[i + 3:i + 6]
            # Two triangles that share a side are one four-cornered shape, whichever way round they go.
            if len(n) == 3 and t[0] == n[0] and t[2] == n[1]:
                quads += [t[0], t[1], t[2], n[2]]
                i += 6
            elif len(n) == 3 and t[0] == n[0] and t[1] == n[2]:
                quads += [t[0], n[1], t[1], t[2]]
                i += 6
            else:
                triangles += t
                i += 3
        commands = [(0x98, strip) for strip in joined]
        for op, run, size in ((0x80, quads, 4), (0x90, triangles, 3)):
            most = 65535 // size * size
            commands += [(op, run[k:k + most]) for k in range(0, len(run), most)]
        lists.append((wrap_s << 16 | wrap_t << 20, texture_ids[tex], commands))
    positions, colors, uvs = (list(t) for t in tables)
    if part.turning:
        positions = [p[2] for p in positions]
    assert max(map(len, tables)) < 65536
    # Short tables get along with one byte for each number.
    small = [len(t) <= 256 for t in tables[1:]]
    corner = struct.Struct(">H" + "".join("B" if s else "H" for s in small))
    kinds = 3 << 2 | (2 if small[0] else 3) << 6 | (2 if small[1] else 3) << 10
    out = bytearray(0x34)

    def block(header_size):
        at = align(out)
        out.extend(bytes(header_size))
        return at
    pos_at = block(8)
    data = align(out)
    struct.pack_into(">IHBB", out, pos_at, data, len(positions), 3 << 4 | frac, 3)
    out += b"".join(struct.pack(">3h", *p) for p in positions)
    col_at = block(8)
    data = align(out)
    if len(colors) == 1:
        colors *= 2  # a single color would be read as a material instead
    struct.pack_into(">IHBB", out, col_at, data, len(colors), 5 << 4, 4)
    out += b"".join(bytes(c) for c in colors)
    tex_at = block(16)
    data = align(out)
    if strips and max((abs(v) for t in uvs for v in t), default=0) < 127:
        # Steps of 1/256 in half the room.
        struct.pack_into(">IHBB", out, tex_at, data, len(uvs), 3 << 4 | 8, 2)
        out += b"".join(struct.pack(">2h", *(round(v * 256) for v in t)) for t in uvs)
    else:
        struct.pack_into(">IHBB", out, tex_at, data, len(uvs), 4 << 4, 2)
        out += b"".join(struct.pack(">2f", *t) for t in uvs)
    display_at = block(12)
    count = 2 + len(lists)
    states_at = align(out)
    out.extend(bytes(16 * count))
    first = align(out)
    states = []
    for k, (wrap, tex, commands) in enumerate(lists):
        at = align(out)
        for op, run in commands:
            out += struct.pack(">BH", op, len(run)) + b"".join(corner.pack(*v) for v in run)
        size = align(out) - at
        texture = 0x11 << 24 | wrap | tex  # 0x11: linear filters
        if k == 0:
            states += [(1, texture, 0, 0), (3, 1, 0, 0), (2, kinds, at, size)]
        else:
            states.append((1, texture, at, size))
    for k, (kind, setting, at, size) in enumerate(states):
        flags = GETS_SHADOWS if kind == 3 and part.shadow and part.name.startswith("field") else 0
        struct.pack_into(">BBHIII", out, states_at + 16 * k, kind, 0, flags, setting, at, size)
    struct.pack_into(">IIH", out, display_at, first, states_at, len(states))
    align(out)
    box = [v for r in reach for v in (-r - 0.01, r + 0.01)]
    struct.pack_into(">5IBBHI6f", out, 0, pos_at, col_at, tex_at, 0, display_at, 1, 0xFF, 0, 0, *box)
    return bytes(out), middle, [built.get(p) for p in tables[0]]


def borrow_layout(geometry, source, at, textures):
    """A model that goes to at and draws the points and shapes of the one at source, with other textures (id -> id).
    It needs headers of its own, since the game adds the place of the model to the offsets in them."""
    out = bytearray(geometry[source:source + 0x34])
    heads = struct.unpack_from(">5I", out)

    def shifted(offset):
        return (offset + source - at) & 0xFFFFFFFF
    for i, size in ((0, 8), (1, 8), (2, 16), (4, 12)):
        struct.pack_into(">I", out, 4 * i, align(out, 4))
        out += geometry[source + heads[i]:source + heads[i] + size]
        if i != 4:
            to = len(out) - size
            struct.pack_into(">I", out, to, shifted(struct.unpack_from(">I", out, to)[0]))
    display = len(out) - 12
    first, states, count = struct.unpack_from(">IIH", out, display)
    struct.pack_into(">II", out, display, shifted(first), align(out, 4))
    for i in range(count):
        kind, setting, shapes, size = struct.unpack_from(">B3x3I", geometry, source + states + 16 * i)
        if kind == 1:
            setting = setting & ~0x1FFF | textures.get(setting & 0x1FFF, setting & 0x1FFF)
        out += struct.pack(">B3x3I", kind, setting, shifted(shapes) if shapes else 0, size)
    return bytes(out)


def write_models(parts, texture_ids, strips=False):
    """A layout with one bone for each place where a model stands, and the palette with the models."""
    layouts = [(None, np.zeros(3), []) if p.like else write_layout(p, texture_ids, strips) for p in parts]
    number = {part.name: i for i, part in enumerate(parts)}
    geometry = bytearray(0x14 + 8 * len(parts))
    struct.pack_into(">5I", geometry, 0, 0x005BBC61, 0, 0, len(parts), 0x14)
    # A part with a rig draws the points that the game writes into the rig's data.
    rig_at, live, corners = 0, {}, []
    for part in parts:
        if part.rig and not part.like:
            points = layouts[number[part.name]][2]
            live[part.name] = len(corners), len(points)
            corners += points
    if corners:
        rig_at = align(geometry)
        data, live_at = next(p.rig for p in parts if p.rig).write(corners)
        geometry += data
        live_at += rig_at
    for i, (part, (data, _, _)) in enumerate(zip(parts, layouts)):
        at = align(geometry)
        if part.like:
            source = number[part.like]
            assert source < i
            data = borrow_layout(geometry, struct.unpack_from(">I", geometry, 0x14 + 8 * source)[0], at,
                                 {texture_ids[a]: texture_ids[b] for a, b in part.swap.items()})
        if part.rig:
            data = bytearray(data)
            first, count = live[part.like or part.name]
            struct.pack_into(">IHBB", data, struct.unpack_from(">I", data)[0], (live_at + 6 * first - at) & 0xFFFFFFFF, count, 3 << 4 | LIVE_BITS, 3)
            struct.pack_into(">6f", data, 0x1C, *(-6.0, 6.0) * 3)
        geometry += data
        struct.pack_into(">I", geometry, 0x14 + 8 * i, at)
    for i, part in enumerate(parts):
        struct.pack_into(">I", geometry, 0x18 + 8 * i, len(geometry))
        geometry += part.name.encode() + b"\0"
    align(geometry)

    places = [(i, middle, part.scale, 0.0) for i, (part, (_, middle, _)) in enumerate(zip(parts, layouts)) if not part.copies]
    for i, part in enumerate(parts):
        for x, y, z, *more in part.copies:
            scale, turn = (*more, 1.0, 0.0)[:2] if len(more) != 1 else (more[0], 0.0)
            places.append((i, (x, -y, z), part.scale * scale, turn))
    bones = len(places)
    controls = 0x20 + 28 * bones
    layout = bytearray(controls + 0x34 * bones)
    struct.pack_into(">IHHIIIHHII", layout, 0, 0x007B7960, 0, bones, 0, 0x20, 0, 0xFFFF, 0, 0, 0)
    for i, (model, place, scale, turn) in enumerate(places):
        at = controls + 0x34 * i
        # The bones are a plain list of siblings: previous, next, parent, children.
        links = (0x20 + 28 * (i - 1) if i else 0, 0x20 + 28 * (i + 1) if i + 1 < bones else 0, 0, 0)
        struct.pack_into(">I4IHHBBH", layout, 0x20 + 28 * i, at, *links, model, i, 1, 0, 8 if parts[model].shadow else 0)
        struct.pack_into(">B3x3f4f3f", layout, at, 8 | (scale != 1) | 4 * (turn != 0), *[scale] * 3,
                         0, math.sin(turn / 2), 0, math.cos(turn / 2), *place)
    align(layout)
    return bytes(layout), bytes(geometry), rig_at


# Collision

class Collision:
    """What the ball and the players run into. Points are like the models': y up."""

    def __init__(self):
        self.triangles = []

    def triangle(self, points, kind, normal):
        """normal: the side that stops the ball. The other side lets it through."""
        a, b, c = (np.array(p, float) for p in points)
        n = np.cross(b - a, c - a)
        if np.linalg.norm(n) < 1e-6:
            return
        # The collision code wants the corners the other way round than the models.
        self.triangles.append(((a, c, b) if np.dot(n, normal) > 0 else (a, b, c), kind))

    def quad(self, a, b, c, d, kind, normal):
        self.triangle((a, b, c), kind, normal)
        self.triangle((a, c, d), kind, normal)

    def write(self):
        cells = {}
        for corners, kind in self.triangles:
            p = np.array(corners) * (1, -1, 1)
            low, high = np.floor(p.min(0) / CELL).astype(int), np.floor(p.max(0) / CELL).astype(int)
            for x in range(low[0], high[0] + 1):
                for z in range(low[2], high[2] + 1):
                    if touches(p[:, [0, 2]], x * CELL, z * CELL):
                        cells.setdefault((x, z), []).append((p, kind))
        # The ball is checked against at most 256 boxes.
        assert len(cells) <= 200, len(cells)
        out = bytearray(4 + 4 * (len(cells) + 1))
        struct.pack_into(">H", out, 0, len(cells))
        struct.pack_into(">I", out, 4, align(out, 4))
        for (x, z), triangles in cells.items():
            y = np.concatenate([p[:, 1] for p, _ in triangles])
            out += struct.pack(">6f", x * CELL - 0.01, y.min() - 0.1, z * CELL - 0.01, (x + 1) * CELL + 0.01, y.max() + 0.1, (z + 1) * CELL + 0.01)
        for i, triangles in enumerate(cells.values()):
            struct.pack_into(">I", out, 8 + 4 * i, len(out))
            out += struct.pack(">BBH", 0, 0, len(triangles))
            for p, kind in triangles:
                for q in p:
                    out += struct.pack(">3fHH", *q, kind, 0)
            out += bytes(4)
        align(out)
        return bytes(out)


def touches(p, x, z):
    """Whether a triangle seen from above touches a collision box (separating axis test)."""
    box = np.array([(x, z), (x + CELL, z), (x + CELL, z + CELL), (x, z + CELL)])
    axes = [(1, 0), (0, 1)] + [(-(b - a)[1], (b - a)[0]) for a, b in zip(p, np.roll(p, -1, 0))]
    for axis in axes:
        s, t = p @ axis, box @ axis
        if s.max() < t.min() - 1e-6 or s.min() > t.max() + 1e-6:
            return False
    return True


def write_stadium(parts, images, collision, sun_textures, first=(), together=0, strips=False):
    """images: name -> (picture, format, mipmaps). sun_textures: the block of another stadium file.
    first: names of the pictures that come first in the file. As many of them as together says share their colors."""
    used = list(first)
    for part in parts:
        used += [name for name in (*(k[0] for k in part.groups), *part.swap.values()) if name not in used]
    ids = {name: i for i, name in enumerate(used)}
    layout, geometry, rig = write_models([p for p in parts if not p.sky], ids, strips)
    sky_layout, sky_geometry, _ = write_models([p for p in parts if p.sky], ids)
    blocks = {0x00: layout, 0x04: sky_layout, 0x08: collision.write(), 0x0C: geometry, 0x10: sky_geometry,
              0x14: write_textures([images[n] for n in used], together), 0x28: sun_textures}
    out = bytearray(HEADER_SIZE)
    for at, block in blocks.items():
        struct.pack_into(">I", out, at, align(out))
        out += block
    if rig:
        struct.pack_into(">I", out, 0x3C, struct.unpack_from(">I", out, 0x0C)[0] + rig)  # only pinthouse.c reads this
    align(out)
    return bytes(out), ids
