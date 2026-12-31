"""The textures of the Dry Bones Boneyard, drawn in code. Nothing here comes from the game.

A canyon of red sandstone in the last sun of the day, where something very large died a long time ago. Everything that people
made here is sandstone or canvas, and everything else is bone."""

import math

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage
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


# Which part of the picture has what, from left to right, in pixels of the drawing. boneyard.py lays them along the walls. The big
# ones are there once each. "plain" is bare stone, which may be stretched.
FOSSILS = {"hunter": (0, 190), "shells": (190, 372), "giant": (372, 572), "tracks": (572, 748), "plain": (750, 766)}
FOSSILS_WIDE = 768


def fossil_wall():
    """The same stone with what is in it, faded and still half in the rock: a hunter in the middle of a step, the skull and the hand of
    something much bigger, and some small things: shells, a fern, a fish and the tracks of the hunter."""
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

    # The giant: a skull with teeth like bananas, looking to the right, and a hand that claws at the stone.
    X = 460
    plate(smooth([(X - 76, 32), (X - 62, 14), (X - 40, 8), (X - 16, 13), (X + 4, 20), (X + 22, 30), (X + 27, 46), (X + 18, 55), (X - 8, 53), (X - 32, 58), (X - 52, 66), (X - 70, 62), (X - 79, 48)]), 5, 8, 1.03)
    plate(smooth([(X - 76, 62), (X - 62, 70), (X - 44, 81), (X - 16, 90), (X + 10, 92), (X + 17, 99), (X + 6, 109), (X - 22, 111), (X - 50, 104), (X - 70, 88), (X - 80, 72)]), 3, 7, 0.98)
    bone_([(X - 58, 13, 4), (X - 70, 5, 3), (X - 84, 6, 0.8)], 6)
    bone_([(X - 46, 9, 3.5), (X - 55, 0, 2.6), (X - 68, -4, 0.8)], 5)
    bone_([(X - 54, 19, 3), (X - 42, 14, 5), (X - 28, 24, 3)], 9)
    bone_([(X - 78, 50, 4), (X - 60, 60, 5), (X - 36, 52, 3)], 7)
    bone_([(X - 24, 48, 2), (X - 2, 47, 4), (X + 20, 48, 3)], 9)
    for px in (X - 26, X - 12, X + 2):
        bone_([(px, 17 + 0.35 * (px - X + 26), 4), (px - 5, 6 + 0.35 * (px - X + 26), 0.8)], 8)
    hole(smooth([(X - 48, 20), (X - 36, 21), (X - 33, 31), (X - 42, 37), (X - 51, 31)]))
    hole(smooth([(X - 25, 27), (X - 10, 29), (X - 3, 41), (X - 16, 44), (X - 28, 39)]))
    hole(smooth([(X + 11, 32), (X + 18, 37), (X + 14, 42), (X + 8, 37)]))
    hole(smooth([(X - 66, 38), (X - 58, 40), (X - 57, 53), (X - 65, 55), (X - 70, 47)]))
    hole(smooth([(X - 56, 85), (X - 44, 89), (X - 42, 95), (X - 54, 93)]))
    for k in range(9):
        px, big = X + 19 - 7.6 * k, (15, 19, 13, 21, 17, 20, 14, 13, 9)[k]
        top = 53 + max(0, k - 4) * 2.4
        bone_([(px, top, 3.6), (px - 1.2, top + 0.6 * big, 2.7), (px - 3.6, top + big, 0.6)], 5, shade=1.1)
    for k in range(7):
        px, big = X + 9 - 8 * k, (13, 16, 11, 15, 12, 10, 8)[k]
        top = 94 - max(0, k - 1) * 2.6
        bone_([(px, top, 3.2), (px + 0.5, top - 0.6 * big, 2.3), (px - 1.5, top - big, 0.5)], 4, shade=1.08)
    # The hand: the wrist is still in the ground.
    wx, wy = X + 62, 116
    bone_([(wx - 7, 134, 5), (wx - 4, wy, 5)], 1, 1.25)
    bone_([(wx + 9, 134, 4), (wx + 5, wy, 4)], 1, 1.25)
    for (ax, ay), (bx, by), (cx, cy), (dx, dy) in (
            ((-9, -4), (-17, -26), (-27, -40), (-27, -56)), ((-3, -8), (-5, -36), (-9, -58), (-4, -76)),
            ((4, -8), (9, -36), (12, -60), (20, -76)), ((9, -4), (21, -26), (30, -42), (39, -52)), ((11, 2), (22, -5), (32, -10), (37, -20))):
        joints = [(wx + ax, wy + ay), (wx + bx, wy + by), (wx + cx, wy + cy)]
        for (a, b_), r in zip(zip(joints, joints[1:]), (3.9, 3.2)):
            bone_([(*a, r), ((a[0] + b_[0]) / 2, (a[1] + b_[1]) / 2, 0.66 * r), (*b_, r)], 3, 1.25)
        tip = joints[-1]
        mid = ((tip[0] + wx + dx) / 2 + 0.22 * (dy - cy), (tip[1] + wy + dy) / 2 - 0.12 * (dx - cx))
        bone_([(*tip, 3.4), (*mid, 2.8), (wx + dx, wy + dy, 0.5)], 5, shade=0.86)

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


def bone_wall():
    """A wall like in old catacombs: rows of leg bones with their knobbed ends out, a row of skulls looking over them, and long
    bones laid across so that it holds. The upper and the lower half are the same kind of stack, because the upper one falls down."""
    w, h = 512, 256
    y, x = np.mgrid[0:h * 2, 0:w * 2] / 2.0
    deep = np.full(x.shape, -40.0)  # how far out each point is, in pixels
    tone = np.zeros((*x.shape, 3))
    rng = np.random.default_rng(31)
    dark = np.zeros(x.shape)

    def add(z, color):
        new = z > deep
        deep[new] = z[new]
        tone[new] = np.broadcast_to(color, tone.shape)[new]
        dark[new] = 0

    def ball(cx, cy, cz, rx, ry, rz, color):
        for ox in (-w, 0, w):
            if cx + ox + rx < 0 or cx + ox - rx > w:
                continue
            q = ((x - cx - ox) / rx) ** 2 + ((y - cy) / ry) ** 2
            add(np.where(q < 1, cz + rz * np.sqrt(np.clip(1 - q, 0, 1)), -99), color)

    def some():
        return np.array(BONE) * rng.uniform(0.84, 1.06) * (1, rng.uniform(0.95, 0.99), rng.uniform(0.9, 1.04))

    def knob(cx, cy, r):
        """The end of a leg bone: two rounded lumps with a groove between them."""
        c, t = some(), rng.uniform(0, math.pi)
        z = rng.uniform(-5, 3)
        for k in (-1, 1):
            ball(cx + k * 0.42 * r * math.cos(t), cy + k * 0.36 * r * math.sin(t), z, 0.68 * r, 0.66 * r, 0.8 * r, c)

    def long(x0, x1, cy, r):
        c, z = some(), rng.uniform(4, 7)
        for ox in (-w, 0, w):
            u = np.clip((x - x0 - ox) / (x1 - x0), 0, 1)
            thick = r * (0.62 + 0.5 * np.abs(2 * u - 1) ** 5)
            q = (y - cy - 1.2 * np.sin(u * 5)) / thick
            on = (np.abs(q) < 1) & (x > x0 + ox) & (x < x1 + ox)
            add(np.where(on, z + thick * np.sqrt(np.clip(1 - q * q, 0, 1)), -99), c)
        for end in (x0, x1):
            for k in (-1, 1):
                ball(end, cy + k * 0.55 * r, z + 1, 0.95 * r, 0.75 * r, r, c)

    def hole(cx, cy, rx, ry, turn=0.0):
        for ox in (-w, 0, w):
            a, b_ = x - cx - ox, y - cy
            q = np.hypot((a * math.cos(turn) + b_ * math.sin(turn)) / rx, (b_ * math.cos(turn) - a * math.sin(turn)) / ry)
            m = np.clip((1 - q) * min(rx, ry), 0, 1)
            deep[:] = deep - m * 11 * np.clip(1.6 - q, 0, 1)
            dark[:] = np.maximum(dark, m)

    def skull(cx, cy, r):
        """Rounded, with a broad muzzle: the kind that Koopas have."""
        c, z, lean = some() * 1.05, 6, rng.uniform(-0.1, 0.1)
        ball(cx, cy - 0.16 * r, z, r, 0.92 * r, r, c)
        ball(cx + lean * r, cy + 0.5 * r, z + 0.35 * r, 0.78 * r, 0.44 * r, 0.85 * r, c)
        for k in (-1, 1):
            ball(cx + k * 0.74 * r, cy + 0.26 * r, z, 0.3 * r, 0.3 * r, 0.7 * r, c)
        for k in (-1, 1):
            hole(cx + k * 0.4 * r, cy - 0.12 * r, 0.27 * r, 0.36 * r, k * 0.25)
            hole(cx + (lean + k * 0.13) * r, cy + 0.36 * r, 0.06 * r, 0.09 * r)
        for k in range(-3, 4):
            hole(cx + (lean + k * 0.17) * r, cy + 0.82 * r, 0.03 * r, 0.12 * r)

    def beast(cx, cy, r):
        """The skull of something with horns and fangs, three times as big as the others."""
        c = np.array(BONE) * (1.0, 0.96, 0.88)
        for k in (-1, 1):
            for t in np.linspace(0, 1, 26):
                ball(cx + k * r * (0.62 + 0.95 * math.sin(1.7 * t)), cy - r * (0.42 + 0.72 * t ** 1.6), 10 + 8 * t, r * 0.25 * (1.08 - t), r * 0.25 * (1.08 - t), r * 0.26 * (1.1 - t), c * (1 - 0.22 * t))
        ball(cx, cy - 0.2 * r, 10, 0.94 * r, 0.7 * r, 0.8 * r, c)
        ball(cx, cy + 0.34 * r, 14, 0.56 * r, 0.52 * r, 0.8 * r, c)
        for k in (-1, 1):
            ball(cx + k * 0.7 * r, cy + 0.16 * r, 12, 0.3 * r, 0.26 * r, 0.6 * r, c)
            for t in np.linspace(0, 1, 9):  # an angry brow
                ball(cx + k * r * (0.2 + 0.62 * t), cy - r * (0.2 + 0.3 * t), 15 + 0.62 * r, 0.13 * r, 0.12 * r, 0.16 * r, c * 1.03)
        for k in (-1, 1):
            hole(cx + k * 0.42 * r, cy - 0.08 * r, 0.27 * r, 0.2 * r, k * -0.4)
            hole(cx + k * 0.15 * r, cy + 0.32 * r, 0.07 * r, 0.13 * r, k * 0.3)
        for k, long_ in ((-2, 0.42), (-1, 0.24), (0, 0.2), (1, 0.24), (2, 0.42)):
            for t in np.linspace(0, 1, 10):
                ball(cx + k * 0.2 * r, cy + r * (0.74 + long_ * t), 40, 0.1 * r * (1.1 - t), 0.1 * r * (1.1 - t), 0.12 * r, c * 1.08)

    def stem(cx, cy, size, turn, r):
        """A leg bone that stands or leans between the skulls."""
        c, z = some() * 0.94, rng.uniform(-9, -5)
        ax, ay = math.sin(turn), math.cos(turn)
        for ox in (-w, 0, w):
            a, b_ = (x - cx - ox) * ax + (y - cy) * ay, (x - cx - ox) * ay - (y - cy) * ax
            thick = r * (0.6 + 0.4 * np.clip(np.abs(a) / size, 0, 1) ** 4)
            q = b_ / thick
            add(np.where((np.abs(q) < 1) & (np.abs(a) < size), z + thick * np.sqrt(np.clip(1 - q * q, 0, 1)), -99), c)
        for end in (-1, 1):
            for k in (-1, 1):
                ball(cx + end * size * ax + k * 0.62 * r * ay, cy + end * size * ay - k * 0.62 * r * ax, z + 1, 0.85 * r, 0.85 * r, r, c)

    for top in (0, 128):
        # From the back to the front: ends that look out, bones that lean, the skulls, and what holds it all.
        for row, cy in enumerate((26, 50, 78, 104)):
            for k in range(15):
                knob(w / 15 * (k + 0.5 * (row % 2)), top + cy, 18)
        count = 5
        for k in range(count):
            at = w / count * k
            stem(at + rng.uniform(-3, 3), top + 62, 33, rng.uniform(-0.28, 0.28), 8.5)
            stem(at + rng.uniform(-2, 2), top + 66, 31, rng.choice((-1, 1)) * rng.uniform(0.5, 0.8), 8)
        big = 1 if top == 0 else 3
        for k in range(count):
            if k != big:
                skull(w / count * (k + 0.5) + rng.uniform(-2, 2), top + 62 + rng.uniform(-2, 2), 37 * rng.uniform(0.95, 1.05))
        for k in range(4):
            at = w / 4 * (k + rng.uniform(-0.04, 0.04))
            long(at + 12, at + w / 4 - 13, top + 116, 9.5)
            long(at + 74, at + w / 4 + 48, top + 10, 8.5)
        beast(w / count * (big + 0.5), top + 62, 47)
    # Light from above, dark in the gaps.
    wrap = lambda a, n: blur(np.concatenate([a[:, -60:], a, a[:, :60]], 1), n)[:, 60:-60]
    gx, gy = np.gradient(np.maximum(deep, -14), 0.5, axis=(1, 0))
    n = np.dstack([-gx, -gy, np.ones(gx.shape)])
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    light = 0.62 + 0.52 * np.clip(-0.35 * n[..., 0] - 0.62 * n[..., 1] + 0.7 * n[..., 2], 0, 1)
    d = np.maximum(deep, -22)
    low = np.clip((wrap(d, 7) - d) / 15, 0, 1) * 0.65 + np.clip((wrap(d, 22) - d) / 24, 0, 1) * 0.55
    grain = noise(w * 2, h * 2, 120, 60, 7) - 0.5
    stain = noise(w * 2, h * 2, 14, 7, 8)
    c = tone * (0.9, 0.87, 0.84) * (light * (1 + 0.14 * grain))[..., None]
    c = c + (np.array((190, 138, 92)) * light[..., None] - c) * (np.clip(stain - 0.5, 0, 1) * 0.7)[..., None]
    c = c + (np.array((74, 40, 30)) - c) * np.clip(low * 1.15, 0, 0.95)[..., None]
    c = c + (np.array((48, 24, 22)) - c) * (0.9 * dark)[..., None]
    c[deep < -39] = (52, 28, 24)
    img = Image.fromarray(np.dstack([c.clip(0, 255), np.full(x.shape, 255.0)]).astype(np.uint8), "RGBA")
    return img.resize((w, h), Image.LANCZOS)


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
    s = Sheet(64, 64, NIGHT)
    x, y = grid(s)
    r = np.hypot(x - 32, y - 32) / 32
    s.color = np.array((255, 176, 40)) * np.clip(1.15 - r, 0, 1)[..., None] + np.array((255, 250, 190)) * np.clip(1 - r * 2.2, 0, 1)[..., None]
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
    """A ball of dry twigs, for the rounded model: long bent ones in front of dark ones."""
    n, k = 128, 3
    rng = np.random.default_rng(88)
    img = Image.new("RGBA", (n * k, n * k))
    d = ImageDraw.Draw(img)
    for layer, (count, base, wide) in enumerate(((46, (88, 58, 40), 2.6), (52, (150, 106, 64), 1.9), (44, (206, 160, 98), 1.5))):
        for _ in range(count):
            x, y, t, bend = rng.uniform(0, n), rng.uniform(0, n), rng.uniform(0, 6.28), rng.choice((-1, 1)) * rng.uniform(0.05, 0.2)
            points = [(x, y)]
            for _ in range(rng.integers(8, 16)):
                t += bend + rng.normal(0, 0.12)
                x, y = x + 6 * math.cos(t), y + 6 * math.sin(t)
                points.append((x, y))
            color = tuple(int(v * rng.uniform(0.85, 1.12)) for v in base) + (255,)
            for ox in (-n, 0, n):
                for oy in (-n, 0, n):
                    d.line([((a + ox) * k, (b_ + oy) * k) for a, b_ in points], fill=color, width=round(wide * k), joint="curve")
    a = np.asarray(img.resize((n, n), Image.LANCZOS)).copy()
    a[a[..., 3] < 40, :3] = (88, 58, 40)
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
        "bone": bone(), "sandstone": sandstone(), "fossil_wall": fossil_wall(), "bone_wall": bone_wall(), "bone_cap": bone_cap(), "cliff": cliff(), "sand": sand(), "dirt": dirt(),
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
