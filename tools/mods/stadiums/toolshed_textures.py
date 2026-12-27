"""The Hammer Bros. Toolshed's own textures, drawn in code. Nothing here comes from the game.

The whole park is made of four things: sooty brick, black iron, old timber and the glow of a forge. Everything is drawn as a
height map with light from the upper left, so nothing has outlines, and only what is hot or lit is orange."""

import math

import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter
from shapely.affinity import translate
from shapely.ops import unary_union

from pinthouse_textures import DIGIT, DIGIT_HEIGHT, LAMP, LAMP_Y, LAMPS, NARROW_DIGIT, SCOREBOARD, SLATE, SLATE_ROWS, SLATES, grass_edge, noise
from toolshed_letters import cut, pen

OVER = 2  # textures are drawn this many times larger, then shrunk

TIMBER, PALE_TIMBER, DARK_TIMBER = (150, 104, 66), (190, 146, 98), (98, 66, 46)
IRON, BRIGHT_IRON = (88, 88, 94), (150, 150, 156)
BRICK, MORTAR = (156, 84, 60), (120, 96, 80)
BRASS, EMBER, HOT = (214, 158, 74), (240, 140, 44), (255, 214, 128)
CANVAS = (206, 184, 146)


def blur(a, r):
    """Blurs a height map whose edges go on at the other side."""
    return gaussian_filter(a.astype(np.float32), r, mode="wrap")


class Sheet:
    """A texture in the making: colors and heights."""

    def __init__(self, w, h, color=(0, 0, 0), high=0.0):
        self.w, self.h = w, h
        self.size = (h * OVER, w * OVER)
        self.color = np.empty((*self.size, 3))
        self.color[:] = color
        self.high = np.full(self.size, float(high))
        self.alpha = np.ones(self.size)

    def mask(self, draw, soft=0.0):
        """What a function draws in white, from 0 to 1. It gets a pen and the scale."""
        img = Image.new("L", self.size[::-1])
        draw(ImageDraw.Draw(img), OVER)
        a = np.asarray(img).astype(float) / 255
        return blur(a, soft * OVER) if soft else a

    def put(self, mask, color=None, high=None, rise=None):
        m = mask[..., None]
        if color is not None:
            self.color = self.color * (1 - m) + np.asarray(color, float) * m
        if high is not None:
            self.high = self.high * (1 - mask) + high * mask
        if rise is not None:
            self.high = self.high + rise * mask

    def tint(self, amount):
        self.color = self.color * np.asarray(amount)[..., None]

    def noise(self, cells_x, cells_y, seed):
        return noise(self.size[1], self.size[0], cells_x, cells_y, seed)

    def done(self, depth=1.0, soot=0.35, wrap=True):
        """Lights it, and shrinks it. depth: of the relief. soot: how dark the low places are."""
        high = self.high * OVER
        if wrap:
            gx, gy = (np.roll(high, -1, k) - np.roll(high, 1, k) for k in (1, 0))
        else:
            gy, gx = (g * 2 for g in np.gradient(high))
        light = 1 + np.clip((gx * 0.45 + gy * 0.9) * 0.16 * depth, -0.42, 0.42)
        low = np.clip((blur(self.high, 3 * OVER) - self.high) * 0.25, 0, 1)
        rgb = self.color * (light * (1 - soot * low))[..., None]
        img = Image.fromarray(np.dstack([np.clip(rgb, 0, 255), self.alpha * 255]).astype(np.uint8), "RGBA")
        return img.resize((self.w, self.h), Image.LANCZOS)


def clear(img, color=(60, 48, 42)):
    """Gives the see-through pixels the color of what is beside them, so that edges don't get a halo."""
    a = np.asarray(img).copy()
    a[a[..., 3] < 8, :3] = color
    return Image.fromarray(a)


def boards(s, count, tones, seed, vertical=False, wear=1.0, nails=False):
    """Covers a sheet with old boards. count: across them."""
    rng = np.random.default_rng(seed)
    h, w = s.size
    across, along = (w, h) if vertical else (h, w)
    grain = noise(along, across, 3, max(8, round(across / OVER / 2.2)), seed + 1) * 0.6 + noise(along, across, 9, max(16, round(across / OVER / 1.1)), seed + 2) * 0.4
    stain = noise(along, across, 4, count, seed + 3)
    color, high = np.empty((across, along, 3)), np.empty((across, along))
    edges = np.round(np.linspace(0, across, count + 1)).astype(int)
    for k, (a, b) in enumerate(zip(edges, edges[1:])):
        base = np.array(tones[k % len(tones)], float) * rng.uniform(0.9, 1.08)
        g = np.roll(grain, rng.integers(along), 1)[a:b]
        # A knot or two that the grain goes around.
        y, x = np.mgrid[0:b - a, 0:along].astype(float)
        for _ in range(rng.integers(0, 2)):
            cx, cy, r = rng.uniform(0, along), (b - a) * rng.uniform(0.3, 0.7), (b - a) * rng.uniform(0.12, 0.2)
            dx = (x - cx + along / 2) % along - along / 2
            q = np.hypot(dx / 1.7, y - cy) / r
            g = np.where(q < 2.6, 0.5 + 0.5 * np.cos(q * 5) * np.exp(-q * 0.5), g)
            g = np.where(q < 0.6, 0.0, g)
        color[a:b] = base * (0.72 + 0.4 * g + 0.16 * stain[a:b])[..., None]
        edge = np.minimum(np.arange(b - a), np.arange(b - a)[::-1])[:, None] / OVER
        worn = np.clip((edge - 0.4 - 1.2 * wear * stain[a:b]) / 1.6, 0, 1)
        high[a:b] = worn * 3 + g * 0.5
        color[a:b] *= (0.42 + 0.58 * np.clip(edge / 1.4, 0, 1))[..., None]
        if nails:
            for t in np.arange(0.125, 1, 0.25 if vertical else 0.5):
                cx = t * along
                for q in (0.28, 0.72) if not vertical else (0.5,):
                    dot = np.hypot(x - cx, y - (b - a) * q) / OVER
                    color[a:b][dot < 1.7] = (62, 56, 54)
                    high[a:b][dot < 1.7] += 0.8
    if vertical:
        color, high = color.transpose(1, 0, 2), high.T
    s.color, s.high = color, high


def wood(w, h, count, tones, seed, vertical=False, **more):
    s = Sheet(w, h)
    boards(s, count, tones, seed, vertical, **more)
    return s


def forged(s, mask, seed, color=IRON, high=3.0, dents=1.0, edge=1.4):
    """Hammered iron where the mask is: dents of the hammer, rust in the low places."""
    n = s.noise(max(4, s.w // 11), max(4, s.h // 11), seed)
    fine = s.noise(max(8, s.w // 3), max(8, s.h // 3), seed + 1)
    rust = np.clip(s.noise(max(3, s.w // 40), max(3, s.h // 40), seed + 2) * 1.8 - 0.95, 0, 1)
    tone = np.array(color, float) * (0.86 + 0.2 * n + 0.08 * fine)[..., None]
    tone = tone * (1 - 0.35 * rust[..., None]) + np.array((126, 78, 52)) * 0.35 * rust[..., None]
    s.put(mask, tone)
    round_edge = np.minimum(blur(mask, edge * OVER) * 2 - 0.9, 1).clip(0, 1) * mask
    s.high = s.high * (1 - mask) + (high * round_edge + dents * 1.6 * n) * mask


def rivets(s, places, r=2.2, color=(116, 116, 122)):
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    for cx, cy in places:
        d = np.hypot(x - cx, y - cy) / r
        s.put((d < 1).astype(float), color)
        s.high += np.sqrt(np.clip(1 - d * d, 0, 1)) * r * 0.9


def rect(x0, y0, x1, y1, r=0.0):
    return lambda d, k: d.rounded_rectangle([x0 * k, y0 * k, x1 * k - 1, y1 * k - 1], r * k, fill=255)


def shape(points):
    return lambda d, k: d.polygon([(x * k, y * k) for x, y in points], fill=255)


def turned(points, x, y, size, turn):
    c, s = math.cos(turn), math.sin(turn)
    return shape([(x + (px * c - py * s) * size, y + (px * s + py * c) * size) for px, py in points])


def write(x, y, text, width, height, seed=1):
    """Plain words, only in one color."""
    return pen(unary_union([g for _, g in cut(text, x, y, width, height, seed, loose=0.9)]))


HANDLE = [(-0.05, -0.3), (0.05, -0.3), (0.062, 0.5), (-0.062, 0.5)]
HEAD = [(-0.31, -0.5), (-0.24, -0.5), (-0.22, -0.47), (0.22, -0.47), (0.24, -0.5), (0.31, -0.5), (0.31, -0.18), (0.24, -0.18), (0.22, -0.21), (-0.22, -0.21), (-0.24, -0.18), (-0.31, -0.18)]


def mallet(s, x, y, size, turn=0.0, seed=1, handle=PALE_TIMBER, head=BRIGHT_IRON, high=4.0):
    """A hammer like those of the Hammer Bros., its middle at x, y, with its shadow on what is behind it."""
    both = np.maximum(s.mask(turned(HANDLE, x, y, size, turn)), s.mask(turned(HEAD, x, y, size, turn)))
    drop = max(1, round(size * 0.035 * OVER))
    s.tint(1 - 0.5 * np.roll(blur(both, size * 0.02 * OVER), (drop, drop), (0, 1)) * (1 - both))
    m = s.mask(turned(HANDLE, x, y, size, turn))
    s.put(m, np.array(handle, float) * (0.8 + 0.4 * s.noise(9, 40, seed))[..., None], high * 0.6 + 2 * blur(m, size * 0.02 * OVER))
    m = s.mask(turned(HEAD, x, y, size, turn))
    s.put(m, np.array(head, float) * (0.84 + 0.26 * s.noise(max(4, s.w // 6), max(4, s.h // 6), seed + 1))[..., None], high + 4 * blur(m, size * 0.03 * OVER))


def light(s, x, y, r, amount=1.0, color=EMBER):
    """A glow on what is there."""
    yy, xx = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    m = np.exp(-((xx - x) ** 2 + (yy - y) ** 2) / (2 * r * r))[..., None] * amount
    s.color = s.color * (1 + m) + np.asarray(color) * m * 0.25


# The brick wall. Both pictures show one part of the wall with the same bricks, so that they fit next to each other.
COURSES = 8


def brick_sheet(w=128, courses=COURSES, across=4, color=BRICK, seed=31):
    s = Sheet(w, w, MORTAR)
    rng = np.random.default_rng(seed)
    h, length = w / courses, w / across
    rough = s.noise(40, 40, seed + 1)
    s.tint(0.7 + 0.4 * rough)
    for r in range(courses):
        for k in range(across):
            x = k * length + (length / 2 if r % 2 else 0)
            tone = np.array(color) * rng.uniform(0.78, 1.14) * (1, rng.uniform(0.94, 1.06), rng.uniform(0.92, 1.08))
            m = np.zeros(s.size)
            for ox in (0, -w):
                m = np.maximum(m, s.mask(rect(x + ox + 0.9, r * h + 0.9, x + ox + length - 0.9, r * h + h - 0.9, 1.8)))
            s.put(m, tone * (0.82 + 0.3 * rough)[..., None])
            s.high += m * (2.4 + rng.uniform(-0.5, 0.5) + rough * 1.6)
    s.high = blur(s.high, 0.5 * OVER)
    s.tint(0.8 + 0.34 * s.noise(3, 3, seed + 2))  # soot
    return s


def bricks():
    return brick_sheet().done(1.1)


ARCH = (0.17, 0.83, 0.74)  # the opening in the picture of an arch: its left and right side, and its height, in parts of it


def arch():
    """An opening in the bricks with cut stones around it, and an iron band. What is behind it shows through."""
    w = 128
    s = brick_sheet()
    left, right, high = (v * w for v in ARCH)
    r = (right - left) / 2
    x, y = (left + right) / 2, w - high + r
    ring, count, stones = 13, 9, 4
    rough = s.noise(36, 36, 33)
    rng = np.random.default_rng(34)
    parts = []
    for k in range(count):
        a, c = math.radians(180 + 180 * k / count + 1.0), math.radians(180 + 180 * (k + 1) / count - 1.0)
        far = r + ring + (4 if k == count // 2 else 0)
        parts.append([(x + q * math.cos(t), y + q * math.sin(t)) for q, ts in ((far, (a, (a + c) / 2, c)), (r - 1, (c, (a + c) / 2, a))) for t in ts])
    for side in (-1, 1):
        for k in range(stones):
            y0, y1 = y + (w - y) * k / stones + 0.6, y + (w - y) * (k + 1) / stones - 0.6
            x0, x1 = sorted((x + side * (r - 1), x + side * (r + ring - 1 + 2 * (k % 2))))
            parts.append([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    whole = np.zeros(s.size)
    for p in parts:
        whole = np.maximum(whole, s.mask(shape(p)))
    s.put(blur(whole, 1.2 * OVER), (52, 40, 34), 0.0)
    for p in parts:
        m = s.mask(shape(p))
        s.put(m, np.array((170, 146, 116)) * rng.uniform(0.86, 1.08) * (0.8 + 0.34 * rough)[..., None], None)
        s.high = s.high * (1 - m) + m * (6.5 * np.minimum(1, blur(m, 1.6 * OVER) * 1.7 - 0.7).clip(0, 1) + rough * 1.5)
    hole = np.maximum(s.mask(lambda d, k: d.ellipse([(x - r) * k, (y - r) * k, (x + r) * k, (y + r) * k], fill=255)), s.mask(rect(x - r, y, x + r, w)))
    light(s, x, w - high * 0.3, 40, 0.3)
    s.alpha = 1 - hole
    return clear(s.done(1.0, wrap=False), (70, 48, 36))


def tunnel():
    """What is seen through an arch: the forge deep inside, and a chute of boards."""
    w = 64
    y, x = np.mgrid[0:w, 0:w] / (w - 1)
    fire = np.exp(-(((x - 0.5) / 0.26) ** 2 + ((y - 0.62) / 0.3) ** 2))[..., None]
    a = np.array((30, 20, 18)) * (1 - fire) + np.array((224, 112, 36)) * fire
    floor = (y > 0.6)[..., None] * (0.55 + 0.45 * np.abs(np.sin((x - 0.5) / (y - 0.45 + 1e-6) * 5)))[..., None]
    a = np.where(floor > 0, a * floor * 0.9, a)
    return Image.fromarray(np.dstack([a, np.full((w, w), 255)]).clip(0, 255).astype(np.uint8))


def end_grain(s, m, cx, cy, tone, rng, stretch=1.0):
    """The rings of a log or a beam seen from its end."""
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    q = np.hypot((x - cx) / stretch, y - cy) + 1.3 * s.noise(8, 5, int(rng.integers(99)))
    rings = 0.5 + 0.5 * np.cos(q * 1.9)
    s.put(m, np.array(tone, float) * (0.76 + 0.28 * rings)[..., None])
    s.high += m * (3 + rings * 0.5)


def lumber():
    """The ends of stacked beams."""
    w = 256
    s = Sheet(w, 128, (40, 28, 22))
    rng = np.random.default_rng(41)
    y = 0
    for r, h in enumerate((32, 24, 40, 32)):
        x = (0, 18, 7, 26)[r]
        for width in {32: (40, 32, 48, 32, 56, 48), 24: (48, 40, 56, 40, 72), 40: (48, 64, 40, 56, 48)}[h]:
            tone = np.array(PALE_TIMBER) * rng.uniform(0.74, 1.02)
            cx, cy = x + width * rng.uniform(0.35, 0.65), y + h * rng.uniform(0.4, 0.7)
            for ox in (0, -w):
                if x + width + ox > 0:
                    end_grain(s, s.mask(rect(x + ox + 1, y + 1, x + ox + width - 1, y + h - 1, 2)), cx + ox, cy, tone, rng, 1.2)
            x += width
        y += h
    s.high = blur(s.high, 0.6 * OVER)
    return s.done(1.2)


def tool_wall():
    """The low wall in left field: heavy boards between iron rails, with a tool hung on them here and there."""
    w, h = 512, 128
    s = wood(w, h, 4, [SEAT_GREEN, (64, 92, 72)], 51)
    for x in (0, 256, 512):
        forged(s, s.mask(rect(x - 9, 0, x + 9, h)), 52)
        rivets(s, [(x + dx, y) for dx in (-5, 5) if 0 < x + dx < w for y in (28, 64, 100)])
    for y0, y1 in ((0, 13), (115, 128)):
        forged(s, s.mask(rect(0, y0, w, y1)), 53)
    rivets(s, [(x, y) for x in range(32, w, 64) for y in (6.5, 121.5)])
    mallet(s, 128, 66, 78, 0.3, 54)
    # A saw.
    x, y, size = 384, 66, 104
    teeth = [(x + size * (0.5 - 0.72 * k / 14), y + size * (0.16 if k % 2 else 0.1)) for k in range(15)]
    m = s.mask(shape([(x - size * 0.22, y - size * 0.18), (x + size * 0.5, y - size * 0.02)] + teeth))
    s.tint(1 - 0.45 * np.roll(blur(m, 2 * OVER), (5, 5), (0, 1)) * (1 - m))
    s.put(m, np.array(BRIGHT_IRON) * (0.9 + 0.2 * s.noise(60, 20, 55))[..., None], 5)
    m = s.mask(rect(x - size * 0.5, y - size * 0.2, x - size * 0.2, y + size * 0.16, size * 0.08)) - s.mask(rect(x - size * 0.41, y - size * 0.1, x - size * 0.29, y + size * 0.06, size * 0.05))
    m = m.clip(0, 1)
    s.put(m, np.array(DARK_TIMBER) * (0.8 + 0.4 * s.noise(50, 30, 56))[..., None])
    s.high += m * 6
    return s.done(1.0)


def rail():
    """The iron along the tops of the walls."""
    s = Sheet(64, 32)
    forged(s, np.ones(s.size), 57, high=0)
    s.put(s.mask(rect(0, 0, 64, 5)), rise=3), s.put(s.mask(rect(0, 27, 64, 32)), rise=3)
    rivets(s, [(16, 16), (48, 16)], 3.2)
    return s.done(1.1)


def tread_plate():
    """The warning track: gravel and cinders."""
    w = 128
    s = Sheet(w, w)
    n = [s.noise(c, c, 60 + k) for k, c in enumerate((5, 22, 60))]
    s.color[:] = np.array((150, 126, 104)) * (0.74 + 0.16 * n[0] + 0.2 * n[1] + 0.18 * n[2])[..., None]
    s.high = n[2] * 2 + n[1]
    return s.done(0.7)


def sawdust():
    """The infield: packed sawdust."""
    w = 128
    s = Sheet(w, w)
    n = [s.noise(c, c, 61 + k) for k, c in enumerate((4, 12, 44, 64))]
    s.color[:] = np.array((206, 156, 104)) * (0.82 + 0.12 * n[0] + 0.1 * n[1] + 0.08 * n[2] + 0.1 * n[3])[..., None]
    s.high = n[2] * 0.8 + n[3] * 0.8
    return s.done(0.5)


def saw_blade():
    """A round blade of forged iron, on the shed. The gaps between its teeth are see-through."""
    w, c, count = 256, 128, 18
    s = Sheet(w, w)
    points = []
    for k in range(count):
        t = 2 * math.pi * k / count
        for dt, r in ((0.0, 126), (0.05, 125), (0.22, 106), (0.32, 106)):
            points.append((c + r * math.cos(t + dt), c + r * math.sin(t + dt)))
    m = s.mask(shape(points))
    forged(s, m, 71, (132, 132, 138), 3.0, 0.7)
    y, x = (np.mgrid[0:w * OVER, 0:w * OVER] + 0.5) / OVER - c
    r = np.hypot(x, y)
    # Two bright wedges, like the shine on a real one, and the marks of the grindstone.
    s.tint(np.where(r > 40, 1 + 0.16 * np.cos(2 * np.arctan2(y, x) + 0.9) + 0.05 * np.cos(r * 1.7), 1.0))
    s.high += 2.0 * (np.abs(r - 97) < 1.4) - 2.5 * (np.abs(r - 100) < 1.2)
    for k in range(6):
        t = 2 * math.pi * k / 6
        d = np.hypot(x - 72 * math.cos(t), y - 72 * math.sin(t))
        s.put((d < 7).astype(float), (46, 40, 40), 0.0)
    hub = (r < 44).astype(float)
    s.high += hub * 4
    s.put(hub, np.array(IRON) * (0.8 + 0.3 * s.noise(26, 26, 73))[..., None])
    s.high -= 3 * (np.abs(r - 37) < 1.5)
    mallet(s, c, c + 1, 52, 0.5, 74, BRASS, BRASS, 8)
    s.alpha = m
    return clear(s.done(1.0, wrap=False), (110, 110, 116))


def steel_plate():
    """Home plate, cut from bright brushed steel, in the same flat tones as the blades around the bases. The point is at the
    bottom."""
    w, k = 64, 8
    size = w * k
    corners = [(0, 0), (1, 0), (1, 0.504), (0.5, 1), (0, 0.504)]
    center = np.array((0.5, 0.42))
    out = Image.new("RGB", (size, size), (74, 64, 62))
    pen = ImageDraw.Draw(out)

    def ring(shrink):
        return [tuple((center + (np.array(p) - center) * shrink) * size) for p in corners]
    outer, inner = ring(0.93), ring(0.76)
    # The slanted edges: those at the top and on the left catch the light.
    for n, tone in enumerate(((236, 236, 232), (150, 152, 158), (128, 130, 138), (166, 168, 172), (214, 216, 216))):
        m = (n + 1) % 5
        pen.polygon([outer[n], outer[m], inner[m], inner[n]], fill=tone)
    face = Image.new("L", out.size)
    ImageDraw.Draw(face).polygon(inner, fill=255)
    y, x = np.mgrid[0:size, 0:size] / size
    streaks = np.repeat(np.random.default_rng(19).normal(0, 1, w)[:, None], k, 0)  # from the brush, across the plate
    shine = np.clip(1 - np.abs(((x + 0.7 * y) - 0.62) / 0.13), 0, 1) ** 0.5 + 0.7 * np.clip(1 - np.abs(((x + 0.7 * y) - 0.92) / 0.05), 0, 1) ** 0.5
    steel = np.array((190, 193, 197)) + (4.0 * streaks + 40 * shine)[..., None]
    out.paste(Image.fromarray(np.clip(steel, 0, 255).astype(np.uint8)), mask=face)
    return out.resize((w, w), Image.LANCZOS).convert("RGBA")


BLADE_DRIFT = 2.4  # the side of the blades that the clay lies on, as an angle
BLADE_TEETH, BLADE_TIP, BLADE_GAP = 14, 0.93, 0.79  # the radius at the tips and between the teeth, of half the picture


def blade_outline(steps=3):
    """The edge of the saw blades around the bases, as (x, y) from -1 to 1: teeth with a long round back and a steep front."""
    step = 2 * math.pi / BLADE_TEETH
    points = []
    for n in range(BLADE_TEETH):
        for v in np.linspace(0, 1, steps):
            r = BLADE_GAP + (BLADE_TIP - BLADE_GAP) * math.sin(v * math.pi / 2) ** 0.8
            points.append((r * math.cos((n + 0.85 * v) * step), r * math.sin((n + 0.85 * v) * step)))
    return points


def base_blade(clay, meters, clay_tile):
    """The top of the saw blades around the bases: worn steel that lies in the infield. The clay of the infield shows in its holes
    and has blown over a part of it. The shape of the teeth is that of the model, so the steel goes on around them. clay: the
    picture of the infield, which is clay_tile meters wide; meters: the width of this one."""
    w = 512
    y, x = ((np.mgrid[0:w, 0:w] + 0.5) / w * 2 - 1)
    r, t = np.hypot(x, y), np.arctan2(y, x)
    size = round(w * clay_tile / meters)
    tile = np.asarray(clay.convert("RGB").resize((size, size), Image.BICUBIC)).astype(float)
    ground = np.tile(tile, (w // size + 2, w // size + 2, 1))[:w, :w]
    rng = np.random.default_rng(23)

    def noise(cells):
        """From 0 to 1, soft."""
        small = Image.fromarray((rng.random((cells, cells)) * 255).astype(np.uint8))
        return np.asarray(small.resize((w, w), Image.BICUBIC)).astype(float) / 255

    def step(a, b, v):
        v = np.clip((v - a) / (b - a), 0, 1)
        return v * v * (3 - 2 * v)
    rings = np.interp(r * 90, np.arange(140), rng.normal(0, 1, 140))  # from the grindstone
    shine = np.cos(2 * t + 1.9) ** 3
    steel = np.array((164, 168, 175)) + (3.0 * rings + 26 * shine)[..., None]
    steel *= (1 - 0.16 * np.exp(-((r - 0.66) / 0.012) ** 2) + 0.08 * np.exp(-((r - 0.685) / 0.012) ** 2))[..., None]
    # The holes: how far inside of one each spot is.
    inside = 0.31 - r
    for n in range(5):
        u = 2 * math.pi * n / 5 + 0.3
        inside = np.maximum(inside, 0.082 - np.hypot(x - 0.5 * math.cos(u), y - 0.5 * math.sin(u)))
    steel *= (1 + 0.22 * np.exp(-((inside + 0.014) / 0.009) ** 2))[..., None]  # the worn edge around them
    deep = ground * (0.42 + 0.58 * step(0.0, 0.075, inside))[..., None]
    out = np.where((inside > 0)[..., None], deep, steel)
    # The clay lies on one side, around the holes, and thinly wherever feet carry it.
    side = 0.5 + 0.5 * np.cos(t - BLADE_DRIFT)
    drift = 0.34 * noise(6) + 0.16 * noise(30) + 0.75 * step(0.3, 0.95, r) * side ** 3 + 0.14 * np.exp(-np.abs(inside) / 0.05)
    cover = step(0.5, 0.78, drift)
    out *= (1 - 0.2 * step(0.42, 0.54, drift) * (1 - cover) * (inside <= 0))[..., None]
    cover = np.maximum(cover, 0.2 * noise(40) + 0.06)
    out = out * (1 - cover[..., None]) + ground * cover[..., None]
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).resize((256, 256), Image.LANCZOS).convert("RGBA")


def blade_shadow():
    """What is dark on the ground close around the blades."""
    w = 64
    y, x = ((np.mgrid[0:w, 0:w] + 0.5) / w * 2 - 1)
    dark = np.clip((1.0 - np.hypot(x, y)) / 0.3, 0, 1) ** 1.2 * 105
    return Image.fromarray(np.dstack([np.full((w, w), v) for v in (62, 42, 28)] + [dark]).astype(np.uint8))


def mound():
    """Sawdust like the ground around it, a little worn."""
    img = np.asarray(sawdust()).astype(float)
    y, x = np.mgrid[0:128, 0:128] - 63.5
    r = np.hypot(x, y)
    img[..., :3] *= (1 - 0.07 * np.exp(-((r - 42) / 4.5) ** 2) + 0.04 * np.exp(-(r / 25) ** 2))[..., None]
    return Image.fromarray(img.clip(0, 255).astype(np.uint8))


def ruler():
    """The foul lines: a folding ruler of pale wood, one meter for each part of the picture."""
    w, h = 256, 32
    s = Sheet(w, h, (238, 226, 196))
    s.tint(0.9 + 0.12 * s.noise(6, 12, 75))
    for k in range(32):
        long = 19 if k % 8 == 0 else 12 if k % 4 == 0 else 7
        s.put(s.mask(rect(k * 8 + 0.6, 0, k * 8 + (3.0 if k % 8 == 0 else 2.2), long)), (70, 48, 38))
    for k in range(4):
        s.put(s.mask(write(k * 64 + 19, 21, str(k + 1), 10, 13)), (70, 48, 38))
    return s.done(0.5)


def siding():
    """The sheds' old boards."""
    return wood(128, 128, 5, [(136, 92, 60), (122, 82, 54), (146, 102, 68)], 81, True, nails=True).done(1.1)


def roof_iron():
    """Sheets of rusty iron."""
    s = Sheet(64, 64)
    x = np.arange(s.size[1]) / OVER
    forged(s, np.ones(s.size), 91, (112, 104, 102), 0, 0.5)
    s.high += 2.6 * np.sin(x * 2 * math.pi * 4 / 64)[None]
    rust = np.clip(s.noise(4, 3, 94) * 1.8 - 0.7, 0, 1)
    s.put(rust * 0.6, (142, 84, 54))
    s.put(s.mask(rect(0, 61, 64, 64)), (50, 44, 44), -2)
    return s.done(1.2)


def saw_edge():
    """A long saw blade, teeth down, along the edges of the roofs."""
    w, h = 128, 32
    s = Sheet(w, h)
    points = [(-9, 0), (w + 9, 0)]
    for k in range(9, -2, -1):
        points += [(k * 16 + 14, 15), (k * 16 + 2, 30), (k * 16 - 1, 15)]
    m = s.mask(shape(points))
    forged(s, m, 95, (128, 128, 134), 2.0, 0.5)
    s.put(s.mask(rect(0, 0, w, 5)), (84, 82, 86), rise=2)
    s.alpha = m
    return clear(s.done(1.0, wrap=False), (100, 98, 102))


def shop_front():
    """The concourse between the rows: a stand under an awning now and then, and shutters. Lanterns light it."""
    w, h = 512, 128
    s = wood(w, h, 24, [(122, 82, 54), (110, 74, 48)], 101, True)
    for i in range(4):
        x0 = i * 128
        if i % 2:
            sub = Sheet(w, h)
            boards(sub, 14, [(116, 80, 54)], 103)
            m = s.mask(rect(x0 + 20, 34, x0 + 108, 118))
            s.put(m, sub.color)
            s.high = s.high * (1 - m) + sub.high * m
        else:
            m = s.mask(rect(x0 + 18, 34, x0 + 110, 92))
            s.put(m, (92, 52, 30), -3)
            for t in (0.25, 0.75):
                light(s, x0 + 18 + 92 * t, 58, 17, 1.5)
            # The counter.
            s.put(s.mask(rect(x0 + 12, 90, x0 + 116, 97)), np.array(PALE_TIMBER) * (0.8 + 0.3 * s.noise(20, 60, 104))[..., None], 7)
            for k in range(5):
                a = x0 + 32 + 16 * k
                s.put(s.mask(rect(a - 4, 81, a + 4, 90, 2)), BRASS if k % 2 else BRIGHT_IRON, 5)
            # The awning: canvas in folds.
            m = s.mask(lambda d, k, x0=x0: (d.rectangle([(x0 + 10) * k, 18 * k, (x0 + 118) * k, 42 * k], fill=255),
                                            [d.ellipse([(x0 + 10 + 13.5 * q) * k, 34 * k, (x0 + 23.5 + 13.5 * q) * k, 49 * k], fill=255) for q in range(8)]))
            stripes = (np.floor((np.arange(s.size[1]) / OVER - x0 - 10) / 13.5) % 2)[None, :, None]
            s.tint(1 - 0.5 * np.roll(blur(m, 3 * OVER), 8, 0) * (1 - m))
            s.put(m, (np.array(CANVAS) * (1 - stripes) + np.array((150, 88, 56)) * stripes) * (0.86 + 0.2 * s.noise(40, 10, 105))[..., None], 8)
    for x in range(0, w + 1, 128):
        m = s.mask(rect(x - 8, 0, x + 8, h))
        s.put(m, np.array(DARK_TIMBER) * (0.8 + 0.4 * s.noise(70, 9, 106))[..., None], 9)
    return s.done(0.9)


def shed_wall():
    """The side of a workshop: old boards between heavy beams with iron on the joints, and a wide window lit from inside."""
    w = 256
    s = wood(w, w, 10, [(136, 92, 60), (122, 82, 54), (146, 102, 68)], 81, True)
    beam = Sheet(w, w)
    boards(beam, 14, [DARK_TIMBER], 112)

    def bar(x0, y0, x1, y1, width):
        m = s.mask(lambda d, k: d.line([x0 * k, y0 * k, x1 * k, y1 * k], fill=255, width=int(width * k)))
        s.tint(1 - 0.4 * np.roll(blur(m, 2.5 * OVER), (4, 4), (0, 1)) * (1 - m))
        s.put(m, np.array(DARK_TIMBER) * (0.76 + 0.44 * s.noise(24, 24, 113))[..., None])
        s.high = s.high * (1 - m) + m * (4 + 5 * blur(m, 2 * OVER))
    bar(0, 256, 128, 128, 13), bar(128, 128, 256, 256, 13)
    for y in (0, 128, 256):
        bar(-9, y, w + 9, y, 16)
    for x in (0, 256):
        bar(x, -9, x, w + 9, 16)
    bar(128, 128, 128, 256, 14)
    for x, y in ((0, 0), (0, 128), (0, 256), (256, 0), (256, 128), (256, 256), (128, 128), (128, 256)):
        forged(s, s.mask(shape([(x - 15, y), (x, y - 15), (x + 15, y), (x, y + 15)])), 114, high=11)
        rivets(s, [(x - 8, y), (x + 8, y), (x, y - 8), (x, y + 8)], 1.8)
    # The window.
    s.put(s.mask(rect(38, 26, 218, 112)), np.array(DARK_TIMBER) * (0.8 + 0.4 * s.noise(40, 20, 115))[..., None], 8)
    glass = s.mask(rect(46, 34, 210, 104))
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    fire = np.exp(-(((x - 128) / 66) ** 2 + ((y - 84) / 34) ** 2))[..., None]
    s.put(glass, np.array((176, 96, 40)) * (1 - fire) + np.array((255, 206, 118)) * fire, 2)
    for a in (87, 128, 169):
        s.put(s.mask(rect(a - 2, 34, a + 2, 104)), (70, 48, 36), 5)
    s.put(s.mask(rect(46, 67, 210, 71)), (70, 48, 36), 5)
    return s.done(0.9)


def toolbox():
    """A dugout: a bench in the shade under lanterns, with helmets on hooks and hammers and bats in a rack."""
    w, h = 256, 64
    s = wood(w, h, 16, [(96, 64, 44), (86, 58, 40)], 116, True)
    s.tint(0.62 + 0.3 * np.linspace(0, 1, s.size[0])[:, None] * np.ones(s.size))
    for x in (60, 196):
        light(s, x, 14, 20, 1.3)
    s.put(s.mask(rect(18, 40, 172, 46)), np.array(TIMBER) * (0.8 + 0.4 * s.noise(20, 40, 117))[..., None], 8)
    for x in (28, 92, 156):
        s.put(s.mask(rect(x, 46, x + 5, 60)), IRON, 6)
    s.put(s.mask(rect(22, 13, 152, 15)), IRON, 5)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    for cx in range(32, 146, 17):
        d = np.hypot((x - cx) / 6.6, (y - 26) / 7.5)
        m = ((d < 1) & (y < 28)).astype(float)
        s.put(m, (134, 116, 92), 0), s.put(m, rise=np.sqrt(np.clip(1 - d * d, 0, 1)) * 7)
    for k in range(3):
        mallet(s, 188 + 15 * k, 40, 30, 0, 118 + k)
    for k in range(3):
        m = s.mask(rect(228 + 8 * k, 22, 232 + 8 * k, 56, 2))
        s.put(m, PALE_TIMBER, 6)
    s.put(s.mask(rect(178, 48, 252, 51)), IRON, 9)
    s.put(s.mask(rect(0, 58, w, h)), (70, 60, 54), 0)
    return s.done(0.9)


def pennant():
    """A flag of canvas dyed in rust, with a hammer on it. All three places have the same one."""
    s = Sheet(192, 64)
    s.alpha[:] = 0
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    s.color[:] = np.array((164, 78, 46)) * (0.86 + 0.22 * s.noise(90, 30, 121))[..., None]
    s.high = 2 * np.sin(x * 2 * math.pi / 21.3)
    for k in range(3):
        m = s.mask(shape([(64 * k, 1), (64 * k + 62, 32), (64 * k, 63)]))
        s.alpha = np.maximum(s.alpha, m)
        for part in (HANDLE, HEAD):
            s.put(s.mask(turned(part, 64 * k + 21, 32, 32, 0)), CANVAS)
    return clear(s.done(0.8), (150, 72, 44))


def shingles():
    """Wooden shingles, dark with age."""
    w = 128
    s = Sheet(w, w, (40, 32, 28))
    grain = s.noise(64, 6, 122)
    for r in range(8, -1, -1):
        for k in range(-1, 6):
            rng = np.random.default_rng((r % 8) * 5 + k % 5)
            x, y = k * 25.6 + 12.8 * (r % 2), r * 16 - 16
            m = s.mask(rect(x + 0.7, y - 6, x + 24.9, y + 20.5 + rng.uniform(-1, 1), 2))
            fall = np.clip((np.arange(s.size[0]) / OVER - y) / 20, 0, 1)[:, None]
            s.put(m, np.array((104, 84, 72)) * rng.uniform(0.82, 1.14) * (0.74 + 0.36 * grain)[..., None])
            s.high = s.high * (1 - m) + m * (4 * fall + 2 * grain)
    return s.done(1.0)


def leather():
    """The work glove."""
    w = 128
    s = Sheet(w, w)
    n = [s.noise(c, c, 131 + k) for k, c in enumerate((5, 18, 60))]
    s.color[:] = np.array((168, 116, 70)) * (0.72 + 0.26 * n[0] + 0.16 * n[1] + 0.1 * n[2])[..., None]
    s.high = n[2] * 1.4 + n[1] * 2
    for x in (32, 96):
        s.put(s.mask(rect(x - 5, 0, x + 5, w)), rise=-2)
        for y in range(2, w, 12):
            s.put(s.mask(rect(x - 1.2, y, x + 1.2, y + 7, 1)), (212, 178, 128), rise=3)
    return s.done(0.9)


def cuff():
    s = Sheet(64, 64)
    s.color[:] = np.array((112, 74, 48)) * (0.8 + 0.34 * s.noise(20, 20, 133))[..., None]
    forged(s, s.mask(rect(0, 22, 64, 42)), 134)
    rivets(s, [(16, 32), (48, 32)], 3.4)
    return s.done(1.0)


def brick_block():
    """A Brick Block."""
    return brick_sheet(64, 4, 2, (184, 100, 56), 135).done(1.2)


def question_block():
    w = 64
    s = Sheet(w, w)
    forged(s, np.ones(s.size), 136, (210, 150, 62), 4, 0.5)
    s.put(np.ones(s.size) - s.mask(rect(4, 4, 60, 60, 3)), (150, 100, 46), 6)
    rivets(s, [(x, y) for x in (10, 54) for y in (10, 54)], 2.6, (170, 118, 54))
    m = s.mask(write(32, 32, "?", 28, 40))
    s.put(m, (250, 226, 176))
    s.high += m * 5
    return s.done(1.0)


def bark():
    s = wood(64, 64, 6, [(104, 72, 50), (92, 62, 44)], 141, wear=2.2)
    return s.done(1.4)


def log_end():
    s = Sheet(64, 64, DARK_TIMBER)
    y, x = np.mgrid[0:128, 0:128] / OVER - 32
    r = np.hypot(x, y)
    end_grain(s, (r < 28).astype(float), 33, 31, PALE_TIMBER, np.random.default_rng(143))
    s.alpha = (r < 31.5).astype(float)
    return clear(s.done(1.2, wrap=False), DARK_TIMBER)


PAINT, CREAM_PAINT, EDGE, OUTLINE = (246, 176, 66), (238, 222, 186), (150, 54, 28), (30, 24, 24)
LETTER_COLORS = {"letter": PAINT, "head": (186, 188, 192), "handle": (196, 142, 84)}


def signwriting(s, letters, seed, paint=None, outline=3.4, depth=(2.6, 4.2)):
    """Letters cut from plate and painted by hand: flat colors that the weather has chipped, one dark outline around all of
    them, and their thick sides to the lower right."""
    whole = unary_union([g for _, g in letters])
    sides = unary_union([translate(whole, depth[0] * t, depth[1] * t) for t in np.linspace(0, 1, 7)])
    back = s.mask(pen(unary_union([whole, sides]).buffer(outline, join_style=2, mitre_limit=2)))
    s.put(back, OUTLINE, 3)
    s.put(s.mask(pen(sides)), EDGE, 3)
    chips = s.noise(max(6, s.w // 5), max(6, s.h // 5), seed) * 0.6 + s.noise(max(4, s.w // 22), max(4, s.h // 22), seed + 1) * 0.4
    strokes = s.noise(max(4, s.w // 40), max(8, s.h // 3), seed + 2)
    for name, g in letters:
        color = np.array(LETTER_COLORS[name] if name != "letter" or paint is None else paint, float)
        m = s.mask(pen(g))
        s.put(m, color * (0.93 + 0.12 * strokes)[..., None], 3)
        s.put(m * np.clip((chips - 0.75) * 14, 0, 1), color * 0.62)
        # The paint is lighter along the top of the letters.
        s.put(np.clip(m - np.roll(m, round(1.5 * OVER), 0), 0, 1), np.minimum(color * 1.16 + 14, 255))


def big_sign():
    """The park's name on black iron. The T is a hammer."""
    w, h = 512, 256
    s = Sheet(w, h)

    def plate(q):
        """With its corners cut off."""
        a, b, c, d, e = 2 + q, 22 + q, w - 2 - q, h - 2 - q, 26 - q * 0.4
        return s.mask(shape([(a + e, b), (c - e, b), (c, b + e), (c, d - e), (c - e, d), (a + e, d), (a, d - e), (a, b + e)]))
    s.alpha = plate(0)
    forged(s, plate(0), 153, (112, 110, 114), 9, 0.8, 2)
    forged(s, plate(12), 155, (56, 50, 50), 0, 1.6, 1)
    rivets(s, [(a, b) for a in (44, 150, 256, 362, 468) for b in (28, h - 8)] + [(a, b) for a in (8, w - 8) for b in (84, 138, 192)], 3.6, (140, 138, 142))
    signwriting(s, cut("HAMMER BROS.", w / 2 - 1, 77, 372, 47, 157, 7, 0.1), 161, CREAM_PAINT, 3.4, (2.2, 3.6))
    signwriting(s, cut("tOOLSHED", w / 2 - 2, 170, 436, 86, 158, 9, 0.16), 164, None, 4.4, (3.4, 5.6))
    return clear(s.done(0.8, wrap=False), (62, 56, 56))


def back_boards():
    """The wall behind the bleachers: old boards, with the Bros.' hammers burned into them."""
    w, h = 512, 128
    s = wood(w, h, 20, [(136, 92, 60), (122, 82, 54), (146, 102, 68)], 181, True)
    forged(s, s.mask(rect(0, 0, w, 10)), 182)
    forged(s, s.mask(rect(0, 116, w, 128)), 183)
    rivets(s, [(x, y) for x in range(16, w, 32) for y in (5, 122)], 2)
    for turn in (-0.62, 0.62):
        for part in (HANDLE, HEAD):
            m = s.mask(turned(part, 256 + 22 * (1 if turn > 0 else -1), 62, 84, turn), 0.8)
            s.tint(1 - 0.66 * m), s.put(m, rise=-2)
    return s.done(1.0)


SLATE_COLOR, TOTAL_COLOR, BOARD_COLOR = (70, 62, 58), (70, 62, 58), (46, 42, 44)
CHALK = (240, 224, 190)


def scoreboard():
    """The scoreboard on the shed, with the digits and lamps for the game under it. All places are those of the Pinthouse's,
    so that the game writes on both the same way."""
    width, height = SCOREBOARD
    s = wood(width, height, 6, [TIMBER, (138, 94, 60)], 191)
    s.put(s.mask(rect(10, 10, width - 10, height - 10)), BOARD_COLOR, 0)
    for x in (6, width - 6):
        for y in (6, height - 6):
            forged(s, s.mask(rect(x - 14, y - 14, x + 14, y + 14)) * (1 - s.mask(rect(10, 10, width - 10, height - 10))), 192, high=6)
            rivets(s, [(x, y)], 2.4)
    for i, (x, label) in enumerate(zip(SLATES, "123456789RHE")):
        s.put(s.mask(write(x + SLATE[0] / 2, 22, label, 7 if label == "1" else 10, 12, i)), CHALK if i < 9 else BRASS)
    for y, name in zip(SLATE_ROWS, ("GUEST", "HOME")):
        s.put(s.mask(write(82, y + SLATE[1] / 2, name, 86 if name == "GUEST" else 78, 20, y)), CHALK)
        for x in SLATES:
            s.put(s.mask(rect(x, y, x + SLATE[0], y + SLATE[1], 2)), (24, 20, 20), 2)
            s.put(s.mask(rect(x + 1.2, y + 1.2, x + SLATE[0] - 1.2, y + SLATE[1] - 1.2, 1.4)), SLATE_COLOR, 2)
    for label, (x, _) in LAMPS.items():
        s.put(s.mask(write(x - {"BALL": 32, "STRIKE": 40, "OUT": 28}[label], LAMP_Y + LAMP / 2, label, {"BALL": 38, "STRIKE": 55, "OUT": 31}[label], 12, x)), CHALK)
    out = Image.new("RGBA", (width, height + DIGIT_HEIGHT), (*BOARD_COLOR, 255))
    out.paste(s.done(0.8, 0.2, wrap=False), (0, 0))
    k, x = 4, 0
    for size in (DIGIT, NARROW_DIGIT):
        for ink, paper in ((CHALK, SLATE_COLOR), ((255, 186, 84), TOTAL_COLOR)):
            for digit in "0123456789":
                cell = Image.new("RGBA", (20 * k, DIGIT_HEIGHT * k), (*paper, 255))
                shape_of = Image.new("L", cell.size)
                write(10, DIGIT_HEIGHT / 2, digit, 10 if digit == "1" else 15, 18, int(digit))(ImageDraw.Draw(shape_of), k)
                cell.paste((*ink, 255), (0, 0), shape_of)
                cell = cell.crop((int(1.7 * k), 0, int(18.3 * k), DIGIT_HEIGHT * k))
                out.paste(cell.resize((size, DIGIT_HEIGHT), Image.LANCZOS), (x, height))
                x += size
    for n, color in enumerate(((26, 22, 22), HOT, HOT, EMBER)):
        cell = Image.new("RGBA", (LAMP * k, LAMP * k), (*BOARD_COLOR, 255))
        pen = ImageDraw.Draw(cell)
        for r, c in ((5.2, (108, 100, 94)), (4.0, color)) + (((2.0, (255, 246, 214)),) if n else ()):
            pen.ellipse([(LAMP / 2 - r) * k, (LAMP / 2 - r) * k, (LAMP / 2 + r) * k, (LAMP / 2 + r) * k], fill=(*c, 255))
        out.paste(cell.resize((LAMP, LAMP), Image.LANCZOS), (x + LAMP * (n % 2), height + LAMP * (n // 2)))
    off = out.crop((x, height, x + LAMP, height + LAMP))
    for left, count in LAMPS.values():
        for n in range(count):
            out.paste(off, (left + (LAMP + 3) * n, LAMP_Y))
    return out


def glow():
    """The light around a lamp that is on."""
    w = 64
    y, x = np.mgrid[0:w, 0:w] - (w - 1) / 2
    r = np.hypot(x, y) / (w / 2)
    alpha = np.clip(1 - r, 0, 1) ** 1.6 * 255
    core = np.clip(1.3 - r * 2.6, 0, 1)[..., None]
    rgb = np.array([255, 164, 56]) * (1 - core) + np.array([255, 244, 206]) * core
    return Image.fromarray(np.dstack([rgb, np.where(r < 0.26, 255, alpha)]).astype(np.uint8))


def houses():
    """Hills far away in the evening, with a workshop's chimney here and there."""
    w, h = 512, 64
    s = Sheet(w, h)
    s.alpha[:] = 0
    x = np.arange(s.size[1]) / OVER
    y = (np.arange(s.size[0]) / OVER)[:, None]
    t = x * 2 * math.pi / w
    rough = s.noise(70, 9, 201)
    for base, sizes, tone in ((20, ((3, 7), (5, 4), (11, 1.6)), (188, 138, 110)), (36, ((2, 6), (7, 3), (13, 1.4)), (128, 104, 82))):
        line = base + sum(a * np.sin(f * t + f * 1.3) for f, a in sizes)
        m = np.clip((y - line[None]) * OVER, 0, 1)
        s.put(m, np.array(tone) * (0.88 + 0.2 * rough)[..., None])
        s.alpha = np.maximum(s.alpha, m)
        if base == 20:
            for cx, bw, bh in ((66, 26, 12), (170, 34, 16), (300, 24, 11), (420, 36, 15)):
                top = 30 - bh
                m = np.maximum(s.mask(rect(cx - bw / 2, top, cx + bw / 2, 48)), s.mask(shape([(cx - bw / 2 - 2, top), (cx + bw / 2 + 2, top), (cx, top - 9)])))
                m = np.maximum(m, s.mask(rect(cx + bw * 0.22, top - 13, cx + bw * 0.22 + 4, top)))
                s.put(m, (112, 86, 74)), s.put(s.mask(rect(cx - bw * 0.3, top + 4, cx + bw * 0.3, top + 8)), (250, 186, 96))
                s.alpha = np.maximum(s.alpha, m)
    return clear(s.done(0.3, wrap=False), (150, 128, 112))


def plain(color, seed, spread=0.2, cells=14):
    s = Sheet(64, 64)
    s.color[:] = np.array(color, float) * (1 - spread / 2 + spread * (0.6 * s.noise(cells, cells, seed) + 0.4 * s.noise(4, 4, seed + 1)))[..., None]
    return s.done(0)


def iron(color, seed, dents=0.8):
    s = Sheet(64, 64)
    forged(s, np.ones(s.size), seed, color, 0, dents)
    return s.done(0.9)


SEAT_GREEN = (70, 100, 78)


def plates():
    """The wall in right center: riveted iron plates, like the side of a boiler, with rust that ran down from the seams."""
    w, h = 256, 128
    s = Sheet(w, h)
    forged(s, np.ones(s.size), 301, (104, 104, 110), 0, 0.6)
    rust = np.clip(s.noise(34, 2, 304) * 1.7 - 0.8, 0, 1) * np.linspace(0.9, 0.25, s.size[0])[:, None]
    s.put(rust * 0.7, (142, 82, 52))
    for k, (x0, y0) in enumerate(((0, 0), (128, 0), (-64, 64), (64, 64), (192, 64))):
        s.tint(1 + (0.1 * (k % 2) - 0.05) * s.mask(rect(x0, y0, x0 + 128, y0 + 64)))
    seams = np.zeros(s.size)
    for box in ((0, 0, w, 9), (0, 60, w, 69), (0, 119, w, 128), (-5, 0, 5, 64), (123, 0, 133, 64), (251, 0, 261, 64), (59, 64, 69, 128), (187, 64, 197, 128)):
        seams = np.maximum(seams, s.mask(rect(*box)))
    s.tint(1 - 0.45 * np.roll(blur(seams, 1.6 * OVER), 5, 0) * (1 - seams))
    forged(s, seams, 306, (92, 90, 96), 4, 0.5, 0.8)
    rivets(s, [(x, y) for x in range(8, w, 16) for y in (4.5, 64.5, 123.5)] + [(x, y) for x in (0, 128, 256) for y in (20, 34, 48)]
           + [(x, y) for x in (64, 192) for y in (82, 96, 110)], 2.4)
    return s.done(1.0)


def foundry():
    """The wall of a foundry: bricks between flat pillars, with a tall round window in an iron frame, lit by the fire inside."""
    w = 256
    s = brick_sheet(w, 24, 10, seed=311)
    pillar = np.maximum(s.mask(rect(0, 0, 22, w)), s.mask(rect(234, 0, 256, w)))
    band = np.maximum(s.mask(rect(0, 0, w, 14)), s.mask(rect(0, 236, w, w)))
    for m in (pillar, band):
        s.tint(1 - 0.4 * np.roll(blur(m, 3 * OVER), (6, 6), (0, 1)) * (1 - m))
        s.high += 6 * m
    s.put(s.mask(rect(0, 12, w, 18)), np.array((170, 146, 116)) * (0.8 + 0.3 * s.noise(40, 40, 312))[..., None], 12)

    def window(q):
        r = 58 - q
        return np.maximum(s.mask(lambda d, k: d.ellipse([(128 - r) * k, (100 - r) * k, (128 + r) * k, (100 + r) * k], fill=255)), s.mask(rect(70 + q, 100, 186 - q, 206 - q)))
    s.put(window(-9), np.array((170, 146, 116)) * (0.78 + 0.34 * s.noise(40, 40, 313))[..., None], 7)
    forged(s, window(0), 314, high=4)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    fire = np.exp(-(((x - 128) / 52) ** 2 + ((y - 176) / 62) ** 2))[..., None]
    s.put(window(5), np.array((168, 84, 36)) * (1 - fire) + np.array((255, 208, 120)) * fire, 1)
    bars = np.zeros(s.size)
    for a in (99, 128, 157):
        bars = np.maximum(bars, s.mask(rect(a - 2, 40, a + 2, 206)))
    for a in (74, 104, 138, 172):
        bars = np.maximum(bars, s.mask(rect(70, a - 2, 186, a + 2)))
    s.put(bars * window(3), (62, 52, 50), 5)
    return s.done(0.9)


def cut_out(s, m, inside=(230, 120, 40)):
    """The game shows a pixel or it doesn't, so that fire and water need no sorting."""
    s.alpha = m
    a = np.asarray(s.done(0, 0, wrap=False)).copy()
    a[..., 3] = np.where(a[..., 3] > 110, 255, 0)
    a[a[..., 3] == 0, :3] = inside
    return Image.fromarray(a)


def flame():
    """A fire, from red at its edge to pale yellow inside."""
    w, h = 64, 96
    s = Sheet(w, h)
    outer = [(32, 95), (16, 90), (6, 76), (5, 60), (12, 46), (13, 34), (19, 43), (23, 30), (24, 10), (34, 24), (40, 38), (45, 30), (50, 44), (58, 58), (59, 74), (50, 90)]

    def tongue(size, x, y):
        points = [((px - 32) * size + x, (py - 95) * size + y) for px, py in outer]
        return np.clip(blur(s.mask(shape(points)), 1.8 * OVER) * 6 - 2.5, 0, 1)
    m = tongue(1, 32, 94)
    for size, y, color in ((1, 94, (222, 82, 30)), (0.78, 93, EMBER), (0.55, 92, (252, 190, 78)), (0.32, 90, (255, 238, 180))):
        s.put(tongue(size, 32, y), color)
    return cut_out(s, m)


def jet():
    """Water that shoots up and falls apart."""
    w, h = 64, 128
    s = Sheet(w, h, (150, 196, 206))
    rng = np.random.default_rng(321)
    m = s.mask(shape([(27, 128), (37, 128), (41, 60), (47, 26), (40, 10), (32, 3), (23, 12), (17, 28), (23, 60)]))
    for _ in range(26):
        y = rng.uniform(4, 74)
        x, r = 32 + rng.choice((-1, 1)) * rng.uniform(6, 26 - 0.2 * y), rng.uniform(1.6, 4.2)
        m = np.maximum(m, s.mask(lambda d, k: d.ellipse([(x - r) * k, (y - r * 1.4) * k, (x + r) * k, (y + r * 1.4) * k], fill=255)))
    streak = s.noise(16, 4, 322)[..., None]
    s.color = np.array((118, 176, 194)) * (1 - streak) + np.array((244, 252, 252)) * streak
    return cut_out(s, m, (170, 210, 218))


COUNT = (32, 56)  # a digit on the sign for the hits into the bay


def count_digit(digit):
    s = Sheet(*COUNT, (30, 25, 25))
    s.put(s.mask(write(COUNT[0] / 2, COUNT[1] / 2, str(digit), 18 if digit == 1 else 27, 46, digit)), PAINT)
    return s.done(0, 0, wrap=False)


def splash_sign():
    """The sign on the brick wall that counts the hits into the bay. The digits are pictures of their own."""
    w, h = 128, 256
    s = Sheet(w, h)
    forged(s, np.ones(s.size), 331, (112, 110, 114), 9, 0.8, 2)
    forged(s, s.mask(rect(8, 8, w - 8, h - 8, 5)), 332, (56, 50, 50), 0, 1.4, 1)
    rivets(s, [(x, y) for x in (4.5, w - 4.5) for y in range(16, h, 32)] + [(x, y) for x in (32, 64, 96) for y in (4.5, h - 4.5)], 2.6, (140, 138, 142))
    signwriting(s, cut("SPLASH", w / 2 - 1, 33, 98, 28, 333, 3, 0.1), 335, CREAM_PAINT, 2.2, (1.4, 2.2))
    signwriting(s, cut("HITS", w / 2 - 1, 69, 88, 36, 334), 336, None, 2.6, (1.8, 2.8))
    # A splash: a crown of water with drops over it.
    y0 = 126
    crown = [(24, y0), (22, y0 - 16), (33, y0 - 9), (39, y0 - 25), (51, y0 - 10), (64, y0 - 32), (77, y0 - 10), (89, y0 - 25), (95, y0 - 9), (106, y0 - 16), (104, y0)]
    m = np.clip(blur(s.mask(shape(crown)), 1.2 * OVER) * 4 - 1.5, 0, 1)
    m = np.maximum(m, s.mask(lambda d, k: d.ellipse([18 * k, (y0 - 6) * k, 110 * k, (y0 + 6) * k], fill=255)))
    for x, y, r in ((28, y0 - 26, 2.6), (100, y0 - 26, 2.6), (51, y0 - 27, 2.2), (77, y0 - 27, 2.2)):
        m = np.maximum(m, s.mask(lambda d, k: d.ellipse([(x - r) * k, (y - r) * k, (x + r) * k, (y + r) * k], fill=255)))
    s.put(m, (150, 184, 188))
    s.high += m * 5 * np.minimum(1, blur(m, 1.6 * OVER) * 2 - 1).clip(0, 1)
    for x in (12, 66):
        s.put(s.mask(rect(x, 146, x + 50, 236, 3)), (104, 100, 102), 8)
        s.put(s.mask(rect(x + 3, 149, x + 47, 233, 2)), (30, 25, 25), 0)
    return s.done(0.8, wrap=False)


def record_shield():
    """The marker of the record home run, like the one that Oracle Park had for number 756."""
    w = 128
    s = Sheet(w, w)

    def shield(q):
        a, c = 3 + q, w - 3 - q
        return shape([(a, 7 + q), (a + 12, 3 + q), (64, 9 + q), (c - 12, 3 + q), (c, 7 + q), (c, 78 - q * 0.3), (c - 18, 104 - q * 0.6), (64, 126 - q * 1.2), (a + 18, 104 - q * 0.6), (a, 78 - q * 0.3)])
    s.alpha = s.mask(shield(0))
    forged(s, s.mask(shield(0)), 341, BRASS, 9, 0.8, 2)
    forged(s, s.mask(shield(6)), 342, (56, 50, 50), 0, 1.4, 1)
    signwriting(s, cut("GRANDPA", w / 2 - 1, 29, 100, 23, 343, 0, 0.06), 344, CREAM_PAINT, 1.8, (1.2, 1.8))
    signwriting(s, cut("756", w / 2 - 2, 70, 94, 50, 345), 346, None, 3, (2.2, 3.4))
    return clear(s.done(0.8, wrap=False), (62, 56, 56))


def own_textures():
    return {
        "bricks": bricks(), "arch": arch(), "tunnel": tunnel(), "lumber": lumber(), "plates": plates(), "foundry": foundry(), "flame": flame(), "jet": jet(), "splash_sign": splash_sign(), "record_shield": record_shield(),
        **{f"count{k}": count_digit(0) for k in range(2)}, **{f"digit{k}": count_digit(k) for k in range(10)},
        "toolbox": toolbox(), "pennant": pennant(), "tool_wall": tool_wall(), "rail": rail(),
        "tread_plate": tread_plate(), "sawdust": sawdust(), "blade": saw_blade().resize((128, 128), Image.LANCZOS), "blade_shadow": blade_shadow(), "steel_plate": steel_plate(), "mound": mound().resize((64, 64), Image.LANCZOS), "ruler": ruler(),
        "siding": siding(), "roof_iron": roof_iron(), "saw_edge": saw_edge(), "shop_front": shop_front(), "shed_wall": shed_wall(),
        "shingles": shingles(), "leather": leather().resize((64, 64), Image.LANCZOS), "cuff": cuff(), "brick_block": brick_block(), "question_block": question_block(),
        "big_sign": big_sign(), "back_boards": back_boards().resize((256, 64), Image.LANCZOS), "scoreboard": scoreboard(), "glow": glow(),
        "houses": houses(), "grass_edge": grass_edge(),
        "bright_iron": iron(BRIGHT_IRON, 211), "iron": iron(IRON, 214), "brass": iron(BRASS, 217, 0.5), "lamp": plain((255, 226, 160), 220, 0.05), "chalk_white": plain((238, 226, 200), 222, 0.12),
        "seat": wood(128, 128, 4, [SEAT_GREEN, (64, 92, 72)], 165).done(1.0), "bench": wood(128, 128, 4, [(168, 122, 80), (156, 112, 74)], 161).done(1.0), "post": wood(64, 64, 2, [TIMBER], 162, True).done(1.0),
        "dark_wood": wood(128, 128, 4, [DARK_TIMBER, (88, 60, 42)], 163, True).done(1.0),
    }


if __name__ == "__main__":
    import sys
    images = own_textures()
    sheet, x, y, high = Image.new("RGB", (1560, 1500), (120, 60, 120)), 0, 0, 0
    for img in images.values():
        if x + img.width > sheet.width:
            x, y, high = 0, y + high + 6, 0
        sheet.paste(img, (x, y), img)
        x, high = x + img.width + 6, max(high, img.height)
    sheet.save(sys.argv[1])
