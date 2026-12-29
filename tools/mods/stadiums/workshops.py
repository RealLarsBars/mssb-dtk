"""The outfield wall of the Hammer Bros. Toolshed: three open workshops side by side. The same iron rail along all of them is the
home run line. Where the wall is low, the shop goes on over it: a floor under the open sky where the Bros work.

Left field is the Fire Bros' foundry of brick and slate, center field the Hammer Bros' toolshed of timber and tin, and right
field the woodshop that the Boomerang Bros have not finished yet. A place on the wall is given by its side, how far along
it is (from right to left) and how deep behind the front. src/game/mods/toolshed_workshops.c has the same places."""

import math
import random

import numpy as np
from shapely.geometry import Polygon

from character import turn_to
from mesh import offset
from paper_bros import body_card, tool_card
from stadium_file import STRUCTURE, WALL

FT = 0.3048 * 0.85  # one foot of the real park


def feet(x, z):
    return (x * FT, z * FT)


# The outfield wall from the left field pole to the right field pole.
LEFT_POLE = feet(-239.7, 239.7)
LEFT = feet(-194, 296)
LEFT_CENTER = feet(-118, 381)
CENTER = feet(0, 391)
DEEP = feet(127, 395)  # the corner in right center, 415 feet away
BRICK_END = feet(165, 346.8)  # where the toolshed stops and the woodshop begins
RIGHT = feet(198, 305)
RIGHT_POLE = feet(218.5, 218.5)
LEFT_TOP = 8 * 0.3048  # the walls have their real heights
LUMBER_TOP = 20 * 0.3048
BRICK_TOP = 24 * 0.3048
# From right to left, so the field is on the path's left.
WOODSHOP = [RIGHT_POLE, RIGHT, BRICK_END]
TOOLSHED = [BRICK_END, DEEP, CENTER]
LOW_TOOLSHED = [CENTER, LEFT_CENTER]
FOUNDRY = [LEFT_CENTER, LEFT, LEFT_POLE]

WARM = (255, 244, 226)
DIM = (188, 166, 146)
INSIDE = (255, 226, 176)  # the light in the shops


class Side:
    """One straight side of the wall."""

    def __init__(self, a, c):
        self.a, self.c = np.array(a), np.array(c)
        self.length = float(np.linalg.norm(self.c - self.a))
        self.along = (self.c - self.a) / self.length
        self.out = np.array((-self.along[1], self.along[0]))
        self.yaw = math.atan2(self.out[0], self.out[1])

    def at(self, s, depth=0.0, y=None):
        p = self.a + self.along * s - self.out * depth
        return tuple(p) if y is None else (p[0], y, p[1])


SIDES = [Side(a, c) for path in (WOODSHOP, TOOLSHED, LOW_TOOLSHED, FOUNDRY) for a, c in zip(path, path[1:])]
LINE, ALLEY, SHED_ALLEY, SHED_CENTER, SHED_LEFT, FOUNDRY_ALLEY, FOUNDRY_LINE = SIDES

# The foundry's columns: a furnace or an open bay.
FOUNDRY_COLUMNS = ((FOUNDRY_ALLEY, "FBFBF"), (FOUNDRY_LINE, "BFB"))
FURNACE_HALF, FURNACE_LOW, FURNACE_HIGH = 1.4, 0.3, 2.05
FOUNDRY_ROOF = (3.7, 5.8)  # how deep the upper floor goes, and how high its back wall is
SILL, HEAD, RECESS = 0.85, 2.0, 0.9
CHIMNEY_DEPTH, CHIMNEY_TOP = 2.2, 8.2
FLOOR_RISE = 0.75  # of an upper floor to its back wall, for the ball only
END_WALL = 1.0  # how high the wall at the upper floor's end is in front

# The toolshed's columns, each with a tape measure in the middle.
SHED_COLUMNS = ((SHED_ALLEY, 2), (SHED_CENTER, 4), (SHED_LEFT, 4))
SHED_SILL, SHED_HEAD, SHED_ROOF = 2.1, 5.6, (5.0, 8.5)
SHED_DEEP = 4.5  # the room behind the counter
LOW_SILL, LOW_HEAD, LOW_ROOF = 1.2, 2.05, (3.7, 5.2)  # the last is the upper floor, too
TAPE_HEIGHT = 0.62
TAPE_LENGTH = 8.2

# The woodshop's panels: kind, and how deep they stand at their right and their left edge for the batter. One that is deeper on
# its left sends the ball toward center field, and the other way around.
PANELS_LINE = (("normal", 0.0, 0.55), ("thick", 0.0, 0.72), ("normal", 0.6, 0.0), ("tarp", 0.12, 0.12),
               ("thick", 0.0, 0.75), ("thin", 0.7, 0.1), ("normal", 0.0, 0.5), ("thick", 0.62, 0.0))
PANELS_ALLEY = (("normal", 0.0, 0.62), ("thin", 0.66, 0.0), ("thick", 0.15, 0.7))
PANEL_TOP = 3.6
SIGN_COLUMN = 0.72  # of the way along the second side: from here on the sign for the splash hits
WOOD_ROOF = (3.4, 9.0)
STUD = 0.24
PANEL_ROOM = 0.8  # how far the field reaches into the wall there


def furnaces():
    """(side, along) of every furnace."""
    return [(side, (k + 0.5) * side.length / len(kinds)) for side, kinds in FOUNDRY_COLUMNS for k, kind in enumerate(kinds) if kind == "F"]


def tapes():
    return [(side, (k + 0.5) * side.length / count) for side, count in SHED_COLUMNS for k in range(count)]


def panels():
    """(side, from, to, kind, depth, depth) of every panel."""
    out = []
    for side, kinds, end in ((LINE, PANELS_LINE, LINE.length), (ALLEY, PANELS_ALLEY, ALLEY.length * SIGN_COLUMN)):
        w = end / len(kinds)
        out += [(side, k * w, (k + 1) * w, *kind) for k, kind in enumerate(kinds)]
    return out


def face(b, tex, side, s0, s1, y0, y1, depth=0.0, uv=(0, 0, 1, 1), color=WARM, dark=(1, 1), lit=True, wrap=(1, 1), twist=0.0):
    """An upright picture on the wall, not mirrored for the batter. depth can be one for each end, and so can the heights.
    twist: how much it hangs askew."""
    d0, d1 = (depth, depth) if np.isscalar(depth) else depth
    low = (y0, y0) if np.isscalar(y0) else y0
    high = (y1, y1) if np.isscalar(y1) else y1
    t = twist / 2
    b.quad(tex, side.at(s1 - t, d1, low[1] + t), side.at(s0 - t, d0, low[0] - t), side.at(s0 + t, d0, high[0] - t), side.at(s1 + t, d1, high[1] + t),
           uv, color, dark, lit, wrap=wrap, normal=(side.out[0], 0, side.out[1]))


def shelf(b, tex, side, s0, s1, y0, y1, d0, d1, tile=3.0, color=WARM, lit=True, under=False):
    """A floor, a counter or a roof between two depths."""
    way = (0, -1 if under else 1, 0)
    b.quad(tex, side.at(s1, d0, y0), side.at(s0, d0, y0), side.at(s0, d1, y1), side.at(s1, d1, y1), (0, 0, (s1 - s0) / tile, (d1 - d0) / tile), color, lit=lit, normal=way)


def post(b, tex, side, s, y0, y1, width, depth=0.0, deep=None, tile=2.0, color=WARM):
    """An upright beam whose front stands at a depth."""
    deep = width if deep is None else deep
    b.box(tex, side.at(s, depth + deep / 2, y0), (width, y1 - y0, deep), side.yaw, tile, color, dark=(0.8, 1.04), back=False)


def rail(b, path, top, height=0.34):
    """The home run line: an iron rail along the edge of the roof."""
    b.strip("rail", offset(path, -0.07), top - height, top, 1.4, wrap=(1, 0), dark=(1.0, 1.1), color=(276, 250, 210))
    b.band("iron", offset(path, -0.07), offset(path, 0.25), top, top + 0.02, 2.0)


def ledge(b, tex, path):
    """The edge of an upper floor. The home run line runs along the wall behind it, since what lands on that floor is in play."""
    b.strip(tex, offset(path, -0.09), LEFT_TOP - 0.2, LEFT_TOP + 0.03, 2.0, uv_v=(0, 0.2), color=(255, 232, 200))
    b.band(tex, offset(path, -0.09), offset(path, 0.2), LEFT_TOP + 0.03, LEFT_TOP + 0.03, 2.0, (255, 236, 206))


def panes():
    """(side, from, to, low, high, depth) of the hard glass in the open fronts, so that the ball stays out of the shops: over the
    counters of the foundry and the toolshed and over the panels of the woodshop. Only the furnaces and the upper floors in left
    field are open."""
    out = []
    for side, kinds in FOUNDRY_COLUMNS:
        w = side.length / len(kinds)
        out += [(side, k * w + 0.46, (k + 1) * w - 0.46, SILL + 0.02, HEAD - 0.02, -0.02) for k, kind in enumerate(kinds) if kind == "B"]
    for side, count in SHED_COLUMNS:
        w = side.length / count
        low, high = (LOW_SILL, LOW_HEAD) if side is SHED_LEFT else (SHED_SILL, SHED_HEAD)
        out += [(side, k * w + 0.22, (k + 1) * w - 0.22, low + 0.03, high, 0.02) for k in range(count)]
    for side, s0, s1, kind, *_ in panels():
        if kind != "tarp":
            out.append((side, s0 + STUD / 2, s1 - STUD / 2, PANEL_TOP + 0.2, BRICK_TOP - 0.3, 0.03))
    return out


def build_glass(b):
    """Comes last in the file, because what is behind glass has to be drawn before it."""
    b.part("glass")
    for n, (side, s0, s1, low, high, depth) in enumerate(panes()):
        # Wide panes are several, with the picture's own frame between them.
        count = max(1, round((s1 - s0) / (high - low) / 1.7))
        w = (s1 - s0) / count
        for k in range(count):
            face(b, "glass", side, s0 + k * w, s0 + (k + 1) * w, low, high, depth, (0.01, 0.01, 0.99, 0.99), (255, 255, 255), lit=False, wrap=(0, 0))


def build_front(b):
    b.part("walls", shadow=True)
    build_foundry(b)
    build_toolshed(b)
    build_woodshop(b)
    build_anvils(b)


def build_foundry(b):
    for side, kinds in FOUNDRY_COLUMNS:
        w = side.length / len(kinds)
        for k, kind in enumerate(kinds):
            s0, s1, m = k * w, (k + 1) * w, (k + 0.5) * w
            if kind == "F":
                face(b, "furnace_front", side, s0, s1, 0, LEFT_TOP, wrap=(0, 0), dark=(0.92, 1.06))
                face(b, "fire_bed", side, m - 2.0, m + 2.0, 0.1, 2.2, 0.7, lit=False, wrap=(0, 0), color=(255, 255, 255))
                shelf(b, "steel_plate", side, m - 1.7, m + 1.7, FURNACE_LOW, FURNACE_LOW, 0, 0.7, 2.0, (255, 176, 104), lit=False)
                # The hearth before it, and the hood over it.
                b.box("paving", side.at(m, -0.04, 0), (3.5, FURNACE_LOW - 0.04, 0.3), side.yaw, 3.0, (255, 220, 184))
            else:
                face(b, "foundry_bay", side, s0, s1, 0, LEFT_TOP, wrap=(0, 0), dark=(0.92, 1.06))
                face(b, "glass_shelf", side, s0 - 1.6, s1 + 1.6, 0.1, 2.45, 2.5, lit=False, wrap=(0, 0), color=(255, 246, 232))
                shelf(b, "paving", side, s0 + 0.4, s1 - 0.4, SILL, SILL, -0.12, 0.7, 3.0, (255, 224, 186), lit=False)
                b.strip("paving", (side.at(s0 + 0.4, -0.12), side.at(s1 - 0.4, -0.12)), SILL - 0.16, SILL, 3.0, uv_v=(0, 0.06), color=(236, 204, 168))
                # Glass that cools on the counter, still hot.
                for x, size, tone in ((-1.6, 1.0, ORANGE), (1.6, 0.9, TEAL)):
                    vase(b, side.at(m + x, 0.3, SILL), size * 0.9, tone)
                shelf(b, "bench", side, s0 - 1.6, s1 + 1.6, 0.06, 0.06, 0.6, 2.5, 3.0, (236, 170, 118), lit=False)
        build_glassworks(b, side, kinds)
    deep, high = FOUNDRY_ROOF
    b.band("bench", offset(FOUNDRY, -0.05), offset(FOUNDRY, deep), LEFT_TOP + 0.02, LEFT_TOP + 0.02, 3.0, (255, 214, 172), lit=False)
    back = offset(FOUNDRY, deep)
    b.strip("glass_shelf", back, LEFT_TOP, high, 6.8, lit=False, color=(255, 250, 240))
    b.strip("rail", offset(FOUNDRY, deep - 0.1), high - 0.3, high + 0.06, 1.4, wrap=(1, 0), color=(230, 214, 190))
    b.strip("bricks", back[::-1], 0, high, 5.0, dark=(0.6, 0.9))
    ledge(b, "paving", FOUNDRY)
    gable(b, "bricks", FOUNDRY_LINE, FOUNDRY_LINE.length, (deep, high), LEFT_TOP + END_WALL)
    gable(b, "bricks", FOUNDRY_ALLEY, 0, (deep, LEFT_TOP), LEFT_TOP)


# Paint and glass: strong colors, and only on small things.
RED, TEAL, YELLOW, BLUE, GREEN, ORANGE, PLUM = (222, 58, 42), (44, 168, 158), (250, 190, 40), (58, 118, 206), (104, 176, 60), (244, 124, 36), (160, 82, 178)
PAINTS = (RED, TEAL, YELLOW, BLUE, GREEN, ORANGE, PLUM)


def build_glassworks(b, side, kinds):
    """The upper floor of the foundry: under every chimney a furnace, and between them benches full of glass."""
    w, y = side.length / len(kinds), LEFT_TOP + 0.02
    for k, kind in enumerate(kinds):
        m = (k + 0.5) * w
        if kind == "F":
            # The furnace, with the shape of the ones below, and its chimney.
            front = CHIMNEY_DEPTH - 0.8
            b.box("bricks", side.at(m, CHIMNEY_DEPTH + 0.05, y + 1.75), (2.9, 0.3, 1.8), side.yaw, 3.6, (255, 226, 200))
            face(b, "furnace_front", side, m - 1.95, m + 1.95, y, y + 1.8, front, wrap=(0, 0), dark=(0.94, 1.08))
            face(b, "fire_bed", side, m - 1.3, m + 1.3, y, y + 1.75, front + 0.35, lit=False, wrap=(0, 0), color=(255, 255, 255))
            for s0, way in ((m - 1.95, -1), (m + 1.95, 1)):
                b.quad("bricks", side.at(s0, front, y), side.at(s0, front + 1.6, y), side.at(s0, front + 1.6, y + 1.8), side.at(s0, front, y + 1.8), (0, 0, 0.45, 0.5), (214, 180, 150),
                       normal=(side.along[0] * way, 0, side.along[1] * way))
            b.box("bricks", side.at(m, CHIMNEY_DEPTH, y + 1.95), (1.9, CHIMNEY_TOP - 0.5 - y - 1.95, 1.6), side.yaw, 3.6, WARM, dark=(0.84, 1.02))
            b.box("paving", side.at(m, CHIMNEY_DEPTH, CHIMNEY_TOP - 0.5), (2.3, 0.3, 2.0), side.yaw, 4.0, (255, 226, 194))
            b.lathe("iron", side.at(m, CHIMNEY_DEPTH, CHIMNEY_TOP - 0.2), [(0.62, 0), (0.5, 0.55), (0.62, 0.65)], 8, color=(255, 214, 190))
            b.disc("lamp", side.at(m, CHIMNEY_DEPTH, CHIMNEY_TOP + 0.36), 0.52, sides=8, color=(300, 170, 80), lit=False)
            continue
        # Benches against the wall with big vases, and crates with finished glass at the front.
        for x, size, tone in ((-2.1, 1.5, TEAL), (-1.3, 1.1, YELLOW), (1.2, 1.25, PLUM), (2.0, 1.6, BLUE)):
            b.box("lumber_post", side.at(m + x, 2.9, y), (0.85, 0.7, 0.8), side.yaw, 1.6, (226, 180, 130), back=False)
            vase(b, side.at(m + x, 2.9, y + 0.7), size, tone)
        for x, tone, other in ((-2.5, ORANGE, GREEN), (2.45, BLUE, RED)):
            b.box("lumber_post", side.at(m + x, 0.55, y), (1.0, 0.45, 0.6), side.yaw + 0.08 * x, 1.2, WARM)
            vase(b, side.at(m + x - 0.22, 0.55, y + 0.4), 0.9, tone), vase(b, side.at(m + x + 0.24, 0.55, y + 0.4), 0.75, other)


def vase(b, p, size, tone):
    profile = [(0.16 * size, 0), (0.27 * size, 0.3 * size), (0.1 * size, 0.62 * size), (0.17 * size, 0.8 * size)]
    if size < 1:
        profile = [profile[0], profile[1], (0.08 * size, 0.8 * size)]
    b.lathe("chalk_white", p, profile, 5, color=np.minimum(330, np.array(tone) * 1.25), lit=False)


def cabinet(b, side, s, depth, y, size, tone):
    """A chest of drawers on wheels, in the color of its owner."""
    w, h, d = size
    b.box("chalk_white", side.at(s, depth, y), (w, h, d), side.yaw, 2.0, np.array(tone) * 0.86, dark=(0.75, 1.05), back=False)
    face(b, "drawers", side, s - w / 2, s + w / 2, y, y + h, depth - d / 2 - 0.02, lit=False, wrap=(0, 0), color=tone)


def paint_can(b, p, tone, size=1.0):
    b.lathe("chalk_white", p, [(0.205 * size, 0), (0.205 * size, 0.35 * size)], 5, color=np.array(tone) * 1.08)
    b.disc("bright_iron", (p[0], p[1] + 0.35 * size, p[2]), 0.205 * size, sides=5)


def anvil(b, side, p):
    """p: the middle of its top, with a hot bar on it."""
    x, y, z = p
    b.box("dark_wood", (x, y - 1.0, z), (0.62, 0.55, 0.55), side.yaw, 1.5, (255, 220, 180))
    b.box("iron", (x, y - 0.45, z), (0.4, 0.2, 0.34), side.yaw, 1.0, (250, 250, 260))
    b.box("bright_iron", (x, y - 0.26, z), (1.0, 0.26, 0.42), side.yaw, 1.0, (216, 220, 232))
    b.box("chalk_white", (x, y, z), (0.7, 0.09, 0.14), side.yaw + 0.3, 1.0, (330, 150, 50), dark=(1, 1), lit=False)


def gable(b, tex, side, s, roof, top, color=WARM, tile=4.0):
    """The end of a shop, from both sides."""
    deep, high = roof
    b.quad(tex, side.at(s, 0, 0), side.at(s, deep, 0), side.at(s, deep, high), side.at(s, 0, top), (0, 0, deep / tile, high / tile), color, both_sides=True)


def build_toolshed(b):
    rng = random.Random(5)
    for path, sill, head, top, roof in ((TOOLSHED, SHED_SILL, SHED_HEAD, LUMBER_TOP, SHED_ROOF), (LOW_TOOLSHED, LOW_SILL, LOW_HEAD, LEFT_TOP, LOW_ROOF)):
        low = path is LOW_TOOLSHED
        b.strip("seat", path, 0, sill, 2.7, dark=(0.78, 1.04), color=WARM)
        b.strip("rail", offset(path, -0.04), 0, 0.24, 1.0, wrap=(1, 0), color=(214, 206, 200))  # iron along the boards
        deep = SHED_DEEP if not low else 2.6
        back = offset(path, deep)
        floor = sill - 0.35 if not low else 0.0
        b.strip("pegboard" if low else "paint_wall", back, floor, head + 0.35, 2 * (head + 0.35 - floor), lit=False, color=INSIDE)
        b.band("bench", path, back, sill, floor if low else sill - 0.02, 3.0, (236, 204, 168), lit=False)
        b.strip("post", offset(path, -0.1), sill - 0.18, sill + 0.02, 3.0, uv_v=(0, 0.2), color=(255, 226, 184))  # the counter's edge
        b.band("post", offset(path, -0.1), offset(path, 0.5), sill + 0.02, sill + 0.02, 2.0, (255, 226, 184))
        b.strip("dark_wood", path, head, top, 3.0, dark=(0.8, 1.0), color=(255, 230, 200))
        b.band("dark_wood", path, back, head, head + 0.3, 3.0, color=(150, 122, 96), lit=False, under=True)
        if low:
            b.band("bench", offset(path, -0.05), offset(path, roof[0]), top + 0.02, top + 0.02, 3.0, (250, 216, 176), lit=False)
            b.strip("rail", offset(path, roof[0] - 0.1), roof[1] - 0.3, roof[1] + 0.06, 1.4, wrap=(1, 0), color=(230, 214, 190))
        else:
            b.band("roof_iron", offset(path, -0.3), offset(path, roof[0]), top + 0.02, roof[1], 3.2, WARM)
        b.strip("siding", offset(path, roof[0])[::-1], 0, roof[1], 5.0, dark=(0.6, 0.9))
        ledge(b, "post", path) if low else rail(b, path, top, 0.36)
    gable(b, "siding", SHED_CENTER, SHED_CENTER.length, SHED_ROOF, LUMBER_TOP)
    gable(b, "siding", SHED_ALLEY, 0, SHED_ROOF, LUMBER_TOP)
    for side, count in SHED_COLUMNS:
        low = side is SHED_LEFT
        sill, head, top = (LOW_SILL, LOW_HEAD, LEFT_TOP) if low else (SHED_SILL, SHED_HEAD, LUMBER_TOP)
        w = side.length / count
        build_benches(b, side, count, low)
        for k in range(count + 1):
            post(b, "lumber_post", side, min(max(k * w, 0.2), side.length - 0.2), 0, top - 0.02, 0.42, -0.09, 0.4)
        for k in range(count):
            m = (k + 0.5) * w
            if not low:
                # Braces under the roof, and a lamp over the bench.
                for s in (-1, 1):
                    b.beam("lumber_post", side.at(m + s * (w / 2 - 0.2), 0.12, head - 1.1), side.at(m + s * (w / 2 - 1.3), 0.12, head + 0.05), 0.2, color=WARM)
                b.beam("iron", side.at(m, 1.2, head + 0.1), side.at(m, 1.2, head - 0.3), 0.05)
                b.lathe("chalk_white", side.at(m, 1.2, head - 0.6), [(0.46, 0), (0.1, 0.34)], 8, color=PAINTS[(2 * k + 1 + (side is SHED_ALLEY)) % 4])
                b.disc("lamp", side.at(m, 1.2, head - 0.59), 0.4, (0, -1, 0), 8, color=(330, 300, 220), lit=False)
            # What lies on the counter.
            for x in () if low else (rng.uniform(-3.1, -2.5), rng.uniform(2.2, 3.1)):
                h = 0.62
                p = side.at(m + x, 0.45, sill)
                if rng.randrange(2):
                    b.box("chalk_white", p, (1.1 * h / 0.62, h * 0.72, 0.5), side.yaw + rng.uniform(-0.2, 0.2), 1.0, rng.choice(PAINTS[:4]))
                    b.beam("bright_iron", side.at(m + x - 0.25, 0.45, sill + h * 0.86), side.at(m + x + 0.25, 0.45, sill + h * 0.86), 0.08)
                else:
                    for dx in (-0.25, 0.25):
                        paint_can(b, side.at(m + x + dx, 0.45, sill), rng.choice(PAINTS), h * 1.6)
    for side, s in tapes():
        w, h = (1.75, 1.12) if side is SHED_LEFT else (2.75, 1.76)
        y = TAPE_HEIGHT - 0.35 * h
        b.box("chalk_white", side.at(s, 0.1, y), (w * 0.94, h * 0.97, 0.5), side.yaw, 2.0, (236, 176, 40), dark=(0.7, 1.0))
        face(b, "tape_case", side, s - w / 2, s + w / 2, y, y + h, -0.17, lit=False, wrap=(0, 0), color=(255, 248, 236))


def build_benches(b, side, count, low):
    """What fills the rooms of the toolshed: every column has its own wall and its own machine."""
    w = side.length / count
    floor, high, deep = (LEFT_TOP + 0.02, LOW_ROOF[1], LOW_ROOF[0]) if low else (SHED_SILL - 0.35, SHED_HEAD + 0.3, SHED_DEEP)
    for k in range(count):
        s0, m = k * w, (k + 0.5) * w
        n = k + (side is SHED_ALLEY) + 2 * low
        face(b, ("paint_wall", "pegboard")[n % 2], side, s0, s0 + w, floor, high, deep - 0.02, (0, 0, w / 2 / (high - floor), 1), (255, 246, 226), lit=False)
        post(b, "lumber_post", side, max(s0, 0.2), floor, high, 0.3, deep - 0.4, tile=2.0, color=(236, 204, 164))
        # Chests in the back, as tall as a Bro.
        for x, tone, size in ((-2.7, PAINTS[(3 * n) % 4], (1.5, 1.75, 0.8)), (2.75, PAINTS[(3 * n + 2) % 4], (1.2, 1.3, 0.8))):
            cabinet(b, side, m + x, deep - 0.75, floor, size, tone)
            paint_can(b, side.at(m + x + (0.25 if x > 0 else -0.3), deep - 0.75, floor + size[1]), PAINTS[(n + 4) % 7], 1.5)
        if n % 2 == 0:  # a grindstone in its frame
            p = side.at(m + 1.35, deep - 1.5, floor + 1.25)
            axis = (side.along[0], 0, side.along[1])
            turn = math.radians(50)
            axis = (axis[0] * math.cos(turn) + side.out[0] * math.sin(turn), 0, axis[2] * math.cos(turn) + side.out[1] * math.sin(turn))
            b.lathe("paving", np.array(p) - 0.16 * np.array(axis), [(0.72, 0), (0.72, 0.32)], 9, axis=axis, color=(236, 226, 214), cap="paving")
            b.box("chalk_white", (p[0], floor, p[2]), (1.0, 0.8, 0.8), side.yaw, 1.0, TEAL)
        else:  # a stack of new boards, and a barrel
            for h in range(3):
                b.box("lumber_post", side.at(m + 1.2 + 0.08 * h, deep - 1.3, floor + 0.26 * h), (1.9, 0.24, 0.9), side.yaw + 0.05 * (h - 1), 1.5, (255, 226 - 12 * h, 176))
            b.lathe("chalk_white", side.at(m - 1.3, deep - 0.8, floor), [(0.42, 0), (0.5, 0.5), (0.42, 1.05)], 6, color=BLUE)
            b.disc("iron", side.at(m - 1.3, deep - 0.8, floor + 1.04), 0.42, sides=6)
    if low:
        for k in range(count):  # the poles of a roof that was never there
            post(b, "lumber_post", side, max(k * w, 0.2), LEFT_TOP, LOW_ROOF[1] + 0.3, 0.3, 0.25, color=WARM)


def build_woodshop(b):
    rng = random.Random(12)
    end = ALLEY.length * SIGN_COLUMN
    # What is dark behind the sheets, so that their gaps show.
    b.band("tread_plate", WOODSHOP, offset(WOODSHOP, 0.85), -0.03, -0.03, 5.0, (150, 132, 118), lit=False)
    b.strip("dark_wood", offset(WOODSHOP, 0.82), -0.05, PANEL_TOP, 3.0, color=(120, 96, 78), lit=False)
    for n, (side, s0, s1, kind, d0, d1) in enumerate(panels()):
        gap = STUD / 2 - 0.02
        if kind == "tarp":
            # It hangs from over the roof's edge down to the ground, with a few folds.
            folds = 6
            width = (s1 - s0 + 0.5) / folds
            for k in range(folds):
                a = s0 - 0.25 + width * k
                depth = [(0.02, -0.13)[(k + e) % 2] for e in (0, 1)]
                face(b, "tarp", side, a, a + width, (0.12, 0.12) if k % 3 else (0.02, 0.16), BRICK_TOP + 0.05, depth, (1 - (k + 1) / folds, 0, 1 - k / folds, 1), WARM, (0.8, 1.05))
            shelf(b, "tarp", side, s0 - 0.25, s1 + 0.25, BRICK_TOP + 0.08, WOOD_ROOF[1] - 0.4, -0.13, WOOD_ROOF[0] - 1.0, 3.0, WARM)
            continue
        tone = {"thin": (255, 240, 206), "normal": (250, 222, 180), "thick": (222, 190, 150)}[kind]
        u = 0.5 * (n % 2)
        turn = rng.choice((-1, 1)) * rng.uniform(0.05, 0.16)
        face(b, "plywood", side, s0 + gap, s1 - gap, rng.uniform(0.02, 0.1), PANEL_TOP - rng.uniform(-0.05, 0.35), (d0, d1), (u, 0, u + 0.5, 1), tone, (0.86, 1.06), wrap=(1, 0), twist=turn)
    face(b, "plywood", ALLEY, end, ALLEY.length, 0, PANEL_TOP, 0.0, (0, 0, 0.6, 1), (240, 214, 176), (0.86, 1.05))
    face(b, "plywood", ALLEY, end, ALLEY.length, PANEL_TOP, BRICK_TOP - 0.3, 0.0, (0.5, 0, 1.1, 1), (250, 226, 186), (0.95, 1.05))

    b.band("bench", WOODSHOP, offset(WOODSHOP, WOOD_ROOF[0]), PANEL_TOP, PANEL_TOP, 3.0, (250, 218, 178), lit=False)
    b.strip("lumber_post", offset(WOODSHOP, -0.02), PANEL_TOP - 0.02, PANEL_TOP + 0.2, 2.4, uv_v=(0, 0.25), color=(255, 232, 192))
    for side, count, last in ((LINE, len(PANELS_LINE), LINE.length), (ALLEY, len(PANELS_ALLEY), end)):
        w = last / count
        for k in range(count + 1):
            s = min(max(k * w, 0.12), side.length - 0.12)
            post(b, "lumber_post", side, s, 0, BRICK_TOP - 0.02, STUD, -0.03, 0.3, 1.6, (255, 236, 200))
            if k < count and not (side is LINE and PANELS_LINE[k][0] == "tarp"):
                m = s + w / 2
                post(b, "lumber_post", side, m, PANEL_TOP, BRICK_TOP, 0.14, 0.05, 0.2, 1.6, (248, 222, 182))
                if (k + (side is ALLEY)) % 3 == 0:  # a brace across
                    b.beam("lumber_post", side.at(s + 0.1, 0.14, PANEL_TOP + 0.3), side.at(s + w - 0.1, 0.14, BRICK_TOP - 0.5), 0.15, color=(255, 230, 190))
        # The rafters, of which only some have sheets on them.
        for k in range(2 * count + 1):
            s = k * w / 2
            b.beam("lumber_post", side.at(s, -0.45, BRICK_TOP - 0.12), side.at(s, WOOD_ROOF[0], WOOD_ROOF[1] - 0.1), 0.14, 0.24, color=(255, 232, 194))
        for k in range(count):
            tarp = side is LINE and PANELS_LINE[k][0] == "tarp"
            if not tarp and k % 3 != 1:
                lift = rng.uniform(0.02, 0.1)
                shelf(b, "plywood", side, k * w + rng.uniform(-0.1, 0.25), (k + 1) * w - rng.uniform(-0.1, 0.3), BRICK_TOP + 0.12 + lift, WOOD_ROOF[1] + 0.1 - (0.7 if k % 2 else 0), -0.1, WOOD_ROOF[0] - (1.3 if k % 2 else 0), w * 2,
                      (250, 224, 184))
            if not tarp and k % 2 == 0:  # sheets at the back, some of them not yet nailed on
                face(b, "plywood", side, k * w + 0.1, (k + 1) * w - 0.2, PANEL_TOP, BRICK_TOP - rng.uniform(0.1, 0.9), WOOD_ROOF[0] - 0.2, (0.5 * (k % 4 // 2), 0, 0.5 + 0.5 * (k % 4 // 2), 1), (196, 160, 122), twist=rng.uniform(-0.25, 0.25))
        for y in (BRICK_TOP - 0.15, 5.4):
            b.beam("lumber_post", side.at(0, WOOD_ROOF[0] - 0.1, y), side.at(side.length, WOOD_ROOF[0] - 0.1, y), 0.18, color=(220, 188, 150))
        b.beam("lumber_post", side.at(0, WOOD_ROOF[0], WOOD_ROOF[1]), side.at(side.length, WOOD_ROOF[0], WOOD_ROOF[1]), 0.24, color=(250, 224, 186))
    b.strip("dark_wood", offset(WOODSHOP, WOOD_ROOF[0])[::-1], 1.2, PANEL_TOP, 4.0, dark=(0.6, 0.9), color=WARM)
    rail(b, WOODSHOP, BRICK_TOP, 0.3)
    b.quad("plywood", LINE.at(0, 0, 0), LINE.at(0, WOOD_ROOF[0], 0), LINE.at(0, WOOD_ROOF[0], PANEL_TOP), LINE.at(0, 0, PANEL_TOP), (0, 0, 0.6, 1), WARM, both_sides=True)
    # Sawhorses with a plank on them, and cones.
    for side, s in ((LINE, 4.4), (LINE, 18.6), (ALLEY, 4.6)):
        for x in (-0.75, 0.75):
            for foot in (-0.34, 0.34):
                b.beam("lumber_post", side.at(s + x, 1.35 + foot, PANEL_TOP), side.at(s + x, 1.35, PANEL_TOP + 0.95), 0.1, color=(255, 206, 140))
        b.box("lumber_post", side.at(s, 1.35, PANEL_TOP + 0.95), (2.3, 0.12, 0.4), side.yaw + 0.06, 1.5, WARM)
    for side, s, depth in ((LINE, 1.7, 0.75), (LINE, 13.2, 0.7), (LINE, 21.0, 0.8), (ALLEY, 2.2, 0.75), (ALLEY, 7.6, 0.8)):
        cone(b, side.at(s, depth, PANEL_TOP + 0.02))


def cone(b, p, size=1.0):
    b.box("chalk_white", p, (0.62 * size, 0.06, 0.62 * size), 0.4, 1.0, (232, 96, 36))
    for r0, y0, r1, y1, color in ((0.24, 0.06, 0.17, 0.32, (244, 104, 40)), (0.17, 0.32, 0.12, 0.5, (255, 250, 240)), (0.12, 0.5, 0.04, 0.8, (244, 104, 40))):
        b.lathe("chalk_white", p, [(r0 * size, y0 * size), (r1 * size, y1 * size)], 7, color=color)


# The Bros at work.
BRO_SIZE = 1.5  # of the grandpa's shapes, times the size on the field
BROS = {"green": "hammer", "red": "pipe", "blue": "hammer"}  # and what they hold
THROWING_ARM = (17, 18, 19, 20, 37)
HOLDING_ARM = (23, 24, 25)
SHOULDER = np.array((0.22, -1.17, 0.0))  # in the model, y down
STRIKE_REACH, STRIKE_HEIGHT = 1.25, 1.0  # where the hammers hit, from the middle of the soles
PAPER = (246, 238, 226)


def bro_places():
    """Where they stand: under their feet. Of each color, the first looks to the right as seen from home plate, the next to the
    left, and so on."""
    def bay(side, count, k, shift):
        return (k + 0.5) * side.length / count + shift
    upper = LEFT_TOP + 0.02
    return {
        "green": [SHED_ALLEY.at(bay(SHED_ALLEY, 2, 0, 0.4), 2.0, SHED_SILL - 0.33), SHED_CENTER.at(bay(SHED_CENTER, 4, 0, -0.3), 2.0, SHED_SILL - 0.33),
                  SHED_CENTER.at(bay(SHED_CENTER, 4, 2, -0.5), 2.0, SHED_SILL - 0.33), SHED_LEFT.at(bay(SHED_LEFT, 4, 0, -0.4), 1.9, upper),
                  SHED_LEFT.at(bay(SHED_LEFT, 4, 2, 0.3), 1.9, upper),
                  SHED_CENTER.at(bay(SHED_CENTER, 4, 1, 0.5), 2.2, SHED_SILL - 0.33), SHED_CENTER.at(bay(SHED_CENTER, 4, 3, -0.2), 2.2, SHED_SILL - 0.33)],
        "red": [FOUNDRY_ALLEY.at(bay(FOUNDRY_ALLEY, 5, 1, 0.0), 1.6, upper), FOUNDRY_ALLEY.at(bay(FOUNDRY_ALLEY, 5, 3, 0.2), 1.6, upper),
                FOUNDRY_LINE.at(bay(FOUNDRY_LINE, 3, 0, 0.0), 1.6, upper), FOUNDRY_LINE.at(bay(FOUNDRY_LINE, 3, 2, 0.0), 1.6, upper)],
        "blue": [LINE.at(6.3, 1.4, PANEL_TOP), LINE.at(16.6, 1.4, PANEL_TOP), ALLEY.at(6.4, 1.4, PANEL_TOP)],
    }


def build_anvils(b):
    """One beside every green Bro, where the hammer comes down."""
    for k, (x, y, z) in enumerate(bro_places()["green"]):
        reach = STRIKE_REACH * (-1) ** k / math.hypot(x, z)
        side = SHED_LEFT if x < 0 else SHED_ALLEY if x > 32.9 else SHED_CENTER
        anvil(b, side, (x + z * reach, y + STRIKE_HEIGHT, z - x * reach))


def hammer_shapes(b, center, size, handle="post", head="bright_iron"):
    """A hammer that stands upright, with its handle's middle at center."""
    c = np.array(center, float)
    b.lathe(handle, c - (0, 0.5 * size, 0), [(0.075 * size, 0), (0.075 * size, size)], 5)
    b.lathe(head, c + (0.0, 0.52 * size, 0.36 * size), [(0.2 * size, 0), (0.2 * size, 0.72 * size)], 8, axis=(0, 0, -1), cap=head)
    b.disc(head, c + (0.0, 0.52 * size, 0.36 * size), 0.2 * size, (0, 0, 1), 8)


def build_bros(b, bro):
    """The Bros in the shops are cards of paper that look to the left, and what they hold is another card with a hand on it. The
    game moves both. Returns a function that adds an arm of the 3D Bro to a part, stretched up, for the statue."""
    for name, tool in BROS.items():
        for part, (left, low, right, high) in ((name, body_card()), (tool, tool_card(tool))):
            whose = f"bro_{name}" + ("" if part == name else "_hand")
            extra = {"like": "bro_green_hand"} if whose == "bro_blue_hand" else {}
            turned = [(x, y, z, 1.0, math.atan2(x, z)) for x, y, z in bro_places()[name]]
            b.part(whose, origin=(0, 0, 0), copies=turned, **extra)
            if not extra:
                b.quad(f"paper_{part}", (left, low, 0), (right, low, 0), (right, high, 0), (left, high, 0), (0, 0, 1, 1), PAPER, lit=False, wrap=(0, 0), both_sides=True)
    points, normals, joints = bro.pose({THROWING_ARM[0]: turn_to((1, 0, 0), (0, -1, 0)), HOLDING_ARM[0]: turn_to((-1, 0, 0), (-0.75, 0.6, -0.4))})
    share = bro.share(THROWING_ARM)

    def shapes(arm, origin, names, size):
        for (texture, wrap_s, wrap_t), corners, uvs in bro.triangles:
            if (max(share[k] for k in corners) > 0.4) != arm:
                continue
            places = [(points[k] - origin) * size * (1, -1, 1) for k in corners]
            colors = [np.round(min(1.14, max(b.light(normals[k] * (1, -1, 1)))) * 32) / 32 * np.full(3, 240.0) for k in corners]
            b.triangle(names.get(f"bro{texture}", f"bro{texture}"), places, uvs, colors, (wrap_s, wrap_t), np.cross(places[1] - places[0], places[2] - places[0]))
    return lambda names, size, arm=True: shapes(arm, SHOULDER if arm else np.zeros(3), names, BRO_SIZE * size)


HIDDEN = -30.0


def build_moving(b):
    """What the hazards show: two tapes that look toward x with their hook at 0, the glow in a furnace, and the hot ball."""
    b.part("tape", origin=(0, 0, 0), copies=[(0, HIDDEN, 0)] * 2)
    n, y = TAPE_LENGTH, 0.0
    # Bent like a real one, so that it stays straight.
    for side in (-1, 1):
        b.quad("tape_strip", (-n, y, 0), (-0.05, y, 0), (-0.05, y + 0.05, side * 0.17), (-n, y + 0.05, side * 0.17), (0, 0.5, n / 1.6, 0.5 + side * 0.5), (255, 250, 230),
               lit=False, wrap=(1, 0), both_sides=True)
    b.box("bright_iron", (0.0, -0.16, 0), (0.07, 0.36, 0.42), 0, 1.0, (270, 270, 270))
    b.box("bright_iron", (-0.09, -0.16, 0), (0.22, 0.05, 0.42), 0, 1.0, (270, 270, 270))
    b.box("chalk_white", (0.0, 0.2, 0), (0.09, 0.07, 0.44), 0, 1.0, (232, 60, 40))
    b.part("swirl", origin=(0, 0, 0), copies=[(0, HIDDEN, 0)])
    f = 1.35
    b.quad("swirl", (f, -f, 0), (-f, -f, 0), (-f, f, 0), (f, f, 0), lit=False, wrap=(0, 0), normal=(0, 0, -1), both_sides=True)
    b.part("hot_ball", origin=(0, 0, 0), copies=[(0, HIDDEN, 0)])
    for turn in (0, math.pi / 2):
        x, z = 0.34 * math.cos(turn), 0.34 * math.sin(turn)
        b.quad("flame", (-x, 0, -z), (x, 0, z), (x, 1.05, z), (-x, 1.05, -z), (0.01, 0, 0.99, 1), lit=False, wrap=(0, 0), both_sides=True)


def chimney_tops():
    return [side.at(s, CHIMNEY_DEPTH, CHIMNEY_TOP + 0.2) for side, s in furnaces()]


# What the ball and the fielders touch.

def panel_ground():
    """The track goes on under the sheets of the woodshop, as deep as they stand back."""
    end, back = ALLEY.length * SIGN_COLUMN, offset(WOODSHOP, PANEL_ROOM)
    return Polygon([LINE.at(0), LINE.at(LINE.length), ALLEY.at(end), ALLEY.at(end, PANEL_ROOM), back[1], back[0]])


def build_collision(c):
    up, down = (0, 1.0, 0), (0, -1.0, 0)

    def upright(side, s0, s1, y0, y1, d0=0.0, d1=None, kind=WALL):
        d1 = d0 if d1 is None else d1
        way = side.out * (s1 - s0) + side.along * (d1 - d0)
        c.quad(side.at(s0, d0, y0), side.at(s1, d1, y0), side.at(s1, d1, y1), side.at(s0, d0, y1), kind, (way[0], 0, way[1]))

    def across(side, s, way, low, high, d0, d1, kind=WALL):
        """A wall that stands square to the front. low and high: at d0 and at d1. way: 1 looks along the wall."""
        n = side.along * way
        c.quad(side.at(s, d0, low[0]), side.at(s, d1, low[1]), side.at(s, d1, high[1]), side.at(s, d0, high[0]), kind, (n[0], 0, n[1]))

    def flat(side, s0, s1, y0, y1, d0, d1, way, kind=WALL):
        c.quad(side.at(s0, d0, y0), side.at(s1, d0, y0), side.at(s1, d1, y1), side.at(s0, d1, y1), kind, way)

    for side, kinds in FOUNDRY_COLUMNS:
        w = side.length / len(kinds)
        for k, kind in enumerate(kinds):
            s0, s1 = k * w, (k + 1) * w
            # A ball goes into a furnace's mouth before it touches this, and the bays have glass.
            upright(side, s0, s1, 0, LEFT_TOP)
    for side, _ in SHED_COLUMNS:  # with glass, too
        upright(side, 0, side.length, 0, LEFT_TOP if side is SHED_LEFT else LUMBER_TOP)
    joints = {}
    for side, s0, s1, kind, d0, d1 in panels():
        a, e = s0 + STUD / 2, s1 - STUD / 2
        joints.setdefault(id(side), (side, []))[1].extend((s0, s1))
        upright(side, a, e, 0, PANEL_TOP, d0, d1)
        flat(side, a, e, PANEL_TOP, PANEL_TOP, 0, PANEL_ROOM, down)
        # The edges of the studs.
        for s, way, d in ((a, 1, d0), (e, -1, d1)):
            if d > 0.01:
                across(side, s, way, (0, 0), (PANEL_TOP, PANEL_TOP), 0, d)
        upright(side, a, e, PANEL_TOP, BRICK_TOP)
    for side, places in joints.values():
        for s in sorted({round(v, 6) for v in places}):
            upright(side, max(0, s - STUD / 2), min(side.length, s + STUD / 2), 0, BRICK_TOP)
    end = ALLEY.length * SIGN_COLUMN
    upright(ALLEY, end + STUD / 2, ALLEY.length, 0, BRICK_TOP)

    # All that is over the line is out of the park.
    for path, top, (deep, high) in ((WOODSHOP, BRICK_TOP, WOOD_ROOF), (TOOLSHED, LUMBER_TOP, SHED_ROOF)):
        back = offset(path, deep)
        for a, e, d, f in zip(path, path[1:], back, back[1:]):
            side = Side(a, e)
            upright(side, 0, side.length, top, top + 0.02, kind=STRUCTURE)
            c.quad((a[0], top + 0.02, a[1]), (e[0], top + 0.02, e[1]), (f[0], high, f[1]), (d[0], high, d[1]), STRUCTURE, up)
            c.quad((d[0], 0, d[1]), (f[0], 0, f[1]), (f[0], high, f[1]), (d[0], high, d[1]), STRUCTURE, (-side.out[0], 0, -side.out[1]))
    # The upper floors in left field are in play up to the top of their back walls. They lean to the field, for the balls that the
    # game doesn't roll into a furnace.
    for path, (deep, high) in ((LOW_TOOLSHED, LOW_ROOF), (FOUNDRY, FOUNDRY_ROOF)):
        back, behind = offset(path, deep), offset(path, deep + 0.6)
        for a, e, d, f, g, h in zip(path, path[1:], back, back[1:], behind, behind[1:]):
            out = Side(a, e).out
            c.quad((a[0], LEFT_TOP + 0.02, a[1]), (e[0], LEFT_TOP + 0.02, e[1]), (f[0], LEFT_TOP + FLOOR_RISE, f[1]), (d[0], LEFT_TOP + FLOOR_RISE, d[1]), WALL, up)
            for low, top, kind in ((LEFT_TOP, high, WALL), (high, high + 0.35, STRUCTURE)):
                c.quad((d[0], low, d[1]), (f[0], low, f[1]), (f[0], top, f[1]), (d[0], top, d[1]), kind, (out[0], 0, out[1]))
            c.quad((d[0], high + 0.35, d[1]), (f[0], high + 0.35, f[1]), (h[0], high + 0.35, h[1]), (g[0], high + 0.35, g[1]), STRUCTURE, up)
            c.quad((g[0], 0, g[1]), (h[0], 0, h[1]), (h[0], high + 0.35, h[1]), (g[0], high + 0.35, g[1]), STRUCTURE, (-out[0], 0, -out[1]))
    deep, high = FOUNDRY_ROOF
    across(FOUNDRY_LINE, FOUNDRY_LINE.length, -1, (LEFT_TOP, LEFT_TOP), (LEFT_TOP + END_WALL, high), 0, deep)
    across(SHED_CENTER, SHED_CENTER.length, 1, (LEFT_TOP, LEFT_TOP), (LOW_ROOF[1], LOW_ROOF[1]), 0, LOW_ROOF[0])
    # Where a tall shop ends beside a lower one, and the outer ends.
    for side, s, way, low, (deep, high), top in ((ALLEY, ALLEY.length, 1, LUMBER_TOP, WOOD_ROOF, BRICK_TOP), (SHED_CENTER, SHED_CENTER.length, 1, LOW_ROOF[1], SHED_ROOF, LUMBER_TOP),
                                                 (LINE, 0.0, -1, 0.0, WOOD_ROOF, BRICK_TOP), (FOUNDRY_LINE, FOUNDRY_LINE.length, 1, 0.0, FOUNDRY_ROOF, LEFT_TOP + END_WALL)):
        across(side, s, way, (low, low), (top, high), 0, deep, STRUCTURE)
    for side, s in furnaces():
        x, d = 0.95, 0.8
        for low, top, kind in ((2.46, FOUNDRY_ROOF[1], WALL), (FOUNDRY_ROOF[1], CHIMNEY_TOP, STRUCTURE)):
            for s0, s1, depth, way in ((s - x, s + x, CHIMNEY_DEPTH - d, 1), (s - x, s + x, CHIMNEY_DEPTH + d, -1)):
                n = side.out * way
                c.quad(side.at(s0, depth, low), side.at(s1, depth, low), side.at(s1, depth, top), side.at(s0, depth, top), kind, (n[0], 0, n[1]))
            for e, way in ((s - x, -1), (s + x, 1)):
                across(side, e, way, (low, low), (top, top), CHIMNEY_DEPTH - d, CHIMNEY_DEPTH + d, kind)
        flat(side, s - x, s + x, CHIMNEY_TOP, CHIMNEY_TOP, CHIMNEY_DEPTH - d, CHIMNEY_DEPTH + d, up, STRUCTURE)


if __name__ == "__main__":  # the numbers for the game's code
    for p in WOODSHOP + TOOLSHED[1:] + LOW_TOOLSHED[1:] + FOUNDRY[1:]:
        print("{ %.4ff, %.4ff }," % p)
    for name, places in (("furnaces", furnaces()), ("tapes", tapes())):
        print(name, [(SIDES.index(side), round(s, 4)) for side, s in places])
    for side, s0, s1, kind, *_ in panels():
        print(SIDES.index(side), round(s1 - s0, 4), kind)
