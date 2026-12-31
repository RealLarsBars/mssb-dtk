"""The Dry Bones Boneyard: Citizens Bank Park's walls at 85% of their distance, in a canyon where something very large lies half
buried around the outfield. Its ribs are the wall in right field, and its skull looks over the Angle with the board in its jaws.
Behind left field a small volcano has filled a pit with tar, right up to the edge of the wall."""

import math
import os
import random

import numpy as np
import shapely
from PIL import Image, ImageDraw
from scipy.ndimage import binary_closing, binary_fill_holes, binary_opening, label
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

import boneyard_textures
import dragon_skull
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
RIGHT = [feet(*m) for m in ((45, 330), (39.2, 326), (34.4, 329), (29.8, 336), (25.3, 345), (21.1, 356), (17.2, 369), (13.5, 383), (10.2, 398))]
CENTER = [RIGHT[-1], feet(0, 401), feet(-6.1, 409)]
ANGLE = [CENTER[-1], feet(-10.8, 387), feet(-15.0, 385)]
LEFT_COUNT = 6
_left = LineString([feet(*m) for m in ((-17.0, 374), (-20.8, 361), (-24.9, 350), (-29.3, 342), (-33.8, 335), (-38.5, 331), (-45, 329))])
LEFT = [(p.x, p.y) for p in (_left.interpolate(k / LEFT_COUNT, normalized=True) for k in range(LEFT_COUNT + 1))]
WALL_PATH = RIGHT + CENTER[1:] + ANGLE[1:] + LEFT
RIGHT_TOP, CENTER_TOP, ANGLE_TOP, ANGLE_LOW, LEFT_TOP = high(13, 3), high(6), high(19), high(12, 8), high(10, 6)
# How high each piece is where it begins and where it ends. The top of the Angle slants: from 19 feet at its deep corner down to 12'8",
# and on to the height of left field. Only toward center field it ends in a step.
TOPS = [(v, v) for v in [RIGHT_TOP] * (len(RIGHT) - 1) + [CENTER_TOP] * 2] + [(ANGLE_TOP, ANGLE_LOW), (ANGLE_LOW, ANGLE_LOW), (ANGLE_LOW, LEFT_TOP)] + [(LEFT_TOP, LEFT_TOP)] * LEFT_COUNT
RIGHT_POLE, LEFT_POLE = WALL_PATH[0], WALL_PATH[-1]
FOUL_TOP = 1.5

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


def surface(b, tex, places, uvs, shades, out, wrap=(1, 1), color=WHITE):
    """A bent sheet: rows of places. shades: how bright it is there. out: about where its front looks, for each place."""
    p = np.array(places, float)
    n = np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0))
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)
    n *= np.sign((n * np.asarray(out)).sum(-1, keepdims=True) + 1e-9)
    rows, cols = p.shape[:2]
    light = [[tuple(np.array(color) * b.light(n[r, k]) * shades[r][k]) for k in range(cols)] for r in range(rows)]
    for r in range(rows - 1):
        for k in range(cols - 1):
            a, c, d, e = (r, k), (r, k + 1), (r + 1, k + 1), (r + 1, k)
            halves = ((a, c, d), (a, d, e)) if (r + k) % 2 else ((a, c, e), (c, d, e))
            for tri in halves:
                b.triangle(tex, [tuple(p[i]) for i in tri], [uvs[i[0]][i[1]] for i in tri], [light[i[0]][i[1]] for i in tri], wrap, sum(n[i] for i in tri))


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

CREST = 256  # high, and half as wide: the other half is its mirror image


def straw(img):
    """The game's grass after a long dry summer."""
    a = np.asarray(img.convert("RGBA")).astype(float)
    v = a[..., :3].mean(-1)
    v = np.clip((v - v[a[..., 3] > 128].mean()) / 60, -1, 1)[..., None]
    a[..., :3] = np.array((166, 152, 74)) * (1 + 0.22 * v)
    return Image.fromarray(a.clip(0, 255).astype(np.uint8))


def grass_crest():
    """The left half of the field paint in center field: a Koopa's skull over two crossed bones, in one coat of chalk."""
    over = 4
    size = CREST * over
    img = Image.new("L", (size, size))
    pen = ImageDraw.Draw(img)

    def at(x, y):
        return (0.5 + x) * size, (0.5 + y) * size

    def disc(x, y, rx, ry=None, fill=255, turn=0.0):
        ry = ry or rx
        pen.polygon([at(x + rx * math.cos(t) * math.cos(turn) - ry * math.sin(t) * math.sin(turn), y + rx * math.cos(t) * math.sin(turn) + ry * math.sin(t) * math.cos(turn)) for t in np.linspace(0, 2 * math.pi, 90)], fill=fill)

    def bones(grow, fill):
        for s in (-1, 1):
            a, c = np.array((-0.40 * s, -0.20)), np.array((0.40 * s, 0.34))
            way = (c - a) / np.linalg.norm(c - a)
            side = np.array((-way[1], way[0]))
            r = 0.042 + grow
            pen.polygon([at(*v) for v in (a + side * r, c + side * r, c - side * r, a - side * r)], fill=fill)
            for end, out in ((a, -1), (c, 1)):
                for k in (-1, 1):
                    disc(*(end + side * k * 0.052 + way * out * 0.02), 0.062 + grow, fill=fill)

    def skull(grow, fill):
        disc(0, -0.14, 0.285 + grow, 0.255 + grow, fill)
        disc(0, 0.13, 0.215 + grow, 0.135 + grow, fill)
        for k in (-1, 1):
            disc(0.215 * k, 0.03, 0.085 + grow, 0.075 + grow, fill)
    bones(0, 255)
    skull(0.028, 0)  # a line of grass between the skull and the bones
    skull(0, 255)
    for k in (-1, 1):
        disc(0.125 * k, -0.10, 0.078, 0.118, 0, 0.16 * k)
        disc(0.045 * k, 0.085, 0.015, 0.024, 0, -0.25 * k)
    pen.line([at(0.17 * math.sin(t), 0.02 + 0.165 * math.cos(t)) for t in np.linspace(-0.95, 0.95, 40)], fill=0, width=round(0.013 * size))
    for k in (-0.09, 0.0, 0.09):
        x, y = k, 0.02 + 0.165 * math.sqrt(1 - (k / 0.17) ** 2 * 0.62)
        pen.line([at(x, y - 0.028), at(x, y + 0.028)], fill=0, width=round(0.011 * size))
    m = np.asarray(img.resize((CREST, CREST), Image.LANCZOS)).astype(float) / 255
    blades = np.random.default_rng(5).random((CREST, CREST))
    blades = 0.5 * blades + 0.25 * (np.roll(blades, 1, 0) + np.roll(blades, -1, 0))
    rgb = np.array((240, 230, 204)) * (0.90 + 0.10 * blades)[..., None]
    alpha = m * (0.74 + 0.16 * blades)  # the grass shows through
    return Image.fromarray(np.dstack([rgb, alpha * 255]).clip(0, 255).astype(np.uint8)[:, : CREST // 2])


def textures(game):
    out = own_textures()
    out.update(crowd_textures(game))
    out["crest"] = grass_crest()
    out["skull"] = dragon_skull.picture()
    for name, (stadium, number) in {"grass": ("mario_stadium", 12), "plate": ("mario_stadium", 21), "base": ("mario_stadium", 22), "chalk": ("mario_stadium", 20)}.items():
        out[name] = game(stadium, number)
    out["grass"], out["grass_edge"] = straw(out["grass"]), straw(grass_edge())
    return out


SOFT = {"grass": (1.0, 0.7, 1.0), "grass_edge": (1.0, 0.7, 0.98), "dirt": (0.85, 0.7, 1.0), "sand": (0.9, 0.8, 1.0)}
GRASS_COLOR = (250, 250, 240)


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
    lawn = FIELD.difference(track).difference(infield).difference(turf)
    stripes = []
    for k in range(-5, 6, 2):  # they run out from home plate
        a0, a1 = math.radians(9 * k), math.radians(9 * (k + 1))
        stripes.append(Polygon([(0, 0), (200 * math.sin(a0), 200 * math.cos(a0)), (200 * math.sin(a1), 200 * math.cos(a1))]))
    stripes = [(unary_union(stripes).intersection(lawn).buffer(0), 0.92)]
    b.ground([(infield, "dirt", 7.0, WHITE, 0), (turf, "grass", 5.0, tuple(v * 0.96 for v in GRASS_COLOR), 0),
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
    for side in (-x, x):
        b.quad("crest", (side, 0.035, z0), (0, 0.035, z0), (0, 0.035, z1), (side, 0.035, z1), wrap=(0, 0), normal=(0, 1, 0), color=(240, 234, 222))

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
RIB_STEP, RIB_RADIUS = 7.6, 1.05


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


# From the right field pole to center field. -1: the other way round.
RIB_BAYS = (("plain", 1), ("shells", 1), ("plain", 1), ("hunter", 1), ("tracks", 1), ("plain", 1), ("shells", -1), ("tracks", -1), ("plain", 1))


def fossils(b, path, top, parts, color=WHITE, tall=4.05):
    """A wall of stone with what is in it. top: its height at both ends. parts: where each begins and ends, from 0 to 1, what it shows, and
    which way round. tall: how high the picture is. Over it there is only stone."""
    line = LineString(path)
    corners = [line.project(Point(p), normalized=True) for p in path]
    if min(top) < tall < max(top):
        corners.append((tall - top[0]) / (top[1] - top[0]))
    for lo, hi, name, way in parts:
        u = np.array(boneyard_textures.FOSSILS[name]) / boneyard_textures.FOSSILS_WIDE
        u = u if way > 0 else u[::-1]
        cuts = [lo] + sorted(c for c in corners if lo + 1e-3 < c < hi - 1e-3) + [hi]
        for s, t in zip(cuts, cuts[1:]):
            p, q = (line.interpolate(v, normalized=True) for v in (s, t))
            n = np.array((-(q.y - p.y), 0, q.x - p.x)) / math.dist((p.x, p.y), (q.x, q.y))
            light = np.array(color) * b.light(n)
            ends = np.interp((s, t), (0, 1), top)
            stone = np.array(boneyard_textures.FOSSILS["plain"]) / boneyard_textures.FOSSILS_WIDE
            for low, high, (u0, u1) in ((0.0, tall, np.interp((s, t), (lo, hi), u)), (tall, 99.0, stone)):
                ys = [low, low, *np.clip(ends[::-1], low, high)]
                points = [(c.x, y, c.y) for c, y in zip((p, q, q, p), ys)]
                uvs = [(w, 1 - y / tall) for w, y in zip((u0, u1, u1, u0), ys)]
                shades = [tuple(np.minimum(light * (0.8 + 0.24 * min(1, y / tall)), 255)) for y in ys]
                for tri in ((0, 1, 2), (0, 2, 3)):
                    if len({points[k] for k in tri}) == 3:
                        b.triangle("fossil_wall", *([v[k] for k in tri] for v in (points, uvs, shades)), normal=tuple(n))


def build_walls(b):
    b.part("walls", shadow=True)
    start = 0.0
    for k, (p, q, top) in enumerate(zip(WALL_PATH, WALL_PATH[1:], TOPS)):
        right, left = k < len(RIGHT) - 1, k >= len(WALL_PATH) - 1 - LEFT_COUNT
        if left:
            b.strip("basalt", (p, q), 0, LEFT_TOP, 7.6, dark=(0.94, 1.12), color=(300, 274, 262), lit=False)
            front, back = offset((p, q), -0.1), offset((p, q), CAP)
            b.strip("basalt", front, LEFT_TOP - 0.22, LEFT_TOP, 7.6, uv_v=(0.8, 0.86), color=(230, 214, 210), lit=False)
            b.band("basalt", front, back, LEFT_TOP, LEFT_TOP, 7.6, uv_v=(0.62, 0.8), color=(230, 214, 210))
            continue
        tex = "fossil_wall" if right or top[0] > 3 else "sandstone"
        if tex == "sandstone":
            start = b.strip(tex, (p, q), 0, top, 7.7, uv_v=(0, top[0] / 7.7), dark=(0.8, 1.04), start=start)
        elif not right:
            parts = [(0, 0.2, "plain", 1), (0.2, 0.78, "scraps", 1), (0.78, 1, "plain", 1)] if k == len(RIGHT) + 1 else [(0, 1, "plain", 1)]
            fossils(b, (p, q), top, parts, (330, 296, 262))
        # The edge is a row of vertebrae.
        front, back = offset((p, q), -0.12), offset((p, q), CAP)
        low, edge = [v - 0.34 for v in top], [v + 0.02 for v in top]
        b.strip("bone_cap", front, low, edge, 2.4, uv_v=(0, 0.7), dark=(0.85, 1.05))
        floor(b, "bone_cap", front, back, edge, edge, 2.4, WHITE)
    # Between two ribs there is one thing at a time, and the ribs hide where the parts of the picture meet.
    line, count = LineString(RIGHT), len(rib_places())
    parts = [((k - 0.5) / count, (k + 0.5) / count, *RIB_BAYS[k]) for k in range(count + 1)]
    fossils(b, RIGHT, (RIGHT_TOP, RIGHT_TOP), [(max(lo, 0), min(hi, 1), name, way) for lo, hi, name, way in parts])
    # Where a high piece ends beside a lower one.
    for k in range(1, len(TOPS)):
        lo, hi = sorted((TOPS[k - 1][1], TOPS[k][0]))
        if hi - lo > 0.1:
            p, out = WALL_PATH[k], offset(WALL_PATH, 2.4)[k]
            b.strip("sandstone", (p, out), lo - 0.05, hi, 7.7, uv_v=(0, (hi - lo) / 7.7), both_sides=True)
    b.strip("sandstone", FOUL, 0, FOUL_TOP, 6.0, uv_v=(0, FOUL_TOP / 6), dark=(0.8, 1.05))
    b.strip("bone_cap", offset(FOUL, -0.08), FOUL_TOP - 0.3, FOUL_TOP, 2.4, uv_v=(0, 0.7))


def build_rib_dirt(b):
    """The ground has broken open where each rib comes out of it: a low bank of dirt, darker at the bone, with stones and clods in it."""
    b.part("field_dirt", shadow=True)
    rng = np.random.default_rng(12)
    sides = 14
    up = b.light((0, 1, 0))
    for k, ((x, z), way) in enumerate(rib_places()):
        along = np.array((way[1], -way[0]))
        rings = []
        for reach, y, tone, solid_ in ((0.9, 0.62, 0.42, 255), (1.35, 0.50, 0.74, 255), (1.85, 0.24, 0.96, 255), (2.6, 0.055, 0.86, 255), (3.5, 0.04, 0.92, 0)):
            ring_ = []
            for i in range(sides + 1):
                t = math.pi * (i / sides) + math.pi  # only on the side of the field
                q = i / sides
                jag = 1 + (0.16 * math.sin(5 * t + 2.3 * k) + 0.12 * math.sin(11 * t + k)) * (reach > 1)
                d = reach * jag
                place = np.array((x, z)) + along * d * 1.12 * math.cos(t) + way * d * math.sin(t)
                lump = 1 + 0.3 * math.sin(7 * t + 1.7 * k) if 1 < reach < 3 else 1
                shade = tone * (1 + 0.1 * math.sin(4 * t + k + reach))
                ring_.append(((place[0], y * lump + SINK, place[1]), (place[0] / 5, place[1] / 5), tuple(np.array((240, 216, 200)) * up * shade) + (solid_,)))
            rings.append(ring_)
        for lo, hi in zip(rings, rings[1:]):
            for i in range(sides):
                for tri in ((lo[i], lo[i + 1], hi[i + 1]), (lo[i], hi[i + 1], hi[i])):
                    b.triangle("dirt", *zip(*tri), normal=(0, 1, 0))
        # Cracks run out from it, and stones lie around.
        for i in range(3):
            t = math.pi * (1.2 + 0.3 * i + rng.uniform(-0.06, 0.06))
            d, size = rng.uniform(1.5, 2.3), rng.uniform(0.14, 0.3)
            p = np.array((x, z)) + along * d * 1.1 * math.cos(t) + way * d * math.sin(t)
            blob(b, lambda u, v, o, p=p: (p[0] + u, 0.1 + v, p[1] + o), (0, 0, 0), (size * 1.3, size * 0.8, size), "sandstone", (236, 206, 186), 5, 3, low=-10, uv=(0.3, 0.1))


def vertebra(b, p, way, up, r, spike, sides=7):
    """A spool with a blade on top and a wing to each side."""
    side = np.cross(way, up)
    side /= np.linalg.norm(side)
    up = np.cross(side, way)
    tint = (250, 240, 216)
    tube(b, [p - way * r * 0.95, p - way * r * 0.55, p + way * r * 0.55, p + way * r * 0.95], [r * 1.04, r * 0.74, r * 0.74, r * 1.04], sides, tint)
    for end in (-1, 1):  # its flat ends
        ring_ = [p + way * end * r * 0.95 + r * 1.04 * (side * math.cos(t) + up * math.sin(t)) for t in np.linspace(0, 2 * math.pi, sides + 1)]
        shade = tuple(np.array(tint) * b.light(way * end) * 0.8)
        for q, s in zip(ring_, ring_[1:]):
            b.triangle("bone", [tuple(p + way * end * r * 0.8), tuple(q), tuple(s)], [(0.5, 0.5), (0, 0), (1, 0)], (shade,) * 3, normal=way * end)
    # The blade leans back, the wings hang a little.
    tube(b, [p + up * r * 0.5, p + up * r * (0.9 + spike * 0.5) - way * r * 0.25, p + up * r * (0.9 + spike) - way * r * 0.95], [r * 0.72, r * 0.42, 0.06], 4, tint, flat=0.45)
    for s in (-1, 1):
        tube(b, [p + side * s * r * 0.5, p + side * s * r * 1.75 - up * r * 0.25 - way * r * 0.3], [r * 0.45, r * 0.16], 3, tint)


def spine_line():
    """From the end of the tail over the ribs and behind center field to the back of the skull."""
    top = []
    for k, ((x, z), way) in enumerate(rib_places()):
        t = k / (len(rib_places()) - 1)
        grow = 0.95 + 0.2 * math.sin(math.pi * (0.15 + 0.7 * t))
        top.append((x + way[0] * RIB_OUT, RIB_HIGH * grow, z + way[1] * RIB_OUT))
    first, second = np.array(top[0]), np.array(top[1])
    way = (first - second) / np.linalg.norm(first - second)
    tail = [first + way * 13 + (2, -4.5, -6), first + way * 27 + (4, -14.0, -17), first + way * 38 + (2, -21.5, -32), first + way * 44 + (-3, -24.5, -48)]
    neck = [(22.5, 23.5, 129.0), (15.0, 23.5, 137.0), skull_at(-6.0, 22.4 + SKULL_UP, 0), skull_at(2.0, 21.4 + SKULL_UP, 0)]
    return top, smooth([*tail[::-1], *top, *neck], 8), len(tail)


RIB_OUT, RIB_HIGH = 15.5, 21.5


def build_skeleton(b):
    """The ribs rise out of the right field wall, bend back over the seats and meet at the spine, which goes on as a neck to the skull."""
    b.part("ribs")
    top, curve, _ = spine_line()
    for ((x, z), way), up in zip(rib_places(), top):
        grow = up[1] / RIB_HIGH
        bend = [(-0.05, -0.5), (-0.05, 2.0), (0.25, 4.3), (2.4, 11.0 * grow), (7.6, 18.2 * grow), (RIB_OUT, up[1])]
        points = smooth([(x + way[0] * d, y, z + way[1] * d) for d, y in bend], 2)
        radii = [RIB_RADIUS * v for v in np.interp(np.linspace(0, 1, len(points)), [0, 0.12, 0.3, 0.7, 1], [1.12, 0.98, 1.0, 1.22, 1.75])]
        tube(b, points, radii, 7, (250, 240, 216))
        # The other side of the cage comes down behind the seats, a little in the shade.
        far = [(RIB_OUT, up[1]), (22.6, 17.6 * grow), (27.6, 9.5 * grow), (28.6, SAND_LOW - 1)]
        points = smooth([(x + way[0] * d, y, z + way[1] * d) for d, y in far], 2)
        tube(b, points, [RIB_RADIUS * v for v in np.interp(np.linspace(0, 1, len(points)), [0, 0.4, 1], [1.7, 1.15, 1.0])], 5, (216, 196, 182))
    b.part("spine")
    curve = np.array(curve)
    runs = np.r_[0, np.cumsum(np.linalg.norm(np.diff(curve, axis=0), axis=1))]
    at = 0.8
    while at < runs[-1] - 0.5:
        share = at / runs[-1]
        r = float(np.interp(share, [0, 0.12, 0.27, 0.5, 0.62, 1], [0.6, 1.8, 3.4, 3.8, 3.3, 2.8]))
        p, q = (np.array([np.interp(at + d, runs, curve[:, i]) for i in range(3)]) for d in (-0.4, 0.4))
        vertebra(b, (p + q) / 2, (q - p) / np.linalg.norm(q - p), np.array((0, 1.0, 0)), r, float(np.interp(share, [0, 0.3, 0.55, 1], [0.8, 1.35, 1.35, 1.0])), 6 if r > 1 else 4)
        at += r * 2.12


# The skull lies on its jaw beyond the Angle and looks past the plate toward left field, so that the neck comes to it from the ribs.
# SNOUT_AT is under the tip of its nose.

SNOUT_AT, SKULL_YAW, SKULL_UP = np.array((-38.0, 117.0)), math.radians(20), 1.7
SKULL_LONG = 38.0
SKULL_TRIANGLES = 4000
STRIP = dragon_skull.BOARD_WIDTH * SCOREBOARD[1] / SCOREBOARD[0]
BOARD_W = 3.55


def skull_ways():
    """Toward the snout, and toward the side that home plate sees."""
    c, s = math.cos(SKULL_YAW), math.sin(SKULL_YAW)
    return np.array((-c, 0, -s)), np.array((s, 0, -c))


def skull_at(s, y, w):
    along, out = skull_ways()
    return np.array((SNOUT_AT[0], y, SNOUT_AT[1])) + along * (s - SKULL_LONG) + out * w


def build_skull(b):
    along, out = skull_ways()

    def at(p):
        return skull_at(p[0], p[1] + SKULL_UP, p[2])

    def turned(n):
        return along * n[0] + np.array((0, n[1], 0)) + out * n[2]
    b.part("scoreboard")
    rows = SCOREBOARD[1] + DIGIT_HEIGHT
    first, last = dragon_skull.BOARD_S, dragon_skull.BOARD_S + dragon_skull.BOARD_WIDTH
    low = dragon_skull.BOARD_LOW + SKULL_UP
    b.quad("scoreboard", skull_at(last, low, BOARD_W), skull_at(first, low, BOARD_W), skull_at(first, low + STRIP, BOARD_W), skull_at(last, low + STRIP, BOARD_W),
           (0, 0, 1, SCOREBOARD[1] / rows), (264, 258, 250), lit=False, wrap=(0, 0), normal=out)
    b.part("skull")
    top = dragon_skull.GUM + SKULL_UP + 1.0
    for way in (1, -1):
        b.quad("dark", skull_at(first - 2.0, 5.0, way * (BOARD_W - 0.15)), skull_at(last + 0.5, 5.0, way * (BOARD_W - 0.15)), skull_at(last + 0.5, top, way * (BOARD_W - 0.15)),
               skull_at(first - 2.0, top, way * (BOARD_W - 0.15)), lit=False, normal=out * way)
    b.quad("dark", skull_at(last + 0.5, 5.0, BOARD_W), skull_at(last + 0.5, 5.0, -BOARD_W), skull_at(last + 0.5, top, -BOARD_W), skull_at(last + 0.5, top, BOARD_W), lit=False, normal=along)
    points, faces, normals = dragon_skull.mesh(SKULL_TRIANGLES)
    tint = np.array((262, 254, 236))
    colors = [tuple(tint * (0.55 * b.light(turned(n)) + 0.42)) for n in normals]
    for tri in faces:
        p = points[tri]
        n = np.cross(p[1] - p[0], p[2] - p[0])
        if np.linalg.norm(n) < 1e-7:
            continue
        n *= 1 if n.dot(normals[tri].sum(0)) >= 0 else -1
        smooth_n = normals[tri].mean(0)
        b.triangle("skull", [tuple(at(q)) for q in p], dragon_skull.spots(p, smooth_n), [colors[i] for i in tri], normal=turned(n))

    # The teeth: long, bent back a little, and yellow at the root.
    b.part("teeth")

    def tooth(s, w, root, tip, r, lean, sides, steps):
        rings = []
        for i in range(steps + 1):
            t = i / steps
            middle = np.array((s - lean * t * t, root + (tip - root) * t, w - math.copysign(0.25, w) * t * t))
            size = r * (1 - t) ** 0.75
            color = np.array((206, 168, 112)) * (1 - min(1, 1.7 * t)) + np.array((262, 252, 226)) * min(1, 1.7 * t)
            rings.append([(middle + size * np.array((math.cos(a), 0, math.sin(a))), np.array((math.cos(a), 0.2, math.sin(a))), color, (0.4 + 0.1 * k, 0.1 + 0.3 * t)) for k, a in enumerate(np.linspace(0, 2 * math.pi, sides + 1))])
        for lo, hi in zip(rings, rings[1:]):
            for k in range(sides):
                for tri in ((lo[k], lo[k + 1], hi[k + 1]), (lo[k], hi[k + 1], hi[k])):
                    if hi is rings[-1] and tri[1] is hi[k + 1]:
                        continue
                    b.triangle("bone", [tuple(at(v[0])) for v in tri], [v[3] for v in tri], [tuple(v[2] * (0.35 + 0.65 * b.light(turned(v[1])))) for v in tri], normal=turned(sum(v[1] for v in tri)))
    for way in (1, -1):
        sides, steps = (6, 3) if way > 0 else (4, 1)
        for s, long in dragon_skull.upper_teeth():
            root = float(np.interp(s, [10, 30, 34, 37], [15.2, 15.2, 14.9, 14.0]))
            tooth(s, way * dragon_skull.tooth_side(s), root, root - 0.5 - long, 0.34 + 0.16 * long, 0.12 * long, sides, steps)
        for s, long in dragon_skull.lower_teeth():
            tooth(s, way * (dragon_skull.tooth_side(s) - 0.1), dragon_skull.LIP - 0.4, dragon_skull.LIP + long, 0.34 + 0.15 * long, 0.12 * long, sides, steps)
        # The tusk in the corner of its mouth.
        tube(b, [at((7.4, 11.0, way * 6.4)), at((9.0, 9.6, way * 7.6)), at((11.0, 10.2, way * 7.9)), at((12.4, 12.2, way * 7.4))], [0.9, 0.75, 0.45, 0.05], 6 if way > 0 else 4, (262, 246, 214))

    b.part("horns")

    def horn(points, r, sides, steps):
        """Thick at the root, with rings that get flatter toward the tip."""
        line = smooth([at(p) for p in points], steps)
        n = len(line)
        tube(b, line, [r * (1 - i / (n - 1)) ** 0.7 * (1.0 + (0.09 if i % 2 else -0.05) * (1 - i / n)) + 0.04 for i in range(n)], sides, (248, 232, 200))
    for way in (1, -1):
        near = way > 0
        horn([(7.0, 26.0, way * 3.6), (1.0, 28.5, way * 6.0), (-7.0, 31.5, way * 8.6), (-14.0, 38.0, way * 9.4), (-17.5, 48.0, way * 8.2)], 2.1, 8 if near else 6, 4 if near else 3)
        horn([(4.0, 23.0, way * 5.0), (-3.0, 24.0, way * 8.2), (-10.0, 27.0, way * 11.0), (-15.0, 33.0, way * 11.6)], 1.25, 6, 3 if near else 2)
        horn([(13.0, 24.6, way * 5.4), (11.0, 27.4, way * 6.4), (7.6, 30.6, way * 6.8)], 0.85, 6, 2)
        # The frill: five long bones that spread from the hinge of the jaw, with old skin between them.
        root = np.array((4.6, 16.0, way * 6.0))
        tips = [np.array(v) * (1, 1, way) for v in ((-15.0, 26.5, 13.0), (-18.5, 19.0, 14.0), (-17.0, 11.5, 14.0), (-12.0, 5.0, 13.0), (-5.0, 1.0, 11.0))]
        rods = []
        for k, tip in enumerate(tips):
            start = root + np.array((0, 3.0 - 1.9 * k, 0))
            middle = (start + tip) / 2 + np.array((0, 1.2 - 0.4 * k, way * 1.0))
            line = smooth([start, middle, tip], 2)
            rods.append(line)
            tube(b, [at(p) for p in line], [0.8, 0.62, 0.55, 0.36, 0.05], 5 if near else 4, (252, 238, 208))
        for lo, hi in zip(rods, rods[1:]):
            n = turned(np.cross(hi[-1] - lo[0], lo[-1] - lo[0]))
            shade = np.array((262, 240, 214)) * (0.45 * b.light(n / np.linalg.norm(n), True) + 0.5)
            edge = (lo[-1] + hi[-1]) / 2 * 0.62 + root * 0.38  # it hangs in an arc between the tips
            rowsf = [(lo[0], hi[0]), (lo[1], hi[1]), (lo[2], hi[2]), (lo[3], hi[3])]
            for i, ((p, q), (r_, s_)) in enumerate(zip(rowsf, rowsf[1:])):
                u0, u1 = i / 3.4, (i + 1) / 3.4
                for tri in (((p, u0, 0), (q, u0, 1), (s_, u1, 1)), ((p, u0, 0), (s_, u1, 1), (r_, u1, 0))):
                    b.triangle("frill", [tuple(at(v[0])) for v in tri], [(v[2], v[1]) for v in tri], (tuple(shade),) * 3, (0, 0))
            for a_, u in ((lo, 0), (hi, 1)):
                b.triangle("frill", [tuple(at(a_[3])), tuple(at(a_[4])), tuple(at(edge))], [(u, 0.88), (u, 0.99), (0.5, 0.88)], (tuple(shade),) * 3, (0, 0))
            b.triangle("frill", [tuple(at(lo[3])), tuple(at(hi[3])), tuple(at(edge))], [(0, 0.88), (1, 0.88), (0.5, 0.96)], (tuple(shade),) * 3, (0, 0))
    # A comb of spikes from the forehead to the neck, and small ones on the nose.
    for s, y, long, r in ((12.0, 27.0, 2.6, 0.75), (9.4, 27.8, 4.2, 0.95), (6.4, 28.0, 4.8, 1.0), (3.4, 27.2, 3.8, 0.9), (22.0, 22.0, 1.3, 0.5), (24.6, 21.6, 1.7, 0.55), (27.2, 21.2, 1.5, 0.5), (29.6, 21.1, 1.2, 0.45)):
        tube(b, [at((s, y - 0.8, 0)), at((s - 0.3 * long, y + 0.55 * long, 0)), at((s - 0.8 * long, y + long, 0))], [r, r * 0.6, 0.04], 5, (252, 238, 208), flat=0.6)
    # The light in its eyes is a model of its own, so that the game can make it flare up after a home run.
    eye = dragon_skull.EYE
    for way in (1, -1):
        b.part("eyes" if way > 0 else "far_eye", origin=tuple(at((eye[0], eye[1], way * 3.4))), copies=[tuple(at((eye[0], eye[1], way * 3.4)))])
        x = 1.75
        b.quad("ember", tuple(-x * along - (0, x, 0)), tuple(x * along - (0, x, 0)), tuple(x * along + (0, x, 0)), tuple(-x * along + (0, x, 0)), lit=False, wrap=(0, 0), normal=out * way)


# The bowl: one stand goes from left center around home plate to right center.

ROWS, ROW_RISE, ROW_RUN = 8, 0.95, 1.5
SETBACK, POLE_ROUND = 1.5, 5
AISLE = 0.85


def bowl_paths():
    """The wall under the first row, the front of the seats, and how high the wall is, for each corner. Around a pole the seats go in an arc."""
    ends = LEFT[SEATS_FROM:-1]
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
    aisles = [(k, 0.5) for k, size in enumerate(sizes) if size > 7.5 and k in (0, len(sizes) - 4)] + [(k, t) for k, size in enumerate(sizes) if size > 24 for t in (0.17, 0.83)]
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
        tube(b, [(p[0], low - 4.6, p[1]), (p[0], low - 4.1, p[1]), (p[0], low - 0.6, p[1]), (p[0], low - 0.1, p[1])], [0.36, 0.2, 0.2, 0.36], 5)
    for p in resample(rear, 11.0):
        b.beam("timber", (p[0], float(y.min()), p[1]), (p[0], tall, p[1]), 0.3)


# The volcano behind left field, and its pit of tar

SEATS_FROM = 4  # the corner of the left field wall where the seats begin. The pit is between there and the Angle.
TAR_Y = LEFT_TOP - 0.12
CONE = (-56.5, 97.0)
LIP, LIP_Y, FOOT = 4.8, 20.0, 14.6  # the crater's edge and its height, and how far out the flank meets the tar
STREAMS = ((-0.8, 0.9, 1.0), (0.0, 1.7, 1.0), (0.42, 0.7, 0.62), (1.15, 1.0, 1.0))  # which way from the one to home plate, how wide, how far down


def pit():
    """How far it is from the middle of the volcano to the edge of the tar, for an angle."""
    back = offset(LEFT, CAP - 0.05)[: SEATS_FROM + 1]
    side = offset(LEFT, SETBACK + ROW_RUN * ROWS + 0.6)
    shape = unary_union([Polygon([*back, side[SEATS_FROM], side[1], offset(LEFT, 9.0)[0]]), Point(CONE).buffer(FOOT + 2.5)])
    ring_ = shape.exterior

    def away(t):
        ray = LineString([CONE, (CONE[0] + 60 * math.sin(t), CONE[1] + 60 * math.cos(t))]).intersection(ring_)
        return max(math.dist(CONE, p.coords[0]) for p in getattr(ray, "geoms", [ray]))
    return away


def flank(t, d):
    """How high the volcano is at a distance from its middle."""
    share = np.clip((d - LIP) / (FOOT - LIP), 0, 1.3)
    ribs = float(bumps(np.array(t % (2 * math.pi)), 71, ((9, 0.8), (19, 0.5))))
    notch = 1.5 * math.exp(-(((t - HOMEWARD + math.pi) % (2 * math.pi) - math.pi) / 0.42) ** 2)  # where it runs over
    top = LIP_Y + 0.7 * ribs - notch
    return TAR_Y - 0.4 + (top - TAR_Y + 0.4) * max(0.0, 1 - share) ** 1.55 + 1.1 * ribs * math.sin(math.pi * min(1, share))


HOMEWARD = math.atan2(-CONE[0], -CONE[1]) % (2 * math.pi)


def build_volcano(b):
    b.part("volcano", shadow=True)
    away = pit()
    n = 34
    turns = [HOMEWARD + 2 * math.pi * k / n for k in range(n + 1)]

    def spot(t, d, y):
        return (CONE[0] + d * math.sin(t), y, CONE[1] + d * math.cos(t))
    out = [(math.sin(t), 0.6, math.cos(t)) for t in turns]
    # The flank. On the far side it goes on down to the sand.
    rows, uvs, shades = [], [], []
    for k, share in enumerate((0, 0.09, 0.24, 0.42, 0.64, 0.84, 1.03)):
        d = LIP + (FOOT - LIP) * share
        jag = bumps(np.array(turns) % (2 * math.pi), 80 + k, ((17, 0.5),)) * (0.2 if k in (0, 6) else 0.8)
        rows.append([spot(t, d + j, flank(t, d)) for t, j in zip(turns, jag)])
        uvs.append([(3 * i / n, 0.02 + 0.95 * share) for i in range(n + 1)])
        shades.append([(1.22 - 0.3 * share) * (1 + 0.12 * j) for j in jag])
    surface(b, "slag", rows, uvs, shades, [out] * 7, color=(292, 262, 250))
    # Inside the crater: a warm glow on the rock, and tar nearly up to its edge.
    inner = [[spot(t, LIP, flank(t, LIP)) for t in turns], [spot(t, LIP - 0.9, LIP_Y - 2.4) for t in turns]]
    surface(b, "slag", inner, [[(3 * i / n, v) for i in range(n + 1)] for v in (0, 0.12)], [[1.2] * (n + 1), [1.5] * (n + 1)], [[(-x, 0.4, -z) for x, _, z in out]] * 2, color=(400, 210, 120))
    for t0, t1 in zip(turns, turns[1:]):
        tri = [spot(0, 0, LIP_Y - 1.95), spot(t0, LIP - 0.6, LIP_Y - 1.95), spot(t1, LIP - 0.6, LIP_Y - 1.95)]
        b.triangle("tar", tri, [(x / 5, z / 5) for x, _, z in tri], [(300, 250, 230)] * 3, normal=(0, 1, 0))
    # The pit, and a bank of rock around the part that no wall holds.
    b.part("tar_pit", shadow=True)
    edge = [away(t) for t in turns]
    for (t0, e0), (t1, e1) in zip(zip(turns, edge), zip(turns[1:], edge[1:])):
        a, c, d, e = spot(t0, FOOT - 0.9, TAR_Y), spot(t1, FOOT - 0.9, TAR_Y), spot(t1, e1, TAR_Y), spot(t0, e0, TAR_Y)
        for tri in ((a, c, d), (a, d, e)):
            b.triangle("tar", tri, [(x / 13, z / 13) for x, _, z in tri], [(255, 236, 226)] * 3, normal=(0, 1, 0))
    b.part("tar_bank", shadow=True)
    held = LineString(offset(LEFT, CAP)[: SEATS_FROM + 1])
    bank = [k for k in range(n + 1) if held.distance(Point(spot(turns[k], edge[k], 0)[::2])) > 0.4]
    # One piece from the seats around the far side to the Angle.
    first = next(k for k in bank if k - 1 not in bank)
    bank = [k for k in range(first, first + n) if k % n in bank or k in bank]
    rows, uvs, shades = [], [], []
    for r, (more, y) in enumerate(((-0.5, TAR_Y - 0.1), (0.1, TAR_Y + 0.7), (1.1, TAR_Y + 0.5), (3.4, SAND_LOW - 0.1))):
        jag = bumps(np.array([turns[k % n] % (2 * math.pi) for k in bank]), 90 + r, ((23, 0.8),))
        rows.append([spot(turns[k % n], edge[k % n] + more + 0.4 * j * (r > 0), y + 0.5 * j * (r in (1, 2))) for k, j in zip(bank, jag)])
        uvs.append([(4 * k / n, (0, 0.06, 0.14, 0.36)[r]) for k in bank])
        shades.append([(0.9, 1.2, 1.15, 0.95)[r]] * len(bank))
    surface(b, "slag", rows, uvs, shades, [[(0, 1, 0)] * len(bank)] * 4, color=(292, 262, 250))
    for k in (bank[1], bank[-2], bank[-4]):
        x, _, z = spot(turns[k % n], edge[k % n] + 1.4, 0)
        boulder(b, x, z, 3.2, 300 + k)
    # Tar runs down from the crater into the pit.
    b.part("tar_streams", shadow=True)
    for number, (turn, width, long) in enumerate(STREAMS):
        rows, uvs, shades = [], [], []
        for k in range(12):
            share = k / 11
            d = LIP - 0.7 + (FOOT + 0.9 - LIP) * share * long
            t = HOMEWARD + turn * (0.55 + 0.45 * share) + 0.07 * math.sin(5 * share + 2 * number)
            w = width * (0.55 + 0.35 * share + 0.16 * math.sin(9 * share + number) + (0.9 * max(0, share - 0.82) / 0.18 if long == 1 else -0.45 * max(0, share - 0.8) / 0.2))
            row = []
            for side, lift in ((-1, 0.02), (-0.55, 0.3), (0.55, 0.3), (1, 0.02)):
                a = t + side * w / max(d, 1)
                y = max(TAR_Y, *(flank(a + v, max(d, LIP)) for v in (-0.09, 0, 0.09)))
                row.append(spot(a, d, y + lift * (1 if y > TAR_Y + 0.3 else 0.4)))
            rows.append(row)
            uvs.append([(0.3 * number + v, 1.0 - 1.4 * share) for v in (0, 0.1, 0.3, 0.4)])
            shades.append([0.85, 1.1, 1.1, 0.85])
        surface(b, "tar", rows, uvs, shades, [[(math.sin(HOMEWARD + turn), 1, math.cos(HOMEWARD + turn))] * 4] * 12, color=(300, 280, 270))
    # And over the edge of the wall, in tongues.
    b.part("tar_drips", shadow=True)
    rng = random.Random(8)
    line = LineString(LEFT[: SEATS_FROM + 1])
    drips, at = [], 1.6
    while at < line.length - 0.8:
        drips.append((at, rng.uniform(0.34, 0.62), rng.choice((0.7, 1.0, 1.5, 2.1, 2.5))))
        at += rng.uniform(1.0, 2.6)
    marks = sorted({0.3, line.length - 0.2, *(at + w * v for at, w, _ in drips for v in (-1.7, -1.2, -0.95, -0.7, 0, 0.7, 0.95, 1.2, 1.7) if 0.3 < at + w * v < line.length - 0.2)})
    rows = [[], [], [], []]
    for m in marks:
        p, q = line.interpolate(m), line.interpolate(min(m + 0.05, line.length))
        p0 = line.interpolate(m - 0.05)
        way = np.array((q.x - p0.x, q.y - p0.y)) / math.dist((q.x, q.y), (p0.x, p0.y))
        into = np.array((-way[1], way[0]))  # onto the field
        down = 0.16
        for at, w, long in drips:
            v = abs(m - at) / w
            if v < 1.7:
                down = max(down, 0.16 + long * (1 - (v / 0.95) ** 4 * 0.35 if v < 0.95 else 0.65 * max(0, (1.7 - v) / 0.75) ** 5))
        near = 0.2 if down > 0.5 else 0.15
        for row, (o, y) in zip(rows, ((-CAP - 0.3, TAR_Y + 0.02), (0.02, LEFT_TOP + 0.09), (near, LEFT_TOP - 0.06), (near - 0.03, LEFT_TOP - down))):
            row.append((p.x + into[0] * o, y, p.y + into[1] * o))
    front = [(0.7, 0.5, -0.7)] * len(marks)
    uvs = [[(m / 3.2, v if r < 3 else (LEFT_TOP - rows[3][k][1]) / 3.2 + 0.35) for k, m in enumerate(marks)] for r, v in enumerate((0, 0.25, 0.32, 0))]
    surface(b, "tar", rows, uvs, [[1.0] * len(marks), [1.35] * len(marks), [1.2] * len(marks), [1.0] * len(marks)], [front] * 4, color=(300, 284, 276))


GLOB_COUNT, PUDDLE_COUNT, BUBBLE_COUNT = 3, 3, 5
PUDDLE_RADIUS = 2.4


def bubble_places():
    c = np.array(CONE)
    return [(*(c + d * np.array((math.sin(HOMEWARD + t), math.cos(HOMEWARD + t)))), size) for t, d, size in ((-0.75, 16.5, 1.1), (-0.3, 15.6, 0.8), (0.22, 16.4, 1.2), (0.6, 17.0, 0.9), (0.95, 18.5, 1.0))]


def build_tar(b):
    """What the game moves: what the volcano spits, what it leaves on the grass, and the bubbles in the pit."""
    b.part("glob", origin=(0, 0, 0), copies=[(0.8 * k, -20.0, 64.0) for k in range(GLOB_COUNT)])
    blob(b, lambda x, y, z: (x, y, z), (0, 0, 0), (0.8, 0.8, 0.8), "tar", (330, 300, 290), 9, 6, uv=(2, 1))
    b.part("bubble", origin=(0, 0, 0), copies=[(x, TAR_Y - 0.1, z, size, 0.0) for x, z, size in bubble_places()])
    blob(b, lambda x, y, z: (x, y, z), (0, 0, 0), (0.8, 0.72, 0.8), "tar", (330, 300, 290), 9, 3, low=0, uv=(2, 0.8))
    b.part("puddle", origin=(0, 0, 0), copies=[(-32.0 + 26 * k, 0.0, 66.0 + 8 * (k % 2)) for k in range(PUDDLE_COUNT)])
    n = 20
    turns = [2 * math.pi * k / n for k in range(n + 1)]
    edge = PUDDLE_RADIUS * (1 + 0.14 * bumps(np.array(turns), 95, ((7, 1.0), (4, 0.6))))
    rows = [[(share * e * math.sin(t), y, share * e * math.cos(t)) for t, e in zip(turns, edge)] for share, y in ((1.0, 0.015), (0.93, 0.09), (0.78, 0.07), (0, 0.06))]
    surface(b, "tar", rows, [[(x / 3.4, z / 3.4) for x, _, z in row] for row in rows], [[v] * (n + 1) for v in (0.8, 1.25, 1.05, 1.0)], [[(0, 1, 0)] * (n + 1)] * 4, color=(290, 268, 258))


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
    steps = 14
    line = LineString([tuple(np.array(CENTER[0]) + (4, 1)), tuple(np.array(CENTER[1]) + (0, 0.6)), (-2.6, CENTER[1][1] + 1.2)])
    base = [(p.x, p.y) for p in (line.interpolate(k / steps, normalized=True) for k in range(steps + 1))]
    ridge = bumps(np.arange(steps + 1) / (steps + 1) * 2 * math.pi, 5, ((5, 0.7), (steps + 1, 0.8)))
    rows, uvs, shades = [], [], []
    for y, back, tone, rough in ((CENTER_TOP - 0.1, 0.0, 1.1, 0), (3.2, 4.0, 1.0, 0.4), (6.8, 4.6, 0.92, 0.8), (7.3, 5.6, 0.9, 0.9), (10.4, 6.2, 1.0, 0.9), (11.0, 9.6, 1.15, 1.0), (13.4, 10.2, 1.0, 1.0), (16.2, 10.8, 1.1, 1.3), (16.6, 14.0, 1.2, 1.0)):
        rows.append([(x + 0.02 * back * x, y + (0.5 * rough * ridge[(3 * k) % (steps + 1)] if y > 4 else 0), z + back + rough * ridge[k]) for k, (x, z) in enumerate(base)])
        uvs.append([(x / 44, 1 - (y + 14) / 60) for x, _ in base])
        shades.append([tone * (1 - 0.14 * v) for v in ridge])
    out = [[(0, 0.4, -1)] * (steps + 1)]
    surface(b, "sand", rows[:2], [[(x / 8, r) for x, _ in base] for r in (0, 0.6)], shades[:2], out * 2, color=(232, 208, 194))
    surface(b, "cliff", rows[1:], uvs[1:], shades[1:], out * (len(rows) - 1), color=(186, 158, 150))
    # Dry plants: grass right behind the wall, bushes and yuccas in front of the rock, and dead trees at both ends and on top.
    # Behind the pitcher only low ones grow.
    b.part("plants")
    rng = random.Random(21)
    grass, bush, yucca, tree = range(4)

    def plant(kind, x, y, z, size, tone=1.0):
        u, v = 0.5 * (kind % 2), 0.5 * (kind // 2)
        uv = (u + 0.004, v + 0.004, u + 0.496, v + 0.496)
        if rng.random() < 0.5:
            uv = (uv[2], uv[1], uv[0], uv[3])
        c = tuple(tone * q * rng.uniform(0.94, 1.04) for q in (262, 244, 226))
        b.card("plants", (x, y - 0.06 * size, z), size, size, (-x, -z), uv, c)
    ground_line = LineString(base)
    for k in range(22):
        p = ground_line.interpolate((k + 0.5 + rng.uniform(-0.3, 0.3)) / 22, normalized=True)
        deep = rng.uniform(0.9, 1.8)
        plant(grass, p.x, 1.9 + 0.3 * deep, p.y + deep, rng.uniform(2.0, 2.9))
    for x, kind, size in ((-1.2, bush, 3.0), (3.4, grass, 2.2), (5.2, bush, 2.8), (7.6, yucca, 3.8), (9.6, grass, 2.6), (11.6, bush, 3.6), (14.2, yucca, 4.6), (16.4, bush, 3.4), (18.6, yucca, 3.6), (20.4, bush, 3.4)):
        near = min(base, key=lambda p: abs(p[0] - x))
        plant(kind, x, 2.9, near[1] + 3.0, 1.25 * size, 1.02)
    for x, kind, size in ((-1.6, tree, 7.0), (1.6, grass, 2.4), (4.0, bush, 3.0), (8.4, grass, 2.6), (10.5, yucca, 4.4), (14.0, tree, 7.5), (17.0, bush, 3.6), (19.5, yucca, 4.6)):
        near = min(base, key=lambda p: abs(p[0] - x))
        plant(kind, x, 10.8, near[1] + 7.6, size, 0.98)
    # And around the skull.
    for x, z, kind, size in ((-10.5, 108.6, grass, 2.4), (-13.0, 107.6, bush, 3.2), (-16.4, 106.6, grass, 2.6), (-19.5, 105.6, yucca, 4.4), (-22.5, 104.4, grass, 2.4), (-25.0, 103.2, bush, 3.2), (-7.0, 109.6, yucca, 4.0), (-4.6, 108.4, grass, 2.2), (-44.0, 118.0, tree, 9.0)):
        plant(kind, x, 0.2, z, size)
    # The sand that the skull lies in.
    b.part("drifts", shadow=True)
    for place, size in (((20, 0, 1), (23, 3.6, 10.5)), ((4, 0, 0), (13, 5.0, 13)), ((36, 0, 0), (7, 2.2, 7))):
        blob(b, skull_at, (place[0], SAND_LOW, place[2]), size, "sand", (255, 238, 220), 16, 4, low=0, uv=(6, 2))


def bumps(t, seed, waves):
    """Noise around a circle. t: angles. waves: (how many around it, how strong)."""
    rng = np.random.default_rng(seed)
    out = np.zeros(np.shape(t))
    for count, size in waves:
        v = rng.uniform(-1, 1, count)
        x = np.asarray(t) / (2 * math.pi) * count % count
        i = np.floor(x).astype(int)
        f = x - i
        f = f * f * (3 - 2 * f)
        out = out + size * (v[i % count] * (1 - f) + v[(i + 1) % count] * f)
    return out


def cliffs(b, radius, seed, high, steps, levels, color, foot, turns):
    """A ring of cliffs. They go back in steps, with buttresses and gullies that the rain has cut, and their edge goes up and down."""
    t = np.linspace(0, 2 * math.pi, steps + 1)
    low, tall = high
    edge = np.clip(0.5 + bumps(t, seed, ((7, 0.55), (17, 0.3), (41, 0.16))), 0, 1)
    edge = low + (tall - low) * edge * edge * (3 - 2 * edge)
    ridges = bumps(t, seed + 1, ((11, 1.0), (29, 0.75), (61, 0.45)))
    rows, uvs, shades, outs = [], [], [], []
    # How high each row is, and how far back it stands: banks go straight up, and between them are ledges.
    for r, (share, back) in enumerate(levels):
        jag = bumps(t, seed + 10 + r, ((23, 0.6), (53, 0.6)))
        up = share * edge + (0 if r in (0, len(levels) - 1) else 0.045 * tall * jag)
        out = radius + back * tall * 0.3 - foot * (1 - share) ** 3 + 0.17 * tall * ridges * (0.5 + 0.5 * share) + 0.05 * tall * jag
        rows.append([(a * math.cos(s), SAND_LOW + y, 35 + a * math.sin(s)) for a, s, y in zip(out, t, up)])
        uvs.append([(turns * k / steps, 1 - (y + 3) / 88) for k, y in enumerate(up)])
        hollow = np.clip(0.5 + 0.35 * ridges, 0, 1)  # gullies are dark, and so is the foot of a bank
        shades.append((1.14 - 0.42 * hollow) * (0.86 + 0.2 * share) * (0.86 if r % 2 and r > 0 else 1.06))
        outs.append([(-math.cos(s), 0.35, -math.sin(s)) for s in t])
    surface(b, "cliff", rows, uvs, shades, outs, color=color)


def spire(b, x, z, tall, r, seed):
    """A pillar of rock with a hard stone on its head."""
    rng = np.random.default_rng(seed)
    levels = [(0, 1.7), (0.12, 1.15), (0.34, 0.8), (0.5, 0.95), (0.68, 0.6), (0.78, 0.55), (0.82, 0.95), (0.93, 1.0), (1.0, 0.5)]
    sides = 7
    lumps = rng.uniform(0.82, 1.18, (len(levels), sides))
    rows, uvs, shades, outs = [], [], [], []
    for k, (h, size) in enumerate(levels):
        ring_ = []
        for i in range(sides + 1):
            a = 2 * math.pi * i / sides
            d = r * size * lumps[k, i % sides]
            ring_.append((x + d * math.sin(a) + 0.6 * math.sin(3 * h + seed), SAND_LOW + h * tall, z + d * math.cos(a)))
        rows.append(ring_)
        uvs.append([(0.5 * i / sides + 0.13 * seed, 1 - (h * tall + 3) / 60) for i in range(sides + 1)])
        shades.append([1.06 if size > 0.9 else 0.88] * (sides + 1))
        outs.append([(math.sin(2 * math.pi * i / sides), 0.2, math.cos(2 * math.pi * i / sides)) for i in range(sides + 1)])
    rows.append([(x, SAND_LOW + tall * 1.02, z)] * (sides + 1))
    uvs.append(uvs[-1])
    shades.append(shades[-1])
    outs.append([(0, 1, 0)] * (sides + 1))
    surface(b, "cliff", rows, uvs, shades, outs, color=(255, 244, 236))


def boulder(b, x, z, size, seed):
    rng = np.random.default_rng(seed)
    turn, long, tall = rng.uniform(0, 3), rng.uniform(1.0, 1.5), rng.uniform(0.6, 0.95)
    c, s = math.cos(turn), math.sin(turn)
    blob(b, lambda u, v, o: (x + (u * c + o * s), SAND_LOW + v, z + (o * c - u * s)), (0, 0.2 * size, 0), (size * long, size * tall, size), "cliff", (250, 226, 210), 7, 4, low=-20, uv=(0.4, 0.12))


def build_canyon(b):
    b.part("ground")
    b.ground([(Point(0, 45).buffer(260, 12).difference(FIELD), "sand", 18.0, (240, 214, 196), SAND_LOW)], shapely.Polygon())
    b.part("canyon", shadow=True)
    cliffs(b, 166, 3, (26, 54), 100, ((0, 0), (0.16, 0.08), (0.42, 0.16), (0.47, 0.34), (0.74, 0.42), (0.79, 0.6), (1.0, 0.68)), (255, 244, 236), 13, 7)
    cliffs(b, 214, 8, (56, 88), 64, ((0, 0), (0.55, 0.1), (0.62, 0.3), (0.84, 0.36), (1.0, 0.44)), (236, 206, 214), 0, 6)
    b.part("spires", shadow=True)
    for k, (angle, away, tall, r) in enumerate(((-39, 160, 40, 5.0), (-42.5, 168, 28, 4.2), (14, 176, 34, 4.4), (38, 160, 44, 5.4), (43, 166, 30, 4.4), (-58, 150, 36, 5.0))):
        spire(b, away * math.sin(math.radians(angle)), away * math.cos(math.radians(angle)), tall, r, k + 1)
    # Fallen rocks at the foot of the cliffs and around the skull, dry bushes between them.
    b.part("litter")
    for k, (x, z, size) in enumerate(((-41, 112, 2.6), (-46, 116, 1.8), (-20, 109.5, 1.5), (-13.5, 109.0, 1.1), (-60, 128, 4.0), (-72, 118, 3.0), (52, 142, 4.4), (70, 128, 3.2), (-5, 152, 4.0), (18, 150, 3.0))):
        boulder(b, x, z, size, 40 + k)
    rng = random.Random(4)
    for k in range(26):
        t = math.radians(rng.uniform(-62, 242))
        r = rng.uniform(126, 144)
        x, z = r * math.cos(t), 35 + r * math.sin(t)
        size = rng.uniform(3, 5)
        b.card("scrub", (x, SAND_LOW, z), size, size, (-x, 35 - z), color=(255, 240, 220))


WEED_COUNT, WEED_RADIUS = 3, 1.05


def build_tumbleweeds(b):
    """Balls of dry twigs, which the game rolls through the outfield. One sees through the outer one to the darker one inside."""
    b.part("tumbleweed", origin=(0, 0, 0), copies=[(-30.0 + 30.0 * k, WEED_RADIUS, 62.0 + 9 * (k % 2)) for k in range(WEED_COUNT)])
    for r, shade, sides, rings in ((0.72, 0.55, 8, 4), (1.0, 1.0, 10, 6)):
        blob(b, lambda x, y, z: (x, y, z), (0, 0, 0), (WEED_RADIUS * r * 1.06, WEED_RADIUS * r * 0.94, WEED_RADIUS * r), "tumbleweed", tuple(shade * v for v in (262, 246, 226)), sides, rings, uv=(2, 1))
    # Pieces of one that has burst.
    b.part("twig", origin=(0, 0, 0), copies=[(0.5 * k, -20.0, 60.0) for k in range(8)])
    b.quad("tumbleweed", (-0.3, 0, -0.22), (0.3, 0, -0.22), (0.3, 0, 0.22), (-0.3, 0, 0.22), (0, 0, 0.4, 0.3), (262, 246, 226), lit=False, normal=(0, 1, 0), both_sides=True)


def build_poles(b):
    b.part("poles")
    for s in (-1, 1):
        x, z = np.array(RIGHT_POLE if s > 0 else LEFT_POLE) + (0.15 * s, 0.15)
        for k in range(4):  # long bones on top of each other, tied with rope
            long_bone(b, (x, 0.4 + 5.0 * k, z), (x, 4.9 + 5.0 * k, z), 0.34, (280, 274, 254), 6)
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


def rib_curve(k):
    """The middle of a rib, from the ground up."""
    (x, z), way = rib_places()[k]
    top = spine_line()[0][k][1]
    grow = top / RIB_HIGH
    return [(x + way[0] * d, y, z + way[1] * d) for d, y in ((-0.05, 0.0), (-0.05, 2.0), (0.25, 4.3), (2.4, 11.0 * grow), (7.6, 18.2 * grow))]


def build_collision():
    c = Collision()
    up = np.array((0, 1.0, 0))

    def ground(area, kind, y=0.0):
        for t in shapely.constrained_delaunay_triangles(area).geoms:
            if t.area > 1e-4:
                c.triangle([(x, y, z) for x, z in list(t.exterior.coords)[:3]], kind, up)

    def wall(path, low, tall, kind):
        """An upright wall that stops what comes from the left of its path."""
        for (ax, az), (bx, bz) in zip(path, path[1:]):
            c.quad((ax, low, az), (bx, low, bz), (bx, tall, bz), (ax, tall, az), kind, (-(bz - az), 0, bx - ax))

    fair = Polygon([(0, 0), (400, 400), (-400, 400)])
    dirt, _, track = field_areas()
    dirt = unary_union([dirt, track])
    sides, z = 16, 18.4
    rings = [[(r * math.sin(2 * math.pi * k / sides), y, z + r * math.cos(2 * math.pi * k / sides)) for k in range(sides + 1)] for r, y in MOUND]
    for low, tall in zip(rings, rings[1:]):
        for k in range(sides):
            c.quad(low[k], low[k + 1], tall[k + 1], tall[k], DIRT, up)
    flat = FIELD.difference(Polygon([(px, pz) for px, _, pz in rings[0][:-1]]))
    for area, kind in ((dirt.intersection(flat), DIRT), (flat.difference(dirt), GRASS)):
        ground(area.intersection(fair), kind)
        ground(area.difference(fair), kind | FOUL_SIDE)
    outside = Polygon([(-150, -100), (150, -100), (150, 250), (-150, 250)]).difference(FIELD)
    ground(outside.intersection(fair), STRUCTURE, -0.05)
    ground(outside.difference(fair), STRUCTURE | FOUL_SIDE, -0.05)

    # The outfield wall. What lands behind its edge is a home run.
    behind, deep = offset(WALL_PATH, CAP), offset(LEFT, SETBACK)
    first = len(WALL_PATH) - 1 - LEFT_COUNT
    for k, (p, q, (t0, t1)) in enumerate(zip(WALL_PATH, WALL_PATH[1:], TOPS)):
        c.quad((p[0], 0, p[1]), (q[0], 0, q[1]), (q[0], t1, q[1]), (p[0], t0, p[1]), WALL, (-(q[1] - p[1]), 0, q[0] - p[0]))
        d, e = deep[k - first : k - first + 2] if k >= first else behind[k : k + 2]
        c.quad((p[0], t0, p[1]), (q[0], t1, q[1]), (e[0], t1, e[1]), (d[0], t0, d[1]), STRUCTURE, up)
    wall(deep[SEATS_FROM:], 0, LEFT_TOP + 0.5, STRUCTURE)
    # The tar behind it, and the volcano.
    far = offset(LEFT, 14.0)
    for k in range(SEATS_FROM):
        c.quad(*((x, LEFT_TOP, z) for x, z in (deep[k], deep[k + 1], far[k + 1], far[k])), STRUCTURE, up)
    ring = [HOMEWARD + math.radians(20 * k) for k in range(-6, 7)]
    for t0, t1 in zip(ring, ring[1:]):
        for (d0, y0), (d1, y1) in (((FOOT, TAR_Y - 0.5), (7.5, 8.2)), ((7.5, 8.2), (LIP, LIP_Y - 1))):
            c.quad(*((CONE[0] + d * math.sin(t), y, CONE[1] + d * math.cos(t)) for t, d, y in ((t0, d0, y0), (t1, d0, y0), (t1, d1, y1), (t0, d1, y1))), STRUCTURE, (math.sin(t0), 0.6, math.cos(t0)))

    # The ribs. In front of the wall they are round, and a ball that hits one above it is a home run.
    for k, ((x, z), way) in enumerate(rib_places()):
        along, curve_ = np.array((-way[1], way[0])), rib_curve(k)
        rows = []
        for px, y, pz in [curve_[0], (curve_[2][0], RIGHT_TOP, curve_[2][2])] + curve_[3:]:
            turns = np.linspace(-math.pi / 2, math.pi / 2, 7)
            rows.append([(px + RIB_RADIUS * (along[0] * math.sin(t) - way[0] * math.cos(t)), y, pz + RIB_RADIUS * (along[1] * math.sin(t) - way[1] * math.cos(t))) for t in turns])
        for r, (low, tall) in enumerate(zip(rows, rows[1:])):
            for i in range(6):
                t = (turns[i] + turns[i + 1]) / 2
                n = along * math.sin(t) - way * math.cos(t)
                c.quad(low[i], low[i + 1], tall[i + 1], tall[i], STRUCTURE if r else UNCLIMBABLE, (n[0], 0, n[1]))

    # The seats all around, their back wall and the wall in front of them on the foul side.
    foul = STRUCTURE | FOUL_SIDE
    wall(FOUL, 0, FOUL_TOP, UNCLIMBABLE | FOUL_SIDE)
    path, front, heights = bowl_paths()
    back = offset(front, ROW_RUN * ROWS)
    for k in range(len(front) - 1):
        side = foul if not fair.contains(Point((front[k][0] + front[k + 1][0]) / 2, (front[k][1] + front[k + 1][1]) / 2)) else STRUCTURE
        h0, h1 = heights[k], heights[k + 1]
        (ax, az), (bx, bz), (cx, cz), (dx, dz) = front[k], front[k + 1], back[k + 1], back[k]
        if side == foul or k >= LEFT_COUNT - SEATS_FROM:
            c.quad((path[k][0], h0, path[k][1]), (path[k + 1][0], h1, path[k + 1][1]), (bx, h1, bz), (ax, h0, az), side, up)
        rise = 0.55 + ROW_RISE * (ROWS - 1)
        c.quad((ax, h0 + 0.5, az), (bx, h1 + 0.5, bz), (cx, h1 + rise, cz), (dx, h0 + rise, dz), side, up)
        c.quad((dx, h0 + rise, dz), (cx, h1 + rise, cz), (cx, h1 + rise + 2.4, cz), (dx, h0 + rise + 2.4, dz), side, (-(cz - dz), 0, cx - dx))

    # What stands behind center field: the ledge and the skull.
    wall([(20.0, CENTER[0][1] + 7.0), (-2.5, CENTER[1][1] + 7.0)], -0.05, 16.0, STRUCTURE)
    p, q = (skull_at(s, 0, 5.0) for s in (0, SKULL_LONG))
    wall([(p[0], p[2]), (q[0], q[2])], -0.05, 23.0, STRUCTURE)

    # The poles, a little inside the corners so that they belong to fair ground.
    for (x, z), top in ((LEFT_POLE, LEFT_TOP), (RIGHT_POLE, RIGHT_TOP)):
        r = 0.35
        square = [(x - r, z - r), (x - r, z + r), (x + r, z + r), (x + r, z - r), (x - r, z - r)]
        for (ax, az), (bx, bz) in zip(square, square[1:]):
            c.quad((ax, top, az), (bx, top, bz), (bx, 20.0, bz), (ax, 20.0, az), FOUL_LINE, ((ax + bx) / 2 - x, 0, (az + bz) / 2 - z))
    return c


FORMATS = {name: (CI8, False) for name in ("scoreboard", "crowd0", "crowd1", "crowd2", "fans", "grass_edge", "chalk", "plate", "awning", "scrub", "frill", "tumbleweed", "crest")}
MIPMAPS = ("grass", "dirt", "sand", "bone", "sandstone", "fossil_wall", "basalt", "slag", "tar", "bone_cap", "bench", "cliff", "canvas", "timber", "dig", "skull")

# The pictures that the game changes come first in the file (src/game/mods/park_show.c).
CROWD = ("crowd0", "crowd1", "crowd2", "fans")
FIRST = CROWD + ("scoreboard",)
STRIPS = True  # the smaller way to write the models


def round_off(parts):
    """Shades and places in the pictures that are almost the same become the same, which makes the file smaller."""
    for part in parts:
        for (tex, *_), corners in part.groups.items():
            if tex in FIRST or tex in ("dark", "sky"):
                continue
            for i, (p, (u, v), color) in enumerate(corners):
                corners[i] = (p, (round(u * 128) / 128, round(v * 128) / 128), tuple(min(255, (c + 4) // 8 * 8) for c in color[:3]) + color[3:])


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
    build_rib_dirt(b)
    build_skull(b)
    build_center(b)
    build_bowl(b)
    build_dugouts(b)
    build_poles(b)
    build_tumbleweeds(b)
    build_volcano(b)
    build_tar(b)
    lay_ground(b.parts)
    round_off(b.parts)
    images = textures(game)
    for name, amounts in SOFT.items():
        images[name] = soften(images[name], *amounts)
    return b, {name: (img, *FORMATS.get(name, (CMPR, name in MIPMAPS))) for name, img in images.items()}


if __name__ == "__main__":
    # The tables of src/game/mods/boneyard.c.
    def pairs(name, points, count=""):
        print(f"static const VecXZ {name}[{count}] = {{")
        texts = [f"{{ {x:.2f}f, {z:.2f}f }}" for x, z in points]
        for k in range(0, len(texts), 6):
            print("    " + ", ".join(texts[k : k + 6]) + ",")
        print("};")
    pairs("ribs", [p for p, _ in rib_places()], "RIB_COUNT")
    print("LEFT_TOP", round(LEFT_TOP, 3), "RIB_RADIUS", RIB_RADIUS, "TAR_Y", round(TAR_Y, 3), "CONE", CONE, "LIP_Y", LIP_Y)
    pairs("bubbles", [p[:2] for p in bubble_places()], "BUBBLE_COUNT")
    print([p[2] for p in bubble_places()], "left:", LEFT)
    print("center:", CENTER, "right:", RIGHT[-1], "poles:", LEFT_POLE)
