"""The Magikoopa Magic House: Tropicana Field's walls at 85% of their distance, as a wizard's study at night, seen by somebody
very small. Its walls are bookcases, and the roof is a sky full of painted stars."""

import math
import os
import random

import numpy as np
import shapely
from PIL import Image, ImageDraw, ImageFilter
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

import toolshed
from bro import Bro
from character import turn_to
from magic_textures import DIGIT_HEIGHT, SCOREBOARD, own_textures
from mesh import Builder, offset, resample
from pinthouse import soften
from stadium_file import CI8, CMPR, DIRT, FOUL as FOUL_SIDE, FOUL_LINE, GRASS, STRUCTURE, UNCLIMBABLE, WALL, Collision
from toolshed import BASE, BASES, CORNER_RADIUS, FAN_PITCH, FAN_SCALE, HOME_RADIUS, MOUND, SINK, SMALL, add_fans, picture, rect

FT = 0.3048 * 0.85  # one foot of the real park


def feet(x, z):
    return (x * FT, z * FT)


# The outfield wall, from the right field pole to the left field pole: 322, 370, 404, 404, 370 and 315 feet away.
RIGHT_POLE = feet(227.7, 227.7)
RIGHT_CENTER = feet(157, 335)
CENTER_RIGHT = feet(50, 401)
CENTER_LEFT = feet(-50, 401)
LEFT_CENTER = feet(-157, 335)
LEFT_POLE = feet(-222.7, 222.7)
WALL_PATH = [RIGHT_POLE, RIGHT_CENTER, CENTER_RIGHT, CENTER_LEFT, LEFT_CENTER, LEFT_POLE]
WALL_TOP = 11 * 0.3048  # its real height
FOUL_TOP = 1.5

# The foul side of the field from the left field pole around home plate to the right field pole.
FOUL_LEFT = [LEFT_POLE, (-51.5, 41.0), (-37.0, 15.0), (-29.0, -5.0), (-19.0, -17.0), (-7.0, -22.0)]
FOUL = FOUL_LEFT + [(-x, z) for x, z in reversed(FOUL_LEFT[1:])] + [RIGHT_POLE]
FIELD = Polygon(FOUL + WALL_PATH[1:-1])


def frame(a, c, share):
    """A spot on the wall: (middle, the way into the field, the direction from right to left along the wall)."""
    a, c = np.array(a), np.array(c)
    along = (c - a) / np.linalg.norm(c - a)
    return a + (c - a) * share, np.array((-along[1], along[0])), along


# The hazards, as in src/game/mods/magic_house.c.
PIPES = 8
PIPE_TOPS = [3.6 + 0.6 * k for k in range(PIPES)]  # the wall is as high as the pipe that stands on it
PIPE_FOOT = 2.5  # the mouths are under this
PIPE_COLUMN = math.dist(RIGHT_POLE, RIGHT_CENTER) / PIPES
FIRE_MIDDLE, FIRE_OUT, FIRE_ALONG = frame(LEFT_CENTER, LEFT_POLE, 0.5)
FIRE_HALF, FIRE_HEIGHT, FIRE_DEPTH = 3.2, 2.9, 2.6
SURROUND = 5.2  # half of the fireplace's width
CHIMNEY_TOP, CHIMNEY_BACK = 15.0, 2.6
HAT_MIDDLE, HAT_OUT, HAT_ALONG = frame(CENTER_RIGHT, CENTER_LEFT, 0.5)
HAT_HALF, HAT_HEIGHT = 4.0, 4.3
BRIM_HALF, BRIM_TOP = 7.4, 6.0
CHANDELIER, CHANDELIER_RADIUS = (6.0, 17.5, 82.0), 4.4

EVENING = (0.96, 0.86, 0.8)
WOOD, WARM = (255, 244, 236), (255, 246, 236)
PIPE_COLOR = (350, 338, 310)
LOWER_ROWS, UPPER_ROWS, BLEACHER_ROWS = 6, 5, 7
HIDDEN = -30.0

# The room: its corners from the right side of home plate to the left, with the back wall behind center field.
ROOM = [(-96, -58), (96, -58), (96, 104), (52, 148), (-52, 148), (-96, 104), (-96, -58)]
ROOM_TOP = 36.0
CASE_TOP = 11.0  # the bookcases end behind the crowd, and the wall over them is plain


# The crowd

CROWD_ROWS = [
    [(0, 0), (64, 1), (128, 2), (192, SMALL), (224, SMALL + 1)],
    [(0, 0), (64, 1), (128, 2), (192, SMALL + 2), (224, SMALL + 3)],
    [(0, 0), (64, 1), (128, 2), (192, SMALL + 1), (224, SMALL)],
]
FAN_COLORS = ("blue", "red", "green")
NARROW_FANS = ((7, 0), (0, 0), (6, 4), (1, 0))  # a Boo, a Shy Guy, a yellow Shy Guy and a Goomba
KOOPA_ARMS = (17, 23)


def wand(d, x, y, size, turn):
    """A Magikoopa's wand, held at x, y."""
    c, s = math.cos(turn), math.sin(turn)

    def at(px, py):
        return ((x + (px * c - py * s) * size) * FAN_SCALE, (y + (px * s + py * c) * size) * FAN_SCALE)
    for wide, color in ((0.17, (44, 22, 40, 255)), (0.08, (232, 186, 92, 255))):
        d.line([at(0, 0.3), at(0, -0.72)], fill=color, width=round(wide * size * FAN_SCALE))
    for r, color in ((0.27, (44, 22, 40, 255)), (0.2, (226, 60, 62, 255)), (0.09, (255, 190, 180, 255))):
        px, py = at(0, -0.86) if r > 0.1 else at(-0.06, -0.93)
        d.ellipse([px - r * size * FAN_SCALE, py - r * size * FAN_SCALE, px + r * size * FAN_SCALE, py + r * size * FAN_SCALE], fill=color)


def koopa_fans(game, color):
    """Four pictures of a Magikoopa who waves a wand."""
    name = f"magikoopa_{color}/model_lod"
    model = Bro(game.file(name))
    images = {n: np.asarray(game(name, n)) for n in {t[0][0] for t in model.triangles}}
    out = []
    for up, other, yaw in ((0.0, 0.2, 0.0), (0.5, 0.5, 0.2), (0.95, 0.9, 0.0), (0.5, 0.5, -0.2)):
        img, joints = picture(model, images, 64, {
            KOOPA_ARMS[0]: turn_to((1, 0, 0), (math.cos(up), -math.sin(up), -0.35)),
            KOOPA_ARMS[1]: turn_to((-1, 0, 0), (-math.cos(other), -math.sin(other), -0.3))}, yaw, FAN_PITCH)
        shoulder, hand = np.array(joints[17]), np.array(joints[19] if 19 in joints else joints[18])
        way = (hand - shoulder) / (np.linalg.norm(hand - shoulder) or 1)
        x, y = (hand + way * 14) / FAN_SCALE
        wand(ImageDraw.Draw(img), min(max(x, 6), 57), max(y, 17), 15, -0.55 + up * 0.55)
        a = np.asarray(img.resize((64, 64), Image.BOX)).copy()
        a[..., 3] = np.where(a[..., 3] > 110, 255, 0)
        a[a[..., 3] == 0] = 0
        out.append(Image.fromarray(a))
    return out


def crowd_textures(game):
    """Four pictures of each fan, which the game puts together into moving rows (src/game/mods/park_show.c)."""
    source = game("mario_stadium", 3)
    sheet = Image.new("RGBA", toolshed.FAN_SHEET)
    for kind, color in enumerate(FAN_COLORS):
        for pose, fan in enumerate(koopa_fans(game, color)):
            sheet.paste(fan, (64 * pose, 64 * kind))
    for i, (column, row) in enumerate(NARROW_FANS):
        for pose in range(4):
            fan = source.crop((32 * column, 64 * (row + pose), 32 * column + 32, 64 * (row + pose) + 64))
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


CREST = 256  # pixels


def grass_crest(folder):
    """The paint on the grass in center field: the official drawing of a Magikoopa on a broom, in front of the moon."""
    size = 1024
    out = Image.new("RGBA", (size, size))
    pen = ImageDraw.Draw(out)

    def disc(x, y, r, color):
        pen.ellipse([x - r, y - r, x + r, y + r], fill=color)
    disc(512, 512, 490, (246, 236, 208, 255))
    disc(512, 512, 470, (62, 54, 118, 255))
    disc(512, 512, 400, (246, 224, 158, 255))
    for x, y, r in ((330, 300, 60), (690, 760, 74), (420, 800, 38), (740, 330, 34)):
        disc(x, y, r, (232, 206, 138, 255))
    for k in range(10):
        t = 2 * math.pi * k / 10 + 0.31
        x, y = 512 + 435 * math.cos(t), 512 + 435 * math.sin(t)
        pen.polygon([(x + (24 if j % 2 == 0 else 10) * math.sin(math.pi * j / 5), y - (24 if j % 2 == 0 else 10) * math.cos(math.pi * j / 5)) for j in range(10)], fill=(246, 224, 158, 255))
    path = os.path.join(folder or "", "Kamek-2D-shaded.png")
    if folder and os.path.exists(path):
        art = Image.open(path).convert("RGBA")
        art = art.resize((900, round(art.height * 900 / art.width)), Image.LANCZOS)
        around = art.getchannel("A").filter(ImageFilter.MaxFilter(19)).point(lambda v: 255 * (v > 127))
        edge = Image.new("RGBA", art.size, (246, 236, 208, 255))
        at = (62, (size - art.height) // 2)
        out.paste(edge, at, around)
        out.alpha_composite(art, at)
    a = np.asarray(out.resize((CREST, CREST), Image.LANCZOS)).astype(float)
    blades = np.random.default_rng(5).random((CREST, CREST))
    blades = 0.5 * blades + 0.5 * np.roll(blades, 1, 0)
    green = np.array((86, 122, 40))
    rgb = a[..., :3] * (0.86 + 0.14 * blades)[..., None] * 0.86 + green * 0.14
    solid = a[..., 3] > 110 + 30 * blades
    rgb[~solid] = green
    return Image.fromarray(np.dstack([rgb, solid * 255.0]).clip(0, 255).astype(np.uint8))


def textures(game):
    out = own_textures()
    out.update(crowd_textures(game))
    out["crest"] = grass_crest(game.art)
    for name, (stadium, number) in {
        "grass": ("mario_stadium", 12), "plate": ("mario_stadium", 21), "base": ("mario_stadium", 22), "chalk": ("mario_stadium", 20),
        "stone": ("bowsers_castle", 14),
    }.items():
        out[name] = game(stadium, number)
    return out


# The field

SOFT = {"grass": (0.6, 0.6, 0.94), "grass_edge": (0.58, 0.7, 0.92), "dust": (0.8, 0.6, 0.98), "carpet": (0.8, 0.8, 0.98), "rug": (0.85, 0.9, 1.0),
        "mound": (0.8, 0.6, 0.98), "stone": (0.55, 0.9, 1.05)}
GRASS_COLOR = (226, 240, 214)
GAP = 1.3


def field_areas():
    """The infield, the turf inside the bases and the warning track."""
    dirt, turf, _ = toolshed.field_areas()
    return dirt, turf, FIELD.difference(FIELD.buffer(-3.8, join_style=2))


CREST_Z, CREST_WIDTH, CREST_LENGTH = 72.0, 23.0, 27.0


def build_field(b):
    b.part("field", shadow=True)
    infield, turf, track = field_areas()
    lawn = FIELD.difference(track).difference(infield).difference(turf)
    # Mowed in stripes that run out from home plate.
    stripes = []
    for k in range(-4, 5, 2):
        a, c = math.radians(11 * k - 5.5), math.radians(11 * k + 5.5)
        stripes.append((Polygon([(0, 0), (160 * math.sin(a), 160 * math.cos(a)), (160 * math.sin(c), 160 * math.cos(c))]).intersection(lawn).buffer(0), 0.87))
    b.ground([(infield, "dust", 6.0, (255, 255, 255), 0), (turf, "grass", 5.0, tuple(v * 0.9 for v in GRASS_COLOR), 0),
              (track, "carpet", 7.0, (240, 236, 244), 0), (lawn, "grass", 5.0, GRASS_COLOR, 0)], shapely.Polygon(), stripes)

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
                           (u, 0.04, u2, 0.95), tuple(np.array(GRASS_COLOR) * 0.96), wrap=(1, 0), normal=(0, 1, 0))
                    u = u2
    light = b.light((0, 1, 0))
    for (x, z), r in zip(BASES, (HOME_RADIUS, *(CORNER_RADIUS,) * 3)):
        c = tuple(np.array((236, 232, 240)) * light)
        uv = [(0.5 + 0.5 * math.sqrt(2) * math.cos(math.pi * (k + 0.5) / 2), 0.5 + 0.5 * math.sqrt(2) * math.sin(math.pi * (k + 0.5) / 2)) for k in range(4)]
        spots = [(x + r * math.sqrt(2) * math.cos(math.pi * (k + 0.5) / 2), 0.02, z + r * math.sqrt(2) * math.sin(math.pi * (k + 0.5) / 2)) for k in range(4)]
        for tri in ((0, 1, 2), (0, 2, 3)):
            b.triangle("rug", [spots[k] for k in tri], [uv[k] for k in tri], (c, c, c), (0, 0), (0, 1, 0))

    b.part("field_crest", shadow=True)
    x, z0, z1 = CREST_WIDTH / 2, CREST_Z - CREST_LENGTH / 2, CREST_Z + CREST_LENGTH / 2
    b.quad("crest", (-x, 0.035, z0), (x, 0.035, z0), (x, 0.035, z1), (-x, 0.035, z1), wrap=(0, 0), normal=(0, 1, 0), color=(224, 222, 226))

    b.part("field_lines", shadow=True)
    y, chalk = 0.03, (255, 255, 255)

    def line(x0, z0, x1, z1, width):
        length = math.hypot(x1 - x0, z1 - z0)
        nx, nz = -(z1 - z0) / length * width / 2, (x1 - x0) / length * width / 2
        b.quad("chalk", (x0 - nx, y, z0 - nz), (x1 - nx, y, z1 - nz), (x1 + nx, y, z1 + nz), (x0 + nx, y, z0 + nz), (0, 0.1, length / 2, 0.9), chalk, wrap=(1, 0), normal=(0, 1, 0))
    for s in (1, -1):
        pole = RIGHT_POLE if s > 0 else LEFT_POLE
        line(s * 1.55, 1.55, pole[0], pole[1], 0.26)
        for x in (0.84, 2.69):
            line(s * x, -1.51, s * x, 1.51, 0.17)
        for z in (-1.42, 1.42):
            line(s * 0.84, z, s * 2.69, z, 0.17)
        line(s * 1.17, -3.66, s * 1.17, -1.5, 0.17)
    line(-1.17, -3.57, 1.17, -3.57, 0.17)
    c = tuple(np.array(chalk) * light)
    corners = [(-0.58, 1.17), (0.58, 1.17), (0.58, 0.6), (0.0, 0.02), (-0.58, 0.6)]
    for i in range(1, 4):
        tri = [corners[0], corners[i], corners[i + 1]]
        b.triangle("plate", [(x, 0.04, z) for x, z in tri], [((x + 0.58) / 1.16, (1.17 - z) / 1.15) for x, z in tri], (c, c, c), (0, 0), (0, 1, 0))
    b.dome("mound", (0, 0, 18.4), MOUND, 18)
    b.box("base", (0, 0.21, 18.4), (0.7, 0.05, 0.2), tile=1)
    for x, z in ((BASE - 0.35, BASE), (0, 2 * BASE), (-BASE + 0.35, BASE)):
        b.box("base", (x, 0, z), (0.55, 0.14, 0.55), math.pi / 4, tile=0.55)


# The walls

def at_wall(spot, side, front, y):
    """side: along the wall, from right to left. front: into the field."""
    m, out, along = spot
    p = m + along * side + out * front
    return (p[0], y, p[1])


def flat_at(spot, side, front):
    x, _, z = at_wall(spot, side, front, 0)
    return (x, z)


def arch_shape(half, height, sides=12, foot=0.0):
    """Points of an opening with a round top, from its right foot to its left one: (side, y)."""
    return [(half, foot)] + [(half * math.cos(math.pi * k / sides), foot + (height - foot) * math.sin(math.pi * k / sides)) for k in range(1, sides)] + [(-half, foot)]


def build_organ(b):
    """Eight brass pipes in the right field wall, short by the pole and tall toward right center."""
    b.part("organ", shadow=True)
    for k in range(PIPES):
        spot = frame(RIGHT_POLE, RIGHT_CENTER, (k + 0.5) / PIPES)
        half, top = PIPE_COLUMN / 2, PIPE_TOPS[k]
        p, q = flat_at(spot, -half, 0), flat_at(spot, half, 0)
        # The case: a foot with a mouth in it, and the pipe above that.
        mouth = arch_shape(1.15, 1.95, 8)
        outer = [(half, 0), (half, PIPE_FOOT)] + [(half - 2 * half * i / 4, PIPE_FOOT) for i in range(1, 4)] + [(-half, PIPE_FOOT), (-half, 0)]
        ring = Polygon([(-x, y) for x, y in outer]).difference(Polygon([(-x, y) for x, y in mouth]))
        for t in shapely.constrained_delaunay_triangles(ring).geoms:
            pts = list(t.exterior.coords)[:3]
            c = tuple(np.array(WARM) * b.light((spot[1][0], 0, spot[1][1])))
            b.triangle("walnut", [at_wall(spot, x, 0, y) for x, y in pts], [(x / 4, y / 4) for x, y in pts], (c, c, c), normal=(spot[1][0], 0, spot[1][1]))
        for (x0, y0), (x1, y1) in zip(mouth, mouth[1:]):
            n = -np.array((spot[1][0], 0, spot[1][1]))
            b.quad("dark", at_wall(spot, x0, -1.2, y0), at_wall(spot, x1, -1.2, y1), at_wall(spot, x1, 0, y1), at_wall(spot, x0, 0, y0), lit=False, both_sides=True)
            b.quad("gold", at_wall(spot, x0, 0.05, y0), at_wall(spot, x1, 0.05, y1), at_wall(spot, x1 * 1.17, 0.05, y1 * 1.1), at_wall(spot, x0 * 1.17, 0.05, y0 * 1.1), normal=-n)
        b.quad("dark", at_wall(spot, 1.2, -1.2, 0), at_wall(spot, -1.2, -1.2, 0), at_wall(spot, -1.2, -1.2, 2), at_wall(spot, 1.2, -1.2, 2), lit=False, both_sides=True)
        b.strip("gold", (flat_at(spot, -half, 0.1), flat_at(spot, half, 0.1)), PIPE_FOOT - 0.12, PIPE_FOOT + 0.18, 2)
        b.band("gold", (flat_at(spot, -half, 0.1), flat_at(spot, half, 0.1)), (flat_at(spot, -half, -1.6), flat_at(spot, half, -1.6)), PIPE_FOOT + 0.18, PIPE_FOOT + 0.18, 2)
        # Its back, as high as the pipe.
        b.strip("walnut", (flat_at(spot, -half, -1.5), flat_at(spot, half, -1.5)), PIPE_FOOT, top + 0.02, 4, dark=(0.3, 0.45))
        b.band("walnut", (flat_at(spot, -half, -1.5), flat_at(spot, half, -1.5)), (flat_at(spot, -half, -2.2), flat_at(spot, half, -2.2)), top, top, 4)
        b.strip("walnut", (flat_at(spot, half, -2.2), flat_at(spot, -half, -2.2)), 0, top, 4)
        for s, low in ((-half, 0 if k == 0 else PIPE_TOPS[k - 1]), (half, 0 if k == PIPES - 1 else top)):
            if low < top:
                b.strip("walnut", (flat_at(spot, s, -2.2), flat_at(spot, s, 0)), low, top, 4, both_sides=True)
        # Thin pipes between the big ones.
        for s in (-1.75, 1.75):
            x, _, z = at_wall(spot, s, -0.62, 0)
            b.lathe("pipe", (x, PIPE_FOOT + 0.1, z), [(0.1, 0), (0.3, 0.45), (0.3, (top - PIPE_FOOT) * 0.8)], 6, (2, 1), PIPE_COLOR, cap="dark")
    for k in range(PIPES):
        # Each big pipe is a model, so that it can shake.
        spot = frame(RIGHT_POLE, RIGHT_CENTER, (k + 0.5) / PIPES)
        x, _, z = at_wall(spot, 0, -1.0, 0)
        b.part(f"pipe{k}", origin=(0, 0, 0), copies=[(x, PIPE_FOOT + 0.15, z)])
        high = PIPE_TOPS[k] - PIPE_FOOT + 0.75
        b.lathe("pipe", (0, 0, 0), [(0.35, 0), (1.18, 0.7), (1.18, high - 0.3), (1.3, high - 0.28), (1.3, high)], 12, (3, 1), PIPE_COLOR, cap="dark")
        # The slot that the sound comes out of.
        turn = np.array((spot[1][0], 0, spot[1][1]))
        side = np.array((-turn[2], 0, turn[0]))
        for w, h0, h1, d, tex in ((0.52, 0.72, 1.12, 1.2, "dark"),):
            m = turn * d
            b.quad(tex, m - side * w + (0, h0, 0), m + side * w + (0, h0, 0), m + side * w * 0.8 + (0, h1, 0), m - side * w * 0.8 + (0, h1, 0), lit=False, normal=turn)


def build_fireplace(b):
    """The fireplace in the left field wall, with a chimney over the seats."""
    b.part("fireplace", shadow=True)
    spot = (FIRE_MIDDLE, FIRE_OUT, FIRE_ALONG)
    n = (FIRE_OUT[0], 0, FIRE_OUT[1])
    front = arch_shape(FIRE_HALF, FIRE_HEIGHT, 10, 1.4)
    front = [(FIRE_HALF, 0)] + front + [(-FIRE_HALF, 0)]
    ring = Polygon([(-SURROUND, 0), (SURROUND, 0), (SURROUND, WALL_TOP), (-SURROUND, WALL_TOP)]).difference(Polygon(front))
    c = tuple(np.array(WARM) * b.light(np.array(n)))
    for t in shapely.constrained_delaunay_triangles(ring).geoms:
        pts = list(t.exterior.coords)[:3]
        b.triangle("stone", [at_wall(spot, x, 0.0, y) for x, y in pts], [(x / 4, -y / 4) for x, y in pts], (c, c, c), normal=n)
    for (x0, y0), (x1, y1) in zip(front, front[1:]):
        glow = [(250, 150, 80)] * 2 + [(120, 66, 60)] * 2
        p = [at_wall(spot, x0, -FIRE_DEPTH, y0), at_wall(spot, x1, -FIRE_DEPTH, y1), at_wall(spot, x1, 0, y1), at_wall(spot, x0, 0, y0)]
        for tri in ((0, 1, 2), (0, 2, 3)):
            b.triangle("stone", [p[k] for k in tri], [((0, 0), (0.4, 0), (0.4, 0.6), (0, 0.6))[k] for k in tri], [glow[k] for k in tri])
    b.quad("stone", at_wall(spot, -FIRE_HALF, -FIRE_DEPTH, 0), at_wall(spot, FIRE_HALF, -FIRE_DEPTH, 0), at_wall(spot, FIRE_HALF, -FIRE_DEPTH, FIRE_HEIGHT), at_wall(spot, -FIRE_HALF, -FIRE_DEPTH, FIRE_HEIGHT),
           (0, 0, 1.6, 0.8), (255, 150, 84), (1.0, 0.5), lit=False, both_sides=True)
    b.band("stone", [flat_at(spot, -FIRE_HALF, 0), flat_at(spot, FIRE_HALF, 0)], [flat_at(spot, -FIRE_HALF, -FIRE_DEPTH), flat_at(spot, FIRE_HALF, -FIRE_DEPTH)], 0.03, 0.03, 4, (240, 150, 100), lit=False)
    # Logs at the back, where the ball doesn't stop.
    for side, y, tilt in ((-0.9, 0.35, 0.1), (0.9, 0.35, -0.1), (0.0, 0.85, 0.05)):
        b.beam("walnut", at_wall(spot, side - 1.5, -1.9, y - tilt), at_wall(spot, side + 1.5, -2.0, y + tilt), 0.55, color=(230, 150, 110), lit=False)
    # Two pillars and the mantel, with a clock's place kept free over it.
    for s in (-1, 1):
        x, _, z = at_wall(spot, s * (SURROUND - 0.55), -0.45, 0)
        b.box("walnut", (x, 0, z), (1.1, WALL_TOP, 1.1), math.atan2(FIRE_OUT[0], FIRE_OUT[1]), tile=3, color=WARM)
    x, _, z = at_wall(spot, 0, -1.1, 0)
    yaw = math.atan2(FIRE_OUT[0], FIRE_OUT[1])
    b.box("walnut", (x, WALL_TOP - 0.1, z), (2 * SURROUND + 0.8, 0.55, 2.5), yaw, tile=4, color=WARM)
    b.strip("gold", (flat_at(spot, -SURROUND - 0.4, 0.17), flat_at(spot, SURROUND + 0.4, 0.17)), WALL_TOP + 0.02, WALL_TOP + 0.2, 2)
    # The chimney, narrower toward its top.
    def chimney(half, deep, y):
        return [at_wall(spot, s * half, -CHIMNEY_BACK + f * deep, y) for s, f in ((-1, 1), (1, 1), (1, -1), (-1, -1))]
    rings = [chimney(3.9, 1.7, WALL_TOP + 0.4), chimney(3.9, 1.7, 5.6), chimney(2.2, 1.4, 8.6), chimney(2.0, 1.3, CHIMNEY_TOP - 1.2)]
    for low, high in zip(rings, rings[1:]):
        for k in range(4):
            a, c_, d, e = low[k], low[(k + 1) % 4], high[(k + 1) % 4], high[k]
            wide, tall = math.dist(a, c_) / 4, math.dist(a, e) / 4
            way = np.array(((a[0] + c_[0]) / 2, 0, (a[2] + c_[2]) / 2)) - (*(np.array(rings[0])[:, 0].mean(),), 0, np.array(rings[0])[:, 2].mean())
            b.quad("stone", a, c_, d, e, (0, 0, wide, tall), WARM, normal=way / np.linalg.norm(way))
    x, _, z = at_wall(spot, 0, -CHIMNEY_BACK, 0)
    b.box("stone", (x, CHIMNEY_TOP - 1.2, z), (4.9, 1.2, 3.5), yaw, tile=4, color=WARM, top="dark")
    b.card("moon_window", at_wall(spot, 0, -0.82, WALL_TOP + 0.75), 1.9, 1.9, FIRE_OUT)
    for s in (-3.0, 3.0):
        candle(b, at_wall(spot, s, -0.4, WALL_TOP + 0.45), 0.24, 1.3)


def candle(b, base, radius, height, sides=6):
    x, y, z = base
    b.lathe("wax", base, [(radius * 1.12, 0), (radius, height * 0.15), (radius, height)], sides, color=(255, 246, 226), cap="wax")
    FLAMES.append((x, y + height, z, max(1.0, radius * 3.4)))


FLAMES = []  # where the candles burn: x, y, z, size


def build_hat(b):
    """A giant hat that lies in center field: its brim against the wall, its mouth open to the field, its tip up in the air."""
    b.part("hat", shadow=True)
    spot = (HAT_MIDDLE, HAT_OUT, HAT_ALONG)
    n = np.array((HAT_OUT[0], 0, HAT_OUT[1]))
    sides = 16
    mouth = arch_shape(HAT_HALF, HAT_HEIGHT, sides)
    brim = arch_shape(BRIM_HALF, BRIM_TOP, sides)
    u = np.linspace(0, 3, sides + 1)
    # The brim curls toward the field at its edge.
    middle = [((x0 + x1) / 2, (y0 + y1) / 2) for (x0, y0), (x1, y1) in zip(mouth, brim)]
    for inner, outer, f0, f1, v0, v1 in ((mouth, middle, 0.02, 0.05, 0.0, 0.35), (middle, brim, 0.05, 0.45, 0.35, 0.7)):
        for k in range(sides):
            a, c, d, e = at_wall(spot, inner[k][0], f0, inner[k][1]), at_wall(spot, inner[k + 1][0], f0, inner[k + 1][1]), at_wall(spot, outer[k + 1][0], f1, outer[k + 1][1]), at_wall(spot, outer[k][0], f1, outer[k][1])
            b.quad("felt", a, c, d, e, (u[k], v0, u[k + 1], v1), WARM, normal=n + (0, 0.25, 0))
    for k in range(sides):
        # The gold hem around the brim, and the band around the mouth.
        for path, grow, f0, f1, tex in ((brim, 1.05, 0.46, 0.4, "gold"), (mouth, 1.08, 0.08, 0.08, "gold")):
            (x0, y0), (x1, y1) = path[k], path[k + 1]
            b.quad(tex, at_wall(spot, x0, f0, y0), at_wall(spot, x1, f0, y1), at_wall(spot, x1 * grow, f1, y1 * grow), at_wall(spot, x0 * grow, f1, y0 * grow), (0, 0, 1, 0.3), normal=n)
        (x0, y0), (x1, y1) = brim[k], brim[k + 1]
        b.quad("felt", at_wall(spot, x0 * 1.05, 0.4, y0 * 1.05), at_wall(spot, x1 * 1.05, 0.4, y1 * 1.05), at_wall(spot, x1 * 0.8, -1.0, y1 * 0.8), at_wall(spot, x0 * 0.8, -1.0, y0 * 0.8), (u[k], 0, u[k + 1], 0.3), (200, 190, 220), both_sides=True)
        # Inside it is dark, with a shine of purple at the far end.
        (x0, y0), (x1, y1) = mouth[k], mouth[k + 1]
        p = [at_wall(spot, x0, 0.02, y0), at_wall(spot, x1, 0.02, y1), at_wall(spot, x1 * 0.55, -4.0, y1 * 0.6 + 0.4), at_wall(spot, x0 * 0.55, -4.0, y0 * 0.6 + 0.4)]
        for tri in ((0, 1, 2), (0, 2, 3)):
            b.triangle("white", [p[i] for i in tri], [(0.5, 0.5)] * 3, [((74, 50, 110), (74, 50, 110), (20, 12, 34), (20, 12, 34))[i] for i in tri])
    b.quad("white", at_wall(spot, -HAT_HALF, -4.0, 0), at_wall(spot, HAT_HALF, -4.0, 0), at_wall(spot, HAT_HALF, -4.0, HAT_HEIGHT), at_wall(spot, -HAT_HALF, -4.0, HAT_HEIGHT), color=(20, 12, 34), lit=False, both_sides=True)
    b.band("white", [flat_at(spot, -HAT_HALF, 0), flat_at(spot, HAT_HALF, 0)], [flat_at(spot, -HAT_HALF, -4), flat_at(spot, HAT_HALF, -4)], 0.03, 0.03, 4, (44, 28, 70), lit=False)

    # The cone: rings around a path that bends up and over.
    path = [((0, 2.4, -0.3), 4.9, 4.0), ((0, 5.0, -4.5), 4.1, 3.9), ((0.3, 8.6, -7.6), 3.0, 3.0), ((0.9, 12.0, -9.2), 1.9, 1.9), ((2.6, 14.4, -9.4), 1.0, 1.0), ((4.6, 14.6, -8.8), 0.45, 0.45), ((5.8, 13.4, -8.4), 0.05, 0.05)]
    rings = []
    for i, (p, wide, tall) in enumerate(path):
        before, after = np.array(path[max(0, i - 1)][0], float), np.array(path[min(len(path) - 1, i + 1)][0], float)
        d = (after - before) / np.linalg.norm(after - before)
        e1 = np.array((1.0, 0, 0)) - d * d[0]
        e1 /= np.linalg.norm(e1)
        e2 = np.cross(d, e1)
        rings.append([np.array(p) + e1 * wide * math.cos(t) + e2 * tall * math.sin(t) for t in np.linspace(0, 2 * math.pi, 15)])
    for i, (low, high) in enumerate(zip(rings, rings[1:])):
        axis = (np.mean(low[:-1], 0) + np.mean(high[:-1], 0)) / 2
        for k in range(14):
            q = [low[k], low[k + 1], high[k + 1], high[k]]
            if max(v[1] for v in q) < 0:
                continue
            way = np.mean(q, 0) - axis
            world = [at_wall(spot, v[0], v[2], v[1]) for v in q]
            facing = np.array(at_wall(((0, 0), HAT_OUT, HAT_ALONG), way[0], way[2], way[1]))
            b.quad("felt", *world, (k * 3 / 14, 1 - (i + 1) * 0.42, (k + 1) * 3 / 14, 1 - i * 0.42), WARM, normal=facing / np.linalg.norm(facing))


def build_walls(b):
    b.part("walls", shadow=True)
    left = FIRE_ALONG * (SURROUND + 0.0)
    shelf = 2 * WALL_TOP
    hat = [flat_at((HAT_MIDDLE, HAT_OUT, HAT_ALONG), s * BRIM_HALF, 0) for s in (-1, 1)]
    for path in ([RIGHT_CENTER, CENTER_RIGHT, tuple(hat[0])], [tuple(hat[1]), CENTER_LEFT, LEFT_CENTER, tuple(FIRE_MIDDLE - left)], [tuple(FIRE_MIDDLE + left), LEFT_POLE]):
        b.strip("wall_shelf", path, 0, WALL_TOP, shelf, color=WARM, dark=(0.86, 1.04))
        b.band("walnut", offset(path, -0.12), offset(path, 0.7), WALL_TOP, WALL_TOP, 4, WOOD)
        b.strip("gold", offset(path, -0.12), WALL_TOP - 0.26, WALL_TOP, 2)
    for s in (-1, 1):
        path = [flat_at((HAT_MIDDLE, HAT_OUT, HAT_ALONG), s * v, -0.05) for v in (HAT_HALF + 0.3, BRIM_HALF)]
        b.strip("wall_shelf", path[::s], 0, WALL_TOP, shelf, color=(150, 130, 160))

    # The foul side: walnut panels.
    b.strip("panel", FOUL, 0, FOUL_TOP, 3.0, dark=(0.8, 1.05), color=WARM)
    b.band("walnut", offset(FOUL, -0.05), offset(FOUL, 0.4), FOUL_TOP, FOUL_TOP, 3.0, WOOD)


# The stands

def stand(b, *args, **more):
    return toolshed.stand(b, *args, **more)


DUGOUTS = [((-36.4, 13.5), (-30.6, -1.0)), ((30.6, -1.0), (36.4, 13.5))]


def dugout_area():
    return unary_union([Polygon([*offset(d, -1.0), *offset(d, 2.6)[::-1]]) for d in DUGOUTS])


def build_stands(b):
    b.part("stands")
    foul = FOUL[1:-1]
    top, y = stand(b, foul, LOWER_ROWS, 2.2, 0.95, 1.5, 0.6, 2.3, 1, aisles=(0.1, 0.3, 0.5, 0.7, 0.9), empty=dugout_area())
    b.strip("bookcase", top, y, y + 4.6, 9.2, uv_v=(0, 0.5), dark=(0.8, 0.95), color=WARM)
    balcony = offset(foul, 7.6)
    deck = y + 4.4
    b.strip("panel", balcony, deck, deck + 1.5, 3, dark=(0.95, 1.05), color=WARM)
    b.strip("rim", offset(balcony, -0.06), deck - 0.75, deck + 0.3, 2.1, wrap=(1, 0))
    b.band("walnut", balcony, offset(foul, 9.8), deck, deck, 4, color=(150, 130, 130), lit=False, under=True)
    top, y = stand(b, foul, UPPER_ROWS, deck + 1.0, 1.05, 1.5, 7.8, 2.3, 2, 0.94, aisles=(0.2, 0.4, 0.6, 0.8))
    b.strip("panel", top, y, y + 2.2, 4.4, color=WARM, dark=(0.85, 1))
    b.band("gold", top, offset(top, 0.5), y + 2.2, y + 2.2, 3)
    b.strip("walnut", offset(top, 0.5)[::-1], 0, y + 2.2, 6, color=WARM)
    for i, facing in ((0, 1), (-1, -1)):
        front, back = foul[i], offset(top, 0.5)[i]
        for (p, q), low, high in (((front, back), 0, (2.2, 7.4)), ((offset(foul, 7.6)[i], back), 7.0, (deck + 1.5, y + 2.2))):
            b.strip("walnut", (p, q) if facing < 0 else (q, p), low, high if facing < 0 else high[::-1], 6.0, color=WARM, both_sides=True)
    for x, z in resample(offset(top, 0.2), 16)[1:-1]:
        candle(b, (x, y + 2.2, z), 0.42, 1.7)

    # The rows go on around both poles.
    for path, seed in ((FOUL[-2:], 11), (FOUL[:2], 12)):
        top, y = stand(b, path, 5, 2.2, 0.95, 1.5, 0.6, 2.3, seed, aisles=(0.5,))
        b.strip("panel", top, y, y + 2.2, 4.4, color=WARM)
        b.band("gold", top, offset(top, 0.5), y + 2.2, y + 2.2, 3)
        b.strip("walnut", offset(top, 0.5)[::-1], 0, y + 2.2, 6.0)
        end = (path[-1], offset(top, 0.5)[-1]) if seed == 11 else (offset(top, 0.5)[0], path[0])
        b.strip("walnut", end[::-1], 0, (y + 2.2, 2.2) if seed == 11 else (2.2, y + 2.2), 6.0, color=WARM, both_sides=True)

    b.part("bleachers")
    # Left field, on both sides of the chimney.
    for path, seed in (([LEFT_CENTER, tuple(FIRE_MIDDLE - FIRE_ALONG * (SURROUND - 0.4))], 3), ([tuple(FIRE_MIDDLE + FIRE_ALONG * (SURROUND - 0.4)), LEFT_POLE], 5)):
        b.strip("walnut", offset(path, 0.7), 0, WALL_TOP + 0.9, 4)
        top, y = stand(b, path, BLEACHER_ROWS, WALL_TOP + 0.9, 0.95, 1.6, 0.7, 2.3, seed)
        b.strip("panel", top, y, y + 2.0, 4.0, color=WARM)
        b.band("gold", top, offset(top, 0.5), y + 2.0, y + 2.0, 3)
        b.strip("walnut", offset(top, 0.5)[::-1], 0, y + 2.0, 6)
        for end, back, turn in ((path[0], offset(top, 0.5)[0], -1), (path[-1], offset(top, 0.5)[-1], 1)):
            b.strip("walnut", (end, back) if turn > 0 else (back, end), 0, (WALL_TOP, y + 2.0)[::turn], 6.0, color=WARM, both_sides=True)
    # A few rows look over the organ.
    organ = [RIGHT_POLE, RIGHT_CENTER]
    b.strip("walnut", offset(organ, 3.0), 0, 8.8, 6)
    top, y = stand(b, organ, 4, 8.8, 0.95, 1.6, 3.0, 2.3, 7, aisles=(0.5,))
    b.strip("panel", top, y, y + 2.0, 4.0, color=WARM)
    b.band("gold", top, offset(top, 0.5), y + 2.0, y + 2.0, 3)
    b.strip("walnut", offset(top, 0.5)[::-1], 0, y + 2.0, 6)
    for end, back, turn in ((offset(organ, 3.0)[0], offset(top, 0.5)[0], -1), (offset(organ, 3.0)[-1], offset(top, 0.5)[-1], 1)):
        b.strip("walnut", (end, back) if turn > 0 else (back, end), 0, (8.8, y + 2.0)[::turn], 6.0, color=WARM, both_sides=True)
    # The tables on both sides of the hat.
    for path in ([RIGHT_CENTER, CENTER_RIGHT], [CENTER_LEFT, LEFT_CENTER]):
        b.band("walnut", offset(path, 0.7), offset(path, TABLE_DEPTH), WALL_TOP - 0.02, WALL_TOP - 0.02, 5, WOOD)
        b.strip("walnut", offset(path, TABLE_DEPTH)[::-1], 0, WALL_TOP, 5)
        for i, turn in ((0, -1), (-1, 1)):
            end, back = path[i], offset(path, TABLE_DEPTH)[i]
            b.strip("walnut", (end, back) if turn > 0 else (back, end), 0, WALL_TOP, 5, both_sides=True)
    add_fans(b, offset([CENTER_LEFT, LEFT_CENTER], 1.8), WALL_TOP - 0.05, 2.3, 255, random.Random(4), 0.9)
    add_fans(b, offset([RIGHT_CENTER, CENTER_RIGHT], 1.8), WALL_TOP - 0.05, 2.3, 255, random.Random(6), 1.7)


TABLE_DEPTH = 15.0


def build_dugouts(b):
    """Drawers that stand open, with a velvet curtain at the back."""
    b.part("dugouts")
    for path in DUGOUTS:
        lid, front, back = offset(path, -0.75), offset(path, -0.25), offset(path, 2.4)
        b.strip("velvet", front, 0, 2.45, 2.4, lit=False, color=(190, 170, 200))
        b.strip("panel", lid, 2.3, 3.1, 1.6, color=WARM)
        b.band("walnut", lid, back, 3.1, 3.2, 4, color=WARM)
        b.band("walnut", lid, front, 2.3, 2.3, 4, under=True)
        for i in (0, 1):
            b.strip("walnut", (lid[i], back[i]) if i else (back[i], lid[i]), 0, 3.1, 4.0, color=WARM, both_sides=True)
        for p in resample(offset(path, -0.7), 5.0)[1:-1]:
            b.beam("gold", (p[0], 0, p[1]), (p[0], 2.3, p[1]), 0.13)


# What stands around

BOOK_COLORS = {"red": (150, 62, 62), "blue": (66, 88, 136), "green": (70, 112, 86), "plum": (112, 76, 134), "tan": (184, 146, 92)}


def book(b, x, y, z, width, height, depth, yaw, color):
    """A great book that lies on its side: its cover, and its pages on three sides."""
    c = BOOK_COLORS[color]
    b.box("cover", (x, y, z), (width, height * 0.14, depth), yaw, tile=8, color=c, top="walnut")
    b.box("pages", (x, y + height * 0.14, z), (width * 0.95, height * 0.72, depth * 0.95), yaw, tile=3, color=WARM)
    b.box("cover", (x, y + height * 0.86, z), (width, height * 0.14, depth), yaw, tile=8, color=c)
    dx, dz = math.sin(yaw), math.cos(yaw)
    b.box("cover", (x - dx * depth * 0.5, y, z - dz * depth * 0.5), (width, height, depth * 0.05), yaw, tile=height, color=c)


BOARD = np.array((-19.5, 121.0))
BALL_RADIUS = 5.4


def build_scoreboard(b):
    """The crystal ball on its stand, over the score and the name of the park, on a pile of books."""
    b.part("scoreboard")
    m, f = BOARD, -BOARD / np.linalg.norm(BOARD)
    right = np.array((f[1], -f[0]))
    right = right if right[0] > 0 else -right
    yaw = math.atan2(f[0], f[1]) + math.pi

    def at(side, back, y):
        p = m + right * side - f * back
        return (p[0], y, p[1])
    y = 0.0
    for color, high, wide, deep, turn in (("green", 3.0, 31, 12, 0.03), ("plum", 2.6, 29, 11, -0.03), ("tan", 2.2, 30, 11.5, 0.02)):
        x, _, z = at(0, 5.8, 0)
        book(b, x, y, z, wide, high, deep, yaw + turn, color)
        y += high
    # The board's case.
    x, _, z = at(0, 1.6, 0)
    b.box("walnut", (x, y, z), (30.4, 13.6, 2.6), yaw, tile=6, color=WARM)
    b.card("scoreboard", at(0, 0.1, y + 0.5), 29.0, 7.25, f, (0, 0, 1, SCOREBOARD[1] / (SCOREBOARD[1] + DIGIT_HEIGHT)))
    b.card("sign", at(0, 0.1, y + 7.9), 21.6, 5.4, f)
    b.box("gold", at(0, 1.6, y + 13.6), (31.2, 0.6, 3.4), yaw, tile=4)
    for s in (-1, 1):
        candle(b, at(s * 13.4, 1.6, y + 14.2), 0.8, 3.4, 8)
        candle(b, at(s * 11.0, 1.6, y + 14.2), 0.6, 2.2, 8)
    # The stand: three claws under the ball.
    base = np.array(at(0, 1.8, y + 14.2))
    b.lathe("gold", base, [(4.0, 0), (3.6, 0.7), (2.0, 1.3), (2.4, 2.4), (3.6, 3.0)], 12, (4, 1))
    center = base + (0, 2.0 + BALL_RADIUS, 0)
    for k in range(4):
        t = math.pi * (0.25 + k / 2)
        e = np.array((math.cos(t), 0, math.sin(t)))
        b.beam("gold", center + e * 3.4 - (0, 4.6, 0), center + e * 5.7 - (0, 1.4, 0), 0.7)
    b.part("crystal_ball", origin=(0, 0, 0), copies=[tuple(center)])
    profile = [(BALL_RADIUS * math.sin(math.pi * i / 9), -BALL_RADIUS * math.cos(math.pi * i / 9)) for i in range(10)]
    b.lathe("crystal", (0, 0, 0), profile, 16, (2, 1), (300, 300, 300), lit=False)


KOOPA_TRIANGLES = 420
ROBES, GLASSES = toolshed.ROBES, toolshed.GLASSES
FLIERS = {"blue": [(-52.0, 27.0, 104.0)], "red": [(54.0, 30.0, 88.0)], "green": [(0.0, 34.0, 134.0)]}
ORGANIST = "yellow"
FLIER_SIZE = 2.3


def cauldron_place():
    m, out, along = frame(RIGHT_CENTER, CENTER_RIGHT, 0.62)
    return tuple(m - out * 8.2)


CAULDRON_RADIUS, CAULDRON_TOP = 5.0, 9.6


def build_cauldron(b):
    b.part("cauldron")
    x, z = cauldron_place()
    y = WALL_TOP
    for k in range(3):
        t = 2 * math.pi * k / 3 + 0.4
        b.beam("gold", (x + 3.0 * math.cos(t), y, z + 3.0 * math.sin(t)), (x + 2.4 * math.cos(t), y + 2, z + 2.4 * math.sin(t)), 0.8)
    b.lathe("iron", (x, y, z), [(0.5, 0.7), (3.4, 1.2), (5.0, 3.0), (5.2, 4.4), (4.5, 5.6), (5.1, 6.1), (5.2, 6.5), (4.6, 6.6)], 16, (4, 2), WARM)
    b.lathe("gold", (x, y, z), [(5.24, 4.0), (5.24, 4.5)], 16, (8, 1))
    b.disc("brew", (x, y + 6.2, z), 4.7, sides=16, color=(255, 255, 255), lit=False)
    for s in (-1, 1):
        b.beam("gold", (x + s * 5.0, y + 5.2, z), (x + s * 6.4, y + 4.2, z), 0.4)
    # Bubbles that rise from it, and fly out of it when it erupts.
    b.part("bubble", origin=(0, 0, 0), copies=[(x + 2 * math.cos(k * 2.4), y + 6.2 + 0.5 * k, z + 2 * math.sin(k * 2.4), 0.7) for k in range(8)])
    toolshed.ball(b, "brew", (0, 0, 0), 1.0, sides=7, rings=4, color=(330, 330, 330), uv=(1, 1))


def organ_seat():
    m, out, along = frame(RIGHT_CENTER, CENTER_RIGHT, 0.12)
    return m - out * 3.4, out


def koopa_part(b, name, koopa, points, normals, copies, scale, swap=None, like=None):
    if like:
        b.part(name, origin=(0, 0, 0), copies=copies, like=like, swap=swap)
        return
    b.part(name, origin=(0, 0, 0), copies=copies)
    for (texture, wrap_s, wrap_t), corners, uvs in koopa.triangles:
        places = [points[k] * scale * (1, -1, 1) for k in corners]
        colors = [np.full(3, 240.0) * np.clip(b.light(normals[k] * (1, -1, 1)), 0.6, 1.1) for k in corners]
        b.triangle(f"koopa{texture}", places, uvs, colors, (wrap_s, wrap_t), np.cross(places[1] - places[0], places[2] - places[0]))


def build_koopas(b, koopa):
    """Three Magikoopas fly around the room on brooms, and one plays the organ. All look toward -z, and the game moves them."""
    points, normals, _ = koopa.pose({17: turn_to((1, 0, 0), (0.45, 0.35, -0.85)), 23: turn_to((-1, 0, 0), (-0.45, 0.35, -0.85))})
    glasses = [t for t in koopa.triangles if t[0][0] == GLASSES]
    koopa.triangles = [t for t in koopa.triangles if t[0][0] != GLASSES]
    koopa.simplify(KOOPA_TRIANGLES)
    koopa.triangles += glasses
    numbers = sorted({t[0][0] for t in koopa.triangles})
    swaps = {name: {f"koopa{t}": f"koopa{t}_{name}" for t in numbers if t in ROBES} for name in ("red", "green", "yellow")}
    koopa_part(b, "flier_blue", koopa, points, normals, FLIERS["blue"], FLIER_SIZE)
    for name in ("red", "green"):
        koopa_part(b, f"flier_{name}", koopa, points, normals, FLIERS[name], FLIER_SIZE, swaps[name], "flier_blue")
    b.part("broom", origin=(0, 0, 0), copies=[p for spots in FLIERS.values() for p in spots])
    b.beam("walnut", (0, 1.15, -4.0), (0, 0.6, 2.0), 0.24, color=(255, 230, 190))
    b.lathe("pages", (0, 0.64, 1.6), [(0.16, 0), (0.62, 0.8), (0.8, 2.4), (0.3, 2.6)], 8, (6, 1), (236, 186, 110), axis=(0, -0.07, 1))
    b.lathe("gold", (0, 0.62, 1.8), [(0.34, 0), (0.42, 0.24)], 8, axis=(0, -0.07, 1))

    # The organist, who looks at the crowd's side of the console, a little to the field.
    (x, z), out = organ_seat()
    y = WALL_TOP
    koopa_part(b, "organist", koopa, points, normals, [(x, y + 0.5, z)], FLIER_SIZE, swaps[ORGANIST], "flier_blue")
    b.part("console")
    side = np.array((-out[1], out[0]))
    p = np.array((x, z)) + side * 2.9
    yaw = math.atan2(out[0], out[1])
    b.box("walnut", (p[0], y, p[1]), (2.0, 2.7, 5.0), yaw, tile=4, color=WARM)
    b.box("walnut", (p[0] + side[0] * 0.5, y + 2.7, p[1] + side[1] * 0.5), (1.0, 2.2, 5.0), yaw, tile=4, color=WARM)
    q = np.array((x, z)) + side * 1.7
    b.box("pages", (q[0], y + 2.1, q[1]), (0.9, 0.24, 4.4), yaw, tile=1.2, color=WARM)
    b.box("velvet", (x, y, z), (2.0, 0.6, 2.4), yaw, tile=2, color=WARM)


def wand_pole(b, x, z, height):
    """The foul poles are wands."""
    b.lathe("gold", (x, 0, z), [(0.34, 0), (0.28, height)], 8, color=(340, 320, 280))
    b.lathe("gold", (x, height, z), [(0.28, 0), (0.9, 0.5), (0.5, 1.0)], 10, color=(300, 290, 250))
    toolshed.ball(b, "crystal", (x, height + 2.2, z), 1.45, sides=10, rings=6, color=(330, 250, 280))


def build_room(b):
    """The walls of the room, with the moon in a window, and the floor."""
    b.part("room")
    for (p, q) in zip(ROOM, ROOM[1:]):
        length = math.dist(p, q)
        tiles = max(1, round(length / 38))
        b.strip("bookcase", offset((p, q), -0.5), 1.0, CASE_TOP, length / tiles / 2, uv_v=(0, 0.5), dark=(0.7, 0.86), color=(226, 214, 226))
        b.band("walnut", offset((p, q), -0.7), (p, q), CASE_TOP, CASE_TOP, 6, WOOD)
        b.strip("panel", offset((p, q), -0.7), CASE_TOP - 0.8, CASE_TOP, 1.6, color=WARM)
        b.strip("wallpaper", (p, q), CASE_TOP, ROOM_TOP - 2.4, 8, dark=(1.0, 0.82))
        b.strip("walnut", offset((p, q), -0.6), 0, 2.4, 6, color=WARM)
        b.strip("panel", offset((p, q), -0.6), ROOM_TOP - 2.4, ROOM_TOP, 4.8, color=WARM)
        b.strip("gold", offset((p, q), -0.9), ROOM_TOP - 0.7, ROOM_TOP + 0.1, 6)
        # A pilaster between the cases.
        n = np.array(offset((p, q), -0.8)[0]) - p
        for k in range(tiles + 1):
            s = np.array(p) + (np.array(q) - p) * k / tiles + n
            b.box("walnut", (s[0], 0, s[1]), (1.6, ROOM_TOP - 2.4, 1.6), math.atan2(n[0], n[1]), tile=8, color=WARM)
    wx, wz = WINDOW[0], WINDOW[2]
    b.card("moon_window", WINDOW, 17.0, 17.0, (-0.25, -1), color=(290, 290, 290))
    b.quad("walnut", *[(wx + sx * 9.6, WINDOW[1] + y, wz + 0.9 - sx * 2.4) for sx, y in ((-1, -1.1), (1, -1.1), (1, 18.1), (-1, 18.1))], (0, 0, 5, 5), (170, 150, 160), normal=(0, 0, -1))

    b.part("floor")
    floor = Polygon(ROOM).difference(FIELD)
    b.ground([(floor, "carpet", 14.0, (214, 206, 220), -0.05)], shapely.Polygon())

    # Great books that stand and lie around the field.
    b.part("books")
    rng = random.Random(3)
    for x, z in ((-66, 104), (-46, 124), (56, 116), (74, 66), (-80, 78), (76, 90)):
        y, wide = 0.0, rng.uniform(12, 15)
        turn = math.atan2(x, z) + rng.uniform(-0.2, 0.2)
        for k in range(rng.choice((4, 5))):
            high = rng.uniform(2.2, 3.2)
            book(b, x, y, z, wide * rng.uniform(0.85, 1.0), high, 10, turn + rng.uniform(-0.16, 0.16), rng.choice(list(BOOK_COLORS)))
            y += high
        candle(b, (x, y, z), 1.1, rng.uniform(4, 7), 8)


WINDOW = (47.0, 14.5, 144.5)


def build_candles(b):
    """Candles that float in the air, and what burns on all of them. The game moves these."""
    rng = random.Random(12)
    places = []
    for x, z in ((-60, 30), (60, 30), (-46, -8), (46, -8), (-22, -34), (22, -34), (-70, 62), (72, 58), (-34, 112), (22, 124), (-58, 94), (60, 96)):
        places.append((x, rng.uniform(27, 33), z))
    b.part("candle", origin=(0, 0, 0), copies=places)
    b.lathe("wax", (0, -1.6, 0), [(0.1, 0), (0.62, 0.3), (0.55, 3.2)], 7, color=(255, 246, 226), cap="wax")
    b.lathe("gold", (0, -1.7, 0), [(0, 0), (0.95, 0.2), (0.95, 0.4)], 8)
    b.part("candle_flame", origin=(0, 0, 0), copies=[(x, y + 1.6, z, 2.3) for x, y, z in places])
    flame_shape(b)
    # The flames that stay where they are, in one model.
    b.part("flames")
    for x, y, z, size in FLAMES:
        flame_shape(b, (x, y - 0.1, z), size)
    spot = (FIRE_MIDDLE, FIRE_OUT, FIRE_ALONG)
    b.part("fire", origin=(0, 0, 0), copies=[(*at_wall(spot, s, -1.9, 0.3), size) for s, size in ((-1.5, 1.5), (0.1, 1.95), (1.6, 1.4))])
    flame_shape(b)


def flame_shape(b, base=(0, 0, 0), size=1.0):
    x0, y0, z0 = base
    for turn in (0, math.pi / 2):
        x, z = 0.5 * size * math.cos(turn), 0.5 * size * math.sin(turn)
        b.quad("flame", (x0 - x, y0, z0 - z), (x0 + x, y0, z0 + z), (x0 + x, y0 + 1.5 * size, z0 + z), (x0 - x, y0 + 1.5 * size, z0 - z), (0.01, 0, 0.99, 1), lit=False, wrap=(0, 0), both_sides=True)


def build_chandelier(b):
    """It hangs over right center field, where a high fly ball can hit it. The candles are a model of their own, because they go
    out."""
    b.part("chandelier", origin=(0, 0, 0), copies=[CHANDELIER])
    r = CHANDELIER_RADIUS
    b.lathe("gold", (0, 0, 0), [(r - 0.4, 0.0), (r, -0.25), (r + 0.1, 0.25), (r - 0.4, 0.3), (r - 0.4, 0.0)], 16, (12, 1), (300, 290, 260))
    b.lathe("gold", (0, 0, 0), [(0, -2.6), (0.7, -2.0), (0.4, -1.2), (1.1, -0.2), (0.5, 0.8), (0.4, 3.0), (0.9, 3.4), (0.2, 4.2)], 8, (2, 1), (290, 280, 250))
    toolshed.ball(b, "crystal", (0, -3.1, 0), 0.8, sides=8, rings=5, color=(300, 300, 320), uv=(1, 0.5))
    for k in range(4):
        t = math.pi * k / 4
        c, s = r * math.cos(t), r * math.sin(t)
        b.beam("gold", (-c, 0.05, -s), (c, 0.05, s), 0.24, color=(280, 270, 240))
    for k in range(8):
        t = math.pi * k / 4
        c, s = math.cos(t), math.sin(t)
        b.lathe("gold", (r * c, 0.2, r * s), [(0.2, 0), (0.6, 0.3), (0.6, 0.42)], 6)
        b.lathe("wax", (r * c, 0.5, r * s), [(0.3, 0), (0.28, 1.3)], 6, cap="wax")
        b.beam("gold", (0.9 * r * c, 0.2, 0.9 * r * s), (0.2 * c, 3.6, 0.2 * s), 0.12)
        toolshed.ball(b, "crystal", (0.97 * r * c, -0.85, 0.97 * r * s), 0.3, 1.8, 5, 3, color=(300, 300, 330), uv=(0.3, 0.3))
    b.beam("gold", (0, 4.0, 0), (0, 40, 0), 0.3, tile=1.0)
    b.part("chandelier_flames", origin=(0, 0, 0), copies=[CHANDELIER])
    for k in range(8):
        t = math.pi * k / 4
        flame_shape(b, (r * math.cos(t), 1.7, r * math.sin(t)), 1.25)


def build_moving(b):
    """What shows what the hazards do. All of it waits under the park."""
    away = (0, HIDDEN, 0)
    b.part("fake_ball", origin=(0, 0, 0), copies=[away] * 2)
    toolshed.ball(b, "baseball", (0, 0, 0), 1.0, sides=10, rings=6, color=(255, 255, 255))
    b.part("puff", origin=(0, 0, 0), copies=[away] * 10)
    toolshed.ball(b, "wax", (0, 0, 0), 1.0, sides=7, rings=5, color=(255, 252, 250))
    b.part("shine", origin=(0, 0, 0), copies=[away] * 2)
    f = 2.2
    b.quad("glow", (f, -f, 0), (-f, -f, 0), (-f, f, 0), (f, f, 0), lit=False, wrap=(0, 0), normal=(0, 0, -1), both_sides=True)


def build_sky(b):
    """The ceiling: a vault with painted stars, which turns slowly."""
    b.part("sky", sky=True)
    n = 20
    rings = [(330, -40, 0.0), (330, 60, 1.0), (300, 170, 2.0), (190, 260, 3.2), (0, 310, 4.6)]
    for (r0, y0, v0), (r1, y1, v1) in zip(rings, rings[1:]):
        for k in range(n):
            t0, t1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p = [(r0 * math.sin(t0), y0, r0 * math.cos(t0)), (r0 * math.sin(t1), y0, r0 * math.cos(t1)), (r1 * math.sin(t1), y1, r1 * math.cos(t1)), (r1 * math.sin(t0), y1, r1 * math.cos(t0))]
            uv = [(k * 0.9, -v0), ((k + 1) * 0.9, -v0), ((k + 1) * 0.9, -v1), (k * 0.9, -v1)]
            for tri in ((0, 1, 2), (0, 2, 3)):
                if r1 or tri == (0, 1, 2):
                    b.triangle("ceiling", [p[i] for i in tri], [uv[i] for i in tri], ((255,) * 3,) * 3, normal=-np.mean([p[i] for i in tri], 0))


def build_collision():
    c = Collision()
    up = np.array((0, 1.0, 0))

    def ground(area, kind, y=0.0):
        for t in shapely.constrained_delaunay_triangles(area).geoms:
            if t.area > 1e-4:
                c.triangle([(x, y, z) for x, z in list(t.exterior.coords)[:3]], kind, up)

    def wall(path, low, high, kind):
        """An upright wall that stops what comes from the left of its path."""
        for (ax, az), (bx, bz) in zip(path, path[1:]):
            c.quad((ax, low, az), (bx, low, bz), (bx, high, bz), (ax, high, az), kind, (-(bz - az), 0, bx - ax))

    def slope(inner, outer, y0, y1, kind):
        for a, b_, d, e in zip(inner, inner[1:], outer, outer[1:]):
            c.quad((a[0], y0, a[1]), (b_[0], y0, b_[1]), (e[0], y1, e[1]), (d[0], y1, d[1]), kind, up)

    def tower(x, z, radius, top, sides=8):
        ring = [(x + radius * math.sin(2 * math.pi * k / sides), z + radius * math.cos(2 * math.pi * k / sides)) for k in range(sides + 1)]
        wall(ring[::-1] if Polygon(ring).exterior.is_ccw else ring, 0, top, STRUCTURE)
        for p, q in zip(ring, ring[1:]):
            c.triangle(((x, top, z), (p[0], top, p[1]), (q[0], top, q[1])), STRUCTURE, up)

    fair = Polygon([(0, 0), (400, 400), (-400, 400)])
    dirt, _, track = field_areas()
    dirt = unary_union([dirt, track])
    sides, z = 16, 18.4
    rings = [[(r * math.sin(2 * math.pi * k / sides), y, z + r * math.cos(2 * math.pi * k / sides)) for k in range(sides + 1)] for r, y in MOUND]
    for low, high in zip(rings, rings[1:]):
        for k in range(sides):
            c.quad(low[k], low[k + 1], high[k + 1], high[k], DIRT, up)
    flat = FIELD.difference(Polygon([(px, pz) for px, _, pz in rings[0][:-1]]))
    for area, kind in ((dirt.intersection(flat), DIRT), (flat.difference(dirt), GRASS)):
        ground(area.intersection(fair), kind)
        ground(area.difference(fair), kind | FOUL_SIDE)
    outside = Polygon(ROOM).buffer(2).difference(FIELD)
    ground(outside.intersection(fair), STRUCTURE, -0.05)
    ground(outside.difference(fair), STRUCTURE | FOUL_SIDE, -0.05)

    # The outfield walls. What is on top of them is out of the park.
    hat = [flat_at((HAT_MIDDLE, HAT_OUT, HAT_ALONG), s * BRIM_HALF * 0.86, 0) for s in (-1, 1)]
    pieces = [([RIGHT_CENTER, CENTER_RIGHT, hat[0]], WALL_TOP, TABLE_DEPTH), (hat, BRIM_TOP - 0.4, 2.0), ([hat[1], CENTER_LEFT, LEFT_CENTER], WALL_TOP, TABLE_DEPTH), ([LEFT_CENTER, LEFT_POLE], WALL_TOP, 0.7)]
    organ = [tuple(np.array(RIGHT_POLE) + (np.array(RIGHT_CENTER) - RIGHT_POLE) * k / PIPES) for k in range(PIPES + 1)]
    pieces += [(organ[k:k + 2], PIPE_TOPS[k], 3.0) for k in range(PIPES)]
    for path, top, depth in pieces:
        wall(path, 0, top, WALL)
        wall(path, top, top + 0.02, STRUCTURE)
        slope(path, offset(path, depth), top + 0.02, top + 0.02, STRUCTURE)
    # Where a tall part ends beside a lower one.
    for p, low, high, way in ([(organ[k], PIPE_TOPS[k - 1], PIPE_TOPS[k], np.subtract(organ[0], organ[1])) for k in range(1, PIPES)]
                              + [(organ[PIPES], WALL_TOP, PIPE_TOPS[-1], np.subtract(organ[1], organ[0])), (hat[0], WALL_TOP, BRIM_TOP - 0.4, (1, 0)), (hat[1], WALL_TOP, BRIM_TOP - 0.4, (-1, 0))]):
        q = np.array(p) + (np.array((0.834, 0.552)) if p in organ else np.array((0, 1.0))) * 2.0
        c.quad((p[0], low, p[1]), (q[0], low, q[1]), (q[0], high, q[1]), (p[0], high, p[1]), STRUCTURE, (way[0], 0, way[1]))
    wall(offset(organ, 3.0), 0, 8.8, STRUCTURE)
    slope(offset(organ, 3.0), offset(organ, 9.4), 8.8, 12.4, STRUCTURE)
    wall(offset(organ, 9.4), 11.4, 14.4, STRUCTURE)

    foul = STRUCTURE | FOUL_SIDE
    wall(FOUL, 0, FOUL_TOP, UNCLIMBABLE | FOUL_SIDE)
    slope(FOUL, offset(FOUL, 0.6), FOUL_TOP, FOUL_TOP, foul)
    inner = FOUL[1:-1]
    slope(offset(inner, 0.6), offset(inner, 9.6), 2.2, 7.4, foul)
    wall(offset(inner, 7.6), 11.3, 12.8, foul)
    slope(offset(inner, 7.8), offset(inner, 15.3), 12.4, 16.9, foul)
    wall(offset(inner, 15.3), 7.4, 19.0, foul)
    for path in (FOUL[-2:], FOUL[:2]):
        slope(offset(path, 0.6), offset(path, 8.1), 2.2, 6.6, foul)
        wall(offset(path, 8.1), 6.0, 8.4, foul)
    # The seats in left field, the chimney, the scoreboard and the cauldron.
    path = [LEFT_CENTER, LEFT_POLE]
    slope(offset(path, 0.7), offset(path, 0.7 + 1.6 * BLEACHER_ROWS), WALL_TOP + 0.9, WALL_TOP + 0.9 + 0.95 * BLEACHER_ROWS, STRUCTURE)
    wall(offset(path, 0.7 + 1.6 * BLEACHER_ROWS), WALL_TOP + 0.95 * BLEACHER_ROWS, WALL_TOP + 0.95 * BLEACHER_ROWS + 3.0, STRUCTURE)
    fire = (FIRE_MIDDLE, FIRE_OUT, FIRE_ALONG)
    wall([flat_at(fire, -2.2, -1.2), flat_at(fire, 2.2, -1.2)], WALL_TOP, CHIMNEY_TOP, STRUCTURE)
    m, f = BOARD, -BOARD / np.linalg.norm(BOARD)
    right = np.array((f[1], -f[0]))
    right = right if right[0] > 0 else -right
    wall([tuple(m + right * 15), tuple(m - right * 15)], 0, 22.0, STRUCTURE)
    x, z = cauldron_place()
    tower(x, z, 5.0, WALL_TOP + 6.2)
    # The sides of the room, behind everything.
    for p, q in zip(ROOM, ROOM[1:]):
        for s, t in zip(np.linspace(0, 1, 9), np.linspace(0, 1, 9)[1:]):
            a, d = np.array(p) + (np.array(q) - p) * s, np.array(p) + (np.array(q) - p) * t
            middle = Point((a + d) / 2)
            wall([tuple(a), tuple(d)], 0, ROOM_TOP, STRUCTURE | (0 if fair.covers(middle) else FOUL_SIDE))
    # The poles, a little inside the corners so that they belong to fair ground.
    for (x, z), low in ((LEFT_POLE, WALL_TOP), (RIGHT_POLE, PIPE_TOPS[0])):
        r = 0.35
        square = [(x - r, z - r), (x - r, z + r), (x + r, z + r), (x + r, z - r), (x - r, z - r)]
        for (ax, az), (bx, bz) in zip(square, square[1:]):
            c.quad((ax, low, az), (bx, low, bz), (bx, 21.0, bz), (ax, 21.0, az), FOUL_LINE, ((ax + bx) / 2 - x, 0, (az + bz) / 2 - z))
    return c


FORMATS = {name: (CI8, False) for name in ("scoreboard", "crowd0", "crowd1", "crowd2", "fans", "glow", "grass_edge", "chalk", "plate", "flame", "rim", "moon_window")}
MIPMAPS = ("grass", "dust", "carpet", "walnut", "bookcase", "wallpaper", "wall_shelf", "panel", "velvet", "stone", "crest", "gold", "pages", "cover")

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
                elif part.name in ("walls", "organ", "fireplace", "hat", "stands", "dugouts", "bleachers") and abs(y) < 1e-6:
                    corners[i] = ((x, -0.06, z), uv, color)


def build(game):
    # The rows of seats are the Toolshed's, in other colors.
    toolshed.EVENING, toolshed.WOOD = EVENING, WOOD
    b = Builder(sun=(0.25, 1.0, -0.5), sun_color=(1.02, 0.88, 0.76), ambient=(0.66, 0.6, 0.7))
    FLAMES.clear()
    build_sky(b)
    build_room(b)
    build_field(b)
    build_walls(b)
    build_organ(b)
    build_fireplace(b)
    build_hat(b)
    build_stands(b)
    build_dugouts(b)
    build_scoreboard(b)
    build_cauldron(b)
    b.part("poles")
    wand_pole(b, RIGHT_POLE[0] + 0.1, RIGHT_POLE[1] + 0.1, 20.0)
    wand_pole(b, LEFT_POLE[0] - 0.1, LEFT_POLE[1] + 0.1, 20.0)
    build_candles(b)
    build_chandelier(b)
    koopa = Bro(game.file("magikoopa_blue/model_lod"))
    koopa_textures = {t[0][0] for t in koopa.triangles}
    build_koopas(b, koopa)
    build_moving(b)
    lay_ground(b.parts)
    for part in b.parts:
        # The names of the Toolshed's textures.
        for key in list(part.groups):
            if key[0] in ("seat", "dark_wood"):
                part.groups[({"seat": "velvet", "dark_wood": "walnut"}[key[0]], *key[1:])] += part.groups.pop(key)
    images = textures(game)
    for number in koopa_textures:
        images[f"koopa{number}"] = game("magikoopa_blue/model_lod", number)
        for name in ("red", "green", "yellow") if number in ROBES else ():
            images[f"koopa{number}_{name}"] = game(f"magikoopa_{name}/model_lod", number).resize((32, 32), Image.BOX)
    for name, amounts in SOFT.items():
        images[name] = soften(images[name], *amounts)
    return b, {name: (img, *FORMATS.get(name, (CMPR, name in MIPMAPS))) for name, img in images.items()}
