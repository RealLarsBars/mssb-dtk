"""The Dry Bones Boneyard: Citizens Bank Park's walls at 85% of their distance, in a canyon where something very large lies half
buried around the outfield. Its ribs are the wall in right field, and its skull looks over the Angle with the board in its jaws."""

import math
import os
import random

import numpy as np
import shapely
from PIL import Image
from scipy.ndimage import binary_closing, binary_fill_holes, binary_opening, label
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

import paper_fans
from boneyard_textures import SCOREBOARD, own_textures
from mesh import Builder, offset, resample
from pinthouse import soften
from pinthouse_textures import DIGIT_HEIGHT, grass_edge
from stadium_file import CI8, CMPR, DIRT, FOUL as FOUL_SIDE, FOUL_LINE, GRASS, STRUCTURE, UNCLIMBABLE, WALL, Collision

FT = 0.3048 * 0.85  # one foot of the real park along the ground. Heights are the real ones.


def feet(angle, distance):
    """A spot of the real park: degrees from the line to center field, to the right, and feet from home plate."""
    t = math.radians(angle)
    return (distance * FT * math.sin(t), distance * FT * math.cos(t))


def high(ft, inches=0):
    return (ft + inches / 12) * 0.3048


# The outfield wall of Citizens Bank Park, from the right field pole to the left field pole. The club gives 330, 369, 401, then
# 409, 387 and 385 for the Angle, 374 and 329, and the heights. What is between them follows the outline in the pybaseball package.
# Which end of the Angle is 19 feet high isn't written down there; it is the deep one here.
RIGHT = [feet(*m) for m in ((45, 330), (39.2, 326), (34.4, 329), (29.8, 336), (25.3, 345), (21.1, 356), (17.2, 369), (13.5, 383), (10.2, 398))]
CENTER = [RIGHT[-1], feet(0, 401), feet(-6.1, 409)]
ANGLE = [CENTER[-1], feet(-10.8, 387), feet(-15.0, 385)]
STACK_COUNT = 6
_left = LineString([feet(*m) for m in ((-17.0, 374), (-20.8, 361), (-24.9, 350), (-29.3, 342), (-33.8, 335), (-38.5, 331), (-45, 329))])
LEFT = [(p.x, p.y) for p in (_left.interpolate(k / STACK_COUNT, normalized=True) for k in range(STACK_COUNT + 1))]
WALL_PATH = RIGHT + CENTER[1:] + ANGLE[1:] + LEFT
RIGHT_TOP, CENTER_TOP, ANGLE_TOP, ANGLE_LOW, LEFT_TOP = high(13, 3), high(6), high(19), high(12, 8), high(10, 6)
TOPS = [RIGHT_TOP] * (len(RIGHT) - 1) + [CENTER_TOP] * 2 + [ANGLE_TOP] + [ANGLE_LOW] * 2 + [LEFT_TOP] * STACK_COUNT  # of each piece
RIGHT_POLE, LEFT_POLE = WALL_PATH[0], WALL_PATH[-1]
FOUL_TOP = 1.5
STACK_LOW = LEFT_TOP / 2  # what is left of a stack of bones after a hard hit

# The foul side of the field from the left field pole around home plate to the right field pole.
FOUL_LEFT = [LEFT_POLE, (-53.0, 41.0), (-37.0, 15.0), (-29.0, -5.0), (-19.0, -17.0), (-7.0, -22.0)]
FOUL = FOUL_LEFT + [(-x, z) for x, z in reversed(FOUL_LEFT[1:])] + [RIGHT_POLE]
FIELD = Polygon(FOUL + WALL_PATH[1:-1])

BASE = 19.4  # x and z of first base
BASES = [(0.0, 0.0), (BASE - 0.35, BASE), (0.0, 2 * BASE), (-BASE + 0.35, BASE)]
MOUND_RADIUS = 2.75
MOUND = [(MOUND_RADIUS, 0.0), (2.0, 0.15), (1.3, 0.22), (0.0, 0.22)]  # radius and height, as in the original parks
HOME_RADIUS, CORNER_RADIUS, GAP = 4.0, 3.3, 1.2
SINK = 0.02  # how far the field is drawn under the floor that players stand on, so that no foot goes through it
WHITE = (255, 255, 255)
SUNLIGHT = (1.0, 0.93, 0.84)  # on the crowd
SAND_LOW = -0.15

# The sand traps, one in each gap: the middle, how wide and how deep they are, and which way they lie.
TRAPS = [(feet(-24.5, 288), 8.6, 5.2, 24.5), (feet(20.5, 300), 8.6, 5.2, -20.5)]


# The crowd: paper Dry Bones of all colors, and those who came through the desert to see them.

paper_fans.FANS.update({
    "dry_bones": ("PMTOK_Dry_Bones_sprite.png", None, 64, 58),
    "dark_bones": ("PMTTYDDarkBones.png", None, 64, 54),
    "red_bones": ("PMTOK_Dry_Bones_sprite.png", None, 64, 56),
    "green_bones": ("PMTOK_Dry_Bones_sprite.png", None, 64, 56),
    "goomba": ("Goomba_PMTOK_sprite.png", None, 32, 38),
    "shy_guy": ("Shy_Guy_yellow_PMTOK_sprite.png", None, 32, 40),
    "red_shy_guy": ("Shy_Guy_PMTOK_sprite.png", None, 32, 40),
    "red_koopa": ("Koopa_Troopa_red_PMTOK_sprite.png", None, 32, 48),
})
TINTS = {"red_bones": (1.0, 0.66, 0.56), "green_bones": (0.72, 0.95, 0.62)}  # the colors that Dry Bones have in the game
WIDE_FANS = ("dry_bones", "dark_bones", "red_bones")
NARROW_FANS = ("goomba", "shy_guy", "red_shy_guy", "red_koopa")
SMALL = 3  # the narrow ones are 3 to 6
FAN_SHEET = (256, 320)
CROWD_ROWS = [  # where in the row, and who
    [(0, 0), (64, 1), (128, 0), (192, SMALL + 3), (224, SMALL)],
    [(0, 2), (64, 0), (128, 0), (192, SMALL + 1), (224, SMALL + 2)],
    [(0, 0), (64, 2), (128, 0), (192, SMALL), (224, SMALL + 1)],
]
CROWD_PLACES = 4
FAN_SPACING = 0.78  # of their height


def crowd_textures(game):
    """Four pictures of each fan, which the game puts together into moving rows (src/game/mods/park_show.c)."""
    fans = {}
    for name in WIDE_FANS + NARROW_FANS:
        fans[name] = paper_fans.paper_fan(game.art, name)
        if name in TINTS:
            for k, fan in enumerate(fans[name]):
                a = np.asarray(fan).astype(float)
                edge = (a[..., :3] == 236).all(-1, keepdims=True)
                a[..., :3] = np.where(edge, a[..., :3], a[..., :3] * TINTS[name])
                fans[name][k] = Image.fromarray(a.astype(np.uint8))
    sheet = Image.new("RGBA", FAN_SHEET)
    for kind, name in enumerate(WIDE_FANS):
        for pose, fan in enumerate(fans[name]):
            sheet.paste(fan, (64 * pose, 64 * kind))
    for i, name in enumerate(NARROW_FANS):
        for pose, fan in enumerate(fans[name]):
            sheet.paste(fan, (128 * (i % 2) + 32 * pose, 192 + 64 * (i // 2)))
    out = {}
    for n, row in enumerate(CROWD_ROWS):
        img = Image.new("RGBA", (256, 64))
        for x, kind in row:
            wide = kind < SMALL
            at = (0, 64 * kind) if wide else (128 * ((kind - SMALL) % 2), 192 + 64 * ((kind - SMALL) // 2))
            fan = sheet.crop((*at, at[0] + (64 if wide else 32), at[1] + 64))
            img.paste(fan.crop((0, 0, fan.width, 59)), (x, 5))
        out[f"crowd{n}"] = img
    out["fans"] = sheet
    return out


def add_fan(b, x, y, z, size, bright, rng):
    before_part = b.current
    name = f"crowd_{size}"
    b.current = next((p for p in b.parts if p.name == name), None) or b.part(name, turning=size)
    place = rng.randrange(CROWD_PLACES)
    u0, u1 = (place + 0.01) / CROWD_PLACES, (place + 0.99) / CROWD_PLACES
    if rng.random() < 0.5:
        u0, u1 = u1, u0
    b.quad(f"crowd{rng.randrange(3)}", (x - size / 2, y, z), (x + size / 2, y, z), (x + size / 2, y + size, z), (x - size / 2, y + size, z),
           (u0, 0, u1, 1), tuple(int(bright * v) for v in SUNLIGHT), (0.8, 1.0), lit=False, wrap=(0, 0), normal=(0, 0, -1))
    b.current = before_part


# Bones

def smooth(points, steps):
    """A soft curve through some points (Catmull-Rom)."""
    p = [np.array(v, float) for v in points]
    p = [2 * p[0] - p[1], *p, 2 * p[-1] - p[-2]]
    out = []
    for a, c, d, e in zip(p, p[1:], p[2:], p[3:]):
        for k in range(steps):
            t = k / steps
            out.append(0.5 * (2 * c + (d - a) * t + (2 * a - 5 * c + 4 * d - e) * t * t + (3 * c - a - 3 * d + e) * t ** 3))
    return out + [p[-2]]


def tube(b, path, radii, sides=8, color=WHITE, tex="bone", flat=1.0):
    """A bone along a path. radii: one for each point. flat: how thick it is across, seen from above."""
    path = [np.array(p, float) for p in path]
    rows, run = [], 0.0
    for i, (p, r) in enumerate(zip(path, radii)):
        way = path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]
        way /= np.linalg.norm(way)
        side = np.cross(way, (0, 1.0, 0)) if abs(way[1]) < 0.97 else np.cross(way, (0, 0, 1.0))
        if rows and np.dot(side, last) < 0:
            side = -side
        side /= np.linalg.norm(side)
        last, up = side, np.cross(side, way)
        run += np.linalg.norm(p - path[i - 1]) if i else 0
        row = []
        for k in range(sides + 1):
            t = 2 * math.pi * k / sides
            out = side * math.cos(t) * flat + up * math.sin(t)
            n = side * math.cos(t) + up * math.sin(t) * flat
            row.append((p + out * r, (2 * k / sides, run / 6), tuple(np.array(color) * b.light(n / np.linalg.norm(n))), n))
        rows.append(row)
    for low, up_ in zip(rows, rows[1:]):
        for k in range(sides):
            n = low[k][3] + low[k + 1][3]
            for tri in ((low[k], low[k + 1], up_[k + 1]), (low[k], up_[k + 1], up_[k])):
                b.triangle(tex, *zip(*(v[:3] for v in tri)), normal=n)


def blob(b, at, center, size, tex="bone", color=WHITE, sides=18, rings=9, low=-90, tall=90, under=1.0, lit=True, uv=(5, 3)):
    """A rounded shape. at: turns its own (x, y, out) into a place in the park. low, tall: from which angle to which.
    under: how much of its height is below the middle."""
    origin = np.array(at(0, 0, 0))
    rows = []
    for r in range(rings + 1):
        v = math.radians(low + (tall - low) * r / rings)
        row = []
        for k in range(sides + 1):
            t = 2 * math.pi * k / sides
            d = np.array((math.sin(t) * math.cos(v), math.sin(v) * (under if v < 0 else 1), math.cos(t) * math.cos(v)))
            place = np.array(at(*(np.array(center) + d * size)))
            n = np.array(at(*(d / size))) - origin
            n = n / (np.linalg.norm(n) or 1)
            row.append((place, (uv[0] * k / sides, uv[1] * r / rings), tuple(np.array(color) * (b.light(n) if lit else 1)), n))
        rows.append(row)
    for a, c in zip(rows, rows[1:]):
        for k in range(sides):
            n = a[k][3] + a[k + 1][3] + c[k][3] + c[k + 1][3]
            for tri in ((a[k], a[k + 1], c[k + 1]), (a[k], c[k + 1], c[k])):
                if np.linalg.norm(np.cross(tri[1][0] - tri[0][0], tri[2][0] - tri[0][0])) > 1e-6:
                    b.triangle(tex, *zip(*(v[:3] for v in tri)), normal=n)


def long_bone(b, a, c, r, color=WHITE, sides=5):
    """The bone from the cartoons: a shaft with two knobs at each end."""
    a, c = np.array(a, float), np.array(c, float)
    tube(b, [a, (a + c) / 2, c] if sides < 7 else [a, a + (c - a) * 0.15, (a + c) / 2, a + (c - a) * 0.85, c], [r * 1.25, r * 0.85, r * 0.72, r * 0.85, r * 1.25][::2] if sides < 7 else [r * 1.25, r * 0.85, r * 0.72, r * 0.85, r * 1.25], sides, color)
    way = (c - a) / np.linalg.norm(c - a)
    side = np.cross(way, (0, 0, 1.0) if abs(way[1]) > 0.9 else (0, 1.0, 0))
    side /= np.linalg.norm(side)
    for end, out in ((a, -1), (c, 1)):
        for s in (-1, 1):
            m = end + side * s * r * 0.95 + way * out * r * 0.3
            blob(b, lambda x, y, z, m=m: m + (x, y, z), (0, 0, 0), np.array((r, r, r)) * 1.25, color=color, sides=sides, rings=3 if sides < 7 else 5, uv=(1, 1))


# The field

CREST = 256


def straw(img):
    """The game's grass after a long dry summer."""
    a = np.asarray(img.convert("RGBA")).astype(float)
    v = a[..., :3].mean(-1)
    v = np.clip((v - v[a[..., 3] > 128].mean()) / 60, -1, 1)[..., None]
    a[..., :3] = np.array((166, 152, 74)) * (1 + 0.22 * v)
    return Image.fromarray(a.clip(0, 255).astype(np.uint8))


def grass_crest(folder):
    """The field paint in center field: a Dry Bones' head, cut out of the official drawing, in one coat of white."""
    colors, mask = paper_fans._figure(os.path.join(folder, "PMTOK_Dry_Bones_sprite.png"))
    h, w = mask.shape
    y, x = np.mgrid[0:h, 0:w]
    labels, count = label(mask & (colors.min(-1) > 150) & (y < 0.5 * h))
    parts = [k for k in range(1, count + 1) if (labels == k).sum() > 0.002 * w * h and y[labels == k].mean() < 0.4 * h]
    head = binary_fill_holes(binary_closing(np.pad(np.isin(labels, parts), 20), iterations=9))[20:-20, 20:-20]
    # The eyes and the nostril stay bare grass, the thin outlines between them don't.
    bare = binary_opening((colors[..., 2] < 110) & head, iterations=3)
    paint = head & ~bare
    ys, xs = np.nonzero(paint)
    img = Image.fromarray((paint * 255).astype(np.uint8)).crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    side = round(max(img.size) * 1.08)
    sheet = Image.new("L", (side, side))
    sheet.paste(img, ((side - img.width) // 2, (side - img.height) // 2))
    m = np.asarray(sheet.resize((CREST, CREST), Image.LANCZOS)).astype(float)
    blades = np.random.default_rng(5).random((CREST, CREST))
    blades = 0.5 * blades + 0.5 * np.roll(blades, 1, 0)
    ground = np.array((166, 152, 74))
    rgb = np.array((244, 236, 214)) * (0.84 + 0.16 * blades)[..., None] * 0.88 + ground * 0.12
    on = m > 105 + 45 * blades
    rgb[~on] = ground
    return Image.fromarray(np.dstack([rgb, on * 255.0]).clip(0, 255).astype(np.uint8))


def textures(game):
    out = own_textures()
    out.update(crowd_textures(game))
    out["crest"] = grass_crest(game.art)
    for name, (stadium, number) in {"grass": ("mario_stadium", 12), "plate": ("mario_stadium", 21), "base": ("mario_stadium", 22), "chalk": ("mario_stadium", 20)}.items():
        out[name] = game(stadium, number)
    out["grass"], out["grass_edge"] = straw(out["grass"]), straw(grass_edge())
    return out


SOFT = {"grass": (1.0, 0.7, 1.0), "grass_edge": (1.0, 0.7, 0.98), "dirt": (0.85, 0.7, 1.0), "sand": (0.9, 0.8, 1.0)}
GRASS_COLOR = (250, 250, 240)


def trap_area(k, grow=0.0):
    (x, z), wide, deep, turn = TRAPS[k]
    round_ = shapely.affinity.scale(Point(0, 0).buffer(1, 10), wide + grow, deep + grow)
    return shapely.affinity.translate(shapely.affinity.rotate(round_, turn, origin=(0, 0)), x, z)


def field_areas():
    """The infield, the turf inside the bases and the warning track."""
    home = Point(0, 0).buffer(HOME_RADIUS + GAP, 20)
    infield = Point(0, 18.4).buffer(29.0, 40).intersection(Polygon([(0, -3), (60, 57), (60, 80), (-60, 80), (-60, 57)]))
    inner = 1.3
    diamond = Polygon([(0, inner), (BASE - inner, BASE), (0, 2 * BASE - inner), (-(BASE - inner), BASE)])
    corners = unary_union([Point(p).buffer((HOME_RADIUS if i == 0 else CORNER_RADIUS) + GAP, 20) for i, p in enumerate(BASES)])
    turf = diamond.difference(corners).difference(Point(0, 18.4).buffer(MOUND_RADIUS + 0.9, 24))
    lanes = unary_union([LineString([(0, 0), (s * BASE, BASE)]).buffer(1.6) for s in (1, -1)])
    bases = unary_union([Point(p).buffer(CORNER_RADIUS + GAP, 20) for p in BASES[1:]])
    dirt = unary_union([infield, home, lanes, bases]).difference(turf)
    return dirt, turf, FIELD.difference(FIELD.buffer(-7.0).buffer(6.0).buffer(-3.0))


CREST_Z, CREST_SIZE = 72.0, 24.0
MOWN = 11.0  # how wide the stripes in the grass are


def build_field(b):
    b.part("field", shadow=True)
    infield, turf, track = field_areas()
    traps = unary_union([trap_area(k) for k in range(len(TRAPS))])
    lawn = FIELD.difference(track).difference(infield).difference(turf).difference(traps)
    stripes = []
    for k in range(-5, 6, 2):  # they run out from home plate
        a0, a1 = math.radians(9 * k), math.radians(9 * (k + 1))
        stripes.append(Polygon([(0, 0), (200 * math.sin(a0), 200 * math.cos(a0)), (200 * math.sin(a1), 200 * math.cos(a1))]))
    stripes = [(unary_union(stripes).intersection(lawn).buffer(0), 0.92)]
    b.ground([(traps, "sand", 6.0, (255, 246, 226), 0), (infield, "dirt", 7.0, WHITE, 0), (turf, "grass", 5.0, tuple(v * 0.96 for v in GRASS_COLOR), 0),
              (track, "dirt", 7.0, (244, 232, 224), 0), (lawn, "grass", 5.0, GRASS_COLOR, 0)], shapely.Polygon(), stripes)

    b.part("field_edges", shadow=True)
    for area in (lawn, turf):
        for g in getattr(area, "geoms", [area]):
            for ring in (g.exterior, *g.interiors):
                points = list(ring.simplify(0.05).coords)
                if not ring.is_ccw:
                    points.reverse()
                outward = 1 if ring is g.exterior else -1
                u = 0.0
                for p, q in zip(points, points[1:]):
                    length = math.dist(p, q)
                    if length < 0.02:
                        continue
                    w, y = 0.45, 0.015
                    nx, nz = (q[1] - p[1]) / length * outward, -(q[0] - p[0]) / length * outward
                    u2 = u + length / 2.6
                    b.quad("grass_edge", (p[0] + nx * w, y, p[1] + nz * w), (q[0] + nx * w, y, q[1] + nz * w), (q[0] - nx * 0.1, y, q[1] - nz * 0.1), (p[0] - nx * 0.1, y, p[1] - nz * 0.1),
                           (u, 0.04, u2, 0.95), GRASS_COLOR, wrap=(1, 0), normal=(0, 1, 0))
                    u = u2
    light = b.light((0, 1, 0))
    for x, z in BASES[1:]:
        shade = tuple(np.array((250, 246, 238)) * light)
        r = CORNER_RADIUS * math.sqrt(2)
        for k in range(4):
            t = [math.pi * (0.25 + 0.5 * (k + j)) for j in (0, 1)]
            corners = [(x, z)] + [(x + r * math.cos(v), z + r * math.sin(v)) for v in t]
            uv = [(0.5, 0.5)] + [(0.5 + 0.5 * math.sqrt(2) * math.cos(v), 0.5 + 0.5 * math.sqrt(2) * math.sin(v)) for v in t]
            b.triangle("dig", [(px, 0.02, pz) for px, pz in corners], uv, (shade,) * 3, (0, 0), (0, 1, 0))

    b.part("field_crest", shadow=True)
    x, z0, z1 = CREST_SIZE / 2, CREST_Z - CREST_SIZE * 0.62, CREST_Z + CREST_SIZE * 0.62
    b.quad("crest", (-x, 0.035, z0), (x, 0.035, z0), (x, 0.035, z1), (-x, 0.035, z1), wrap=(0, 0), normal=(0, 1, 0), color=(232, 228, 218))

    b.part("field_lines", shadow=True)
    y, chalk = 0.03, WHITE

    def chalk_line(x0, z0, x1, z1, width):
        length = math.hypot(x1 - x0, z1 - z0)
        nx, nz = -(z1 - z0) / length * width / 2, (x1 - x0) / length * width / 2
        b.quad("chalk", (x0 - nx, y, z0 - nz), (x1 - nx, y, z1 - nz), (x1 + nx, y, z1 + nz), (x0 + nx, y, z0 + nz), (0, 0.1, length / 2, 0.9), chalk, wrap=(1, 0), normal=(0, 1, 0))
    for s in (1, -1):
        pole = RIGHT_POLE if s > 0 else LEFT_POLE
        chalk_line(s * 1.55, 1.55, pole[0], pole[1], 0.24)
        for x in (0.84, 2.69):
            chalk_line(s * x, -1.51, s * x, 1.51, 0.17)
        for z in (-1.42, 1.42):
            chalk_line(s * 0.84, z, s * 2.69, z, 0.17)
        chalk_line(s * 1.17, -3.66, s * 1.17, -1.5, 0.17)
    chalk_line(-1.17, -3.57, 1.17, -3.57, 0.17)
    shade = tuple(np.array(chalk) * light)
    corners = [(-0.58, 1.17), (0.58, 1.17), (0.58, 0.6), (0.0, 0.02), (-0.58, 0.6)]
    for i in range(1, 4):
        tri = [corners[0], corners[i], corners[i + 1]]
        b.triangle("plate", [(x, 0.04, z) for x, z in tri], [((x + 0.58) / 1.16, (1.17 - z) / 1.15) for x, z in tri], (shade,) * 3, (0, 0), (0, 1, 0))
    b.lathe("dirt", (0, 0, 18.4), MOUND, 18, (6, 0.4))
    b.box("base", (0, 0.21, 18.4), (0.7, 0.05, 0.2), tile=1)
    for x, z in ((BASE - 0.35, BASE), (0, 2 * BASE), (-BASE + 0.35, BASE)):
        b.box("base", (x, 0, z), (0.55, 0.14, 0.55), math.pi / 4, tile=0.55)


# The walls

CAP = 0.7
RIB_STEP, RIB_RADIUS = 7.6, 0.85


def rib_places():
    """Where the ribs come out of the ground along the right field wall, and the way out of the field there."""
    line = LineString(RIGHT)
    count = round(line.length / RIB_STEP)
    out = []
    for k in range(count):
        at = line.length * (k + 0.5) / count
        p, q = line.interpolate(at - 0.1), line.interpolate(at + 0.1)
        m = line.interpolate(at)
        way = np.array((q.y - p.y, -(q.x - p.x))) / math.dist((p.x, p.y), (q.x, q.y))
        out.append(((m.x, m.y), way))
    return out


def stack_places():
    """The six stacks of bones in left field: the middle of each, its angle, and how long it is."""
    out = []
    for p, q in zip(LEFT, LEFT[1:]):
        out.append((((p[0] + q[0]) / 2, (p[1] + q[1]) / 2), math.atan2(-(q[1] - p[1]), q[0] - p[0]), math.dist(p, q)))
    return out


def build_walls(b):
    b.part("walls", shadow=True)
    start = 0.0
    for k, (p, q, top) in enumerate(zip(WALL_PATH, WALL_PATH[1:], TOPS)):
        right, left = k < len(RIGHT) - 1, k >= len(WALL_PATH) - 1 - STACK_COUNT
        if left:
            b.strip("bone_wall", (p, q), 0, STACK_LOW, math.dist(p, q) / 1.0, uv_v=(0.5, 1), dark=(0.72, 0.95))
            continue
        tex = "fossil_wall" if right or top > 3 else "sandstone"
        tile = 8.2 if right else 11.6 if top > 5 else 7.7
        start = b.strip(tex, (p, q), 0, top, tile, uv_v=(0, 1) if tex == "fossil_wall" else (0, top / 7.7), dark=(0.8, 1.04), start=start)
        # The edge is a row of vertebrae.
        front, back = offset((p, q), -0.12), offset((p, q), CAP)
        b.strip("bone_cap", front, top - 0.34, top + 0.02, 2.4, uv_v=(0, 0.7), dark=(0.85, 1.05))
        b.band("bone_cap", front, back, top + 0.02, top + 0.02, 2.4, uv_v=(0, 1))
    # Where a high piece ends beside a lower one.
    for k in range(1, len(TOPS)):
        lo, hi = sorted((TOPS[k - 1], TOPS[k]))
        if hi - lo > 0.1:
            p, out = WALL_PATH[k], offset(WALL_PATH, 2.4)[k]
            b.strip("sandstone", (p, out), lo - 0.05, hi, 7.7, uv_v=(0, (hi - lo) / 7.7), both_sides=True)
    b.strip("sandstone", FOUL, 0, FOUL_TOP, 6.0, uv_v=(0, FOUL_TOP / 6), dark=(0.8, 1.05))
    b.strip("bone_cap", offset(FOUL, -0.08), FOUL_TOP - 0.3, FOUL_TOP, 2.4, uv_v=(0, 0.7))

    # The upper half of each stack is a model of its own, for the game to knock down.
    length = np.mean([v[2] for v in stack_places()]) + 0.1
    b.part("stack", origin=(0, 0, 0), copies=[(x, STACK_LOW, z, 1.0, turn) for (x, z), turn, _ in stack_places()])
    x, h = length / 2, LEFT_TOP - STACK_LOW
    b.quad("bone_wall", (x, 0, 0), (-x, 0, 0), (-x, h, 0), (x, h, 0), (0, 0, 1, 0.5), dark=(0.95, 1.08), normal=(0, 0, -1), lit=False)
    b.quad("bone_wall", (-x, 0, CAP), (x, 0, CAP), (x, h, CAP), (-x, h, CAP), (0, 0, 1, 0.5), (190, 176, 160), normal=(0, 0, 1), lit=False)
    b.quad("bone_wall", (x, h, 0), (-x, h, 0), (-x, h, CAP), (x, h, CAP), (0, 0.03, 1, 0.2), normal=(0, 1, 0))
    # Behind it the bones lie loose, which one sees once it is down.
    b.part("walls_back", shadow=True)
    b.band("bone_wall", LEFT, offset(LEFT, CAP), STACK_LOW, STACK_LOW, 11, uv_v=(0.03, 0.2))


def build_skeleton(b):
    """The ribs rise out of the right field wall, bend back over the seats and meet at the spine, which goes on as a neck to the skull."""
    b.part("ribs")
    top = []
    for k, ((x, z), way) in enumerate(rib_places()):
        t = k / (len(rib_places()) - 1)
        grow = 0.86 + 0.2 * math.sin(math.pi * (0.15 + 0.7 * t))
        curve = [(-0.05, -0.5), (-0.05, 2.0), (0.25, 4.3), (2.6, 10.5 * grow), (8.0, 16.6 * grow), (15.5, 19.5 * grow)]
        points = smooth([(x + way[0] * d, y, z + way[1] * d) for d, y in curve], 3)
        radii = [RIB_RADIUS * v for v in np.interp(np.linspace(0, 1, len(points)), [0, 0.25, 0.7, 1], [1.15, 1.0, 1.05, 1.35])]
        tube(b, points, radii, 8)
        top.append(tuple(points[-1]))
    b.part("spine")
    first, second = np.array(top[0]), np.array(top[1])
    way = (first - second) / np.linalg.norm(first - second)
    tail = [first + way * 11 + (0, -5.0, -6), first + way * 22 + (0, -13.0, -16), first + way * 30 + (0, -21, -28)]
    f, right = skull_way()
    neck_end = np.array(skull_at(0, 21, -9))
    last = np.array(top[-1])
    neck = [last * (1 - t) + neck_end * t + np.array((0, y, 11 * math.sin(math.pi * t))) for t, y in ((0.3, -4.0), (0.55, -5.5), (0.8, -2.5))]
    curve = smooth([*tail[::-1], *top, *neck, neck_end], 6)
    line = [curve[0]]
    for p in curve[1:]:  # one vertebra every 2.6 m
        while np.linalg.norm(p - line[-1]) >= 1.3:
            line.append(line[-1] + (p - line[-1]) / np.linalg.norm(p - line[-1]) * 1.3)
    share = np.linspace(0, 1, len(line))
    thick = np.interp(share, [0, 0.2, 0.7, 1], [0.35, 1.25, 1.45, 1.35])
    tube(b, line, [r * (1.0 if i % 2 else 0.66) for i, r in enumerate(thick)], 7)
    for i in range(1, len(line) - 3, 2):  # what stands up from each
        p, r = np.array(line[i]), thick[i]
        way = line[i + 1] - line[i - 1]
        way /= np.linalg.norm(way)
        up = np.array((0, 1.0, 0))
        tube(b, [p, p + up * r * 1.6 - way * r * 0.2, p + up * r * 2.7 - way * r * 0.8], [r * 0.55, r * 0.42, 0.05], 5)


# The skull. x is to the right of somebody who looks at it, and out is the way toward home plate.

SKULL = np.array(feet(-12.3, 387)) * 1.17
BOARD_WIDTH, BOARD_LOW, BOARD_OUT = 27.0, 7.3, 3.6
STRIP = BOARD_WIDTH * SCOREBOARD[1] / SCOREBOARD[0]
SNOUT = BOARD_LOW + STRIP + 1.5


def skull_way():
    f = -SKULL / np.linalg.norm(SKULL)
    return f, np.array((-f[1], f[0]))


def skull_at(x, y, out):
    f, right = skull_way()
    p = SKULL + right * x + f * out
    return (p[0], y, p[1])


def build_skull(b):
    f, _ = skull_way()
    front = np.array((f[0], 0, f[1]))
    b.part("scoreboard")
    rows = SCOREBOARD[1] + DIGIT_HEIGHT
    half = BOARD_WIDTH / 2
    b.quad("scoreboard", skull_at(-half, BOARD_LOW, BOARD_OUT), skull_at(half, BOARD_LOW, BOARD_OUT), skull_at(half, BOARD_LOW + STRIP, BOARD_OUT), skull_at(-half, BOARD_LOW + STRIP, BOARD_OUT),
           (0, 0, 1, SCOREBOARD[1] / rows), (264, 258, 250), lit=False, wrap=(0, 0), normal=front)
    b.part("skull")
    b.quad("dark", skull_at(-half - 1.2, 3, BOARD_OUT - 0.3), skull_at(half + 1.2, 3, BOARD_OUT - 0.3), skull_at(half + 1.2, SNOUT + 1, BOARD_OUT - 0.3), skull_at(-half - 1.2, SNOUT + 1, BOARD_OUT - 0.3), lit=False, normal=front)
    y = SNOUT
    blob(b, skull_at, (0, y + 9.2, -4.5), (11.2, 9.6, 9.5), sides=22, rings=10)
    blob(b, skull_at, (0, y, 2.0), (16.4, 7.6, 9.6), sides=26, rings=9, low=-90, under=0.14)
    for s in (-1, 1):
        blob(b, skull_at, (s * 13.2, y + 1.5, -4.0), (3.6, 4.4, 5.0), sides=12, rings=6)  # the cheeks
        blob(b, skull_at, (s * 4.5, y + 10.6, 3.9), (3.1, 4.7, 1.5), "dark", sides=14, rings=6, lit=False)
        blob(b, skull_at, (s * 2.6, y + 5.6, 7.6), (1.15, 0.8, 1.0), "dark", sides=8, rings=4, lit=False)  # the nostrils
        tube(b, [skull_at(s * 15.0, 5.0, -2.0), skull_at(s * 16.4, 10.0, -3.0), skull_at(s * 14.6, y + 1.0, -4.0)], [2.0, 1.5, 2.2], 9)
    # The lower jaw lies in the sand.
    blob(b, skull_at, (0, 5.6, 2.4), (16.8, 5.8, 9.8), sides=26, rings=7, low=-90, tall=8)
    # Teeth: a zigzag all along the upper jaw, and a few in the corners of the lower one.
    for k in range(9):
        x = -14.0 + 3.5 * k
        out = 2.0 + 9.6 * math.sqrt(1 - (x / 16.4) ** 2) - 1.1
        long = 2.1 if k % 2 == 0 else 1.5
        tube(b, [skull_at(x, y + 0.2, out), skull_at(x, y - long * 0.5, out), skull_at(x, y - long - 0.6, out + 0.1)], [1.5, 0.95, 0.06], 6, (262, 256, 240))
    for x in (-15.0, -12.4, 12.4, 15.0):
        out = 2.4 + 9.8 * math.sqrt(max(0, 1 - (x / 16.8) ** 2)) - 1.0
        tube(b, [skull_at(x, 5.8, out), skull_at(x, 7.0, out), skull_at(x, 8.6, out)], [1.3, 0.85, 0.05], 6, (262, 256, 240))
    # The light in its eyes is a model of its own, so that the game can make it flare up after a home run.
    b.part("eyes")
    for s in (-1, 1):
        b.disc("ember", skull_at(s * 4.3, y + 10.2, 5.5), 1.3, front, 12, lit=False)


# The bowl: one stand goes from left center around home plate to right center.

ROWS, ROW_RISE, ROW_RUN = 8, 0.95, 1.5
SETBACK, POLE_ROUND = 1.5, 5
AISLE = 0.85


def bowl_paths():
    """The wall under the first row, the front of the seats, and how high the wall is, for each corner. Around a pole the seats go in an arc."""
    ends = [LEFT[k] for k in range(len(LEFT) - 1)]
    path = [*ends, *FOUL, *RIGHT[1:]]
    tops = [LEFT_TOP] * len(ends) + [None] + [FOUL_TOP] * (len(FOUL) - 2) + [None] + [RIGHT_TOP] * (len(RIGHT) - 1)
    wall, front, heights = [], [], []
    for k, (p, top) in enumerate(zip(path, tops)):
        if top is not None:
            wall.append(p)
            heights.append(top)
            front.append(offset(path, SETBACK)[k])
            continue
        before, after = tops[k - 1], tops[k + 1]
        a, c = offset((path[k - 1], p), SETBACK)[1], offset((p, path[k + 1]), SETBACK)[0]
        t0, t1 = (math.atan2(q[1] - p[1], q[0] - p[0]) for q in (a, c))
        t1 += 2 * math.pi * (t1 < t0)
        for i in range(POLE_ROUND + 1):
            t = t0 + (t1 - t0) * i / POLE_ROUND
            wall.append(p)
            front.append((p[0] + SETBACK * math.cos(t), p[1] + SETBACK * math.sin(t)))
            heights.append(before + (after - before) * i / POLE_ROUND)
    return wall, front, heights


DUGOUTS = [((-36.4, 13.5), (-30.6, -1.0)), ((30.6, -1.0), (36.4, 13.5))]


def dugout_area():
    return unary_union([Polygon([*offset(d, -1.0), *offset(d, 2.6)[::-1]]) for d in DUGOUTS])


def sloped(b, tex, path, low, up, tile, color=WHITE, dark=(1, 1), v=None):
    """A strip whose heights are given for each corner."""
    u = 0.0
    for k in range(len(path) - 1):
        if math.dist(path[k], path[k + 1]) > 0.01:
            u = b.strip(tex, path[k : k + 2], (low[k], low[k + 1]), (up[k], up[k + 1]), tile, color=color, dark=dark, start=u, uv_v=v or (0, 1))


def floor(b, tex, inner, outer, y0, y1, tile, color):
    u = 0.0
    for k in range(len(inner) - 1):
        length = math.dist(outer[k], outer[k + 1])
        a, c, d, e = inner[k], inner[k + 1], outer[k + 1], outer[k]
        b.quad(tex, (a[0], y0[k], a[1]), (c[0], y0[k + 1], c[1]), (d[0], y1[k + 1], d[1]), (e[0], y1[k], e[1]), (u, 0, u + length / tile, math.dist(a, e) / tile), color, normal=(0, 1, 0))
        u += length / tile


def build_bowl(b):
    b.part("stands")
    rng = random.Random(1)
    wall, front, heights = bowl_paths()
    heights = np.array(heights)
    seats = unary_union([dugout_area()])
    outfield = heights > FOUL_TOP + 0.01
    sizes = [math.dist(p, q) for p, q in zip(front, front[1:])]
    floor(b, "sandstone", wall, front, heights, heights, 6.0, (236, 228, 220))
    y = heights + 0.55
    before = heights
    # Where a stairway goes up: a piece of the path, and how far along it.
    aisles = [(k, 0.5) for k, size in enumerate(sizes) if size > 7.5 and k in (2, len(sizes) - 4)] + [(k, t) for k, size in enumerate(sizes) if size > 24 for t in (0.17, 0.83)]
    for row in range(ROWS):
        d = ROW_RUN * row
        path, back = offset(front, d), offset(front, d + ROW_RUN)
        level = 0.86 + 0.14 * row / (ROWS - 1)
        tint = (int(255 * level),) * 3
        sloped(b, "bench", path, before, y, 2.6, tint, (0.62, 0.98))
        floor(b, "timber", path, back, y, y, 4.0, tint)
        middle = offset(front, d + ROW_RUN * 0.55)
        for k, (p, q) in enumerate(zip(middle, middle[1:])):
            length = math.dist(p, q)
            count = max(1, round(length / (2.4 * FAN_SPACING)))
            for i in range(count):
                t = (i + 0.5 + rng.uniform(-0.12, 0.12)) / count
                if any(j == k and abs(t - s) * length < AISLE + 0.45 for j, s in aisles):
                    continue
                back_ = 0.16 * (-1) ** i
                x = p[0] + (q[0] - p[0]) * t + (q[1] - p[1]) / length * back_
                z = p[1] + (q[1] - p[1]) * t - (q[0] - p[0]) / length * back_
                level_y = y[k] + (y[k + 1] - y[k]) * t
                if level_y < 3.6 and seats.covers(Point(x, z)):
                    continue
                add_fan(b, x, level_y - 0.05, z, 2.4, 252 * level, rng)
        before, y = y, y + ROW_RISE
    y = before
    top = offset(front, ROW_RUN * ROWS)
    first = offset(front, 0)
    for k, t in aisles:
        def spot(path, more):
            p, q = np.array(path[k]), np.array(path[k + 1])
            return p + (q - p) * t + (q - p) / np.linalg.norm(q - p) * more
        p, q, r, s = spot(first, -AISLE), spot(first, AISLE), spot(top, AISLE), spot(top, -AISLE)
        lo, hi = heights[k] + 0.6, y[k] + 0.55
        b.quad("bench", (p[0], lo, p[1]), (q[0], lo, q[1]), (r[0], hi, r[1]), (s[0], hi, s[1]), (0, 0, 0.7, ROWS), (250, 236, 220), normal=(0, 1, 0), lit=False)
    # A wall at the back, with a rail of bones, and canvas on poles over the last rows behind home plate and along the lines.
    b.part("stands_back")
    sloped(b, "sandstone", top, y, y + 1.2, 6.0, v=(0, 0.2))
    outer = offset(top, 0.7)
    floor(b, "bone_cap", offset(top, -0.1), outer, y + 1.2, y + 1.2, 2.4, WHITE)
    for k in range(len(outer) - 1):
        if math.dist(outer[k], outer[k + 1]) > 0.01:
            b.strip("sandstone", (outer[k + 1], outer[k]), SAND_LOW, (y[k + 1] + 1.2, y[k] + 1.2), 6.0, uv_v=(0, 2))
    for k, way in ((0, 1), (-1, -1)):  # its two ends, which climb with the rows
        p, q = wall[k], outer[k]
        ends = (y[k] + 1.2, heights[k])
        b.strip("sandstone", (q, p) if way > 0 else (p, q), 0, ends if way > 0 else ends[::-1], 6.0, uv_v=(0, 1.6), both_sides=True)
    b.part("awnings")
    inside = [k for k in range(len(front)) if not outfield[k]]
    a, c = inside[0], inside[-1] + 1
    fore, rear = offset(front, ROW_RUN * 4.2)[a:c], offset(top, 0.2)[a:c]
    low, tall = float(y.min()) + 5.0, float(y.min()) + 6.4
    b.band("canvas", fore, rear, low, tall, 5.0, both_sides=True, lit=False, color=(244, 226, 206))
    b.strip("awning", offset(fore, -0.05), low - 1.7, low + 0.05, 3.4, wrap=(1, 0), both_sides=True, lit=False, uv_v=(0, 0.99), color=(255, 244, 230))
    for p in resample(fore, 11.0):
        long_bone(b, (p[0], low - 4.6, p[1]), (p[0], low - 0.1, p[1]), 0.24)
    for p in resample(rear, 11.0):
        b.beam("timber", (p[0], float(y.min()), p[1]), (p[0], tall, p[1]), 0.3)


def build_dugouts(b):
    b.part("dugouts")
    for path in DUGOUTS:
        lid, front, back = offset(path, -0.75), offset(path, -0.25), offset(path, 2.4)
        b.strip("dugout", front, 0, 2.45, 4.9, lit=False, color=(250, 246, 240))
        b.strip("bone_cap", lid, 2.45, 3.0, 2.4)
        b.band("canvas", lid, back, 3.0, 3.6, 4)
        b.band("timber", lid, front, 2.4, 2.4, 4, under=True, lit=False, color=(150, 140, 130))
        for i in (0, 1):
            b.strip("sandstone", (lid[i], back[i]) if i else (back[i], lid[i]), 0, (3.0, 3.6) if i else (3.6, 3.0), 6.0, both_sides=True, uv_v=(0, 0.5))
        for p in resample(offset(path, -0.65), 5.0)[1:-1]:
            long_bone(b, (p[0], 0.1, p[1]), (p[0], 2.35, p[1]), 0.13)


# Behind center field, and the canyon

def build_center(b):
    """Behind the low wall a shaded ledge of rock, plain and dark behind the pitcher, and sand that drifts up to it."""
    b.part("center")
    path = [offset(WALL_PATH, 0.6)[len(RIGHT) - 1], offset(CENTER, 0.6)[1], offset(CENTER, 0.6)[2]]
    path[0] = tuple(np.array(CENTER[0]) + (0.2, 0.6))
    line = LineString([tuple(np.array(CENTER[0]) + (4, 1)), tuple(np.array(CENTER[1]) + (0, 0.6)), (-3.5, CENTER[1][1] + 1.2)])
    base = [(p.x, p.y) for p in (line.interpolate(t, normalized=True) for t in np.linspace(0, 1, 10))]
    ledge = [(x + 0.6 * math.sin(k * 2.1), z + 4.6 + 0.9 * math.sin(k * 1.3 + 1)) for k, (x, z) in enumerate(base)]
    b.band("sand", base, ledge, CENTER_TOP - 0.1, 3.4, 8.0, (226, 204, 190))
    b.strip("cliff", ledge, 3.0, 10.6, 26.0, uv_v=(0.3, 0.72), color=(158, 134, 126), dark=(0.8, 1.0))
    upper = [(x * 1.02, z + 6.0 + 1.2 * math.sin(k * 1.7)) for k, (x, z) in enumerate(ledge)]
    b.band("sand", ledge, upper, 10.6, 11.4, 8.0, (236, 214, 200))
    b.strip("cliff", upper, 11.0, 16.0, 26.0, uv_v=(0.0, 0.2), color=(190, 160, 150))
    for k, size in ((1, 2.6), (4, 2.0), (6, 2.9), (8, 2.2)):
        x, z = (np.array(ledge[k]) + upper[k]) / 2
        b.card("scrub", (x, 10.9, z), size, size, (-x, -z), color=(255, 240, 220))
    # Drifts around the skull and behind the Angle.
    b.part("drifts", shadow=True)
    for (x, out), (wide, tall, deep) in (((-13, 4), (8, 3.2, 9)), ((13, 4), (8, 3.6, 9)), ((0, 9), (18, 2.6, 7)), ((0, -8), (24, 8, 9))):
        blob(b, skull_at, (x, 0, out), (wide, tall, deep), "sand", (255, 238, 220), 16, 4, low=0, uv=(6, 2))


def canyon_ring(radius, seed, low, tall, steps, wobble):
    rng = np.random.default_rng(seed)
    t = np.linspace(0, 2 * math.pi, steps + 1)
    r = radius + wobble * (np.sin(5 * t + seed) * 0.5 + np.sin(11 * t + 2 * seed) * 0.3) + wobble * 0.5 * np.r_[(n := rng.uniform(-1, 1, steps)), n[0]]
    blocks = np.repeat(rng.uniform(low, tall, steps // 4 + 1), 4)[:steps]
    return [(a * math.cos(s), 35 + a * math.sin(s)) for a, s in zip(r, t)], blocks


def build_canyon(b):
    b.part("ground")
    b.ground([(Point(0, 45).buffer(260, 12).difference(FIELD), "sand", 18.0, (240, 214, 196), SAND_LOW)], shapely.Polygon())
    b.part("canyon", shadow=True)
    for radius, seed, low, tall, wobble, color, foot in ((168, 3, 30, 52, 9, (255, 246, 240), 7), (212, 8, 58, 84, 12, (232, 206, 214), 0)):
        path, blocks = canyon_ring(radius, seed, low, tall, 64, wobble)
        for k, (p, q) in enumerate(zip(path, path[1:])):
            top = blocks[k]
            b.strip("cliff", (p, q), SAND_LOW, top, 52, uv_v=(0.02, 0.02 + top / 60), color=color, dark=(0.8, 1.08), start=k * 0.32)
            near = blocks[k - 1]
            if abs(near - top) > 0.5:  # the side of a block that stands higher than the one beside it
                x, z = p
                far = (x * 1.12, 35 + (z - 35) * 1.12)
                b.strip("cliff", (p, far), min(top, near), max(top, near), 52, uv_v=(0.3, 0.5), color=tuple(v * 0.8 for v in color), both_sides=True)
            if foot:
                inner = [(x - (x) * foot / radius, z - (z - 35) * foot / radius) for x, z in (p, q)]
                b.band("sand", inner, [p, q], SAND_LOW, 4.0 + 2 * math.sin(k), 14, (244, 210, 186))
    # Dry bushes, and bones of others.
    b.part("litter")
    rng = random.Random(4)
    for k in range(26):
        t = math.radians(rng.uniform(-62, 242))
        r = rng.uniform(128, 150)
        x, z = r * math.cos(t), 35 + r * math.sin(t)
        size = rng.uniform(3, 5)
        b.card("scrub", (x, SAND_LOW, z), size, size, (-x, 35 - z), color=(255, 240, 220))


def build_poles(b):
    b.part("poles")
    for s in (-1, 1):
        x, z = np.array(RIGHT_POLE if s > 0 else LEFT_POLE) + (0.15 * s, 0.15)
        for k in range(4):  # long bones on top of each other, tied with rope
            long_bone(b, (x, 0.4 + 5.0 * k, z), (x, 4.9 + 5.0 * k, z), 0.34, (280, 274, 254), 8)
            if k:
                b.lathe("timber", (x, 5.0 * k - 0.35, z), [(0.42, 0), (0.5, 0.35), (0.42, 0.7)], 8, color=(255, 190, 130))


def build_sky(b):
    b.part("sky", sky=True)
    n = 24
    rings = [(330, -40, 0.0), (330, 30, 0.04), (322, 100, 0.42), (280, 185, 0.72), (170, 262, 0.93), (0, 300, 0.99)]
    for (r0, y0, v0), (r1, y1, v1) in zip(rings, rings[1:]):
        for k in range(n):
            t0, t1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p = [(r0 * math.sin(t0), y0, r0 * math.cos(t0)), (r0 * math.sin(t1), y0, r0 * math.cos(t1)), (r1 * math.sin(t1), y1, r1 * math.cos(t1)), (r1 * math.sin(t0), y1, r1 * math.cos(t0))]
            uv = [(k * 0.25, 1 - v0), ((k + 1) * 0.25, 1 - v0), ((k + 1) * 0.25, 1 - v1), (k * 0.25, 1 - v1)]
            for tri in ((0, 1, 2), (0, 2, 3)):
                if r1 or tri == (0, 1, 2):
                    b.triangle("sky", [p[i] for i in tri], [uv[i] for i in tri], ((255,) * 3,) * 3, normal=-np.mean([p[i] for i in tri], 0))


FORMATS = {name: (CI8, False) for name in ("scoreboard", "crowd0", "crowd1", "crowd2", "fans", "grass_edge", "chalk", "plate", "rail", "awning", "scrub")}
MIPMAPS = ("grass", "dirt", "sand", "bone", "sandstone", "fossil_wall", "bone_wall", "bone_cap", "bench", "cliff", "canvas", "timber", "crest", "dig")

# The pictures that the game changes come first in the file (src/game/mods/park_show.c).
CROWD = ("crowd0", "crowd1", "crowd2", "fans")
FIRST = CROWD + ("scoreboard",)


def lay_ground(parts):
    """Lowers the field a little, and what stands on it with it."""
    for part in parts:
        for corners in part.groups.values():
            for i, ((x, y, z), uv, color) in enumerate(corners):
                if part.name.startswith("field"):
                    corners[i] = ((x, y - SINK, z), uv, color)
                elif part.name in ("walls", "stands", "dugouts") and abs(y) < 1e-6:
                    corners[i] = ((x, -0.06, z), uv, color)


def build(game):
    b = Builder(sun=(-0.8, 0.9, -0.5), sun_color=(1.1, 0.86, 0.62), ambient=(0.66, 0.62, 0.68))
    build_sky(b)
    build_canyon(b)
    build_field(b)
    build_walls(b)
    build_skeleton(b)
    build_skull(b)
    build_center(b)
    build_bowl(b)
    build_dugouts(b)
    build_poles(b)
    lay_ground(b.parts)
    images = textures(game)
    for name, amounts in SOFT.items():
        images[name] = soften(images[name], *amounts)
    return b, {name: (img, *FORMATS.get(name, (CMPR, name in MIPMAPS))) for name, img in images.items()}
