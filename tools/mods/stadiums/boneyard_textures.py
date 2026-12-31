"""The textures of the Dry Bones Boneyard, drawn in code. Nothing here comes from the game.

A canyon of red sandstone in the last sun of the day, where something very large died a long time ago. Everything that people
made here is sandstone or canvas, and everything else is bone."""

import math

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage, spatial
from scipy.interpolate import CubicSpline

from hand_letters import cut_word
from mansion_textures import line, shadow, solid
from pinthouse_textures import DIGIT, DIGIT_HEIGHT, LAMP, LAMP_Y, LAMPS, NARROW_DIGIT, SCOREBOARD, SLATE, SLATE_ROWS, SLATES
from toolshed_textures import OVER, Sheet, blur, boards, noise, rect, shape

BONE, OLD_BONE = (232, 220, 190), (204, 184, 146)
STONE, PALE_STONE, DARK_STONE = (196, 126, 82), (216, 156, 106), (142, 82, 58)
SAND = (214, 162, 108)
CLAY = (186, 116, 74)
STRAW = (188, 168, 82)
CANVAS, RUST = (220, 200, 160), (158, 66, 44)
NIGHT = (40, 30, 34)


def grid(s):
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    return x, y


def bone():
    """Old bone: pale, with fine grain along it, pits and a few cracks. Along the bone is up."""
    s = Sheet(64, 128)
    x, y = grid(s)
    n = s.noise(5, 5, 1) * 0.5 + s.noise(24, 5, 2) * 0.5
    s.color = np.array((240, 220, 192)) * (0.86 + 0.2 * n)[..., None]
    s.high = 1.2 * n
    rng = np.random.default_rng(3)
    for _ in range(2):
        px, py = rng.uniform(4, 60), rng.uniform(0, 100)
        points = [(px, py)]
        for _ in range(5):
            px, py = px + rng.normal(0, 2.2), py + rng.uniform(3, 7)
            points.append((px, py))
        s.put(s.mask(line(points, 0.9)), np.array((206, 176, 140)), -0.5)
    pits = np.clip((s.noise(16, 32, 4) - 0.88) * 8, 0, 1)
    s.put(pits, np.array(OLD_BONE) * 0.95, rise=-0.6)
    return s.done(0.7, 0.3)


def sandstone():
    """Large blocks, cut from the canyon: its layers go on through them."""
    s = Sheet(128, 128, DARK_STONE)
    x, y = grid(s)
    rng = np.random.default_rng(11)
    wave = 3 * s.noise(4, 4, 12)
    layers = 0.5 + 0.5 * np.sin((y + wave) * 2 * math.pi / 16) * s.noise(3, 16, 13)
    rough = s.noise(40, 40, 14)
    for r in range(4):
        cuts = [(0, 44), (44, 128)] if r % 2 else [(-18, 62), (62, 110)]
        for a, b in cuts:
            for ox in (-128, 0, 128):
                m = s.mask(rect(a + ox + 0.8, r * 32 + 0.8, b + ox - 0.8, r * 32 + 31.2, 3))
                if m.any():
                    s.put(m, np.array(STONE) * rng.uniform(0.95, 1.05) * (0.84 + 0.2 * layers + 0.1 * rough)[..., None])
                    s.high += m * 3
    s.high = blur(s.high, OVER * 0.8) + layers * 0.6 + rough * 0.6
    return s.done(0.6, 0.3)


# Which part of the picture has what, from left to right, in pixels of the drawing. boneyard.py lays them along the walls. The
# hunter is there only once. "plain" is bare stone, which may be stretched.
FOSSILS = {"hunter": (0, 190), "shells": (190, 372), "scraps": (372, 572), "tracks": (572, 748), "plain": (750, 766)}
FOSSILS_WIDE = 768


def fossil_wall():
    """The same stone with what is in it, faded and still half in the rock: a hunter in the middle of a step, and small
    things: shells, a fern, a fish, the tracks of the hunter and scattered bones."""
    w, h = FOSSILS_WIDE, 128
    s = Sheet(w, h, STONE)
    x, y = grid(s)
    # Where two parts may meet, every line of the stone has the same height.
    away = np.min([np.abs((x - edge + w / 2) % w - w / 2) for part in FOSSILS.values() for edge in part], 0)
    free = np.clip(away / 26, 0, 1)
    layers = 0.5 + 0.5 * np.sin((y + 5 * (s.noise(9, 3, 21) - 0.5) * free) * 2 * math.pi / 21.3) * (0.7 + 0.6 * (s.noise(8, 8, 22) - 0.5) * free)
    rough = s.noise(170, 40, 23)
    s.color = s.color * (0.82 + 0.26 * layers + 0.08 * rough)[..., None]
    deep = np.full(x.shape, -40.0)
    tone = np.zeros(x.shape)
    dark = np.zeros(x.shape)
    rng = np.random.default_rng(24)

    def ball(cx, cy, r, z=0.0, tall=1.0, shade=1.0):
        for ox in (-w, 0, w):
            x0, x1 = (int(np.clip((cx + ox + k * r) * OVER + k, 0, w * OVER)) for k in (-1, 1))
            y0, y1 = (int(np.clip((cy + k * r) * OVER + k, 0, h * OVER)) for k in (-1, 1))
            if x0 >= x1 or y0 >= y1:
                continue
            part = np.s_[y0:y1, x0:x1]
            q = ((x[part] - cx - ox) ** 2 + (y[part] - cy) ** 2) / r ** 2
            new = z + tall * r * np.sqrt(np.clip(1 - q, 0, 1))
            on = (q < 1) & (new > deep[part])
            deep[part][on], tone[part][on], dark[part][on] = new[on], shade, 0

    def bend(points, count=60):
        """A smooth line through the points, which may have more numbers than x and y."""
        p = np.array(points, float)
        t = np.linspace(0, len(p) - 1, count)
        return CubicSpline(np.arange(len(p)), p)(t)

    def bone_(points, z=0.0, knobs=0.0, shade=None):
        """points: x, y and how thick it is there."""
        shade = shade or rng.uniform(0.92, 1.05)
        for px, py, r in bend(points, 70) if len(points) > 2 else np.linspace(*np.array(points, float), 50):
            ball(px, py, max(r, 0.5), z, 1.0, shade)
        if knobs:
            for px, py, r in (points[0], points[-1]):
                ball(px, py, r * knobs, z + 0.5, 0.9, shade)

    def chain(points, step, z=0.0, spikes=0.0):
        """A row of vertebrae, with a spike on each."""
        line_ = bend(points, 400)
        way = np.r_[0, np.cumsum(np.hypot(*np.diff(line_[:, :2], axis=0).T))]
        at = 0.0
        while at < way[-1]:
            k = min(int(np.searchsorted(way, at)), 398)
            px, py, r = line_[k]
            dx, dy = line_[k + 1, :2] - line_[k, :2]
            d = math.hypot(dx, dy)
            if spikes:
                bone_([(px, py, 0.5 * r), (px + (dy + 0.4 * dx) / d * spikes * r, py + (-dx + 0.4 * dy) / d * spikes * r, 0.25 * r)], z - 1)
            ball(px, py, r, z, 1.0, rng.uniform(0.93, 1.06))
            at += max(step * r, 1.2)
        return line_

    def plate(points, z, thick, shade=1.0, soft=2.2):
        """A flat piece of a skull, round at its edge."""
        m = sum(s.mask(shape([(px + ox, py) for px, py in points])) for ox in (0, w))
        inside = ndimage.distance_transform_edt(m > 0.5) / OVER
        new = z + thick * np.sqrt(np.clip(1 - (1 - np.clip(inside / (thick * soft), 0, 1)) ** 2, 0, 1))
        on = (m > 0.5) & (new > deep)
        deep[on], tone[on], dark[on] = new[on], shade, 0

    def hole(points):
        m = sum(s.mask(shape([(px + ox, py) for px, py in points]), 0.5) for ox in (0, w))
        deep[:] = np.where(m > 0.05, deep * (1 - m) + (-3.0) * m, deep)
        dark[:] = np.maximum(dark, m)

    def smooth(points, count=90):
        p = np.array(points + points[:1], float)
        return CubicSpline(np.arange(len(p)), p, bc_type="periodic")(np.linspace(0, len(p) - 1, count))

    # The hunter: it runs to the left, the neck in a bow, the jaws wide open, the tail over it all.
    X = 97
    back = chain([(X - 44, 38, 2.4), (X - 36, 46, 2.7), (X - 26, 47, 3.3), (X - 8, 42, 4.0), (X + 14, 44, 4.2), (X + 34, 52, 3.4), (X + 54, 50, 2.6), (X + 70, 36, 1.9), (X + 78, 18, 1.2)], 1.35, 1, 1.7)
    for k in range(9):
        px, py = X - 23 + 4.6 * k, 45 - 2.6 * math.sin(k / 8 * math.pi)
        long_ = 27 * math.sin(math.pi * (k + 3.0) / 13)
        bone_([(px, py, 1.5), (px - 6, py + 0.55 * long_, 1.6), (px + 1, py + long_, 1.0)], 2)
    plate(smooth([(X + 12, 42), (X + 22, 40), (X + 31, 46), (X + 29, 56), (X + 20, 60), (X + 13, 54)]), 3, 3.5)  # its hip
    for side, z in ((0, 4), (1, 0)):  # legs: one far ahead, one behind
        if side == 0:
            joints = [(X + 21, 54), (X + 2, 76), (X + 14, 97), (X - 1, 112)]
        else:
            joints = [(X + 22, 54), (X + 39, 73), (X + 58, 84), (X + 57, 103)]
        for (a, b_), r in zip(zip(joints, joints[1:]), (3.6, 2.7, 2.1)):
            bone_([(*a, r), ((a[0] + b_[0]) / 2, (a[1] + b_[1]) / 2, 0.68 * r), (*b_, r)], z, 1.3)
        fx, fy = joints[-1]
        for k, (dx, dy) in enumerate(((-15, 2), (-13, 7), (-7, 9))):
            bone_([(fx, fy, 1.8), (fx + 0.6 * dx, fy + 0.4 * dy, 1.5), (fx + dx, fy + dy, 0.6)], z + 1)
        bone_([(fx - 1, fy - 1, 1.8), (fx - 7, fy - 9, 1.5), (fx - 13, fy - 6, 0.5)], z + 2)  # the big claw
    for z, dx in ((5, 0), (1, 9)):  # arms
        bone_([(X - 27 + dx, 55, 2.4), (X - 32 + dx, 65, 1.6), (X - 28 + dx, 73, 2.0)], z, 1.2)
        bone_([(X - 28 + dx, 73, 1.7), (X - 41 + dx, 76, 1.5)], z, 1.2)
        for k in range(3):
            bone_([(X - 42 + dx, 76, 1.3), (X - 50 + dx, 74 + 5 * k, 1.1), (X - 53 + dx, 80 + 5 * k, 0.5)], z)
    # Its head.
    plate(smooth([(X - 40, 30), (X - 48, 21), (X - 62, 21), (X - 80, 29), (X - 86, 35), (X - 80, 38), (X - 60, 38), (X - 45, 39)]), 4, 4)
    plate(smooth([(X - 43, 37), (X - 50, 45), (X - 66, 54), (X - 77, 56), (X - 79, 52), (X - 64, 47), (X - 50, 39)]), 2, 3)
    hole(smooth([(X - 52, 25), (X - 58, 26), (X - 59, 32), (X - 53, 33), (X - 49, 29)]))
    hole(smooth([(X - 64, 29), (X - 71, 31), (X - 70, 34), (X - 63, 34)]))
    hole(smooth([(X - 77, 32.5), (X - 80, 34), (X - 77, 35)]))
    for k in range(8):
        px = X - 81 + 4.2 * k
        bone_([(px, 37, 1.3), (px + 1.2, 43 - 0.2 * k, 0.5)], 3)
        bone_([(px + 5, 53 - 1.4 * k, 1.1), (px + 5, 48 - 1.5 * k, 0.5)], 2)

    # What is left of small animals: a skull, some leg bones, a few vertebrae in a row, a rib or two and two teeth.
    X, Y = 432, 48
    plate(smooth([(X - 19, Y - 2), (X - 12, Y - 13), (X + 2, Y - 13), (X + 14, Y - 5), (X + 25, Y + 1), (X + 24, Y + 7), (X + 8, Y + 8), (X - 10, Y + 9)]), 2, 3)
    plate(smooth([(X - 15, Y + 11), (X - 4, Y + 13), (X + 12, Y + 14), (X + 20, Y + 18), (X + 8, Y + 20), (X - 8, Y + 18)]), 1, 2)
    hole(smooth([(X - 6, Y - 8), (X + 1, Y - 7), (X + 1, Y - 1), (X - 6, Y - 1)]))
    hole(smooth([(X + 12, Y), (X + 16, Y + 1), (X + 15, Y + 4), (X + 11, Y + 3)]))
    for k in range(6):
        bone_([(X + 1 + 3.6 * k, Y + 7.5, 1.0), (X + 1.6 + 3.6 * k, Y + 11.5, 0.4)], 2)
    for ax, ay, cx, cy, r in ((398, 96, 430, 108, 3.2), (478, 34, 506, 22, 2.8), (520, 96, 546, 78, 3.4), (466, 104, 484, 92, 2.4)):
        bone_([(ax, ay, r), ((ax + cx) / 2, (ay + cy) / 2, 0.62 * r), (cx, cy, r)], 1, 1.45)
    chain([(476, 66, 3.0), (492, 60, 2.8), (510, 62, 2.5), (524, 54, 2.0), (532, 44, 1.4)], 1.7, 1, 1.2)
    for k in range(3):
        bone_([(484 + 9 * k, 66, 1.4), (480 + 9 * k, 76, 1.4), (485 + 9 * k, 85 - 2 * k, 0.6)], 1)
    for px, py in ((548, 34), (446, 90)):
        bone_([(px, py - 6, 2.6), (px + 1, py, 2.0), (px - 1.5, py + 8, 0.5)], 1)

    # The small things. A shell is a coil that gets thicker, with ridges across.
    def shell(cx, cy, r, turn=0.0):
        for t in np.linspace(0, 1, 260):
            a, d = turn + 2 * math.pi * 2.6 * t, r * 0.80 * t ** 1.25
            ridge = 0.5 + 0.5 * math.cos(t ** 0.7 * 2 * math.pi * 34)
            ball(cx + d * math.cos(a), cy + d * math.sin(a), max(1.2, 0.25 * r * t ** 1.1), 2 * t, 0.85 + 0.15 * ridge, 0.88 + 0.12 * ridge)
    shell(238, 74, 27, 0.6)
    shell(283, 40, 13, 2.4)
    shell(346, 98, 11, 4.0)
    stalk = bend([(300, 112), (314, 88), (332, 62), (342, 34)], 15)  # a fern
    bone_([(*q, 1.3) for q in stalk[::7]], 0)
    for k, (px, py) in enumerate(stalk[1:]):
        long_ = 21 * math.sin(math.pi * (k + 3) / 18)
        for side in (-1, 1):
            bone_([(px, py, 1.1), (px + side * 0.6 * long_, py - 0.28 * long_ + side * 2, 1.7), (px + side * long_, py - 0.62 * long_ + side * 3, 0.6)], 0)
    # A fish.
    chain([(612, 44, 2.4), (640, 41, 2.1), (668, 45, 1.3)], 1.5, 1)
    for k in range(12):
        px, long_ = 614 + 4.4 * k, 13 * math.sin(math.pi * (k + 3) / 16)
        for side in (-1, 1):
            bone_([(px, 42.5, 0.9), (px + 5, 42.5 + side * long_, 0.6)], 0)
    plate(smooth([(612, 33), (613, 54), (600, 53), (588, 45), (599, 35)]), 1, 2.4)
    hole(smooth([(598, 40), (602, 40), (602, 44), (598, 44)]))
    for side in (-1, 1):
        bone_([(668, 45, 1.4), (675, 45 + side * 6, 1.7), (682, 45 + side * 12, 0.6)], 0)
    # Its last way: three-toed tracks, pressed into the stone.
    tracks = np.zeros(x.shape)
    for px, py in ((606, 104), (642, 92), (678, 105), (714, 92)):
        for turn in (-0.5, 0.0, 0.5):
            tip = (px + 14 * math.cos(turn), py + 13 * math.sin(turn))
            tracks = np.maximum(tracks, s.mask(shape([(px - 4, py - 3), (px + 6 * math.cos(turn - 0.35), py + 6 * math.sin(turn - 0.35)), tip, (px + 6 * math.cos(turn + 0.35), py + 6 * math.sin(turn + 0.35)), (px - 4, py + 3)]), 0.7))
    shell(716, 50, 10, 1.0)

    # The stone is cut away around them, in rough chips, and dark where they come out of it.
    on = deep > -39
    far = ndimage.distance_transform_edt(np.tile(~on, (1, 3)))[:, w * OVER:2 * w * OVER] / OVER
    pit = np.clip((4 + 7 * s.noise(60, 12, 25) - far) / 2.5, 0, 1)
    chips = s.noise(160, 30, 26)
    s.high = layers * 1.6 + rough * 1.2 + (1 - pit) * 2.6 + pit * 1.2 * chips - 3 * tracks
    s.color = s.color * (1 - pit * (0.13 + 0.10 * chips) - 0.2 * tracks)[..., None]
    s.color = s.color * (1 - 0.42 * np.exp(-far / 2.2) * ~on)[..., None]
    grain = s.noise(300, 60, 27)
    pale = np.array((212, 168, 126)) * (tone * (0.9 + 0.1 * grain))[..., None]
    pale = pale * 0.8 + 0.2 * s.color  # the rock is still on it
    pale = pale + (np.array(DARK_STONE) * 0.62 - pale) * (0.95 * dark)[..., None]
    s.color = np.where(on[..., None], pale, s.color)
    s.high = np.where(on, 1.4 + 0.6 * np.maximum(deep, -3) + 0.15 * grain, s.high)
    s.high = blur(s.high, OVER * 0.35)
    return s.done(0.7, 0.4).resize((512, 128), Image.LANCZOS)


TAR, TAR_SKY, TAR_GLOW, TAR_GLINT = (22, 18, 18), (142, 112, 110), (150, 84, 50), (246, 222, 196)


def wet(high, inside=None, over=OVER, wrap=True):
    """Paints tar on a height map: brown black sludge, with a dull broad sheen on what looks up, a warm edge below, and a few small glints.
    inside: where there is tar at all."""
    if wrap:
        gx, gy = ((np.roll(high, -1, k) - np.roll(high, 1, k)) / 2 for k in (1, 0))
    else:
        gy, gx = np.gradient(high)
    n = np.dstack([-gx, -gy, np.ones(high.shape)])
    n /= np.linalg.norm(n, axis=-1, keepdims=True)

    def lit(way, lo, hi):
        v = np.clip(((n * (np.array(way) / np.linalg.norm(way))).sum(-1) - lo) / (hi - lo), 0, 1)
        return (v * v * (3 - 2 * v))[..., None]
    c = np.array(TAR) * (0.7 + 0.9 * np.clip(n[..., 2:], 0, 1))
    c = c + (np.array((58, 48, 48)) - c) * 0.85 * lit((-0.35, -0.8, 0.6), 0.45, 0.98)
    c = c + (np.array(TAR_SKY) - c) * 0.75 * lit((-0.45, -0.85, 0.5), 0.76, 0.98)
    c = c + (np.array(TAR_GLOW) - c) * 0.45 * lit((0.45, 0.85, 0.1), 0.72, 0.98)
    c = c + (np.array((68, 56, 55)) - c) * 0.5 * lit((-0.2, -0.27, 1.0), 0.975, 0.9995)
    c = c + (np.array(TAR_GLINT) - c) * 0.85 * lit((-0.55, -0.62, 0.62), 0.968, 0.988)
    return c


def swollen(inside, r):
    """The height of something wet that fills a mask: round at its edge, over r pixels, and flat behind that."""
    d = ndimage.distance_transform_edt(inside)
    t = np.clip(d / r, 0, 1)
    return ndimage.gaussian_filter(r * np.sqrt(1 - (1 - t) ** 2) * 0.9 + 0.12 * np.minimum(d, 3 * r), r * 0.12)


def folds(inside, wide, over, seed):
    """Wrinkles that thick tar gets where it piles up as it flows: they follow its edge, and fade toward the middle."""
    h, w = inside.shape
    d = ndimage.distance_transform_edt(inside) / over
    warp = 5.5 * (noise(w, h, 5, 5, seed) - 0.5) + 2.2 * (noise(w, h, 11, 11, seed + 1) - 0.5)
    d2 = ndimage.gaussian_filter(d, 2.5 * over) + wide * warp
    wave = np.abs(np.sin(math.pi * d2 / wide)) ** 0.7
    some = np.clip(3.2 * noise(w, h, 5, 5, seed + 2) - 1.1, 0, 1)  # not everywhere
    return over * wave * some * np.clip(d / wide, 0, 1) * np.exp(-d / (4.5 * wide))


def shrink(img, w, h):
    return img.resize((w, h), Image.LANCZOS)


def crust(x, y, w, h, k, rng):
    """A bank of burnt rocks that have baked together: broad faces with cracks between them, and red dust at the foot."""
    spots, tones = [], []
    for row in range(7):
        count = 26
        for i in range(count):
            spots.append(((i + 0.5 * (row % 2) + rng.uniform(-0.32, 0.32)) * w / count, (row + rng.uniform(-0.3, 0.3)) * h / 6))
            tones.append(rng.uniform(0.74, 1.16))
    points = np.array([(px + dx, py) for dx in (-w, 0, w) for px, py in spots])
    tree = spatial.cKDTree(points * (1, 1.15))
    warp = 5 * (noise(w * k, h * k, 40, 12, 70) - 0.5)
    d, i = tree.query(np.stack([x + warp, (y + warp) * 1.15], -1), k=2)
    gap = d[..., 1] - d[..., 0]
    cell = i[..., 0] % len(spots)
    face = rng.normal(0, 1, (len(spots), 2))[cell]
    away = np.stack([x, y], -1) - points[i[..., 0]]
    high = 6 * np.clip(gap / 7, 0, 1) ** 0.5 + 0.10 * (face * away).sum(-1) + 2.6 * noise(w * k, h * k, 90, 24, 71) + 1.2 * noise(w * k, h * k, 200, 50, 72)
    gy, gx = np.gradient(ndimage.gaussian_filter(high, 0.5 * k)) * np.array(k)
    light = 1 + np.clip(-(0.5 * -gx + 0.9 * -gy) * -0.42, -0.45, 0.5)
    tone = np.array(tones)[cell] * light * (0.45 + 0.55 * np.clip(gap / 3.2, 0, 1))
    dust = np.clip((y - 78) / 46, 0, 1) * 0.6 + 0.25 * np.clip(light - 1.1, 0, 1)
    c = np.array((98, 64, 60)) + (np.array((176, 94, 64)) - np.array((98, 64, 60))) * np.clip(dust, 0, 1)[..., None]
    return c * tone[..., None]


def tar_wall():
    """The wall in left field: burnt rock, and the tar that has run down over it in tongues, thick at their ends."""
    w, h, k = 512, 128, 3
    x, y = np.meshgrid(np.arange(w * k) / k, np.arange(h * k) / k)
    rng = np.random.default_rng(12)
    rock = crust(x, y, w, h, k, rng)
    inside = y < 9 + 3 * np.sin(2 * math.pi * x / 128) + 2 * np.sin(2 * math.pi * x / 51.2 + 1)
    at, tongues = 6.0, []
    kinds = [(9, 74), (5, 40), (15, 140), (6, 58), (8, 92), (4.5, 34), (11, 112), (6, 50), (18, 140), (7, 80), (5, 44), (10, 100)]
    for wide, long in kinds:
        tongues.append((at + wide, wide, long))
        at += 2 * wide + rng.uniform(13, 21)
    scale = w / at
    for c, wide, long in tongues:
        c *= scale
        dx = np.abs((x - c - 1.6 * np.sin(y / 17 + c) + w / 2) % w - w / 2)
        # It widens to the lip in a curve, and has a drop at its end.
        body = wide * (0.72 + 0.28 * np.clip(y / long, 0, 1) ** 3) + 9 * np.exp(-np.clip(y - 6, 0, 99) / 7)
        inside |= (dx < body) & (y < long - wide)
        drop = wide * (1.18 if wide < 9 else 1.05)
        inside |= dx ** 2 + ((y - (long - drop)) / 1.3) ** 2 < drop ** 2
        if long > 125:  # it spreads on the ground
            inside |= (dx / (wide * 1.7)) ** 2 + ((y - h) / 15) ** 2 < 1
    # Drops that have come off.
    for c, r in ((58, 3.2), (163, 2.4), (300, 3.0), (420, 2.6), (486, 2.0)):
        inside |= ((x - c) ** 2 + ((y - 96 - 5 * r) / 1.3) ** 2) < r * r
    wide_mask = np.hstack([inside[:, -60 * k :], inside, inside[:, : 60 * k]])
    high = swollen(wide_mask, 10.0 * k)[:, 60 * k : -60 * k]
    high += 7 * k * (noise(w * k, h * k, 28, 7, 65) - 0.5) + 1.1 * folds(wide_mask, 5.5, k, 66)[:, 60 * k : -60 * k]
    m = ndimage.gaussian_filter(inside.astype(float), 0.5 * k)[..., None]
    shade = 1 - 0.55 * ndimage.gaussian_filter(np.roll(inside.astype(float), (4 * k, 3 * k), (0, 1)), 2.2 * k)[..., None]
    c = rock * shade * (1 - m) + wet(high, over=k) * m
    return shrink(Image.fromarray(c.clip(0, 255).astype(np.uint8)), w, h).convert("RGBA")


SPLAT = 128


def tar_splat(seed):
    """What is on the grass where tar has landed. It came from the left: a thick heap with folds, fat tongues that crept on to the
    right, and a few heavy clots around it."""
    k = 4
    size = SPLAT * k
    x, y = np.meshgrid((np.arange(size) + 0.5) / size * 2 - 1, (np.arange(size) + 0.5) / size * 2 - 1)
    rng = np.random.default_rng(seed)
    # Bent a little everywhere, so that nothing is round.
    bx = x + 0.16 * (noise(size, size, 4, 4, seed) - 0.5) + 0.05 * (noise(size, size, 11, 11, seed + 1) - 0.5)
    by = y + 0.20 * (noise(size, size, 4, 4, seed + 2) - 0.5) + 0.05 * (noise(size, size, 11, 11, seed + 3) - 0.5)
    field_ = np.zeros(x.shape)

    def drop(cx, cy, r, long=1.0, turn=0.0, weight=1.0):
        c, q = math.cos(turn), math.sin(turn)
        u, v = (bx - cx) * c + (by - cy) * q, -(bx - cx) * q + (by - cy) * c
        return weight * np.exp(-((u / (r * long)) ** 2 + (v / r) ** 2))
    for _ in range(10):  # the heap
        field_ += drop(rng.uniform(-0.48, 0.22), rng.uniform(-0.30, 0.30), rng.uniform(0.15, 0.27), rng.uniform(1.0, 1.7), rng.uniform(-0.5, 0.5), 0.8)
    for i in range(5):  # tongues, that fan out
        turn = -0.72 + 1.44 * (i + rng.uniform(0.15, 0.85)) / 5
        start, end = 0.15, rng.uniform(0.40, 0.74)
        for t in np.linspace(0, 1, 7):
            d = start + (end - start) * t
            field_ += drop(d * math.cos(turn) - 0.05, d * math.sin(turn), 0.125 * (1 - 0.3 * t) + (0.03 if t == 1 else 0), 1.4, turn, 0.62)
    for _ in range(6):  # and some to the back and the sides
        turn = rng.uniform(1.2, 5.1)
        field_ += drop(-0.13 + 0.62 * math.cos(turn), 0.52 * math.sin(turn), rng.uniform(0.09, 0.15), 1.3, turn, 0.9)
    for _ in range(6):  # clots
        turn, d = rng.normal(0, 0.7), rng.uniform(0.66, 0.9)
        field_ += drop(d * math.cos(turn), d * math.sin(turn), rng.uniform(0.028, 0.055), 1.25, turn, 1.6)
    field_ *= np.clip((0.985 - np.maximum(np.abs(x), np.abs(y))) / 0.04, 0, 1)
    inside = field_ > 0.5
    high = swollen(inside, 0.12 * size / 2) + 2.6 * folds(inside, 7.5, k, seed + 6)
    high += 16 * k * noise(size, size, 4, 4, seed + 4) + 5 * k * noise(size, size, 8, 8, seed + 5)
    for _ in range(7):  # bubbles that are stuck in it
        cx, cy, r = rng.uniform(-0.42, 0.3) * size / 2, rng.uniform(-0.34, 0.34) * size / 2, rng.uniform(2.2, 6.0) * k
        dd = ((x * size / 2 - cx) ** 2 + (y * size / 2 - cy) ** 2) / r ** 2
        high = high + np.sqrt(np.clip(1 - dd, 0, 1)) * r * 0.75 - 0.10 * r * np.exp(-((np.sqrt(dd) - 1.15) / 0.2) ** 2)
    alpha = ndimage.gaussian_filter(inside.astype(float), 0.6 * k)
    c = np.dstack([wet(high, wrap=False), alpha * 255])
    return shrink(Image.fromarray(c.clip(0, 255).astype(np.uint8), "RGBA"), SPLAT, SPLAT)


def tar_shadow():
    """Under a drop of tar in the air."""
    y, x = np.mgrid[-15.5:16, -15.5:16] / 16
    c = np.zeros((32, 32, 4))
    c[..., 3] = 120 * np.clip((1 - np.hypot(x, y)) / 0.35, 0, 1)
    return Image.fromarray(c.astype(np.uint8), "RGBA")


def tar_ball():
    """Around a bubble or a drop in the air, from its foot to its top."""
    w, h, k = 64, 64, 4
    x, y = np.meshgrid(np.arange(w * k) / k, 1 - (np.arange(h * k) + 0.5) / (h * k))
    c = np.empty((h * k, w * k, 3))
    c[:] = TAR
    y = y + 0.16 * (noise(w * k, h * k, 6, 3, 67) - 0.5)
    lumps = noise(w * k, h * k, 9, 7, 68)[..., None]
    step = lambda v, lo, hi: np.clip((v - lo) / (hi - lo), 0, 1)[..., None]
    c = c + (np.array((58, 48, 48)) - c) * 0.9 * step(y, 0.40, 0.85)
    c = c + (np.array(TAR_SKY) - c) * 0.75 * step(y, 0.60, 0.98)
    c = c + (np.array(TAR_GLOW) - c) * 0.4 * step(-y, -0.26, -0.04)
    c = c * (0.55 + 0.95 * lumps)
    for cx, cy, rx, ry in ((14, 0.70, 4.5, 0.05), (46, 0.72, 4.0, 0.045)):
        d = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2
        c = c + (np.array(TAR_GLINT) - c) * 0.7 * step(-d, -1.2, -0.5)
    return shrink(Image.fromarray(c[::-1].clip(0, 255).astype(np.uint8)), w // 2, h).convert("RGBA")


def slag():
    """The rim of the tar pit: burnt rock with gullies that run down. Up is up."""
    w = 256
    s = Sheet(w, w)
    x, y = grid(s)
    bend_ = 9 * (s.noise(5, 4, 51) - 0.5)
    ridge = np.abs(((x + bend_ + 16 * (s.noise(4, 2, 52) - 0.5)) / 21.33) % 1 - 0.5) * 2
    small = np.abs(((x - bend_) / 8.533 + 2 * s.noise(6, 5, 53)) % 1 - 0.5) * 2
    rough = s.noise(60, 44, 54)
    s.high = 5 * ridge ** 0.8 + 1.8 * small + 2.4 * s.noise(22, 16, 55) + rough
    s.color = np.array((112, 72, 64)) * (0.62 + 0.36 * ridge + 0.18 * rough)[..., None]
    rust = np.clip((s.noise(10, 7, 56) - 0.52) * 3, 0, 1)
    s.color = s.color + (np.array((150, 80, 54)) * (0.7 + 0.4 * ridge)[..., None] - s.color) * (0.6 * rust)[..., None]
    return shrink(s.done(0.75, 0.4), 128, 128)


def tar():
    """The pit from above: slow swells with the sky on them."""
    w, k = 128, 3
    size = w * k
    high = 26 * k * noise(size, size, 3, 3, 61) + 12 * k * noise(size, size, 5, 5, 62)
    x, y = np.meshgrid(np.arange(size) / k, np.arange(size) / k)
    for cx, cy, r in ((30, 40, 8), (88, 22, 5), (104, 84, 9), (52, 98, 6), (16, 104, 4)):
        d = (((x - cx + 64) % 128 - 64) ** 2 + ((y - cy + 64) % 128 - 64) ** 2) / r ** 2
        high = high + np.sqrt(np.clip(1 - d, 0, 1)) * r * k * 0.8
    # Skin that has been pushed together into wrinkles.
    swirl = 34 * noise(size, size, 3, 3, 63) + 7 * noise(size, size, 7, 7, 64)
    high = high + 2.6 * k * np.abs(np.sin(math.pi * swirl / 3.4)) ** 0.7 * np.clip(2.2 * noise(size, size, 4, 4, 65) - 0.5, 0, 1)
    high = blur(high, 0.8 * k)
    return shrink(Image.fromarray(wet(high).clip(0, 255).astype(np.uint8)), w, w).convert("RGBA")


def bone_cap():
    """A row of vertebrae, for the edge of a wall or a rail."""
    s = Sheet(64, 32, OLD_BONE)
    x, y = grid(s)
    u = (x / 16) % 1 - 0.5
    s.color = np.array(BONE) * (0.8 + 0.22 * np.sqrt(np.clip(1 - (2 * u) ** 2, 0, 1)) + 0.05 * s.noise(20, 8, 41))[..., None]
    s.high = 5 * np.sqrt(np.clip(1 - (2.1 * u) ** 2, 0, 1)) * np.sqrt(np.clip(1 - ((y - 16) / 17) ** 2, 0, 1))
    return s.done(0.8, 0.5)


def cliff():
    """The canyon: many thin layers of red rock, hard ones that stick out and soft ones that the rain has washed away, with
    streaks that run down over them. The layers bend, and the picture goes on at its sides. It is lighter toward the top."""
    w, h = 512, 512
    s = Sheet(w, h)
    x, y = grid(s)
    side = s.noise(4, 3, 53)
    # The rock breaks into blocks, and each has slipped a little.
    bent = x + 14 * (s.noise(3, 14, 60) - 0.5) + 5 * (s.noise(8, 50, 61) - 0.5)
    slip = np.random.default_rng(9).uniform(-1, 1, 64)
    cuts = np.sort(np.random.default_rng(10).uniform(0, w, 26))
    block = np.searchsorted(cuts, bent % w)
    y2 = y + 30 * (side - 0.5) + 8 * slip[block % len(cuts)] + 9 * (s.noise(11, 5, 55) - 0.5) + 7 * (s.noise(44, 22, 56) - 0.5) + 3 * (s.noise(120, 60, 62) - 0.5)
    flutes = s.noise(34, 3, 51) * 0.55 + s.noise(90, 5, 52) * 0.45
    rng = np.random.default_rng(8)
    tones = [(224, 146, 92), (190, 104, 66), (232, 170, 118), (176, 88, 60), (212, 128, 80), (160, 78, 58), (204, 116, 72), (238, 186, 136), (184, 96, 66), (146, 72, 56)]
    s.color[:] = tones[1]
    at, k = -24.0, 0
    while at < h + 24:
        thick = rng.uniform(26, 58) if k % 3 == 0 else rng.uniform(7, 20)
        t = np.clip((y2 - at) / thick, 0, 1)
        m = np.clip((y2 - at) * 1.5, 0, 1) * np.clip((at + thick - y2) * 1.5, 0, 1)
        tone = np.array(tones[k % len(tones)]) * rng.uniform(0.94, 1.05)
        if k % 3 == 0:  # a hard bank that breaks along joints
            high = 9 + 5 * flutes - 3 * t
            s.put(m, tone * (0.86 + 0.26 * flutes)[..., None])
        else:
            high = (3 if k % 3 == 1 else 6) + 3 * flutes - 2 * t
            s.put(m, tone * (0.92 + 0.14 * flutes)[..., None])
        s.high = s.high * (1 - m) + high * m
        at += thick
        k += 1
    # Joints from top to bottom, each through a few of the layers.
    for _ in range(46):
        px, py, left = rng.uniform(0, w), rng.uniform(-20, h), rng.uniform(30, 120)
        points = [(px, py)]
        while left > 0:
            step = rng.uniform(5, 12)
            px, py, left = px + rng.normal(0, 2.4), py + step, left - step
            points.append((px, py))
        for ox in (-w, 0, w):
            m = s.mask(line([(a + ox, b) for a, b in points], rng.uniform(1.0, 2.6)))
            s.put(0.55 * blur(m, 1.2), np.array((104, 50, 42)), rise=-4.0)
    edge = np.zeros(s.size)
    for cut in cuts:
        q = np.abs((bent - cut + w / 2) % w - w / 2)
        edge = np.maximum(edge, np.clip(1.6 - q / 1.6, 0, 1))
    edge *= np.clip(2.4 * s.noise(7, 9, 63) - 0.7, 0, 1)
    s.put(0.6 * edge, np.array((112, 54, 44)), rise=-5.0)
    # Dark streaks of old water, and dust.
    streak = np.clip(s.noise(60, 2, 57) - 0.62, 0, 1) * np.clip(s.noise(9, 4, 58) - 0.35, 0, 1)
    s.color = s.color * (1 - 1.5 * np.clip(streak, 0, 0.3))[..., None]
    s.tint(0.84 + 0.17 * s.noise(110, 110, 54) + 0.17 * s.noise(44, 30, 64))
    s.high = s.high + 3.2 * s.noise(50, 44, 65) + 1.8 * s.noise(120, 90, 59)
    return s.done(0.55, 0.42).resize((512, 256), Image.LANCZOS)


def frill():
    """Old skin between the bones of the frill, worn through in places."""
    s = Sheet(128, 128)
    x, y = grid(s)
    n = s.noise(6, 6, 91) * 0.6 + s.noise(20, 20, 92) * 0.4
    ribs = 0.5 + 0.5 * np.cos(y / 128 * 2 * math.pi * 9 + 2.5 * s.noise(4, 4, 93))
    s.color = np.array((190, 142, 96)) * (0.8 + 0.3 * n + 0.05 * ribs)[..., None]
    s.high = 0.7 * ribs + 2 * n
    rng = np.random.default_rng(6)
    for _ in range(9):
        cx, cy = rng.uniform(12, 116), rng.uniform(20, 104)
        a, b = rng.uniform(4, 9), rng.uniform(6, 15)
        q = np.hypot((x - cx) / a, (y - cy) / b) + 0.5 * (s.noise(14, 14, 94) - 0.5)
        s.put(np.clip((1.35 - q) * 4, 0, 1), np.array((140, 94, 66)))
        s.alpha = np.minimum(s.alpha, np.clip((q - 1) * 6, 0, 1))
    return s.done(0.7, 0.3)


def sand():
    s = Sheet(128, 128)
    x, y = grid(s)
    n = s.noise(4, 4, 61) * 0.5 + s.noise(20, 20, 62) * 0.25 + s.noise(60, 60, 63) * 0.25
    ripple = np.sin((y + 7 * s.noise(4, 4, 64)) * 2 * math.pi / 9.14)
    s.color = np.array(SAND) * (0.88 + 0.18 * n)[..., None]
    s.high = 0.9 * ripple + n
    return s.done(0.3, 0.2)


def dirt():
    s = Sheet(128, 128)
    n = s.noise(5, 5, 71) * 0.4 + s.noise(18, 18, 72) * 0.35 + s.noise(56, 56, 73) * 0.25
    s.color = np.array(CLAY) * (0.84 + 0.28 * n)[..., None]
    s.high = 1.6 * n
    return s.done(0.35)


def dig():
    """The floor around a base: a shallow, round hole in the sand with a brushed edge, as around a find."""
    w = 128
    s = Sheet(w, w, CLAY)
    x, y = grid(s)
    x, y = x - w / 2, y - w / 2
    r, t = np.hypot(x, y), np.arctan2(y, x)
    n = s.noise(26, 26, 81) * 0.6 + s.noise(5, 5, 82) * 0.4
    disc = np.clip((62 - r) * 2, 0, 1)
    s.put(disc, np.array(SAND) * (0.9 + 0.16 * n)[..., None], 1)
    # Vertebrae in a ring, half in the ground.
    seg = (t * 20 / (2 * math.pi)) % 1 - 0.5
    ring = np.clip((5.2 - np.abs(r - 54)) * 1.5, 0, 1) * np.clip((0.40 - np.abs(seg)) * 14, 0, 1)
    s.put(ring, np.array(BONE) * (0.86 + 0.16 * n)[..., None], 5)
    s.high = blur(s.high, OVER * 0.6) + n
    s.alpha = disc
    return solid(s.done(0.6, 0.4, wrap=False), CLAY)


def bench():
    """The front of a row: a sandstone step with a plank on it."""
    s = Sheet(64, 32, DARK_STONE)
    n = s.noise(24, 5, 91)
    s.color = np.array(DARK_STONE) * (0.86 + 0.24 * n)[..., None]
    s.put(s.mask(rect(0, 1, 64, 10)), np.array((156, 108, 70)) * (0.84 + 0.3 * n)[..., None], 3)
    s.high = blur(s.high, OVER * 0.5)
    return s.done(0.6)


def awning():
    """Canvas over the dig: sun-bleached, with rust-red stripes and a torn edge."""
    s = Sheet(64, 64)
    x, y = grid(s)
    stripe = np.abs((x / 32) % 1 - 0.5) < 0.14
    fold = 0.92 + 0.1 * np.cos(2 * math.pi * x / 16)
    s.color = np.where(stripe[..., None], np.array(RUST, float), np.array(CANVAS, float)) * (fold * (0.92 + 0.14 * s.noise(5, 7, 101)))[..., None]
    edge = 56 + 5 * np.abs(((x * 5 / 64) % 1) - 0.5) * 2 + 3 * np.sin(2 * math.pi * x / 64 * 3)
    s.alpha = (y < edge).astype(float)
    return solid(s.done(0, 0, wrap=False), CANVAS)


def canvas():
    s = Sheet(64, 64)
    x, y = grid(s)
    s.color = np.array(CANVAS) * (0.88 + 0.08 * np.cos(2 * math.pi * x / 32) + 0.1 * s.noise(6, 6, 111))[..., None]
    return s.done(0, 0)


def dugout():
    """Timber props and a lamp, like the way into a dig."""
    s = Sheet(128, 64)
    boards(s, 8, [(108, 72, 48), (96, 62, 42)], 121, vertical=True, wear=0.4)
    s.high *= 0.3
    x, y = grid(s)
    lamp = np.exp(-(((x - 64) / 32) ** 2 + ((y - 16) / 22) ** 2))[..., None]
    s.color = s.color * (0.55 + 0.9 * lamp) + np.array((120, 72, 24)) * lamp * 0.6
    s.put(s.mask(rect(0, 44, 128, 49)), (140, 98, 62), 3)
    s.put(s.mask(lambda d, k: d.ellipse([59 * k, 10 * k, 69 * k, 22 * k], fill=255)), (255, 226, 150))
    return s.done(0.6)


def plain(color, seed=1, spread=0.16, size=32):
    s = Sheet(size, size)
    s.color = np.array(color, float) * (1 - spread / 2 + spread * (0.6 * s.noise(4, 4, seed) + 0.4 * s.noise(11, 11, seed + 1)))[..., None]
    return s.done(0, 0)


def ember():
    """The light in its eyes."""
    s = Sheet(32, 32, NIGHT)
    x, y = grid(s)
    r = np.hypot(x - 16, y - 16) / 16
    s.color = np.array((255, 176, 40)) * np.clip(1.15 - 0.5 * r, 0, 1)[..., None] + np.array((255, 250, 190)) * np.clip(1 - r * 2.2, 0, 1)[..., None]
    s.alpha = np.clip((0.97 - r) / 0.7, 0, 1)
    return s.done(0, 0, wrap=False)


def scrub():
    """A dry bush."""
    w, h, k = 64, 64, 4
    rng = np.random.default_rng(131)
    img = Image.new("RGBA", (w * k, h * k), (122, 104, 62, 0))
    pen = ImageDraw.Draw(img)

    def twig(px, py, turn, long, wide):
        qx, qy = px + long * math.sin(turn), py - long * math.cos(turn)
        tone = rng.uniform(0.8, 1.2)
        pen.line([(px * k, py * k), (qx * k, qy * k)], fill=tuple(int(min(255, v * tone)) for v in (136, 116, 66)) + (255,), width=max(2, round(wide * k)))
        if long > 4:
            for _ in range(3):
                twig(qx, qy, turn + rng.normal(0, 0.55), long * rng.uniform(0.55, 0.8), wide * 0.72)
    for t in np.linspace(-1.0, 1.0, 9):
        twig(32, 63, t, rng.uniform(13, 18), 1.7)
    return solid(img.convert("RGBa").resize((w, h), Image.BOX).convert("RGBA"), (128, 108, 64))


def plants():
    """What grew behind center field before it got too hot: four dry plants, each in a corner of the picture. A tuft of grass, a thorn
    bush, a yucca with the stalk of its last flowers, and a small dead tree."""
    n, k = 128, 4
    rng = np.random.default_rng(77)
    sheet = Image.new("RGBA", (2 * n * k, 2 * n * k))
    d = ImageDraw.Draw(sheet)

    def tone(base, light):
        return tuple(int(max(0, min(255, v * light))) for v in base) + (255,)

    def stroke(points, w0, w1, base, light):
        """A bent line that gets thinner, dark on its right side."""
        for side, more in ((0.22, 0.62), (0.0, 1.0)):
            count = len(points)
            for i, (p, q) in enumerate(zip(points, points[1:])):
                w = w0 + (w1 - w0) * i / count
                o = side * w
                d.line([(p[0] + o) * k, (p[1] + o * 0.4) * k, (q[0] + o) * k, (q[1] + o * 0.4) * k], fill=tone(base, light * more), width=max(1, round(w * k)))
                r = w * k / 2
                d.ellipse([(q[0] + o) * k - r, (q[1] + o * 0.4) * k - r, (q[0] + o) * k + r, (q[1] + o * 0.4) * k + r], fill=tone(base, light * more))

    def blade(x, y, t, long, bend, w, base, light):
        points = []
        for i in range(9):
            u = i / 8
            a = t + bend * u * u
            points.append((x + long * u * math.sin(a), y - long * u * math.cos(a)))
        stroke(points, w, 0.5, base, light)

    # Grass: many thin blades that hang over at their ends.
    for i in range(120):
        light = 0.62 + 0.45 * i / 120 + rng.uniform(-0.08, 0.08)
        t = rng.normal(0, 0.42)
        blade(64 + rng.normal(0, 13), 127, t, rng.uniform(46, 104) * (1 - 0.35 * abs(t)), t * 1.1 + rng.normal(0, 0.3), 2.0, (214, 176, 104) if i % 4 else (178, 128, 72), light)

    def clear_below(cell):
        """Nothing hangs out of a plant's own corner of the picture."""
        x0, y0 = cell[0] * n * k, cell[1] * n * k
        keep = sheet.crop((x0, y0, x0 + n * k, y0 + n * k))
        sheets.append((keep, (x0, y0)))
        sheet.paste((0, 0, 0, 0), (0, 0, *sheet.size))
    sheets = []
    clear_below((0, 0))

    # The bush: twigs that fork again and again.
    def twig(x, y, t, long, w, left, base, light, wild):
        points = [(x, y)]
        for _ in range(4):
            t += rng.normal(0, 0.16 * wild)
            x, y = x + long / 4 * math.sin(t), y - long / 4 * math.cos(t)
            points.append((x, y))
        stroke(points, w, w * 0.62, base, light)
        if left:
            for turn in (-0.62, 0.42) if rng.random() < 0.5 else (-0.35, 0.68):
                twig(x, y, t + turn * wild + rng.normal(0, 0.14), long * rng.uniform(0.66, 0.84), w * 0.62, left - 1, base, light * rng.uniform(0.94, 1.1), wild)
    for i, t in enumerate((-1.05, 1.0, -0.62, 0.6, -0.25, 0.22, 0.0)):
        twig(192 + 5 * t, 127, t, 27, 3.6, 4, (152, 104, 72), 0.72 + 0.06 * i, 1.0)

    clear_below((1, 0))

    # The yucca: a crown of stiff leaves, brown ones below, and a stalk with empty pods.
    stroke([(64, 238), (65, 205), (63, 172), (66, 138)], 3.8, 2.0, (142, 96, 62), 1.0)
    for i in range(34):
        y = rng.uniform(138, 196)
        long = rng.uniform(2, 4.5 + 5.5 * (y - 134) / 60) * rng.choice((-1, 1))
        stroke([(64.5, y + 3), (64.5 + long, y)], 1.3, 0.9, (142, 96, 62), 0.9)
        size = rng.uniform(1.8, 2.9)
        for more, light in ((0.7, 0.6), (0.0, rng.uniform(0.85, 1.1))):
            d.ellipse([(64.5 + long - size + more) * k, (y - 1.3 * size + more) * k, (64.5 + long + size + more) * k, (y + 1.3 * size + more) * k], fill=tone((186, 134, 84), light))
    for i in range(54):
        t = rng.uniform(-1.8, 1.8)
        low = abs(t) > 1.0
        blade(64, 247, t, rng.uniform(38, 57), 0.3 * t if low else 0.05 * t, 4.0, (164, 108, 66) if low else (184, 156, 96), 0.6 + 0.45 * rng.random())
    clear_below((0, 1))

    # The tree: bleached, and leaning from the wind.
    twig(190, 255, -0.12, 38, 9, 5, (186, 152, 122), 0.95, 1.05)
    clear_below((1, 1))
    for img, at in sheets:
        sheet.paste(img, at)
    a = np.asarray(sheet.resize((2 * n, 2 * n), Image.LANCZOS)).astype(float)
    solid_ = a[..., 3:] / 255
    for size in (2, 8):  # the color around them, for the edges
        near = np.stack([blur(a[..., c] * solid_[..., 0], size) for c in range(3)], -1) / np.maximum(blur(solid_[..., 0], size), 1e-3)[..., None]
        if size == 2:
            first, weight = near, blur(solid_[..., 0], size)
    around = np.where((weight > 0.02)[..., None], first, near)
    a[..., :3] = a[..., :3] * solid_ + around * (1 - solid_)
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def tumbleweed():
    """A bush that has dried out and come off its root: thin twigs that all bend around, with air between them and loose ends all
    around. The model has several of these, one through the other."""
    n, k = 128, 4
    rng = np.random.default_rng(88)
    img = Image.new("RGBA", (n * k, n * k))
    d = ImageDraw.Draw(img)
    middle = n / 2

    def twig(r, a, turn, long, wide, color):
        """From r and a around the middle, bent so that it stays inside the ball."""
        x, y = middle + r * math.cos(a), middle + r * math.sin(a)
        points = [(x, y)]
        for _ in range(long):
            out = math.hypot(x - middle, y - middle) / 56
            inward = math.atan2(middle - y, middle - x)
            turn += 0.34 * out ** 3 * math.sin(inward - turn) + rng.normal(0, 0.10)
            x, y = x + 4 * math.cos(turn), y + 4 * math.sin(turn)
            points.append((x, y))
        for i, (p, q) in enumerate(zip(points, points[1:])):
            w = wide * (1 - 0.55 * i / long)
            d.line([p[0] * k, p[1] * k, q[0] * k, q[1] * k], fill=color, width=max(1, round(w * k)))
        return points

    for count, base, wide in ((44, (118, 80, 50), 2.1), (42, (176, 128, 78), 1.8), (34, (222, 180, 118), 1.6)):
        for _ in range(count):
            a = rng.uniform(0, 6.28)
            light = rng.uniform(0.86, 1.1)
            color = tuple(int(min(255, v * light)) for v in base) + (255,)
            points = twig(rng.uniform(2, 44), a, a + rng.choice((-1, 1)) * rng.uniform(0.7, 1.7), int(rng.integers(10, 22)), wide, color)
            if rng.random() < 0.5:  # it forks
                x, y = points[len(points) // 2]
                a = math.atan2(y - middle, x - middle)
                twig(math.hypot(x - middle, y - middle), a, a + rng.uniform(-0.8, 0.8), 5, 0.8 * wide, color)
    a = np.asarray(img.resize((n, n), Image.LANCZOS)).copy()
    a[a[..., 3] < 40, :3] = (188, 142, 86)
    return Image.fromarray(a, "RGBA")


def sky():
    """The sun has just gone behind the canyon: violet above, gold at the foot, with long thin clouds lit from below."""
    w, h = 256, 256
    s = Sheet(w, h)
    x, y = grid(s)
    t = y / h
    stops = [(0.0, (62, 62, 118)), (0.3, (112, 86, 140)), (0.55, (206, 118, 122)), (0.75, (246, 164, 98)), (1.0, (255, 214, 132))]
    s.color = np.stack([np.interp(t, [p for p, _ in stops], [c[i] for _, c in stops]) for i in range(3)], -1)
    band = blur(s.noise(4, 26, 141) * 0.6 + s.noise(9, 40, 142) * 0.4, OVER)
    cloud = np.clip((band - 0.56) * 5, 0, 1) * np.clip((t - 0.12) * 5, 0, 1) * np.clip((0.92 - t) * 6, 0, 1)
    under = np.roll(cloud, 3 * OVER, 0)
    s.put(cloud * 0.75, np.array((255, 190, 130)) * under[..., None] + np.array((176, 104, 128)) * (1 - under[..., None]))
    return s.done(0, 0)


# The scoreboard

BOARD, CELL = (74, 48, 42), (38, 27, 28)
INK, WARM_INK = (240, 226, 188), (255, 186, 84)


def chalked(img, text, x0, x1, y0, y1, over, color=INK, seed=1, gap=0.09, **more):
    cell, _ = cut_word(img.size, text, x0, x1, y0, y1, over, seed, gap, wobble=0.02, middle=True, **more)
    drop = Image.new("L", img.size)
    drop.paste(cell, (round(0.8 * over), round(1.0 * over)))
    img.paste((26, 17, 18, 255), (0, 0), drop)
    img.paste((*color, 255), (0, 0), cell)


def scoreboard():
    """A slab of dark slate with the innings scratched into it. Its places are those of the Pinthouse's, so that the game writes on both the same way."""
    width, height = SCOREBOARD
    k = 4
    small = Sheet(width // 2, height // 2)
    n = small.noise(24, 8, 151) * 0.5 + small.noise(60, 20, 152) * 0.5
    n = np.asarray(Image.fromarray((n * 255).astype(np.uint8)).resize((width * k, height * k))) / 255
    big = Image.fromarray((np.array(BOARD) * (0.86 + 0.28 * n)[..., None]).clip(0, 255).astype(np.uint8)).convert("RGBA")
    pen = ImageDraw.Draw(big)
    for i, (x, label) in enumerate(zip(SLATES, "123456789RHE")):
        chalked(big, label, x + 4, x + SLATE[0] - 4, 13, 26, k, seed=i)
    for y, name in zip(SLATE_ROWS, ("GUEST", "HOME")):
        chalked(big, name, 22, 136, y + 4, y + 23, k, seed=y, gap=0.14)
        for x in SLATES:
            pen.rectangle([(x - 1) * k, (y - 1) * k, (x + SLATE[0] + 1) * k, (y + SLATE[1] + 1) * k], fill=(28, 19, 20, 255))
            pen.rectangle([x * k, (y + SLATE[1]) * k, (x + SLATE[0]) * k, (y + SLATE[1] + 1) * k], fill=(128, 88, 70, 255))
            pen.rectangle([x * k, y * k, (x + SLATE[0]) * k - 1, (y + SLATE[1]) * k - 1], fill=(*CELL, 255))
    for label, (x, _) in LAMPS.items():
        chalked(big, label, x - 70, x - 9, LAMP_Y, LAMP_Y + 12, k, seed=x, gap=0.14)
    out = Image.new("RGBA", (width, height + DIGIT_HEIGHT), (*BOARD, 255))
    out.paste(big.resize((width, height), Image.LANCZOS), (0, 0))
    x = 0
    for size in (DIGIT, NARROW_DIGIT):
        for ink in (INK, WARM_INK):
            for digit in "0123456789":
                cell = Image.new("RGBA", (16 * k, DIGIT_HEIGHT * k), (*CELL, 255))
                cut, _ = cut_word(cell.size, digit, 0.6, 15.4, 2, 22, k, int(digit), wobble=0.015, middle=True)
                cell.paste((*ink, 255), (0, 0), cut)
                out.paste(cell.resize((size, DIGIT_HEIGHT), Image.LANCZOS), (x, height))
                x += size
    for n, color in enumerate(((36, 26, 27), (164, 206, 104), (255, 196, 84), (232, 84, 52))):
        cell = Image.new("RGBA", (LAMP * k, LAMP * k), (*BOARD, 255))
        pen = ImageDraw.Draw(cell)
        pen.ellipse([0.8 * k, 0.8 * k, 11.2 * k, 11.2 * k], fill=(*OLD_BONE, 255))
        pen.ellipse([2.2 * k, 2.2 * k, 9.8 * k, 9.8 * k], fill=(*color, 255))
        out.paste(cell.resize((LAMP, LAMP), Image.LANCZOS), (x + LAMP * (n % 2), height + LAMP * (n // 2)))
    off = out.crop((x, height, x + LAMP, height + LAMP))
    for left, count in LAMPS.values():
        for n in range(count):
            out.paste(off, (left + (LAMP + 3) * n, LAMP_Y))
    return out


def own_textures():
    return {
        "bone": bone(), "sandstone": sandstone(), "fossil_wall": fossil_wall(), "slag": slag(), "tar": tar(), "tar_wall": tar_wall(), "tar_splat": tar_splat(23), "tar_splat2": tar_splat(31), "tar_ball": tar_ball(), "tar_shadow": tar_shadow(), "bone_cap": bone_cap(), "cliff": cliff(), "sand": sand(), "dirt": dirt(),
        "dig": dig(), "bench": bench(), "frill": frill(), "awning": awning(), "canvas": canvas(), "dugout": dugout(), "ember": ember(), "scrub": scrub(), "plants": plants(), "tumbleweed": tumbleweed().resize((96, 96), Image.LANCZOS), "sky": sky(),
        "scoreboard": scoreboard(), "dark": plain(NIGHT, 161), "timber": plain((128, 88, 58), 163, 0.3),
    }


if __name__ == "__main__":
    out = Image.new("RGBA", (1100, 860), (60, 120, 120, 255))
    x = y = tall = 0
    for name, img in own_textures().items():
        if x + img.width > 1100:
            x, y, tall = 0, y + tall + 4, 0
        out.alpha_composite(img, (x, y))
        x, tall = x + img.width + 4, max(tall, img.height)
    out.save("/tmp/textures.png")
