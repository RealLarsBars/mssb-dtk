"""The dragon's skull of the Boneyard. It is sculpted as a solid shape out of simple ones, made into a mesh with few triangles, and what
the mesh can't have (cracks, pits, shade in the hollows) goes into a picture of the shape from the side, from the top and from both ends.

s runs from the back of the head to the snout, y up, and w sideways, all in meters. Both sides are the same."""

import functools
import math

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates

STEP = 0.16
S0, S1, Y0, Y1, W1 = -2.0, 40.0, -1.0, 29.5, 9.6
BOARD_S, BOARD_LOW, BOARD_WIDTH = 10.9, 6.4, 22.4  # where the scoreboard is, between the teeth
GUM, LIP = 14.6, 5.0  # the lower edge of the upper jaw, and the upper edge of the lower one
SIDE_SCALE = 512 / (S1 - S0)  # pixels a meter
SHEET = 512
SIDE_H, TOP_H = 348, 82
LINES = {"side": 0, "top": SIDE_H, "end": SIDE_H + TOP_H}


def curve(points):
    """A soft line through points of (s, value)."""
    from scipy.interpolate import PchipInterpolator

    xs, ys = zip(*points)
    f = PchipInterpolator(xs, ys, extrapolate=False)
    return lambda s: f(np.clip(s, xs[0], xs[-1]))


def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


def cut(a, b, k):
    return -smin(-a, b, k)


def loft(s, y, w, first, last, low, high, wide, p=2.6):
    """A long shape: its lower and upper edge and half its width at each s."""
    lo, hi, hw = low(s), high(s), wide(s)
    hh = (hi - lo) / 2
    q = (np.abs(w / hw) ** p + np.abs((y - (lo + hi) / 2) / hh) ** p + 1e-9) ** (1 / p)
    return np.maximum((q - 1) * np.minimum(hw, hh), np.maximum(first - s, s - last))


def egg(s, y, w, center, size, turn=0.0):
    """turn: degrees that its front goes up."""
    c, d = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    a, b = s - center[0], y - center[1]
    q = np.sqrt(((a * c + b * d) / size[0]) ** 2 + ((b * c - a * d) / size[1]) ** 2 + ((w - center[2]) / size[2]) ** 2 + 1e-9)
    return (q - 1) * min(size)


def rod(s, y, w, a, b, r0, r1):
    a, b = np.array(a, float), np.array(b, float)
    way = b - a
    t = np.clip(((s - a[0]) * way[0] + (y - a[1]) * way[1] + (w - a[2]) * way[2]) / way.dot(way), 0, 1)
    return np.sqrt((s - a[0] - t * way[0]) ** 2 + (y - a[1] - t * way[1]) ** 2 + (w - a[2] - t * way[2]) ** 2) - (r0 + (r1 - r0) * t)


def bent_rod(s, y, w, points, radii):
    d = None
    for a, b, r0, r1 in zip(points, points[1:], radii, radii[1:]):
        e = rod(s, y, w, a, b, r0, r1)
        d = e if d is None else np.minimum(d, e)
    return d


def ring(s, y, w, center, size, thick, turn, tilt=0.0):
    """The rim of a hole that one looks into from the side. tilt: how far it goes in with every meter forward."""
    c, d = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    a, b = s - center[0], y - center[1]
    u, v = (a * c + b * d) / size[0], (b * c - a * d) / size[1]
    r = np.sqrt(u * u + v * v + 1e-9)
    return np.sqrt(((r - 1) * min(size)) ** 2 + (w - center[2] + tilt * a) ** 2) - thick


EYE, EYE_SIZE, EYE_TURN = (15.2, 20.0, 5.0), (3.5, 2.25), -24
NOSE, NOSE_SIZE, NOSE_TURN = (31.6, 18.3, 3.5), (1.75, 0.95), -8


def solid(s, y, w):
    """How far a place is from the bone: less than 0 inside."""
    w = np.abs(w)
    # The upper jaw, from the cheeks to the beak.
    roof = curve([(8, 22), (12, 24.2), (16, 24.2), (20, 22.6), (24, 21.0), (28, 20.4), (32, 20.6), (35, 20.0), (37.5, 17.6), (38.6, 14.8)])
    gum = curve([(8, 16.4), (12, 15.4), (18, 14.8), (24, 14.7), (30, 14.8), (34, 14.5), (36.4, 13.6), (38.6, 12.0)])
    wide = curve([(8, 5.2), (13, 5.8), (18, 5.4), (22, 4.7), (27, 4.6), (32, 4.9), (35, 4.2), (37.3, 2.4), (38.6, 0.7)])
    d = loft(s, y, w, 8, 38.6, gum, roof, wide, 2.5)
    d = smin(d, egg(s, y, w, (8.6, 21.2, 0), (8.6, 7.4, 6.2), 14), 1.6)  # the brain case
    d = cut(d, egg(s, y, w, (26.2, 19.8, 5.6), (4.6, 1.9, 1.7), -4), 1.2)  # the hollow beside the nose
    d = smin(d, egg(s, y, w, (21.6, 21.2, 3.2), (3.2, 1.6, 1.8), -20), 0.8)  # the swelling in front of the eye
    d = smin(d, rod(s, y, w, (24.5, 21.5, 0.9), (34.5, 21.0, 0.8), 0.9, 0.7), 0.9)  # the bridge of the nose
    d = smin(d, bent_rod(s, y, w, [(34.6, 21.1, 0), (36.8, 20.0, 0), (38.3, 17.0, 0), (38.7, 12.8, 0)], [1.0, 1.5, 1.3, 0.35]), 0.7)  # the beak
    # The bone under the eye runs back to the hinge of the jaw, with a hole over and under it.
    d = cut(d, egg(s, y, w, (9.0, 17.0, 6.6), (2.9, 1.5, 3.4), 20), 0.7)
    d = smin(d, bent_rod(s, y, w, [(24.0, 16.4, 4.2), (18.5, 16.9, 5.6), (12.5, 17.6, 6.5), (7.0, 19.6, 6.4)], [0.9, 1.15, 1.1, 1.3]), 0.7)
    d = smin(d, bent_rod(s, y, w, [(5.4, 21.0, 5.4), (6.4, 16.5, 6.3), (7.6, 12.0, 6.2), (6.6, 7.6, 5.9), (8.0, 3.0, 5.6)], [1.7, 1.5, 1.05, 1.5, 2.0]), 0.9)
    d = smin(d, rod(s, y, w, (2.6, 18.0, 5.2), (4.6, 5.5, 5.4), 1.1, 0.8), 0.7)
    # The sockets, with a thick rim and a heavy brow that gives it an angry look.
    d = cut(d, egg(s, y, w, (EYE[0], EYE[1], 5.6), (*EYE_SIZE, 5.0), EYE_TURN), 0.35)
    d = smin(d, ring(s, y, w, (EYE[0], EYE[1], 5.3), (EYE_SIZE[0] + 0.45, EYE_SIZE[1] + 0.45), 0.62, EYE_TURN, 0.08), 0.35)
    d = smin(d, bent_rod(s, y, w, [(10.0, 24.0, 5.2), (13.5, 23.6, 6.0), (17.0, 21.9, 5.9), (20.4, 19.4, 5.0)], [1.0, 1.05, 1.0, 0.6]), 0.4)
    for k, (a, r) in enumerate(((10.6, 0.8), (12.6, 0.95), (14.6, 0.85), (16.4, 0.75), (18.0, 0.6))):  # knobs on the brow
        up = np.interp(a, [10, 13.5, 17, 20.4], [24.4, 24.1, 22.4, 19.8])
        d = smin(d, rod(s, y, w, (a, up, 5.9), (a - 0.9, up + 1.9 * r, 6.6), r * 0.62, 0.12), 0.3)
    d = cut(d, egg(s, y, w, (NOSE[0], NOSE[1], 5.0), (*NOSE_SIZE, 2.6), NOSE_TURN), 0.25)
    d = smin(d, ring(s, y, w, (NOSE[0], NOSE[1], 4.45), (NOSE_SIZE[0] + 0.2, NOSE_SIZE[1] + 0.2), 0.36, NOSE_TURN, 0.02), 0.25)
    # Swollen gums over the roots of the teeth.
    for a, _ in upper_teeth():
        side = tooth_side(a)
        d = smin(d, rod(s, y, w, (a, GUM + 0.5, side), (a - 0.3, GUM + 2.4, side + 0.05), 0.62, 0.3), 0.35)
    for a in (4.4, 7.2, 10.0):  # plates on top of the head
        d = smin(d, egg(s, y, w, (a, 27.6 - 0.05 * (a - 7) ** 2, 1.6), (1.5, 0.8, 1.4), 0), 0.4)

    # The lower jaw, with a deep chin.
    lip = curve([(6, 6.0), (9, 6.2), (12, 5.3), (20, 5.0), (30, 5.1), (34, 5.5), (37, 5.4)])
    under = curve([(6, 1.2), (10, 1.4), (16, 0.6), (22, 0.9), (28, 0.4), (32, -0.8), (35, -0.6), (37, 1.6)])
    thick = curve([(6, 5.9), (12, 6.0), (22, 5.4), (30, 5.3), (34, 4.7), (36, 3.2), (37, 1.4)])
    j = loft(s, y, w, 6, 37, under, lip, thick, 2.8)
    j = cut(j, egg(s, y, w, (17.0, 3.2, 7.0), (5.4, 1.0, 1.6), 3), 0.8)
    j = smin(j, bent_rod(s, y, w, [(9, 1.6, 5.4), (15, 1.2, 5.6), (20, 1.4, 5.2)], [1.0, 0.9, 0.5]), 0.6)
    j = smin(j, egg(s, y, w, (33.5, 1.0, 3.6), (2.4, 1.6, 1.6), 20), 0.6)
    for a, _ in lower_teeth():
        side = tooth_side(a) + 0.15
        j = smin(j, rod(s, y, w, (a, LIP - 0.3, side), (a, LIP - 1.9, side + 0.05), 0.6, 0.3), 0.35)
    return smin(d, j, 0.5)


def tooth_side(a):
    return float(np.interp(a, [10, 20, 30, 33.5, 35.2, 36.4, 37.2], [5.0, 4.75, 4.6, 4.2, 3.2, 1.9, 0.8]))


def upper_teeth():
    """Where, and how long."""
    out = [(11.6 + 1.62 * k, 1.5 + 0.45 * (k % 3 == 1)) for k in range(12)]
    return out + [(31.2, 1.8), (33.6, 3.3), (35.0, 3.9), (36.2, 2.7), (37.0, 1.8)]


def lower_teeth():
    out = [(12.4 + 1.62 * k, 1.25 + 0.35 * (k % 3 == 0)) for k in range(12)]
    return out + [(32.2, 1.7), (34.5, 4.2), (35.8, 3.2), (36.7, 2.2)]


@functools.lru_cache(None)
def volume():
    """The shape on a grid, w from the middle to one side."""
    s, y, w = (np.arange(a, b, STEP, dtype=np.float32) for a, b in ((S0, S1), (Y0, Y1), (-2 * STEP, W1)))
    return solid(s[:, None, None], y[None, :, None], w[None, None, :]).astype(np.float32)


def look(values, s, y, w):
    at = [(s - S0) / STEP, (y - Y0) / STEP, (np.abs(w) + 2 * STEP) / STEP]
    return map_coordinates(values, at, order=1, mode="nearest")


@functools.lru_cache(None)
def mesh(triangles):
    """Points of (s, y, w), triangles and normals."""
    import fast_simplification
    from skimage.measure import marching_cubes

    v = volume()[:, :, 2:]
    v = np.pad(np.concatenate([v[:, :, :0:-1], v], 2), 1, constant_values=1.0)
    points, faces, _, _ = marching_cubes(v, 0.0)
    points = (points - 1) * STEP + (S0, Y0, -(v.shape[2] - 3) / 2 * STEP)
    points, faces = points.astype(np.float32), faces.astype(np.int32)
    for agg in (3, 5, 7, 9, 9, 9):
        if len(faces) > triangles:
            points, faces = fast_simplification.simplify(points, faces, target_count=max(triangles, len(faces) // 6), agg=agg)
    e = 0.3
    n = np.stack([look(volume(), *(points + o).T) - look(volume(), *(points - o).T) for o in np.eye(3) * e], 1)
    return points, faces, n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)


def _noise(shape, cells, seed):
    rng = np.random.default_rng(seed)
    small = rng.random((cells[0] + 3, cells[1] + 3))
    y, x = np.mgrid[0 : shape[0], 0 : shape[1]]
    return map_coordinates(small, [1 + y * cells[0] / shape[0], 1 + x * cells[1] / shape[1]], order=3, mode="nearest")


def _cracks(shape, seed, count, rng_len):
    """Fine dark lines that wander and fork."""
    from PIL import ImageDraw

    rng = np.random.default_rng(seed)
    img = Image.new("L", (shape[1] * 3, shape[0] * 3))
    d = ImageDraw.Draw(img)
    for _ in range(count):
        lines = [(rng.uniform(0, shape[1]), rng.uniform(0, shape[0]), rng.uniform(0, 6.28), rng.integers(*rng_len), 1.5)]
        while lines:
            x, y, t, left, wide = lines.pop()
            while left > 0:
                t2 = t + rng.normal(0, 0.55)
                step = rng.uniform(3, 7)
                x2, y2 = x + step * math.cos(t2), y + step * math.sin(t2)
                d.line([x * 3, y * 3, x2 * 3, y2 * 3], fill=255, width=max(1, round(3 * wide * min(1, left / 5 + 0.3))))
                x, y, left = x2, y2, left - 1
                if rng.random() < 0.1 and wide > 1:
                    lines.append((x, y, t + rng.choice((-1, 1)) * rng.uniform(0.6, 1.2), left // 2, 0.9))
    return np.asarray(img.resize((shape[1], shape[0]), Image.LANCZOS)) / 255


def _shade(s, y, w, hit, seed, away=None):
    """The colors of what a picture shows. s, y, w: the place on the bone that each pixel sees. away: how far that is from the viewer."""
    v = volume()
    n = np.stack([look(v, s + a, y + b, w + c) - look(v, s - a, y - b, w - c) for a, b, c in np.eye(3) * 0.2], -1)
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)
    open_ = np.zeros_like(s)
    for far, share in ((0.35, 0.3), (0.8, 0.3), (1.6, 0.25), (3.0, 0.15)):
        got = look(v, s + far * n[..., 0], y + far * n[..., 1], w + far * n[..., 2]) / far
        open_ += share * np.clip(got, 0, 1)
    if away is not None:  # what lies deeper than all around it is dark
        near = np.minimum(away, 9.0)
        m = gaussian_filter(hit.astype(float), 12)
        hollow = near - gaussian_filter(near * hit, 12) / np.maximum(m, 1e-3)
        open_ -= np.clip(hollow * 0.3 - 0.12, 0, 0.6)
    shape = s.shape
    grain = _noise(shape, (max(3, shape[0] // 5), max(3, shape[1] // 34)), seed) - 0.5  # along the head
    blots = _noise(shape, (max(2, shape[0] // 40), max(2, shape[1] // 44)), seed + 1) - 0.5
    pits = np.clip((_noise(shape, (max(3, shape[0] // 6), max(3, shape[1] // 6)), seed + 2) - 0.93) * 6, 0, 1)
    cracks = _cracks(shape, seed + 3, max(3, shape[0] * shape[1] // 11000), (6, 18))
    high = 1.6 * grain + 1.2 * blots - 1.4 * pits - 2.6 * cracks
    slope = np.gradient(high, axis=0) * 0.35
    lit = 0.90 + 0.2 * n[..., 1] + 0.05 * n[..., 0] + np.clip(slope, -0.16, 0.16)
    bone = np.array((246, 232, 200.0))
    old = np.array((150, 104, 68.0))
    dark = np.array((46, 26, 24.0))
    c = bone * (lit * (1 + 0.16 * grain))[..., None]
    c += (np.array((222, 186, 138)) - c) * np.clip(0.28 + 0.9 * blots, 0, 0.5)[..., None] * 0.7
    low = np.clip((5.5 - y) / 6, 0, 1)[..., None] * 0.4  # the sand has colored what lay in it
    c += (np.array((206, 142, 96)) * lit[..., None] - c) * low
    shade = np.clip(1 - open_, 0, 1)[..., None]
    c += (old * lit[..., None] - c) * np.clip(shade * 1.9 - 0.25, 0, 1)
    c += (dark - c) * np.clip(shade * 2.4 - 1.15, 0, 1)
    c += (old * 0.6 - c) * np.clip(cracks * 0.85 + pits * 0.35, 0, 1)[..., None]
    c[~hit] = bone * 0.8
    return c.clip(0, 255)


def _see(a0, a1, b0, b1, width, height, place, depths):
    """A picture without perspective: goes through the grid until it meets the bone."""
    a, b = np.meshgrid(a0 + (np.arange(width) + 0.5) * (a1 - a0) / width, b1 - (np.arange(height) + 0.5) * (b1 - b0) / height)
    found = np.full(a.shape, np.nan)
    last = np.ones(a.shape)
    for d0, d1 in zip(depths, depths[1:]):
        got = look(volume(), *place(a, b, np.full(a.shape, d1)))
        new = np.isnan(found) & (got < 0)
        found[new] = (d0 + (d1 - d0) * last / np.maximum(last - got, 1e-6))[new]
        last = got
    hit = ~np.isnan(found)
    return [np.asarray(v, float) for v in place(a, b, np.where(hit, found, depths[-1]))], hit


def spread(c, hit):
    """What is around the shape gets the color of its edge, so that no gap shows there."""
    m = hit.astype(float)
    out = c.copy()
    for size in (2, 6, 20):
        near = gaussian_filter(m, size)
        blur = np.stack([gaussian_filter(c[..., k] * m, size) for k in range(3)], -1) / np.maximum(near, 1e-4)[..., None]
        fill = (~hit) & (near > 0.02)
        out[fill] = blur[fill]
        hit = hit | fill
        c, m = out.copy(), hit.astype(float)
    return out


@functools.lru_cache(None)
def picture():
    sheet = np.zeros((SHEET, SHEET, 3))
    deep = np.arange(W1 - 0.1, -0.2, -STEP)
    (s, y, w), hit = _see(S0, S1, Y0, Y1, SHEET, SIDE_H, lambda a, b, d: (a, b, d), deep)
    sheet[:SIDE_H] = spread(_shade(s, y, w, hit, 1, W1 - w), hit)
    (s, y, w), hit = _see(S0, S1, 0, 8.0, SHEET, TOP_H, lambda a, b, d: (a, d, b), np.arange(Y1 - 0.2, 9, -STEP))
    sheet[SIDE_H : SIDE_H + TOP_H] = spread(_shade(s, y, w, hit, 11), hit)
    h = SHEET - LINES["end"]
    for k, depths in enumerate((np.arange(S1 - 0.2, 20, -STEP), np.arange(S0 + 0.2, 18, STEP))):  # from the front, from behind
        (s, y, w), hit = _see(Y0, Y1, 0, 8.0, SHEET // 2, h, lambda a, b, d: (d, a, b), depths)
        sheet[LINES["end"] :, k * SHEET // 2 : (k + 1) * SHEET // 2] = spread(_shade(s, y, w, hit, 21 + k), hit)
    return Image.fromarray(np.dstack([sheet, np.full((SHEET, SHEET), 255)]).astype(np.uint8), "RGBA")


def spots(points, normal):
    """Where the corners of a triangle are in the picture."""
    s, y, w = np.asarray(points, float).T
    w = np.abs(w)
    a, b, c = np.abs(normal)
    if c >= 0.75 * max(a, b):
        u, v = (s - S0) / (S1 - S0) * SHEET, (Y1 - y) / (Y1 - Y0) * SIDE_H
        v = np.clip(v, 1, SIDE_H - 2)
    elif b >= a:
        u, v = (s - S0) / (S1 - S0) * SHEET, SIDE_H + np.clip((8.0 - w) / 8.0 * TOP_H, 2, TOP_H - 3)
    else:
        h = SHEET - LINES["end"]
        u = np.clip((y - Y0) / (Y1 - Y0) * SHEET / 2, 1, SHEET / 2 - 2) + (0 if normal[0] > 0 else SHEET / 2)
        v = LINES["end"] + np.clip((8.0 - w) / 8.0 * h, 2, h - 2)
    return [(p / SHEET, q / SHEET) for p, q in zip(u, v)]


if __name__ == "__main__":
    picture().save("/tmp/skull.png")
    points, faces, _ = mesh(4200)
    print(len(points), len(faces))
