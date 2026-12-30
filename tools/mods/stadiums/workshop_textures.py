"""Pictures for the three workshops in the outfield wall and the planks of the foul lines, drawn like the rest of
toolshed_textures.py: height maps with light from the upper left. Nothing here comes from the game."""

import math

import numpy as np
from PIL import Image
from shapely.geometry import LineString

from toolshed_letters import pen
from toolshed_textures import (BRASS, BRIGHT_IRON, DARK_TIMBER, EMBER, HOT, IRON, OVER, PALE_TIMBER, TIMBER, Sheet, blur, boards, brick_sheet, clear,
                               forged, light, mallet, rect, rivets, shape, turned, wood, write)

STONE = (176, 152, 122)
PLY = (214, 184, 140)
TAPE_YELLOW = (250, 196, 36)


def line(points, width):
    return pen(LineString(points).buffer(width / 2))


def mix(a, b, t):
    return np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t


def bricks_wide(w, h, seed):
    """The park's bricks, for a sheet that is not square."""
    s, big = Sheet(w, h), brick_sheet(max(w, h), 16, 8, seed=seed)
    rows, columns = s.size
    s.color, s.high = big.color[:rows, :columns].copy(), big.high[:rows, :columns].copy()
    return s


def stone(s, polygons, seed, color=STONE, high=6.0):
    rng, rough = np.random.default_rng(seed), s.noise(48, 24, seed + 1)
    whole = np.zeros(s.size)
    for p in polygons:
        whole = np.maximum(whole, s.mask(shape(p)))
    s.put(blur(whole, 1.3 * OVER), (44, 32, 28), 0.0)
    for p in polygons:
        m = s.mask(shape(p))
        s.put(m, np.array(color) * rng.uniform(0.84, 1.1) * (0.78 + 0.36 * rough)[..., None])
        s.high = s.high * (1 - m) + m * (high * np.minimum(1, blur(m, 1.4 * OVER) * 1.7 - 0.7).clip(0, 1) + rough * 1.4)


def pilasters(s, wide, seed):
    """Cut stones up both sides, half of a pillar on each."""
    w, h = s.w, s.h
    parts = []
    for k in range(5):
        y0, y1 = h * k / 5 + 0.7, h * (k + 1) / 5 - 0.7
        x = wide + (3 if k % 2 else 0)
        parts += [[(-4, y0), (x, y0), (x, y1), (-4, y1)], [(w - x, y0), (w + 4, y0), (w + 4, y1), (w - x, y1)]]
    stone(s, parts, seed)


def furnace_front():
    """A furnace in the brick wall: a wide arch of cut stones with an iron band and a hook on both sides. The mouth is open
    down to the ground, so that a ball can roll in."""
    w, h = 256, 128  # 5.9 by 2.44 meters
    s = bricks_wide(w, h, 401)
    pilasters(s, 13, 402)
    px, py = w / 5.9, h / 2.438
    cx, half, spring, top = w / 2, 1.4 * px, h - 1.15 * py, h - 2.05 * py
    ring = 15

    def arc(k, count, r):  # flatter than half a circle
        t = math.pi * (1 + k / count)
        return cx + (half + r) * math.cos(t), spring + (spring - top + r) * math.sin(t)
    count, parts = 11, []
    for k in range(count):
        far = ring + (6 if k == count // 2 else 0)
        parts.append([arc(k + 0.06, count, far), arc(k + 0.5, count, far), arc(k + 0.94, count, far), arc(k + 0.94, count, -1), arc(k + 0.5, count, -1), arc(k + 0.06, count, -1)])
    for side in (-1, 1):
        for k in range(3):
            y0, y1 = spring + (h - spring) * k / 3 + 0.7, spring + (h - spring) * (k + 1) / 3 - 0.7
            x0, x1 = sorted((cx + side * (half - 1), cx + side * (half + ring + 4 * (k % 2) - 2)))
            parts.append([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    light(s, cx, h * 0.62, 74, 0.55)
    stone(s, parts, 403, (190, 158, 122))
    light(s, cx, h * 0.62, 50, 0.4)
    # Iron plates with rivets on the bricks beside it, and tongs that hang there.
    for x in (30, w - 30):
        m = s.mask(rect(x - 9, 30, x + 9, h - 26, 2))
        s.tint(1 - 0.45 * np.roll(blur(m, 1.6 * OVER), (4, 4), (0, 1)) * (1 - m))
        forged(s, m, 404, IRON, 5.0)
        rivets(s, [(x + dx, y) for dx in (-5.5, 5.5) for y in (35, h - 31)], 1.9)
        for dx in (-2, 2):
            m = s.mask(line([(x, 42), (x + dx * 1.9, 58), (x + dx * 0.5, 72), (x + dx * 2.2, 90)], 2.4))
            s.put(m, np.array(BRIGHT_IRON) * 1.1), setattr(s, "high", s.high + 4 * m)
    hole = np.maximum(s.mask(shape([arc(k, 32, 0) for k in range(33)])), s.mask(rect(cx - half, spring - 1, cx + half, h + 4)))
    s.alpha = 1 - (hole > 0.5)
    return clear(s.done(1.1, wrap=False), (150, 74, 34))


def fire_bed():
    """What burns inside: white hot at the coals, red under the vault."""
    w, h = 128, 64
    s = Sheet(w, h)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    n = 0.6 * s.noise(9, 5, 411) + 0.4 * s.noise(22, 12, 412)
    # Tongues of fire over the coals.
    tongues = np.zeros(s.size)
    for k, (cx, tall, wide) in enumerate(((22, 36, 11), (40, 50, 13), (60, 44, 13), (81, 54, 14), (104, 38, 12))):
        base = h - 9
        up = np.clip((base - y) / tall, 0, 1.3)
        sway = 5 * np.sin(up * 4 + k * 1.9)
        tongues = np.maximum(tongues, np.clip(1.25 - np.abs(x - cx - sway) / (wide * np.clip(1.05 - up, 0.02, 1) ** 0.75) - up * 0.35, 0, 1) * (up < 1.02))
    glow = np.exp(-(((x - w / 2) / 50) ** 2 + ((y - h * 0.78) / 30) ** 2))
    heat = np.clip(0.2 + 0.52 * glow + 0.72 * blur(tongues, 1.2 * OVER) + 0.3 * (n - 0.5), 0, 1)
    stops = np.array((0, 0.25, 0.5, 0.75, 1.0))
    colors = np.array(((52, 14, 10), (142, 34, 14), (232, 96, 22), (255, 176, 58), (255, 240, 176)), float)
    s.color = np.dstack([np.interp(heat, stops, colors[:, i]) for i in range(3)])
    rng = np.random.default_rng(413)
    for k in range(26):
        cx, cy, r = rng.uniform(0, w), h - rng.uniform(1, 9), rng.uniform(3, 5.5)
        d = np.hypot(x - cx, (y - cy) * 1.25) / r
        m = np.clip((1 - d) * 4, 0, 1)
        s.put(m, mix((96, 30, 18), (255, 150, 44), rng.uniform(0, 1)))
        s.put(np.clip(1 - abs(d - 0.92) * 9, 0, 1), (255, 220, 120))
    for cx in (32, 64, 96):  # the grate
        m = s.mask(rect(cx - 1.4, h - 15, cx + 1.4, h))
        s.put(m, (70, 24, 16))
    s.put(s.mask(rect(0, h - 15, w, h - 12.4)), (84, 28, 18))
    return s.done(0.2, 0.0, wrap=False)


def foundry_bay():
    """The open front of the foundry between two furnaces: stone pillars, a low wall under the counter, and an iron beam."""
    w, h = 256, 128
    s = bricks_wide(w, h, 421)
    px, py = w / 5.9, h / 2.438
    x0, x1, y0, y1 = 0.42 * px, w - 0.42 * px, h - 2.0 * py, h - 0.85 * py
    pilasters(s, x0 - 1, 422)
    beam = s.mask(rect(0, y0 - 17, w, y0))
    s.tint(1 - 0.5 * np.roll(blur(beam, 1.6 * OVER), 6, 0) * (1 - beam))
    forged(s, beam, 423, (96, 92, 96), 6.0, 0.7)
    rivets(s, [(x, y0 - 8.5) for x in range(10, w, 22)], 2.6)
    # Flat stones along the foot of the wall, and air holes with a glow.
    stone(s, [[(x0 + 2 + (x1 - x0 - 4) * k / 6 + 0.7, h - 13), (x0 + 2 + (x1 - x0 - 4) * (k + 1) / 6 - 0.7, h - 13), (x0 + 2 + (x1 - x0 - 4) * (k + 1) / 6 - 0.7, h + 3), (x0 + 2 + (x1 - x0 - 4) * k / 6 + 0.7, h + 3)] for k in range(6)], 424)
    for cx in (w * 0.3, w * 0.5, w * 0.7):
        s.put(s.mask(rect(cx - 7, h - 30, cx + 7, h - 21, 4), 0.6), (206, 92, 30), -3)
        light(s, cx, h - 25, 9, 0.7)
    s.alpha = 1 - (s.mask(rect(x0, y0, x1, y1)) > 0.5)
    return clear(s.done(1.1, wrap=False), (96, 58, 38))


GLASS = ((112, 206, 184), (246, 168, 70), (120, 178, 224), (236, 112, 84), (182, 214, 110), (206, 150, 214))


def glass_shelf():
    """The back of the foundry: finished glass on two shelves, with the light of the fire behind it."""
    w, h = 256, 128
    s = brick_sheet(w, 24, 10, seed=431)
    s2 = Sheet(w, h)
    s2.color, s2.high = s.color[:h * OVER].copy(), s.high[:h * OVER].copy()
    s = s2
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    s.color = s.color * np.array((0.86, 0.66, 0.5))
    light(s, w * 0.2, h * 0.7, 46, 1.0), light(s, w * 0.78, h * 0.62, 50, 1.0)
    rng = np.random.default_rng(432)
    for row, floor in enumerate((52, 104)):
        m = s.mask(rect(0, floor, w, floor + 7))
        s.tint(1 - 0.5 * np.roll(blur(m, 1.5 * OVER), 7, 0) * (1 - m))
        s.put(m, np.array(TIMBER) * (0.7 + 0.5 * s.noise(12, 40, 433))[..., None], 4)
        cx = 14
        while cx < w - 10:
            tall, wide = rng.uniform(20, 36), rng.uniform(6.5, 11)
            tone = np.array(GLASS[rng.integers(len(GLASS))], float)
            kind = rng.integers(3)
            t = np.clip((floor - y) / tall, 0, 1)
            shape_at = {0: 0.5 + 0.5 * np.sin(math.pi * np.clip(t * 1.35, 0, 1)) * (t < 0.72) + 0.0, 1: np.where(t < 0.55, 1.0, np.where(t < 0.7, 1 - (t - 0.55) * 4.4, 0.34)),
                        2: 0.42 + 0.58 * np.abs(np.cos(t * math.pi))}[int(kind)]
            half = wide * shape_at
            inside = np.clip((half - np.abs(x - cx)) * 1.6, 0, 1) * ((y < floor) & (y > floor - tall))
            side = (x - cx) / np.maximum(half, 1)
            shade = 0.62 + 0.5 * np.clip(1 - np.abs(side + 0.1), 0, 1) - 0.3 * np.clip(np.abs(side) - 0.7, 0, 1)
            s.put(inside * 0.92, tone * shade[..., None])
            s.put(np.clip(1 - np.abs(side + 0.45) * 7, 0, 1) * inside * (t > 0.12) * (t < 0.88) * 0.85, (255, 250, 232))
            cx += wide * 2 + rng.uniform(3, 9)
    return s.done(0.5, 0.2)


def pegboard():
    """The back of the toolshed: a board full of holes, where every tool has its painted outline."""
    w, h = 256, 128
    s = Sheet(w, h, (112, 178, 164))
    s.tint(0.88 + 0.2 * s.noise(6, 60, 441) + 0.1 * s.noise(40, 40, 442))
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    holes = np.clip(1.6 - np.hypot((x + 4) % 8 - 4, (y + 4) % 8 - 4) * 1.15, 0, 1)
    s.put(holes * 0.75, (44, 88, 84))
    for box in ((0, 0, w, 7), (0, h - 7, w, h), (-4, 0, 4, h), (w - 4, 0, w + 4, h), (124, 0, 132, h)):
        m = s.mask(rect(*box))
        s.put(m, np.array(TIMBER) * (0.76 + 0.4 * s.noise(30, 30, 443))[..., None], 5)

    def tool(parts, color, seed, high=5.0, tone=(236, 244, 214)):
        """parts: masks that belong together. A light outline is painted on the board behind them."""
        m = np.zeros(s.size)
        for p in parts:
            m = np.maximum(m, p)
        s.put((blur(m, 1.8 * OVER) > 0.12) * (1 - m) * 0.55, tone)
        s.tint(1 - 0.5 * np.roll(blur(m, 1.4 * OVER), (6, 6), (0, 1)) * (1 - m))
        s.put(m, np.array(color, float) * (0.84 + 0.28 * s.noise(50, 30, seed))[..., None])
        s.high += high * np.minimum(1, blur(m, 0.8 * OVER) * 1.5) * m

    mallet(s, 30, 60, 74, -0.18, 444), mallet(s, 66, 66, 58, 0.14, 446)
    # A saw.
    teeth = [(210 - 5.2 * k, 44 + (5 if k % 2 else 0) + 0.35 * k) for k in range(12)]
    tool([s.mask(shape([(212, 26), (152, 22), (152, 47)] + teeth[::-1]))], BRIGHT_IRON, 447)
    tool([np.clip(s.mask(rect(134, 18, 158, 50, 6)) - s.mask(rect(140, 25, 151, 42, 4)), 0, 1)], (226, 62, 40), 448)
    # Two wrenches, a square, a drill bit and pliers.
    for cx, size, turn in ((92, 1.0, 0.1), (110, 0.8, -0.08)):
        ends = []
        for cy in (30, 30 + 66 * size):
            ring = s.mask(lambda d, k, cy=cy: d.ellipse([(cx - 8 * size) * k, (cy - 8 * size) * k, (cx + 8 * size) * k, (cy + 8 * size) * k], fill=255))
            gap = s.mask(rect(cx - 3 * size, cy - (12 if cy == 30 else -1) * size, cx + 3 * size, cy + (1 if cy == 30 else 12) * size))
            ends.append(np.clip(ring - gap, 0, 1))
        tool(ends + [s.mask(rect(cx - 3.2 * size, 34, cx + 3.2 * size, 30 + 62 * size, 2))], (166, 166, 172), 449)
    tool([s.mask(shape([(140, 62), (147, 62), (147, 104), (184, 104), (184, 111), (140, 111)]))], (176, 176, 180), 451)
    tool([s.mask(rect(196, 62, 202, 92, 2))], (170, 170, 178), 452), tool([s.mask(rect(192.5, 90, 205.5, 114, 5))], (250, 176, 40), 453)
    tool([s.mask(line([(224, 60), (230, 78), (221, 112)], 5)), s.mask(line([(236, 60), (230, 78), (239, 112)], 5))], (222, 58, 42), 454)
    tool([s.mask(lambda d, k: d.ellipse([222 * k, 18 * k, 248 * k, 44 * k], fill=255))], (112, 112, 118), 455)
    s.put(s.mask(lambda d, k: d.ellipse([228 * k, 24 * k, 242 * k, 38 * k], fill=255)), (180, 136, 80), 0)
    light(s, 64, 14, 58, 0.45, HOT), light(s, 192, 14, 58, 0.45, HOT)
    return s.done(0.9)


PAINTS = ((214, 62, 44), (46, 156, 150), (244, 184, 44), (62, 116, 198), (112, 172, 64), (238, 126, 42), (156, 88, 172))


def paint_wall():
    """The other back wall of the toolshed: shelves full of paint, jars and boxes."""
    w, h = 256, 128
    s = Sheet(w, h, (150, 92, 58))
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    s.tint((0.8 + 0.22 * s.noise(6, 60, 521)) * (1 - 0.35 * np.clip(1 - np.abs((x % 21) - 0.6), 0, 1)))
    rng = np.random.default_rng(522)
    light(s, 64, 20, 70, 0.6, HOT), light(s, 192, 20, 70, 0.6, HOT)
    last = -1
    for floor in (38, 80, 121):
        m = s.mask(rect(0, floor, w, floor + 6))
        s.tint(1 - 0.5 * np.roll(blur(m, 1.5 * OVER), 6, 0) * (1 - m))
        s.put(m, np.array(PALE_TIMBER) * (0.76 + 0.34 * s.noise(10, 40, 523))[..., None], 5)
        cx = 8.0
        while cx < w - 14:
            kind = rng.integers(4)
            pick = rng.integers(len(PAINTS))
            pick = (pick + 1) % len(PAINTS) if pick == last else pick
            last = pick
            tone = np.array(PAINTS[pick], float)
            wide, tall = ((19, 22), (12, 25), (27, 17), (15, 14))[kind]
            x0, x1, top = cx, cx + wide, floor - tall
            if x1 > w - 5:
                break
            m = s.mask(rect(x0, top, x1, floor, 2.5 if kind == 1 else 1))
            s.tint(1 - 0.45 * np.roll(blur(m, 1.3 * OVER), (3, 4), (0, 1)) * (1 - m))
            q = np.clip((x - x0) / wide, 0, 1)
            if kind in (0, 3):  # a can: tin with a band of its color, and a drip
                s.put(m, np.array((196, 196, 202)) * (0.62 + 0.55 * np.sin(math.pi * np.clip(q + 0.12, 0, 1)))[..., None], 5)
                band = s.mask(rect(x0, top + 4, x1, floor - 3))
                s.put(band, tone * (0.72 + 0.42 * np.sin(math.pi * np.clip(q + 0.12, 0, 1)))[..., None], 5)
                s.put(s.mask(rect(x0 + wide * 0.6, top + 1, x0 + wide * 0.6 + 3, top + 10, 1.5)), tone * 1.1, 6)
            elif kind == 1:  # a jar
                s.put(m, (tone * 0.5 + 118) * (0.75 + 0.4 * np.sin(math.pi * q))[..., None], 4)
                s.put(s.mask(rect(x0 + 2, top - 3, x1 - 2, top + 2, 1)), (222, 176, 78), 5)
                s.put(s.mask(rect(x0 + 2.5, top + 5, x0 + 4.5, floor - 4, 1)), (255, 252, 236), 4)
            else:  # a box with a handle
                s.put(m, tone * (0.86 + 0.2 * s.noise(20, 20, 524))[..., None], 5)
                s.put(np.clip(s.mask(rect(x0, top, x1, floor, 1)) - s.mask(rect(x0 + 1.6, top + 1.6, x1 - 1.6, floor - 1.6, 1)), 0, 1) * 0.6, tone * 0.5)
                s.put(s.mask(rect(x0 + 9, top + 6, x1 - 9, top + 9, 1.5)), (238, 226, 200), 7)
            cx = x1 + rng.uniform(2, 6)
    for box in ((-3, 0, 4, h), (w - 4, 0, w + 3, h), (125, 0, 131, h)):
        m = s.mask(rect(*box))
        s.put(m, np.array(TIMBER) * (0.8 + 0.4 * s.noise(30, 30, 525))[..., None], 6)
    return s.done(0.8)


def drawers():
    """The front of a chest of drawers, in white: it takes the color of the shape."""
    w, h = 64, 64
    s = Sheet(w, h, (250, 250, 250))
    s.tint(0.94 + 0.08 * s.noise(9, 9, 531))
    for y0, y1 in ((3, 13), (15, 25), (27, 41), (43, 60)):
        m = s.mask(rect(4, y0, w - 4, y1, 1.5))
        s.put(np.clip(blur(m, 1.0 * OVER) * 2, 0, 1) * (1 - m) * 0.85, (92, 84, 84), 0)
        s.high += 4 * m
        s.put(s.mask(rect(20, y0 + 3, w - 20, y0 + 6, 1.4)), (120, 116, 122), 7)
    return s.done(0.9, wrap=False)


def tape_case():
    """The front of a tape measure as large as a door: a yellow case with a black grip around it, and a steel plate."""
    w, h = 128, 80
    s = Sheet(w, h, (34, 32, 34))
    s.high += 2 * np.minimum(1, blur(s.mask(rect(1, 1, w - 1, h - 1, 14)), 2 * OVER) * 2 - 0.9).clip(0, 1)
    s.tint(0.85 + 0.3 * s.noise(40, 26, 461))
    m = s.mask(rect(7, 6, w - 7, h - 11, 12))
    s.put(m, np.array(TAPE_YELLOW) * (0.92 + 0.14 * s.noise(9, 7, 462))[..., None])
    s.high = s.high * (1 - m) + 7 * np.minimum(1, blur(m, 1.6 * OVER) * 1.8 - 0.75).clip(0, 1) * m
    # The round plate, with the head of a screw.
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    cx, cy, r = 42, 28, 18.5
    d = np.hypot(x - cx, y - cy) / r
    s.put(np.clip((1.12 - d) * 14, 0, 1), (40, 36, 36), 5)
    turn = np.arctan2(y - cy, x - cx)
    s.put(np.clip((1 - d) * 14, 0, 1), np.array((188, 188, 194)) * (0.8 + 0.24 * np.abs(np.cos(turn * 2 + 0.6)) + 0.07 * np.sin(d * 60))[..., None], 8)
    s.put(np.clip((0.3 - d) * 30, 0, 1), (96, 94, 98), 10)
    m = s.mask(rect(cx - 1.4, cy - 6, cx + 1.4, cy + 6))
    s.put(m, (30, 28, 30), 6)
    # Its length, on a black field, and the thumb lock.
    m = s.mask(rect(75, 14, w - 13, 36, 3))
    s.put(m, (36, 32, 32), 6)
    s.put(s.mask(write(94.5, 25, "8 M", 32, 14)), (255, 226, 120))
    for k in range(3):
        m = s.mask(rect(78 + k * 11, 42, 86 + k * 11, 51, 2))
        s.put(m, (196, 50, 34)), setattr(s, "high", s.high + 3 * m)
    # The slot with the end of the tape.
    s.put(s.mask(rect(w * 0.5 - 17, h - 30, w * 0.5 + 17, h - 22, 2)), (16, 14, 16), 0)
    s.put(s.mask(rect(w * 0.5 - 13, h - 28, w * 0.5 + 13, h - 24.6)), (250, 214, 90), 4)
    m = s.mask(rect(w * 0.5 - 15, h - 25.5, w * 0.5 + 15, h - 19.5, 1))
    s.put(m, (206, 206, 212), 7)
    return s.done(1.0, wrap=False)


def tape_strip():
    """The tape itself: 1.6 meters of it."""
    w, h = 128, 32
    s = Sheet(w, h, (255, 212, 50))
    for k in range(16):
        long = 15 if k % 4 == 0 else 9
        for y0, y1 in ((0, long), (h - long, h)):
            s.put(s.mask(rect(k * 8 + 3, y0, k * 8 + (5.6 if k % 4 == 0 else 4.4), y1)), (34, 26, 24))
    for k in range(4):
        s.put(s.mask(rect(k * 32 + 13, h / 2 - 4.5, k * 32 + 25, h / 2 + 4.5, 1)), (196, 40, 30) if k == 0 else (34, 26, 24))
    return s.done(0.3, 0)


def plywood():
    """Two sheets of cheap plywood side by side: long grain, plugs, a stamp, and screws along the edges."""
    w, h = 256, 128
    s = Sheet(w, h)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    for k in range(2):
        a = s.mask(rect(k * 128, 0, k * 128 + 128, h)) > 0.5
        warp = 7 * s.noise(3, 3, 471 + k) + 2.4 * s.noise(9, 4, 473 + k)
        q = (x - k * 128 - 64) / 64
        rings = np.sin((y * 0.20 + 9 * np.exp(-(q * 1.6) ** 2) * (1 if k else -0.7) + warp) * 1.35)
        fine = s.noise(8, 100, 475 + k)
        tone = np.array(PLY if k == 0 else (196, 162, 118), float) * (0.88 + 0.085 * rings + 0.13 * fine + 0.1 * s.noise(5, 4, 477 + k))[..., None]
        s.color = np.where(a[..., None], tone, s.color)
        # Football shaped plugs.
        for cx, cy in (((34, 40), (92, 96)) if k == 0 else ((84, 30), (26, 84))):
            d = np.hypot((x - cx - k * 128) / 11, (y - cy) / 4.4)
            s.put(np.clip((1 - d) * 8, 0, 1), np.array((190, 142, 88)) * (0.9 + 0.2 * fine)[..., None])
            s.put(np.clip(1 - np.abs(d - 1) * 8, 0, 1) * 0.6, (120, 80, 48))
        edge = np.minimum(np.minimum(x - k * 128, k * 128 + 128 - x), np.minimum(y, h - y))
        s.put(np.clip(1 - edge / 1.8, 0, 1) * a * 0.75, (110, 74, 46))
        s.put(np.clip(1 - np.abs(edge - 2.6), 0, 1) * a * 0.5, (244, 212, 158))
        rivets(s, [(k * 128 + dx, dy) for dx in (7, 121) for dy in (10, 46, 82, 118)], 1.5, (112, 108, 110))
    ink = (142, 52, 38)
    # The mill's stamp, and a carpenter's marks.
    frame = np.clip(s.mask(rect(40, 58, 92, 80, 2)) - s.mask(rect(42, 60, 90, 78, 1)), 0, 1)
    s.put(np.maximum(frame, s.mask(write(66, 69, "BROS", 30, 10))) * (0.5 + 0.4 * s.noise(50, 30, 481)), ink)
    pencil = np.maximum(s.mask(line([(150, 104), (236, 98)], 1.2)), s.mask(line([(196, 44), (204, 56), (218, 36)], 1.8)))
    s.put(pencil * 0.7, (70, 60, 64))
    s.put(s.mask(line([(150, 18), (164, 34)], 2.4)) * 0.8 + s.mask(line([(164, 18), (150, 34)], 2.4)) * 0.8, ink)
    return s.done(0.5, 0.2)


def tarp():
    """A blue tarp: woven, faded along the folds, with brass eyes at its hem."""
    w, h = 64, 64
    s = Sheet(w, h, (46, 104, 178))
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    s.tint(0.86 + 0.2 * s.noise(4, 3, 491) + 0.08 * ((np.floor(x / 2) + np.floor(y / 2)) % 2))
    s.high = 2.0 * np.sin(x / w * 4 * math.pi + 0.8 * np.sin(y / h * 2 * math.pi)) + 0.9 * np.sin(y / h * 14 * math.pi + x / w * 2 * math.pi)
    s.put(np.clip(np.sin(x / w * 4 * math.pi + 0.6) - 0.72, 0, 1) * 1.2, (134, 182, 226))
    m = s.mask(rect(0, 57, w, 64))
    s.put(m * 0.5, (28, 70, 134))
    for cx in (16, 48):
        d = np.hypot(x - cx, (y - 60.4) * 1.9)  # the picture is drawn out to the whole height of the wall
        s.put(np.clip(2.6 - d, 0, 1), BRASS), s.put(np.clip(1.3 - d, 0, 1), (30, 34, 50))
    return s.done(0.8, 0.2)


def glass():
    """A pane of hard glass in an iron frame. The game doesn't draw what is less than half solid, so all there is to see of the
    glass are the streaks of light on it."""
    w, h, k = 128, 64, 4
    y, x = np.mgrid[0:h * k, 0:w * k] / k
    along = x + 0.62 * y  # the streaks lean
    solid = np.zeros(x.shape)
    for start, wide in ((42, 6), (52, 2.5), (108, 9), (121, 2.5)):
        solid[(along > start) & (along < start + wide)] = 0.55
    edge = np.minimum(np.minimum(x, w - x), np.minimum(y, h - y))
    color = np.full((*x.shape, 3), 246.0)
    solid[edge < 3] = 1
    color[edge < 3] = (92, 88, 92)
    color[edge < 1.6] = (150, 146, 148)
    solid[(edge >= 3) & (edge < 4)] = 0
    img = np.dstack([color, solid * 255]).clip(0, 255).astype(np.uint8)
    return Image.fromarray(img).resize((w, h), Image.BOX)


def swirl():
    """Fire that is drawn into a spiral. Everything else is see-through."""
    w = 64
    s = Sheet(w, w, EMBER)
    y, x = (np.mgrid[0:s.size[0], 0:s.size[1]] / OVER - w / 2) / (w / 2)
    r, t = np.hypot(x, y), np.arctan2(y, x)
    arms = 0.5 + 0.5 * np.cos(3 * t + 9.0 * r ** 0.7)
    fade = np.clip((1 - r) * 3, 0, 1)
    heat = np.clip(arms ** 1.6 * fade + np.clip(1 - r * 2.6, 0, 1), 0, 1)
    s.color = mix((226, 70, 14), (255, 232, 150), heat[..., None] ** 1.3)
    s.alpha = np.clip(heat * 1.25, 0, 1)
    img = np.dstack([s.color, s.alpha * 255]).clip(0, 255).astype(np.uint8)
    return Image.fromarray(img, "RGBA").resize((w, w), Image.LANCZOS)


def planks():
    """The foul lines: weathered planks laid end to end, each held by four bolts, with a gap where they meet."""
    w, h, count = 256, 32, 4
    s = Sheet(w, h)
    rng = np.random.default_rng(501)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    length = w / count
    bolts = []
    for k in range(count):
        a = ((x >= k * length) & (x < (k + 1) * length)).astype(float)
        warp = 1.6 * s.noise(6, 3, 502 + k)
        grain = 0.5 + 0.5 * np.sin((y * 0.62 + warp) * 2.6 + k * 2)
        fine = s.noise(10, 26, 506 + k)
        tone = np.array((240, 226, 198), float) * rng.uniform(0.92, 1.04) * (0.86 + 0.1 * grain + 0.1 * fine)[..., None]
        s.color = s.color * (1 - a[..., None]) + tone * a[..., None]
        s.high = s.high * (1 - a) + a * (3 + 0.7 * grain)
        # Cracks that start at the ends.
        for end in (k * length, (k + 1) * length):
            way = 1 if end == k * length else -1
            cy = rng.uniform(8, 24)
            s.put(s.mask(line([(end, cy), (end + way * rng.uniform(8, 15), cy + rng.uniform(-1.5, 1.5))], 0.9)) * 0.7, (112, 88, 66), 1)
        bolts += [(end + way * 5.5, cy) for end, way in ((k * length, 1), ((k + 1) * length, -1)) for cy in (8, 24)]
    seam = np.zeros(s.size)
    for k in range(count + 1):
        seam = np.maximum(seam, s.mask(rect(k * length - 1.1, 0, k * length + 1.1, h)))
    s.put(seam, (66, 48, 36), 0)
    for box in ((0, 0, w, 1.8), (0, h - 1.8, w, h)):
        s.put(s.mask(rect(*box)), (92, 68, 50), 0)
    for cx, cy in bolts:
        s.put(np.clip(3.4 - np.hypot(x - cx, y - cy), 0, 1) * 0.45, (96, 72, 54))
    rivets(s, bolts, 2.2, (104, 102, 108))
    return s.done(0.9)


def workshop_textures():
    return {
        "furnace_front": furnace_front(), "fire_bed": fire_bed(), "foundry_bay": foundry_bay(), "glass_shelf": glass_shelf(), "pegboard": pegboard(), "paint_wall": paint_wall(), "drawers": drawers(),
        "tape_case": tape_case().resize((128, 64), Image.LANCZOS), "tape_strip": tape_strip(), "plywood": plywood(), "tarp": tarp(), "swirl": swirl(), "glass": glass(), "planks": planks(),
        "lumber_post": wood(64, 64, 2, [PALE_TIMBER, (182, 136, 88)], 511, True).done(0.9),
    }


if __name__ == "__main__":
    import sys
    sheet, x, y, high = Image.new("RGB", (800, 560), (120, 60, 120)), 0, 0, 0
    for img in workshop_textures().values():
        img = img.convert("RGBA")
        if x + img.width > sheet.width:
            x, y, high = 0, y + high + 6, 0
        sheet.paste(img, (x, y), img)
        x, high = x + img.width + 6, max(high, img.height)
    sheet.save(sys.argv[1])
