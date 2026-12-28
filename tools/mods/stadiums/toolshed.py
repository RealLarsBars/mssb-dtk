"""The Hammer Bros. Toolshed: Oracle Park's walls at 85% of their distance, as a workshop among foundries beside a bay."""

import math
import random

import numpy as np
import shapely
from PIL import Image, ImageDraw
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

from bro import Bro
from character import turn_to
from mesh import Builder, offset, resample
from pinthouse import soften
from stadium_file import CI8, CMPR, DIRT, FOUL as FOUL_SIDE, FOUL_LINE, GRASS, STRUCTURE, UNCLIMBABLE, WALL, Collision
from toolshed_crest import draw_crest
from toolshed_textures import ARCH, DIGIT_HEIGHT, SCOREBOARD, BLADE_DRIFT, base_blade, blade_outline, own_textures

FT = 0.3048 * 0.85  # one foot of the real park


def feet(x, z):
    return (x * FT, z * FT)


# The outfield wall from the left field pole to the right field pole.
LEFT_POLE = feet(-239.7, 239.7)
LEFT = feet(-194, 296)
LEFT_CENTER = feet(-118, 381)
CENTER = feet(0, 391)
DEEP = feet(127, 395)  # the corner in right center, 415 feet away
BRICK_END = feet(165, 346.8)  # where the lumber stops and the bricks begin
RIGHT = feet(198, 305)
RIGHT_POLE = feet(218.5, 218.5)
LEFT_TOP = 8 * 0.3048  # the walls have their real heights
LUMBER_TOP = 20 * 0.3048
BRICK_TOP = 24 * 0.3048
FOUL_TOP = 1.5
BRICK = [RIGHT_POLE, RIGHT, BRICK_END]
LUMBER = [BRICK_END, DEEP, CENTER]  # lower, and with a deeper walk on it. Its first side is of bricks too, as at the real park
PEGBOARD = [CENTER, LEFT_CENTER, LEFT, LEFT_POLE]

# The foul side of the field from the left field pole around home plate to the right field pole.
FOUL_LEFT = [LEFT_POLE, (-54.0, 42.0), (-37.0, 15.0), (-29.0, -5.0), (-19.0, -17.0), (-7.0, -22.0)]
FOUL = FOUL_LEFT + [(-x, z) for x, z in reversed(FOUL_LEFT[2:])] + [(51.0, 42.0), RIGHT_POLE]
FENCE = [LEFT_POLE, LEFT, LEFT_CENTER, CENTER, DEEP, BRICK_END, RIGHT, RIGHT_POLE]
FIELD = Polygon(FOUL + FENCE[-2:0:-1])

# The trick arches, as in src/game/mods/toolshed.c: in the bottom row of the bricks, in some of their columns.
COLUMNS = (6, 4, 4)  # of the three sides with bricks, from the pole to the corner in right center
BRICK_SIDES = [(RIGHT_POLE, RIGHT, BRICK_TOP), (RIGHT, BRICK_END, BRICK_TOP), (BRICK_END, DEEP, LUMBER_TOP)]
ARCH_COLUMNS = ((1, 2, 3, 4, 5), (0, 1, 2), (0, 1, 2, 3))
ARCH_ROW = BRICK_TOP / 2
ARCH_DEPTH = 2.2

BASE = 19.4  # x and z of first base
MOUND_RADIUS = 2.75
MOUND = [(MOUND_RADIUS, 0.0), (2.0, 0.15), (1.3, 0.22), (0.0, 0.22)]  # radius and height, as in the original parks
SINK = 0.02  # how far the field is drawn under the floor that players stand on, so that no foot goes through it
HOME_RADIUS, CORNER_RADIUS = 4.2, 3.6  # of the clay at home plate and of the saw blades at the other bases
SAWDUST_TILE = 5.5
GAP = 1.3  # of sawdust around them, before the grass begins
# The middle of each base. First and third lie inside the foul lines.
BASES = [(0.0, 0.0), (BASE - 0.35, BASE), (0.0, 2 * BASE), (-BASE + 0.35, BASE)]

EVENING = (0.96, 0.86, 0.76)  # the light on the crowd
WOOD, WARM = (255, 236, 212), (255, 244, 226)
LOWER_ROWS, UPPER_ROWS, BLEACHER_ROWS = 6, 5, 8
WATER = -0.12  # just under the ground that the ball falls on

# The walkway between the brick wall and the bay. A ball has to fly over all of it to go straight into the water.
QUAY_DEPTH, QUAY_TOP = 16.0, 1.2
SHORE = 56.0  # x; the water in fair ground is all to the right of this, as in src/game/mods/toolshed.c

# The Bros who move, as in src/game/mods/toolshed.c.
BRO_SIZE = 1.45  # times their size on the field: about as tall as the ones in the pictures of the crowd
BROS = ("green", "red", "blue")
THROWING_ARM = (17, 18, 19, 20, 37)
HOLDING_ARM = (23, 24, 25)
SHOULDER = np.array((0.22, -1.17, 0.0))  # in the model, y down
BLOCKS = 5  # Brick Blocks in a row
BLOCK = 2.2
# Two rows of Brick Blocks over the bay and two over the seats in left field: (middle, height of the lower row, direction).
ROW_RISE = 5.2


def block_rows():
    out = []
    for (x, z), y in (((66.0, 92.0), 11.0), ((-64.0, 98.0), 13.0)):
        f = np.array((-x, -z)) / math.hypot(x, z)
        out.append((np.array((x, z)), y, f))
    return out


def arches():
    """(middle, the way out, the direction along the wall) of every trick arch, from the pole."""
    out = []
    for (a, c, _), columns, picked in zip(BRICK_SIDES, COLUMNS, ARCH_COLUMNS):
        a, c = np.array(a), np.array(c)
        along = (c - a) / np.linalg.norm(c - a)
        for k in picked:
            out.append((a + (c - a) * (k + 0.5) / columns, np.array((-along[1], along[0])), along))
    return out


# The crowd.
FAN_SHEET = (256, 320)
# Who stands where in the three pictures of fans, as in src/game/mods/park_crowd.c: (left edge, kind).
GREEN_BRO, RED_BRO, BLUE_BRO, SMALL = 0, 1, 2, 3  # the small ones are 3 to 6
CROWD_ROWS = [
    [(0, GREEN_BRO), (64, RED_BRO), (128, BLUE_BRO), (192, SMALL), (224, SMALL + 1)],
    [(0, GREEN_BRO), (64, RED_BRO), (128, BLUE_BRO), (192, SMALL + 2), (224, SMALL + 3)],
    [(0, GREEN_BRO), (64, RED_BRO), (128, BLUE_BRO), (192, SMALL + 1), (224, SMALL)],
]
CROWD_PLACES = 4
FAN_SPACING = 0.66  # of their height


def picture(model, textures, size, turns, yaw=0.0, pitch=0.0, over=4):
    """A character from the front as a flat picture, for the crowd. textures: number -> picture."""
    points, normals, joints = model.pose(turns)
    c, s = math.cos(yaw), math.sin(yaw)
    e, f = math.cos(pitch), math.sin(pitch)
    turn = np.array(((1, 0, 0), (0, e, f), (0, -f, e))) @ np.array(((c, 0, s), (0, 1, 0), (-s, 0, c)))
    points, normals = points @ turn.T, normals @ turn.T
    big = size * over
    scale = big * 0.86 / 2.1
    sun = np.array((0.4, -1.0, -0.7)) / np.linalg.norm((0.4, 1.0, 0.7))
    out, depth = np.zeros((big, big, 4), np.uint8), np.full((big, big), 1e9)
    for (texture, wrap_s, wrap_t), corners, uvs in model.triangles:
        img = textures[texture]
        h, w = img.shape[:2]
        x = big / 2 - points[corners, 0] * scale
        y = big * 0.97 + points[corners, 1] * scale
        z = points[corners, 2]
        x0, x1 = max(0, int(x.min())), min(big - 1, int(x.max()) + 1)
        y0, y1 = max(0, int(y.min())), min(big - 1, int(y.max()) + 1)
        d = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0])
        if x1 < x0 or y1 < y0 or abs(d) < 1e-9:
            continue
        px, py = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        a = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) / d
        b = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) / d
        far = z[0] + a * (z[1] - z[0]) + b * (z[2] - z[0])
        spots = []
        for axis, count, kind in ((1, h, wrap_t), (0, w, wrap_s)):
            v = np.floor((uvs[0][axis] + a * (uvs[1][axis] - uvs[0][axis]) + b * (uvs[2][axis] - uvs[0][axis])) * count).astype(int)
            if kind == 0:
                v = np.clip(v, 0, count - 1)
            elif kind == 1:
                v %= count
            else:
                v %= 2 * count
                v = np.where(v < count, v, 2 * count - 1 - v)
            spots.append(v)
        color = img[spots[0], spots[1]]
        there = (a >= -1e-6) & (b >= -1e-6) & (a + b <= 1 + 1e-6) & (far < depth[y0:y1 + 1, x0:x1 + 1]) & (color[..., 3] > 100)
        light = 0.98 + 0.42 * max(0.0, float(normals[corners].mean(0) @ sun))
        lit = np.dstack([np.clip(color[..., :3] * light, 0, 255), np.full(there.shape, 255)]).astype(np.uint8)
        out[y0:y1 + 1, x0:x1 + 1][there] = lit[there]
        depth[y0:y1 + 1, x0:x1 + 1][there] = far[there]
    return Image.fromarray(out), {k: (big / 2 - (p @ turn.T)[0] * scale, big * 0.97 + (p @ turn.T)[1] * scale) for k, p in joints.items()}


FAN_PITCH = -0.42
FAN_SCALE = 4  # they are drawn this many times larger


def fan_hammer(d, x, y, size, turn=0.0, line=1.6, handle=(196, 140, 84, 255), head=(150, 150, 156, 255)):
    """The hammer in the hand of a small fan, its middle at x, y."""
    c, s = math.cos(turn), math.sin(turn)

    def shape(x0, y0, x1, y1, grow, color):
        points = ((x0 - grow, y0 - grow), (x1 + grow, y0 - grow), (x1 + grow, y1 + grow), (x0 - grow, y1 + grow))
        d.polygon([((x + px * c - py * s) * FAN_SCALE, (y + px * s + py * c) * FAN_SCALE) for px, py in points], fill=color)
    dark = tuple(int(v * 0.72) for v in head[:3]) + (255,)
    bright = tuple(int(v + (255 - v) * 0.6) for v in head[:3]) + (255,)
    for grow, colors in ((line, ((44, 22, 16, 255),) * 5), (0, (handle, head, dark, bright, bright))):
        shape(-size * 0.055, -size * 0.3, size * 0.055, size * 0.5, grow, colors[0])
        shape(-size * 0.3, -size * 0.5, size * 0.3, -size * 0.18, grow, colors[1])
        if not grow:
            shape(-size * 0.3, -size * 0.27, size * 0.3, -size * 0.18, 0, colors[2])
            shape(-size * 0.26, -size * 0.46, size * 0.26, -size * 0.41, 0, colors[3])
            for side in (-1, 1):
                a, b = sorted((side * size * 0.2, side * size * 0.24))
                shape(a, -size * 0.5, b, -size * 0.18, 0, dark)


def bro_fans(game, name):
    """Four pictures of a Bro who cheers with a hammer, seen from a little above, so that the color of the helmet shows."""
    model = Bro(game.file(f"{name}/model_lod"))
    images = {n: np.asarray(game(f"{name}/model_lod", n)) for n in {t[0][0] for t in model.triangles}}
    out = []
    for up, other, yaw in ((0.0, 0.1, 0.0), (0.45, 0.5, 0.2), (0.9, 0.9, 0.0), (0.45, 0.5, -0.2)):
        img, joints = picture(model, images, 64, {
            THROWING_ARM[0]: turn_to((1, 0, 0), (math.cos(up), -math.sin(up), -0.35)),
            HOLDING_ARM[0]: turn_to((-1, 0, 0), (-math.cos(other), -math.sin(other), -0.3))}, yaw, FAN_PITCH)
        shoulder, hand = np.array(joints[THROWING_ARM[0]]), np.array(joints[THROWING_ARM[2]])
        way = (hand - shoulder) / (np.linalg.norm(hand - shoulder) or 1)
        x, y = (hand + way * 12) / FAN_SCALE
        size = 21
        lean = -0.5 + up * 0.5
        # The handle's middle is in the hand.
        fan_hammer(ImageDraw.Draw(img), max(size * 0.42, min(64 - size * 0.42, x - 0.0)), max(size * 0.62, y - size * 0.24), size, lean, line=1.0)
        a = np.asarray(img.resize((64, 64), Image.BOX)).copy()
        # The game shows a pixel or it doesn't, so that the crowd needs no sorting.
        a[..., 3] = np.where(a[..., 3] > 110, 255, 0)
        a[a[..., 3] == 0] = 0
        out.append(Image.fromarray(a))
    return out


def crowd_textures(game):
    """The Bros and others: four pictures of each, which the game puts together into moving fans.
    Gives the pictures of the fans as they are at first, and the sheet with all of them."""
    source = game("mario_stadium", 3)
    sheet = Image.new("RGBA", FAN_SHEET)
    for kind, name in enumerate(("hammer_bro", "fire_bro", "boomerang_bro")):
        for frame, fan in enumerate(bro_fans(game, name)):
            sheet.paste(fan, (64 * frame, 64 * kind))
    # A blue Toad, a Goomba, a Shy Guy and a Paratroopa.
    for i, (column, row) in enumerate(((6, 0), (1, 0), (0, 0), (3, 4))):
        for frame in range(4):
            fan = source.crop((32 * column, 64 * (row + frame), 32 * column + 32, 64 * (row + frame) + 64))
            sheet.paste(fan, (128 * (i % 2) + 32 * frame, 192 + 64 * (i // 2)))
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
    """The crest as paint on the grass in center field."""
    a = np.asarray(draw_crest(folder).resize((CREST, CREST), Image.LANCZOS)).astype(float)
    # The blades of grass show through the paint.
    blades = np.random.default_rng(5).random((CREST, CREST))
    blades = 0.5 * blades + 0.5 * np.roll(blades, 1, 0)
    rgb = a[..., :3] * (0.86 + 0.14 * blades)[..., None]
    green = np.array((86, 122, 40))
    rgb = rgb * 0.88 + green * 0.12
    solid = a[..., 3] > 110 + 30 * blades
    rgb[~solid] = green
    return Image.fromarray(np.dstack([rgb, solid * 255.0]).clip(0, 255).astype(np.uint8))


def textures(game):
    out = own_textures()
    out.update(crowd_textures(game))
    out["crest"] = grass_crest(game.art)
    for name, (stadium, number) in {
        "grass": ("mario_stadium", 12), "base": ("mario_stadium", 22), "chalk": ("mario_stadium", 20),
        "clouds": ("yoshi_park", 1), "waves": ("mario_stadium", 127), "paving": ("peach_garden", 44),
    }.items():
        out[name] = game(stadium, number)
    return out


# The field

# What lies under the ball and the players is less bright and busy, like in the original parks: color, contrast, brightness.
SOFT = {"grass": (0.62, 0.6, 0.98), "grass_edge": (0.6, 0.7, 0.96), "sawdust": (0.76, 0.6, 0.95), "tread_plate": (0.9, 0.7, 0.96),
        "mound": (0.76, 0.6, 0.95), "ruler": (0.82, 0.9, 0.96), }


def rect(x0, z0, x1, z1):
    return Polygon([(x0, z0), (x1, z0), (x1, z1), (x0, z1)])


def field_areas():
    """The infield, the turf inside the bases and the warning track."""
    home = Point(0, 0).buffer(HOME_RADIUS + GAP, 20)
    infield = Point(0, 18.4).buffer(29.0, 40).intersection(Polygon([(0, -3), (60, 57), (60, 80), (-60, 80), (-60, 57)]))
    inner = 1.3
    diamond = Polygon([(0, inner), (BASE - inner, BASE), (0, 2 * BASE - inner), (-(BASE - inner), BASE)])
    corners = unary_union([Point(p).buffer((HOME_RADIUS if i == 0 else CORNER_RADIUS) + GAP, 20) for i, p in enumerate(BASES)])
    mound = Point(0, 18.4).buffer(MOUND_RADIUS + 0.9, 24)
    turf = diamond.difference(corners).difference(mound)
    lanes = unary_union([LineString([(0, 0), (s * BASE, BASE)]).buffer(1.6) for s in (1, -1)])
    bases = unary_union([Point(p).buffer(CORNER_RADIUS + GAP, 20) for p in BASES[1:]])
    dirt = unary_union([infield, home, lanes, bases]).difference(turf)
    track = FIELD.difference(FIELD.buffer(-3.8, join_style=2))
    return dirt, turf, track


def bar(x0, z0, x1, z1, width):
    return LineString([(x0, z0), (x1, z1)]).buffer(width / 2, cap_style=2)


BLADE_THICK, BLADE_SLOPE = 0.055, 0.09  # how far the blades stand out of the ground, and how wide their slanted edge is
SHADOW_RADIUS = 4.4


def build_base_blade(b, x, z, spin, level):
    """A saw blade that lies in the clay around a base."""
    up = b.light((0, 1, 0))
    flat = tuple(255 * up * level)
    c, s = math.cos(spin), math.sin(spin)
    shape = blade_outline()
    low = [(p * c - q * s, p * s + q * c) for p, q in shape]
    # The same corners on the upper edge: each moves in along the middle between its two sides.
    top = []
    for before, (p, q), after in zip([low[-1], *low], low, [*low[1:], low[0]]):
        a = np.array((q - before[1], before[0] - p)) / math.dist((p, q), before)
        d = np.array((after[1] - q, p - after[0])) / math.dist((p, q), after)
        m = (a + d) / max(0.7, 1 + float(a @ d))
        top.append((p - m[0] * BLADE_SLOPE / CORNER_RADIUS, q - m[1] * BLADE_SLOPE / CORNER_RADIUS))

    def uv(p):
        return 0.5 + (p[0] * c + p[1] * s) / 2, 0.5 + (p[1] * c - p[0] * s) / 2

    def spot(p, y):
        return x + p[0] * CORNER_RADIUS, y, z + p[1] * CORNER_RADIUS
    f = SHADOW_RADIUS
    b.quad("blade_shadow", (x - f, 0.01, z - f), (x + f, 0.01, z - f), (x + f, 0.01, z + f), (x - f, 0.01, z + f), color=(255 * level,) * 3, wrap=(0, 0), normal=(0, 1, 0))
    for k in range(len(low)):
        n = (k + 1) % len(low)
        b.triangle("base_blade", [(x, BLADE_THICK, z), spot(top[k], BLADE_THICK), spot(top[n], BLADE_THICK)], [uv(p) for p in ((0, 0), top[k], top[n])], (flat,) * 3, normal=(0, 1, 0))
        out = np.array((low[n][1] - low[k][1], 0, low[k][0] - low[n][0]))
        out = out / np.linalg.norm(out)
        # Under the clay that has blown over one side, the edge can't be seen.
        p, q = shape[k]
        buried = min(1, 1.7 * (0.5 + 0.5 * math.cos(math.atan2(q, p) - BLADE_DRIFT)) ** 3)
        color = tuple(np.minimum(255, 255 * up * level * (b.light(out * 0.85 + (0, 0.53, 0)).mean() / up.mean()) ** (3.0 * (1 - buried))))
        for tri in ((low[k], low[n], top[n]), (low[k], top[n], top[k])):
            b.triangle("base_blade", [spot(p, 0.0 if p in low else BLADE_THICK) for p in tri], [uv(p) for p in tri], (color,) * 3, normal=out + (0, 1, 0))


CREST_Z, CREST_WIDTH, CREST_LENGTH = 73.0, 22.0, 28.0


def build_field(b, shadows):
    """Sawdust for the infield with saw blades around the bases but home plate, where the batters stand, foul lines that are rulers, and a warning track of cinders."""
    b.part("field", shadow=True)
    infield, turf, track = field_areas()
    lawn = FIELD.difference(track).difference(infield).difference(turf)
    # The outfield is mowed in rings around home plate, the way a saw blade is.
    rings = [(Point(0, 0).buffer(r + 7, 48).difference(Point(0, 0).buffer(r, 48)).intersection(FIELD), 0.84) for r in (50, 64, 78, 92)]
    rings = [(ring.simplify(0.12), v) for ring, v in rings]
    white = (255, 255, 255)
    edge = FIELD.buffer(-3.8, join_style=2).difference(FIELD.buffer(-4.4, join_style=2)).difference(infield)
    grass = (255, 232, 190)
    b.ground([(infield, "sawdust", SAWDUST_TILE, white, 0), (turf, "grass", 5.0, tuple(int(v * 0.9) for v in grass), 0),
              (track, "tread_plate", 4.0, white, 0), (lawn.difference(edge), "grass", 5.0, grass, 0), (edge, "grass", 5.0, grass, 0)],
             shadows, rings)

    # What lies on it: blades of grass over the edges of the sawdust, and the stripes along the track.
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
                    middle = Point((p[0] + q[0]) / 2, (p[1] + q[1]) / 2)
                    if length < 0.02:
                        continue
                    tex, w, tile, y = "grass_edge", 0.45, 2.6, 0.015
                    nx, nz = (q[1] - p[1]) / length * outward, -(q[0] - p[0]) / length * outward
                    level = 0.6 if shadows.covers(middle) else 1.0
                    color = tuple(np.array(grass) * level * 0.96)
                    u2 = u + length / tile
                    b.quad(tex, (p[0] + nx * w, y, p[1] + nz * w), (q[0] + nx * w, y, q[1] + nz * w), (q[0] - nx * 0.1, y, q[1] - nz * 0.1), (p[0] - nx * 0.1, y, p[1] - nz * 0.1),
                           (u, 0.04, u2, 0.95), color, wrap=(1, 0), normal=(0, 1, 0))
                    u = u2
    # At first and third the blades are turned so that the foul line passes between their holes.
    for (x, z), spin in zip(BASES[1:], (0.8, 0.8, 0.485)):
        build_base_blade(b, x, z, spin, 0.6 if shadows.covers(Point(x, z)) else 1.0)

    # The crest in center field, a little longer than it is wide, because everybody sees it from low above the ground.
    b.part("field_crest", shadow=True)
    x, z0, z1 = CREST_WIDTH / 2, CREST_Z - CREST_LENGTH / 2, CREST_Z + CREST_LENGTH / 2
    b.quad("crest", (-x, 0.035, z0), (x, 0.035, z0), (x, 0.035, z1), (-x, 0.035, z1), wrap=(0, 0), normal=(0, 1, 0), color=(225, 222, 216))

    b.part("field_lines", shadow=True)
    y, chalk = 0.03, (255, 255, 255)

    def line(x0, z0, x1, z1, width, tex="chalk", tile=2.0, uv=(0.1, 0.9), y=y, y_end=None, start=0.0):
        length = math.hypot(x1 - x0, z1 - z0)
        nx, nz = -(z1 - z0) / length * width / 2, (x1 - x0) / length * width / 2
        y_end = y if y_end is None else y_end
        b.quad(tex, (x0 - nx, y, z0 - nz), (x1 - nx, y_end, z1 - nz), (x1 + nx, y_end, z1 + nz), (x0 + nx, y, z0 + nz),
               (start / tile, uv[0], (start + length) / tile, uv[1]), chalk, wrap=(1, 0), normal=(0, 1, 0))
    for s in (1, -1):
        pole = RIGHT_POLE if s > 0 else LEFT_POLE
        # The outside edge of the tape is on the foul line's outside edge.
        # It goes over the blades at first and third base.
        start, end, middle = np.array((s * 1.55, 1.55)), np.array(pole), np.array(BASES[1 if s > 0 else 3])
        way = (end - start) / np.linalg.norm(end - start)
        at = float((middle - start) @ way)
        high, edge = BLADE_THICK + 0.01, CORNER_RADIUS * 0.94
        stops = [(0.0, y), (at - edge - 0.9, y), (at - edge, high), (at + edge, high), (at + edge + 0.9, y), (float((end - start) @ way), y)]
        for (p, low), (q, top) in zip(stops, stops[1:]):
            line(*(start + way * p), *(start + way * q), 0.42, "ruler", 4.0, (0.02, 0.98) if s > 0 else (0.98, 0.02), low, top, p)
        # The boxes of the batter and the catcher, as large as in the game's own stadiums.
        for x in (0.84, 2.69):
            line(s * x, -1.51, s * x, 1.51, 0.17)
        for z in (-1.42, 1.42):
            line(s * 0.84, z, s * 2.69, z, 0.17)
        line(s * 1.17, -3.66, s * 1.17, -1.5, 0.17)
    line(-1.17, -3.57, 1.17, -3.57, 0.17)
    c = tuple(np.array(chalk) * b.light((0, 1, 0)))
    corners = [(-0.58, 1.17), (0.58, 1.17), (0.58, 0.6), (0.0, 0.02), (-0.58, 0.6)]
    for i in range(1, 4):
        tri = [corners[0], corners[i], corners[i + 1]]
        b.triangle("steel_plate", [(x, 0.04, z) for x, z in tri], [((x + 0.58) / 1.16, (1.17 - z) / 1.15) for x, z in tri], (c, c, c), (0, 0), (0, 1, 0))
    b.dome("mound", (0, 0, 18.4), MOUND, 18)
    b.box("base", (0, 0.21, 18.4), (0.7, 0.05, 0.2), tile=1)
    for x, z in BASES[1:]:
        b.box("base", (x, 0, z), (0.55, 0.14, 0.55), math.pi / 4, tile=0.55)


# The walls

def build_quay(b):
    """The walkway along the bay, with lanterns and a rail, and the sign that counts the hits that go over it into the water."""
    b.part("quay")
    inner, outer = offset(BRICK, 3.4), offset(BRICK, QUAY_DEPTH)
    b.band("paving", inner, outer, QUAY_TOP, QUAY_TOP, 6.0, (226, 206, 184))
    b.strip("bricks", outer[::-1], WATER - 0.4, QUAY_TOP, 5.0, dark=(0.55, 0.95), color=WARM)
    b.strip("bricks", (outer[0], inner[0])[::-1], WATER - 0.4, QUAY_TOP, 5.0, color=WARM, both_sides=True)
    b.strip("bricks", (inner[-1], outer[-1])[::-1], WATER - 0.4, QUAY_TOP, 5.0, color=WARM, both_sides=True)
    rail = resample(offset(BRICK, QUAY_DEPTH - 0.4), 6.0)
    for p, q in zip(rail, rail[1:]):
        b.beam("iron", (p[0], QUAY_TOP + 1.05, p[1]), (q[0], QUAY_TOP + 1.05, q[1]), 0.14)
    for k, p in enumerate(rail):
        b.box("iron", (p[0], QUAY_TOP, p[1]), (0.16, 1.05, 0.16), tile=2)
        if k % 2:
            b.lathe("iron", (p[0], QUAY_TOP, p[1]), [(0.24, 0), (0.12, 0.6), (0.1, 5.0)], 6)
            b.lathe("lamp", (p[0], QUAY_TOP + 5.0, p[1]), [(0.22, 0), (0.42, 0.5), (0.3, 0.9)], 6, color=(330, 310, 260), lit=False)
            b.lathe("iron", (p[0], QUAY_TOP + 5.9, p[1]), [(0.5, 0), (0, 0.45)], 6)
    add_fans(b, offset(BRICK, QUAY_DEPTH - 1.6), QUAY_TOP - 0.05, 2.3, 245, random.Random(9), 1.7)

    # The sign takes the last column of the wall, which has no arch.
    b.current = next(p for p in b.parts if p.name == "quay")
    a, c = np.array(BRICK[1]), np.array(BRICK[2])
    along = (c - a) / np.linalg.norm(c - a)
    out = np.array((-along[1], along[0]))
    m = a + (c - a) * 3.5 / COLUMNS[1]

    def spot(side, front, y):
        # The batter sees the wall's direction from right to left.
        p = m - along * side + out * front
        return (p[0], y, p[1])
    b.card("splash_sign", spot(0, 0.3, SIGN_LOW), SIGN_WIDTH, 2 * SIGN_WIDTH, out, color=(278, 262, 240))
    b.box("iron", spot(0, -0.02, SIGN_LOW), (SIGN_WIDTH, 2 * SIGN_WIDTH, 0.6), math.atan2(out[0], out[1]), tile=4)
    pixel = SIGN_WIDTH / 128
    for k, x in enumerate((37, 91)):
        b.card(f"count{k}", spot((x - 64) * pixel, 0.34, SIGN_LOW + (256 - 232) * pixel), 43 * pixel, 82 * pixel, out)

    # Pipes on the wall for the water that shoots up after a splash.
    for p in jet_places():
        b.lathe("brass", (p[0], BRICK_TOP - 0.1, p[2]), [(0.62, 0), (0.62, 0.3), (0.34, 0.4), (0.34, 1.1), (0.52, 1.5), (0.3, 1.5)], 8, color=(290, 270, 240))


SIGN_WIDTH, SIGN_LOW = 3.9, 0.25


def jet_places():
    """Over the walk on the brick wall, between the arches."""
    (a, c), out = np.array(BRICK[:2]), arches()[0][1]
    return [(x, BRICK_TOP + 1.35, z) for x, z in (a + (c - a) * k / COLUMNS[0] - out * 2.7 for k in range(1, COLUMNS[0]))]


def build_walls(b):
    b.part("walls", shadow=True)
    # Everything is laid from right to left, so the field is on the path's left.
    for (a, c, top), columns, picked in zip(BRICK_SIDES, COLUMNS, ARCH_COLUMNS):
        spots = [tuple(np.array(a) + (np.array(c) - a) * k / columns) for k in range(columns + 1)]
        b.strip("bricks", (a, c), ARCH_ROW, top, math.dist(a, c) / columns, dark=(0.94, 1.08), color=WARM)
        for k in range(columns):
            b.strip("arch" if k in picked else "bricks", spots[k:k + 2], 0, ARCH_ROW, math.dist(a, c) / columns, dark=(0.76, 0.94), color=WARM)
    column = math.dist(*BRICK[:2]) / COLUMNS[0]
    for middle, out, along in arches():
        # The chute behind it: its end, its sides and its floor.
        half = column * 0.46
        back = -out * ARCH_DEPTH
        near, far = [middle + along * side * half for side in (-1, 1)], [middle + along * side * half + back for side in (-1, 1)]
        b.strip("tunnel", (tuple(far[0]), tuple(far[1])), 0, ARCH_ROW * 0.9, 2 * half, lit=False, wrap=(0, 0))
        b.strip("dark_wood", (tuple(near[0]), tuple(far[0])), 0, ARCH_ROW * 0.9, 3, color=(120, 92, 80), lit=False)
        b.strip("dark_wood", (tuple(far[1]), tuple(near[1])), 0, ARCH_ROW * 0.9, 3, color=(120, 92, 80), lit=False)
        b.band("dark_wood", [tuple(near[0]), tuple(near[1])], [tuple(v) for v in far], 0.03, 0.03, 3, color=(190, 150, 120), lit=False)
        # Its lamp, which is off. The game puts a model with a bright one in its place.
        p = middle + out * 0.32
        b.lathe("iron", (*(p[:1]), ARCH_ROW + 0.1, p[1]), [(0.5, 0.42), (0.34, 0.62), (0.1, 0.72)], 8)
        b.lathe("iron", (p[0], ARCH_ROW + 0.52, p[1]), [(0.32, 0), (0.3, 0.3), (0, 0.5)], 8, axis=(0, -1, 0), color=(120, 96, 96))

    # A steel rail with a walk behind it, like the one over the arches at the real park.
    b.strip("rail", offset(BRICK, -0.07), BRICK_TOP - 0.5, BRICK_TOP, 1.7, wrap=(1, 0), dark=(0.95, 1))
    b.band("iron", offset(BRICK, -0.07), offset(BRICK, 0.4), BRICK_TOP, BRICK_TOP, 3)
    walk = offset(BRICK, 3.4)
    b.band("bench", offset(BRICK, 0.4), walk, BRICK_TOP - 0.05, BRICK_TOP - 0.05, 4, WOOD)
    b.strip("bricks", walk[::-1], QUAY_TOP, BRICK_TOP, 4, dark=(0.6, 0.9), color=WARM)
    for path in ((tuple(BRICK[0]), walk[0]),):
        b.strip("bricks", path[::-1], 0, BRICK_TOP, 4, color=WARM, both_sides=True)
    rail = resample(offset(BRICK, 3.2), 5.0)
    for p, q in zip(rail, rail[1:]):
        b.beam("bright_iron", (p[0], BRICK_TOP + 1.05, p[1]), (q[0], BRICK_TOP + 1.05, q[1]), 0.12)
    for p in rail:
        b.box("bright_iron", (p[0], BRICK_TOP, p[1]), (0.12, 1.05, 0.12), tile=2)

    # The side of a boiler beside the lower bricks, with a walk of planks on both.
    b.strip("plates", LUMBER[1:], 0, LUMBER_TOP, 2 * LUMBER_TOP, dark=(0.8, 1.06), color=WARM)
    b.strip("rail", offset(LUMBER[:2], -0.07), LUMBER_TOP - 0.5, LUMBER_TOP, 1.7, wrap=(1, 0), dark=(0.95, 1))
    b.band("iron", offset(LUMBER[:2], -0.07), offset(LUMBER[:2], 0.4), LUMBER_TOP + 0.01, LUMBER_TOP + 0.01, 3)
    b.band("bench", LUMBER, offset(LUMBER, 6.0), LUMBER_TOP, LUMBER_TOP, 4.0, WOOD)
    b.strip("bricks", offset(LUMBER, 6.0)[::-1], 0, LUMBER_TOP, 5.0, dark=(0.6, 0.9))
    for end, back, turn in ((LUMBER[0], offset(LUMBER, 6.0)[0], -1), (LUMBER[-1], offset(LUMBER, 6.0)[-1], 1)):
        b.strip("plates", (end, back)[::turn], 0, LUMBER_TOP, 2 * LUMBER_TOP, color=WARM, both_sides=True)

    # The pegboard with its tools.
    b.strip("tool_wall", PEGBOARD, 0, LEFT_TOP, LEFT_TOP * 4, dark=(0.82, 1.06), color=WARM)
    b.band("iron", PEGBOARD, offset(PEGBOARD, 0.45), LEFT_TOP, LEFT_TOP, 3)

    # The foul side: low boards under a striped rail.
    b.strip("dark_wood", FOUL, 0, FOUL_TOP, 3.0, dark=(0.75, 1.15), color=(255, 236, 214))
    b.strip("rail", offset(FOUL, -0.05), FOUL_TOP - 0.34, FOUL_TOP, 1.4, wrap=(1, 0))
    b.band("iron", offset(FOUL, -0.05), offset(FOUL, 0.35), FOUL_TOP, FOUL_TOP, 2.0)


# The stands

def add_fans(b, path, y, size, bright, rng, spacing=FAN_SPACING, empty=None):
    """A row of fans, each a picture of its own that the game turns toward the camera."""
    before_part = b.current
    name = f"crowd_{size}"
    b.current = next((p for p in b.parts if p.name == name), None) or b.part(name, turning=size)
    before = None
    for p, q in zip(path, path[1:]):
        length = math.dist(p, q)
        count = max(1, round(length / (size * spacing)))
        for i in range(count):
            t = (i + 0.5 + rng.uniform(-0.14, 0.14)) / count
            back = 0.09 * size * (-1) ** i
            x = p[0] + (q[0] - p[0]) * t + (q[1] - p[1]) / length * back
            z = p[1] + (q[1] - p[1]) * t - (q[0] - p[0]) / length * back
            if empty is not None and y < 3.2 and empty.covers(Point(x, z)):
                continue
            place = rng.choice([k for k in (0, 1, 2, SMALL, SMALL, SMALL) if k == SMALL or k != before])
            before = place
            u0, u1 = (place + 0.01) / CROWD_PLACES, (place + 0.99) / CROWD_PLACES
            if rng.random() < 0.5:
                u0, u1 = u1, u0
            b.quad(f"crowd{rng.randrange(3)}", (x - size / 2, y, z), (x + size / 2, y, z), (x + size / 2, y + size, z), (x - size / 2, y + size, z),
                   (u0, 0, u1, 1), tuple(int(bright * v) for v in EVENING), (0.8, 1.0), lit=False, wrap=(0, 0), normal=(0, 0, -1))
    b.current = before_part


def split_at_aisles(path, spots, half):
    """The parts of a path between its aisles. spots: how far along they are, from 0 to 1."""
    lengths = [math.dist(p, q) for p, q in zip(path, path[1:])]
    total, out, piece, run = sum(lengths), [], [path[0]], 0.0
    cuts = [v for s in spots for v in (s * total - half, s * total + half)]

    def at(d):
        for (p, q), length in zip(zip(path, path[1:]), lengths):
            if d <= length:
                return tuple(np.array(p) + np.subtract(q, p) * d / length)
            d -= length
        return path[-1]
    marks = sorted([(d, "cut", k % 2) for k, d in enumerate(cuts)] + [(sum(lengths[:i + 1]), "corner", path[i + 1]) for i in range(len(lengths))])
    inside = False
    for d, kind, v in marks:
        if kind == "corner":
            if not inside:
                piece.append(v)
        elif v == 0:
            out.append(piece + [at(d)])
            inside = True
        else:
            piece, inside = [at(d)], False
    del run
    return out + [piece]


def stand(b, path, rows, low, rise, run, setback, size, seed, dark=1.0, aisles=(), empty=None):
    """Rows of green benches with a crowd, and stairs with yellow edges between them. Returns the path and height of the top row's back."""
    rng = random.Random(seed)
    y, d = low, setback
    for row in range(rows):
        front, back = offset(path, d), offset(path, d + run)
        level = dark * (0.86 + 0.14 * row / max(1, rows - 1))
        tint = tuple(int(v * level) for v in WOOD)
        b.strip("seat", front, y - rise, y, 4.0, color=tint, dark=(0.6, 0.95))
        b.band("seat", front, back, y, y, 4.0, tint)
        for piece in split_at_aisles(offset(path, d + run * 0.55), aisles, 0.9):
            add_fans(b, piece, y - 0.05, size, int(252 * level), rng, empty=empty)
        y += rise
        d += run
    for s in aisles:
        a = split_at_aisles(offset(path, setback), (s,), 0.75)
        c = split_at_aisles(offset(path, d), (s,), 0.75)
        p, q, r, t = a[0][-1], a[1][0], c[1][0], c[0][-1]
        lift = rise / run * 0.0 + 0.1
        b.quad("dark_wood", (p[0], low - rise + lift, p[1]), (q[0], low - rise + lift, q[1]), (r[0], y - rise + lift, r[1]), (t[0], y - rise + lift, t[1]),
               (0, 0, 0.9, rows * 1.0), tuple(int(v * dark) for v in (236, 220, 196)), normal=(0, 1, 0), lit=False)
    return offset(path, d), y - rise


def build_stands(b):
    b.part("stands")
    foul = FOUL[1:-1]
    # The lower rows, the food stands under the upper rows, then a tin roof with teeth.
    top, y = stand(b, foul, LOWER_ROWS, 2.2, 0.95, 1.5, 0.6, 2.3, 1, aisles=(0.1, 0.3, 0.5, 0.7, 0.9), empty=dugout_area())
    b.strip("shop_front", top, y, y + 4.6, -18.4, dark=(0.86, 1.0), color=WARM, lit=False)
    balcony = offset(foul, 7.6)
    deck = y + 4.4
    b.strip("bright_iron", balcony, deck, deck + 0.35, 3)
    b.strip("iron", balcony, deck + 0.35, deck + 1.5, 4, dark=(0.85, 1.05), color=WARM)
    b.strip("saw_edge", offset(balcony, -0.06), deck - 0.9, deck + 0.4, 5.2, wrap=(1, 0), lit=False)
    b.band("dark_wood", balcony, offset(foul, 9.8), deck, deck, 4, color=(170, 160, 150), lit=False, under=True)
    top, y = stand(b, foul, UPPER_ROWS, deck + 1.0, 1.05, 1.5, 7.8, 2.3, 2, 0.94, aisles=(0.2, 0.4, 0.6, 0.8))
    b.strip("foundry", top, y - 1, y + 6.0, 7.0, dark=(0.85, 0.95), color=WARM)
    eave, ridge = offset(foul, 6.0), offset(foul, 16.8)
    roof = y + 3.2  # which is ROOF
    print(roof) if abs(roof - ROOF) > 0.01 else None
    b.band("roof_iron", eave, ridge, roof, roof + 3.4, 5.0, WARM)
    b.band("dark_wood", offset(foul, 6.05), ridge, roof - 0.3, roof + 3.1, 4, color=(150, 128, 108), lit=False, under=True)
    b.strip("saw_edge", offset(foul, 5.92), roof - 1.3, roof + 0.12, 5.6, wrap=(1, 0), lit=False)
    b.strip("foundry", ridge[::-1], 0, roof + 3.4, 11.5, uv_v=(0, 2))
    for p, low in zip(resample(offset(foul, 7.0), 12), [deck] * 99):
        b.box("iron", (p[0], low, p[1]), (0.5, roof - low + 0.2, 0.5), tile=2, color=WARM)
    # The ends of the two wings.
    for i, facing in ((0, 1), (-1, -1)):
        front, back = foul[i], ridge[i]
        for (p, q), low, high in (((front, back), 0, (2.2, roof - 0.4)), ((offset(foul, 7.6)[i], back), roof - 7.0, (roof - 6.0, roof + 3.2))):
            b.strip("bricks", (p, q) if facing < 0 else (q, p), low, high if facing < 0 else high[::-1], 7.0, uv_v=(0, 2), color=WARM, both_sides=True)

    # The rows go on around both poles.
    for path, seed in ((FOUL[-2:], 11), (FOUL[:2], 12)):
        top, y = stand(b, path, 5, 2.2, 0.95, 1.5, 0.6, 2.3, seed, aisles=(0.5,))
        b.strip("bricks", top, y, y + 2.4, 5.0, color=WARM)
        b.band("iron", top, offset(top, 0.6), y + 2.4, y + 2.4, 3)
        b.strip("bricks", offset(top, 0.6)[::-1], 0, y + 2.4, 5.0)
        end = (path[-1], offset(top, 0.6)[-1]) if seed == 11 else (offset(top, 0.6)[0], path[0])
        b.strip("bricks", end[::-1], 0, (y + 2.4, 2.2) if seed == 11 else (2.2, y + 2.4), 5.0, color=WARM, both_sides=True)

    # The bleachers in left field, with painted boards along their back.
    b.part("bleachers")
    path = [LEFT_CENTER, LEFT, LEFT_POLE]
    b.strip("dark_wood", offset(path, 0.9), 0, LEFT_TOP + 0.9, 4)
    top, y = stand(b, path, BLEACHER_ROWS, LEFT_TOP + 1.0, 0.95, 1.6, 0.9, 2.3, 3, aisles=(0.22, 0.5, 0.78))
    b.strip("back_boards", top, y, y + 4.2, -16.8, color=WARM, dark=(0.94, 1.04))
    b.band("iron", top, offset(top, 0.6), y + 4.2, y + 4.2, 3)
    b.strip("bricks", offset(top, 0.6)[::-1], 0, y + 4.2, 7)
    for end, back, turn in ((path[0], offset(top, 0.6)[0], -1), (path[-1], offset(top, 0.6)[-1], 1)):
        b.strip("bricks", (end, back) if turn > 0 else (back, end), 0, (LEFT_TOP, y + 4.2)[::turn], 6.0, color=WARM, both_sides=True)
    add_fans(b, offset(BRICK, 1.7), BRICK_TOP - 0.05, 2.3, 255, random.Random(4), 1.0)
    add_fans(b, offset(LUMBER, 3.4), LUMBER_TOP - 0.05, 2.3, 255, random.Random(6), 0.95)


DUGOUTS = [((-36.4, 13.5), (-30.6, -1.0)), ((30.6, -1.0), (36.4, 13.5))]


def dugout_area():
    """Where no fans can stand."""
    return unary_union([Polygon([*offset(d, -1.0), *offset(d, 2.6)[::-1]]) for d in DUGOUTS])


def build_dugouts(b):
    """Open toolboxes with a handle on the lid."""
    b.part("dugouts")
    for path in DUGOUTS:
        lid, front, back = offset(path, -0.75), offset(path, -0.25), offset(path, 2.4)
        length = math.dist(*path)
        b.strip("toolbox", front, 0, 2.45, length / 2, lit=False)
        b.strip("iron", lid, 2.35, 3.0, 40, color=WARM)
        b.strip("bright_iron", offset(lid, -0.02), 2.55, 2.66, 40)
        b.band("iron", lid, back, 3.0, 3.15, 4, color=WARM)
        b.band("dark_wood", lid, front, 2.35, 2.35, 4, under=True)
        for i in (0, 1):
            b.strip("iron", (lid[i], back[i]) if i else (back[i], lid[i]), 0, 3.05, 4.0, color=WARM, both_sides=True)
        a, c = (np.array(offset(path, 0.7)[0]) * (1 - t) + np.array(offset(path, 0.7)[1]) * t for t in (0.36, 0.64))
        for p in (a, c):
            b.beam("iron", (p[0], 3.0, p[1]), (p[0], 3.9, p[1]), 0.22)
        b.beam("bright_iron", (a[0], 3.9, a[1]), (c[0], 3.9, c[1]), 0.34)
        for p in resample(offset(path, -0.7), 5.0)[1:-1]:
            b.beam("iron", (p[0], 0, p[1]), (p[0], 2.4, p[1]), 0.13)


def build_pennants(b):
    """Flags along the roof, which the game waves."""
    foul = FOUL[1:-1]
    places = resample(offset(foul, 6.3), 17)[1:-1]
    for k, color in enumerate(BROS):
        b.part(f"flag_{color}", origin=(0, 0, 0), copies=[(x, ROOF + 0.2, z) for x, z in places[k::3]])
        b.lathe("bright_iron", (0, 0, 0), [(0.09, 0), (0.07, 4.6)], 5)
        b.quad("pennant", (0, 2.5, 0), (3.4, 2.5, 0), (3.4, 4.5, 0), (0, 4.5, 0), (k / 3 + 0.004, 0, k / 3 + 0.33, 1), lit=False, wrap=(0, 0), both_sides=True)


ROOF = 19.75


# What stands around

def shed_place():
    """The toolshed behind center field: (middle of its front, the way it looks, to its right for the batter)."""
    m = np.array((-15.0, 116.0))
    f = -m / np.linalg.norm(m)
    return m, f, np.array((-f[1], f[0]))


def build_shed(b):
    """The toolshed itself, with the scoreboard on its front, its doors under it, and a saw blade that turns on the roof."""
    b.part("shed")
    m, f, right = shed_place()
    right = right if right[0] > 0 else -right
    half, deep, wall, peak = 17.5, 18.0, 15.0, 24.0

    def at(side, back, y):
        p = m + right * side - f * back
        return (p[0], y, p[1])
    normal = (f[0], 0, f[1])
    b.quad("shed_wall", at(-half, 0, 0), at(half, 0, 0), at(half, 0, wall), at(-half, 0, wall), (0, 0, 4, 1.72), WARM, (0.82, 1.02), normal=normal)
    c = tuple(np.array(WARM) * b.light(np.array(normal)))
    b.triangle("siding", (at(-half, 0, wall), at(half, 0, wall), at(0, 0, peak)), ((0, 0), (5, 0), (2.5, -1.6)), (c, c, c), normal=normal)
    for side in (-1, 1):
        n = (right[0] * side, 0, right[1] * side)
        b.quad("shed_wall", at(side * half, 0, 0), at(side * half, deep, 0), at(side * half, deep, wall), at(side * half, 0, wall), (0, 0, 2, 1.72), WARM, normal=n)
        # The roof, wider than the walls, with saw blades along its front.
        low = wall - 1.6
        a, d = at(side * (half + 3), -1.6, low), at(side * (half + 3), deep + 1, low)
        e, g = at(0, -1.6, peak + 0.4), at(0, deep + 1, peak + 0.4)
        n = np.array((right[0] * side * (peak - low), half + 3, right[1] * side * (peak - low)))
        b.quad("shingles", a, d, g, e, (0, 0, 3, 3.4), WARM, normal=n / np.linalg.norm(n))
        b.quad("dark_wood", a, d, g, e, (0, 0, 3, 3), (150, 120, 100), lit=False, normal=-n / np.linalg.norm(n))
        lower = [np.array(v) - (0, 1.7, 0) for v in (a, e)]
        b.quad("saw_edge", lower[0], lower[1], e, a, (0, 0, 4, 1), lit=False, wrap=(1, 0), both_sides=True)

    def board(tex, side, y, width, height, out=0.15, uv=(0, 0, 1, 1), color=(255, 255, 255)):
        b.card(tex, at(side, -out, y), width, height, f, uv, color)
    board("scoreboard", 0, 7.0, 29.0, 7.25, uv=(0, 0, 1, SCOREBOARD[1] / (SCOREBOARD[1] + DIGIT_HEIGHT)))
    board("big_sign", 0, peak - 7.4, 21.0, 10.5, 1.9)
    # A brick chimney on one side of the roof.
    p = at(half * 0.62, 8, wall + 1)
    b.box("bricks", p, (2.6, 9.0, 2.6), math.atan2(f[0], f[1]), tile=4, color=WARM)
    b.box("dark_wood", (p[0], p[1] + 9.0, p[2]), (3.2, 0.6, 3.2), math.atan2(f[0], f[1]), tile=4)

    # The blade is a model of its own, looking toward -z, so that the game can turn it.
    b.part("blade", origin=(0, 0, 0), copies=[at(0, -0.6, peak + 4.6)])
    r = 6.0
    for back in (False, True):
        b.quad("blade", (r, -r, 0), (-r, -r, 0), (-r, r, 0), (r, r, 0), lit=False, wrap=(0, 0), normal=(0, 0, 1 if back else -1))


def ball(b, tex, center, radius, stretch=1.0, sides=8, rings=4, axis=(0, 1, 0), color=(255, 255, 255), uv=(1, 1)):
    profile = [(radius * math.sin(math.pi * i / rings), -radius * stretch * math.cos(math.pi * i / rings)) for i in range(rings + 1)]
    b.lathe(tex, center, profile, sides, uv, color, axis)


def finger(b, base, tip, radius, tex="leather", sides=9, color=WARM):
    base, tip = np.array(base, float), np.array(tip, float)
    n = np.linalg.norm(tip - base)
    b.lathe(tex, base, [(radius * 0.92, 0), (radius, n * 0.6), (radius * 0.8, n * 0.9), (0, n * 1.05)], sides, (2, 1.5), color, tip - base)


def build_landmarks(b):
    """What Oracle Park has behind left field, only from a workshop: a giant work glove instead of the baseball glove, and an
    oil can that tips over instead of the bottle."""
    b.part("landmarks")
    x, z, y = -45.0, 116.0, 9.0
    b.box("lumber", (x, 0, z), (15, y, 9), 0.36, tile=9, color=WARM, top="bench")
    f = np.array((-x, -z)) / math.hypot(x, z)
    r = np.array((-f[1], f[0]))
    r = r if r[0] > 0 else -r

    def at(side, front, up):
        p = np.array((x, z)) + r * side + f * front
        return (p[0], y + up, p[1])
    b.lathe("cuff", at(0, 0, 0), [(3.4, 0), (3.7, 2.2), (3.2, 3.4)], 14, (6, 1), WARM)
    b.lathe("leather", at(0, 0, 3.2), [(3.2, 0), (4.4, 2.2), (4.7, 5.0), (4.2, 7.4), (0, 8.6)], 14, (4, 2), WARM)
    for k, (side, height) in enumerate(((-3.1, 5.6), (-1.05, 6.9), (1.05, 6.7), (3.1, 5.2))):
        finger(b, at(side, 0.2, 9.0), at(side * 1.3, 0.2, 9.2 + height), 1.32)
    finger(b, at(3.6, 0.6, 5.0), at(8.6, 1.0, 9.8), 1.45)

    # Foul poles that are hammers, standing on their handles.
    for (px, pz), height in ((RIGHT_POLE, 21.0), (LEFT_POLE, 21.0)):
        k = 0.1 if px > 0 else -0.1
        px, pz = px + k, pz + 0.1
        b.lathe("brass", (px, 0, pz), [(0.3, 0), (0.3, height)], 8, color=(350, 330, 290))
        d = np.array((px, pz)) / math.hypot(px, pz)
        way = np.array((d[1], 0, -d[0]))
        b.lathe("bright_iron", np.array((px, height + 0.9, pz)) - way * 2.6, [(1.25, 0), (1.4, 0.2), (1.4, 1.1), (1.05, 1.35), (1.05, 3.85), (1.4, 4.1), (1.4, 5.0), (1.25, 5.2)], 12, axis=way, cap="bright_iron")
        b.disc("bright_iron", np.array((px, height + 0.9, pz)) - way * 2.6, 1.25, -way, 12)
        b.lathe("iron", (px, height + 2.0, pz), [(0.55, 0), (0.55, 0.8), (0, 1.0)], 8)

    # Work lamps on iron tripods light the field.
    for px, pz, height in ((-84, 38, 34), (76, 30, 34), (-75, 92, 31), (22, 124, 31)):
        f = np.array((-px, 40.0 - pz))
        f /= np.linalg.norm(f)
        r = np.array((-f[1], f[0]))
        for side, front in ((-3.2, 1.8), (3.2, 1.8), (0, -3.6)):
            p = np.array((px, pz)) + r * side + f * front
            b.beam("iron", (p[0], 0, p[1]), (px, height - 3.0, pz), 0.55, tile=6, color=WARM)
        for k in range(2):
            for side in (-2.5, 2.5):
                q = np.array((px, pz)) + r * side
                b.box("iron", (q[0], height - 3 + 3.6 * k, q[1]), (4.7, 3.4, 1.2), math.atan2(f[0], f[1]), tile=4)
                b.card("lamp", (q[0] + f[0] * 0.65, height - 2.7 + 3.6 * k, q[1] + f[1] * 0.65), 4.1, 2.8, f, color=(330, 322, 280), wrap=(1, 1))
        b.beam("iron", (px - r[0] * 5, height + 0.6, pz - r[1] * 5), (px + r[0] * 5, height + 0.6, pz + r[1] * 5), 0.4)

    # Lumber and barrels of bolts in the yard, seen between the stands.
    rng = random.Random(8)
    for px, pz in ((-31, 114), (8, 121), (13, 119), (30, 116)):
        b.box("lumber", (px, 0, pz), (6, rng.uniform(8.0, 10.5), 4), rng.uniform(-0.3, 0.3), tile=9, color=WARM, top="bench")
    # The oil can and its drop.
    can = CAN
    b.box("lumber", (can[0], 0, can[2]), (8, can[1], 8), 0.6, tile=9, color=WARM, top="bench")
    b.part("oil_can", origin=(0, 0, 0), copies=[can])
    b.lathe("iron", (0, 0, 0), [(3.4, 0), (3.6, 0.4), (3.6, 3.6), (3.0, 4.4), (1.2, 7.2), (0.8, 7.8)], 16, (3, 1), WARM)
    b.lathe("bright_iron", (0, 7.6, 0), [(0.95, 0), (0.6, 0.6), (0.24, 7.4)], 8, axis=(0.45, 1, -0.3))
    for y0, y1 in ((1.0, 0.8), (3.0, 0.8)):
        b.beam("bright_iron", (-3.4, y0 + 0.2, 0), (-5.6, y0 + 0.8, 0), 0.5)
    b.beam("bright_iron", (-5.5, 0.8, 0), (-5.5, 4.2, 0), 0.5)
    


CAN = (-31.0, 9.5, 121.0)


def build_blocks(b):
    """Two rows of Brick Blocks in the air on both sides of the outfield, where a pair of Bros hops up and down."""
    b.part("blocks")
    for middle, low, f in block_rows():
        right = np.array((-f[1], f[0]))
        for row in range(2):
            for k in range(BLOCKS):
                p = middle + right * (k - (BLOCKS - 1) / 2) * BLOCK
                b.box("question_block" if row and k == BLOCKS // 2 else "brick_block", (p[0], low + ROW_RISE * row - BLOCK, p[1]), (BLOCK * 0.98,) * 3,
                      math.atan2(f[0], f[1]), tile=BLOCK, dark=(0.86, 1.04), color=WARM)


def hammer_shapes(b, center, size):
    """A hammer that stands upright, with its handle's middle at center."""
    c = np.array(center, float)
    b.lathe("post", c - (0, 0.5 * size, 0), [(0.075 * size, 0), (0.075 * size, size)], 6)
    b.lathe("bright_iron", c + (0.0, 0.52 * size, 0.36 * size), [(0.2 * size, 0), (0.2 * size, 0.72 * size)], 8, axis=(0, 0, -1), cap="bright_iron")
    b.disc("bright_iron", c + (0.0, 0.52 * size, 0.36 * size), 0.2 * size, (0, 0, 1), 8)


def build_bros(b, bro):
    """Two pairs of Bros on the blocks, looking toward -z. The game moves them and their throwing arms. All share the shapes of
    the green one."""
    points, normals, joints = bro.pose({THROWING_ARM[0]: turn_to((1, 0, 0), (0, -1, 0)), HOLDING_ARM[0]: turn_to((-1, 0, 0), (-0.75, 0.6, -0.4))})
    share = bro.share(THROWING_ARM)

    def shapes(arm, origin):
        for (texture, wrap_s, wrap_t), corners, uvs in bro.triangles:
            if (max(share[k] for k in corners) > 0.4) != arm:
                continue
            places = [(points[k] - origin) * BRO_SIZE * (1, -1, 1) for k in corners]
            colors = [np.round(min(1.14, max(b.light(normals[k] * (1, -1, 1)))) * 32) / 32 * np.full(3, 240.0) for k in corners]
            b.triangle(f"bro{texture}", places, uvs, colors, (wrap_s, wrap_t), np.cross(places[1] - places[0], places[2] - places[0]))
    rows = block_rows()
    spots = {}
    for pair, names in enumerate((("green", "blue"), ("red", "green"))):
        middle, low, f = rows[pair]
        right = np.array((-f[1], f[0]))
        for k, name in enumerate(names):
            p = middle + right * (2 * k - 1) * 3.0
            spots.setdefault(name, []).append((p[0], low + ROW_RISE * (k ^ pair), p[1]))
    shoulder = SHOULDER * BRO_SIZE * (1, -1, 1)
    for n, name in enumerate(BROS):
        extra = {} if n == 0 else {"like": "bro_green", "swap": {f"bro{t}": f"bro{t}_{name}" for t in sorted({t[0][0] for t in bro.triangles})}}
        b.part(f"bro_{name}", origin=(0, 0, 0), copies=spots[name], **extra)
        if n == 0:
            shapes(False, np.zeros(3))
        if n:
            extra["like"] += "_arm"
        b.part(f"bro_{name}_arm", origin=(0, 0, 0), copies=[tuple(np.array(p) + shoulder * (1, 1, 1)) for p in spots[name]], **extra)
        if n == 0:
            shapes(True, SHOULDER)
    # The hammers they throw: two for each pair, hidden under the park until then.
    b.part("hammer", origin=(0, 0, 0), copies=[(0, HIDDEN, 0)] * HAMMERS)
    hammer_shapes(b, (0, 0, 0), 1.7)


HIDDEN = -30.0
HAMMERS = 4

# Barry Bonds' 756th home run, the one that broke the record, came down 435 feet from home plate in right center. Here
# the record belongs to the Hammer Bros.' grandpa, who stands there in brass. He has the shapes of the green Bro.
GRANDPA = (12.5, 112.0)
GRANDPA_SIZE, GRANDPA_BASE = 2.3, 13.6


def build_grandpa(b, bro):
    (x, z), y, size = GRANDPA, GRANDPA_BASE, GRANDPA_SIZE
    brass = {f"bro{t}": f"grandpa{t}" for t in {t[0][0] for t in bro.triangles}}
    shoulder = SHOULDER * BRO_SIZE * size * (1, -1, 1)
    arm = np.array((x, y, z)) + shoulder
    b.part("grandpa", origin=(0, 0, 0), copies=[(x, y, z)], like="bro_green", swap=brass, scale=size)
    b.part("grandpa_arm", origin=(0, 0, 0), copies=[tuple(arm)], like="bro_green_arm", swap=brass, scale=size)
    b.part("grandpa_hammer", origin=(0, 0, 0), copies=[tuple(arm + (0, 1.3 * size, 0))], like="hammer", swap={"post": "brass", "bright_iron": "brass"}, scale=size)
    b.part("grandpa_base")
    b.box("bricks", (x, 0, z), (4.6, y - 0.5, 4.6), tile=5, color=WARM)
    b.box("iron", (x, y - 0.5, z), (5.4, 0.5, 5.4), tile=4, color=WARM)
    # His mustache, over the beak.
    for side in (-1, 1):
        ball(b, "chalk_white", (x - 0.06 + side * 0.44, y + 4.98, z - 1.66), 0.27, 2.0, 8, 5, (side * 1.0, -0.5, 0.25), color=(270, 244, 206))
    b.card("record_shield", (x, y - 4.9, z - 2.5), 4.8, 4.8, (0, -1), color=(270, 262, 246))


def brassy(img, size):
    """A picture of a Bro as cast brass."""
    a = np.asarray(img.convert("RGBA").resize((min(img.width, size), min(img.height, size)), Image.BOX)).astype(float)
    light = np.clip((a[..., :3] @ (0.35, 0.5, 0.15) / 255 - 0.12) / 0.6, 0, 1)[..., None]
    out = np.array((104, 52, 14)) * (1 - light) + np.array((255, 196, 74)) * light
    return Image.fromarray(np.dstack([out, a[..., 3]]).clip(0, 255).astype(np.uint8))


def build_moving(b):
    """The lamp over the arch where the ball comes out."""
    b.part("arch_lamp", origin=(0, 0, 0), copies=[(0, HIDDEN, 0)] * 2)
    b.lathe("lamp", (0, 0.3, 0), [(0.36, 0), (0.34, 0.35), (0, 0.6)], 8, axis=(0, -1, 0), color=(420, 400, 300), lit=False)
    f = 2.3
    b.quad("glow", (f, -f, -0.5), (-f, -f, -0.5), (-f, f, -0.5), (f, f, -0.5), lit=False, wrap=(0, 0), normal=(0, 0, -1), both_sides=True)


# The Magikoopas in the bay, as in src/game/mods/toolshed.c: who sits where. They look toward x, so that the game can roll their
# paddles, and wait for balls that fall into the water, like the boats at the real park.
KAYAKS = {"blue": [(76.0, 92.0), (80.0, 74.0)], "red": [(67.0, 104.0)], "green": [(90.0, 88.0)], "yellow": [(79.0, 110.0)]}
KAYAK_HULLS = {"blue": (226, 112, 52), "red": (240, 196, 84), "green": (214, 92, 70), "yellow": (92, 160, 156)}
KOOPA_SIZE, KAYAK_SIZE, KAYAK_SINK = 1.25, 0.66, 0.2
KOOPA_WAIST, KOOPA_NECK, KOOPA_TRIANGLES = 0.42, 0.69, 350
KOOPA_SEAT = 0.42  # the waist over the water
# All that moves is a model of its own: the boat, the body on its waist, and the head, the arms and the paddle, which hang on the
# body. The arms are made as they are in the middle of a stroke. These are from the waist, for a size of 1: ahead, up, to the left.
KOOPA_SHOULDER = np.array((0.0, 0.58, 0.33))
KOOPA_GRIP = np.array((0.44, 0.34, 0.36))
KOOPA_ARM_BONES = {"left": (17, 18), "right": (23, 24)}
KOOPA_HEAD_BONE = 70


def build_kayaks(b, koopa):
    ahead, up, left = KOOPA_GRIP - KOOPA_SHOULDER
    points, normals, _ = koopa.pose({17: turn_to((1, 0, 0), (left, -up, -ahead)), 23: turn_to((-1, 0, 0), (-left, -up, -ahead))})
    # What is under the waist sits in the boat.
    koopa.triangles = [t for t in koopa.triangles if -points[t[1], 1].mean() > KOOPA_WAIST]
    glasses = [t for t in koopa.triangles if t[0][0] == GLASSES]  # these would fall apart
    koopa.triangles = [t for t in koopa.triangles if t[0][0] != GLASSES]
    koopa.simplify(KOOPA_TRIANGLES)
    koopa.triangles += glasses
    forward = np.array(((0, 0, -1), (0, -1, 0), (1, 0, 0)), float)  # from y down and toward -z
    places, normals = points @ forward.T - (0, KOOPA_WAIST, 0), normals @ forward.T
    shares = {side: koopa.share(bones) for side, bones in KOOPA_ARM_BONES.items()}
    shares["head"] = koopa.share((KOOPA_HEAD_BONE,))
    numbers = sorted({t[0][0] for t in koopa.triangles})
    sides = {"left": np.array((1, 1, 1)), "right": np.array((1, 1, -1))}
    origins = {"body": np.zeros(3), "head": np.array((0, KOOPA_NECK, 0)), **{side: KOOPA_SHOULDER * m for side, m in sides.items()}}

    def shapes(piece):
        for (texture, wrap_s, wrap_t), corners, uvs in koopa.triangles:
            if piece == "body":  # also has the first part of the sleeves, so that no gap opens when the arms move
                inside = max(shares["head"][corners]) < 0.5 and all(min(shares[side][corners]) < 0.5 for side in sides)
            else:
                inside = max(shares[piece][corners]) > 0.5
            if not inside:
                continue
            at = [(places[k] - origins[piece]) * KOOPA_SIZE for k in corners]
            colors = [np.full(3, 236.0) * np.minimum(1.12, b.light(normals[k])) for k in corners]
            b.triangle(f"koopa{texture}", at, uvs, colors, (wrap_s, wrap_t), np.cross(at[1] - at[0], at[2] - at[0]))

    for name, spots in KAYAKS.items():
        def part(kind, height, swap):
            copies = [(x, WATER + height, z) for x, z in spots]
            b.part(f"{kind}_{name}", origin=(0, 0, 0), copies=copies, **({} if name == "blue" else {"like": f"{kind}_blue", "swap": swap}))
            return name == "blue"

        robe = {f"koopa{t}": f"koopa{t}_{name}" for t in numbers if t in ROBES}
        if part("kayak", 0, {"hull_blue": f"hull_{name}"}):
            f = KAYAK_SIZE
            b.lathe("hull_blue", (-4.6 * f, 0.1 * f - KAYAK_SINK, 0), [(r * f, x * f) for r, x in ((0, 0), (0.42, 0.9), (0.86, 2.6), (1.02, 4.6), (0.86, 6.6), (0.42, 8.3), (0, 9.2))], 8, axis=(1, 0, 0))
            b.lathe("dark_wood", (0, 0.62 * f - 0.08, 0), [(1.02 * f, 0), (1.12 * f, 0.24 * f), (0.84 * f, 0.3 * f)], 10, color=(150, 120, 104))
        for piece in ("body", "head", "left", "right"):
            if part(f"koopa_{piece}", KOOPA_SEAT + origins[piece][1] * KOOPA_SIZE, robe):
                shapes(piece)
                if piece in sides:  # the hand
                    hand = (KOOPA_GRIP * sides[piece] - origins[piece]) * KOOPA_SIZE
                    r = 0.105 * KOOPA_SIZE
                    b.lathe("hull_red", hand - (0, 0, r), [(0, 0), (r * 0.9, r * 0.45), (r * 0.9, r * 1.55), (0, 2 * r)], 6, axis=(0, 0, 1), color=(250, 214, 120))
    b.part("paddle", origin=(0, 0, 0), copies=[(x, WATER + KOOPA_SEAT + KOOPA_GRIP[1] * KOOPA_SIZE, z) for spots in KAYAKS.values() for x, z in spots])
    b.beam("post", (0, 0, -1.7), (0, 0, 1.7), 0.09)
    for side in (-1, 1):
        b.box("hull_yellow", (0, -0.2, side * 1.98), (0.08, 0.4, 0.8), tile=2, color=(255, 246, 226))


ROBES, GLASSES = (3, 9, 12), 5  # textures: those with the color of the robe, and the glasses


def build_surroundings(b, shadows):
    b.part("yard")
    # The yard ends where the walkway along the bay begins.
    quay = offset(BRICK, QUAY_DEPTH)
    land = Polygon([(-190, -190), (190, -190), (190, 34), (76, 34), *quay, (SHORE, 112), (SHORE, 178), (-190, 178)]).buffer(0)
    bay = rect(40, 30, 420, 330).difference(land)
    lot = Polygon(offset(FOUL, 24) + [(60, 60), (-80, 60)]).buffer(0)
    lawn = land.difference(FIELD)
    b.ground([(lot.intersection(lawn), "paving", 7.0, (240, 226, 206), -0.05), (lawn, "grass", 9.0, (236, 220, 180), -0.05)], shadows, shadow_level=0.66)
    b.quad("grass", (-420, -1.4, -300), (420, -1.4, -300), (420, -1.4, 420), (-420, -1.4, 420), (0, 0, 40, 40), (220, 206, 170), lit=False, normal=(0, 1, 0))

    # Beams along the water where there is no walkway.
    for path in ([(190, 34), (76, 34), quay[0]], [quay[2], (SHORE, 112), (SHORE, 178)]):
        b.strip("lumber", path[::-1], WATER - 0.6, 0.05, 9, dark=(0.6, 1.0), color=WARM, both_sides=True)
    b.ground([(bay, "waves", 25.0, (200, 170, 150), WATER)], shapely.Polygon())

    # Workshops behind left field.
    rng = random.Random(21)
    for x, z in ((-104, 62), (-112, 88), (-101, 112), (-88, 134), (-120, 30)):
        w, h, d = rng.uniform(11, 16), rng.uniform(8, 15), rng.uniform(10, 14)
        yaw = math.atan2(-x, -z) + rng.uniform(-0.3, 0.3)
        wall = rng.choice(("shed_wall", "bricks", "foundry"))
        b.box(wall, (x, 0, z), (w, h, d), yaw, tile=5 if wall == "bricks" else w, color=WARM)
        c, s = math.cos(yaw), math.sin(yaw)

        def at(px, y, pz):
            return (x + px * c + pz * s, y, z - px * s + pz * c)
        w, d, peak = w / 2 + 0.8, d / 2 + 0.8, h + w * 0.4
        tex = rng.choice(("shingles", "roof_iron"))
        for side in (-1, 1):
            n = np.array((side * c * 0.6, 1.0, -side * s * 0.6))
            b.quad(tex, at(side * w, h - 0.3, -d), at(side * w, h - 0.3, d), at(0, peak, d), at(0, peak, -d), (0, 0, 2, 1), WARM, normal=n / np.linalg.norm(n))
            light = tuple(np.array(WARM) * 0.9)
            b.triangle("siding", (at(-w, h - 0.3, side * (d - 0.8)), at(w, h - 0.3, side * (d - 0.8)), at(0, peak, side * (d - 0.8))), ((0, 0), (3, 0), (1.5, -1)), (light,) * 3,
                       normal=(side * s, 0, side * c))
    for x, z, width, height in ((-170, 300, 330, 41), (120, 370, 380, 47), (330, 190, 300, 38), (390, 30, 260, 38), (-330, 100, 330, 41)):
        b.card("houses", (x, -2.0, z), width, height, (-x, -z), wrap=(1, 0))


STACKS = [(43.0, 152.0, 44.0), (-74.0, 150.0, 40.0)]  # x, z and height of the chimneys


def build_foundry(b):
    """What the park stands among: a foundry with a roof like a saw behind center field, chimneys with fire on them, and a
    steel bridge far over the bay, like the one at Oracle Park."""
    b.part("foundry")
    x0, x1, z, deep, wall = 0.0, 54.0, 158.0, 16.0, 17.0
    bays = 4
    w = (x1 - x0) / bays
    b.quad("foundry", (x1, 0, z), (x0, 0, z), (x0, wall, z), (x1, wall, z), (0, 0, bays, 1.26), WARM, normal=(0, 0, -1))
    b.quad("foundry", (x0, 0, z), (x0, 0, z + deep), (x0, wall, z + deep), (x0, wall, z), (0, 0, 1, 1.26), WARM, normal=(-1, 0, 0))
    light = tuple(np.array(WARM) * b.light((0, 0, -1)))
    for k in range(bays):
        a, c = x0 + w * k, x0 + w * (k + 1)
        b.triangle("bricks", ((a, wall, z), (c, wall, z), (a, wall + 6.5, z)), ((0, 0), (3, 0), (0, -1.6)), (light,) * 3, normal=(0, 0, -1))
        b.quad("roof_iron", (a, wall + 6.5, z - 0.5), (a, wall + 6.5, z + deep), (c, wall, z + deep), (c, wall, z - 0.5), (0, 0, 3, 3), WARM, normal=(0.43, 0.9, 0))
        b.quad("lamp", (a, wall, z), (a, wall, z + deep), (a, wall + 6.5, z + deep), (a, wall + 6.5, z), color=(226, 150, 84), normal=(-1, 0, 0), lit=False)
    for x, z, height in STACKS:
        b.lathe("bricks", (x, 0, z), [(3.6, 0), (2.3, height)], 12, (5, height / 5), WARM)
        for h, r in ((height * 0.55, 3.0), (height * 0.8, 2.7), (height - 1.6, 2.75)):
            b.lathe("iron", (x, h, z), [(r, 0), (r - 0.04, 1.3 if h < height - 2 else 1.8)], 12, (6, 1))
        b.disc("iron", (x, height, z), 2.7, sides=12, color=(110, 90, 80))

    # The bridge. It is far away, so the evening air has taken some of its color.
    b.part("bridge")
    steel = (232, 178, 146)
    a, c = np.array((62.0, 262.0)), np.array((318.0, 118.0))
    deck, top = 17.0, 50.0

    def at(t, y):
        p = a + (c - a) * t
        return (p[0], y, p[1])
    b.beam("iron", at(0, deck), at(1, deck), 2.0, tile=20, color=steel, lit=False)
    b.beam("iron", at(0, deck - 5.0), at(1, deck - 5.0), 1.2, tile=20, color=steel, lit=False)
    for k in range(20):
        b.beam("iron", at(k / 20, deck - 5.0 * (k % 2)), at((k + 1) / 20, deck - 5.0 * ((k + 1) % 2)), 0.7, tile=20, color=steel, lit=False)
    towers = (0.2, 0.5, 0.8)
    for t in towers:
        for side in (-0.009, 0.009):
            b.beam("iron", at(t + side, WATER), at(t + side, top), 2.0, tile=20, color=steel, lit=False)
        for y in (26.0, 34.0, 42.0, top - 1):
            b.beam("iron", at(t - 0.009, y), at(t + 0.009, y), 1.3, tile=20, color=steel, lit=False)
    for t0, t1, y0, y1 in ((0.0, 0.2, deck, top), (0.2, 0.5, top, top), (0.5, 0.8, top, top), (0.8, 1.0, top, deck)):
        before = None
        for k in range(9):
            q = k / 8
            y = y0 + (y1 - y0) * q - 4 * q * (1 - q) * (29.0 if y0 == y1 else 5.0)
            p = at(t0 + (t1 - t0) * q, y)
            if before is not None:
                b.beam("iron", before, p, 0.8, tile=20, color=steel, lit=False)
            if 0 < k < 8 and y > deck + 2:
                b.beam("iron", (p[0], deck, p[2]), p, 0.35, tile=20, color=steel, lit=False)
            before = p


def build_elements(b):
    """Fire on the chimneys and beside the sign, water over the brick wall, and steam from the foundry. The game moves them."""
    m, f, right = shed_place()
    fires = [(x, height - 0.3, z, 5.2) for x, z, height in STACKS]
    b.part("landmarks_fire")
    for side in (-1, 1):
        p = m + right * side * 14.6 + f * 1.2
        b.lathe("iron", (p[0], 17.6, p[1]), [(0.3, -3.4), (0.3, 0), (1.5, 1.0), (1.7, 1.7), (1.3, 1.5)], 8, color=WARM)
        fires.append((p[0], 18.8, p[1], 2.7))
    b.part("flame", origin=(0, 0, 0), copies=fires)
    for turn in (0, math.pi / 2):
        x, z = 0.5 * math.cos(turn), 0.5 * math.sin(turn)
        b.quad("flame", (-x, 0, -z), (x, 0, z), (x, 1.5, z), (-x, 1.5, -z), (0.01, 0, 0.99, 1), lit=False, wrap=(0, 0), both_sides=True)
    b.part("jet", origin=(0, 0, 0), copies=jet_places())
    for turn in (0, math.pi / 2):
        x, z = 1.7 * math.cos(turn), 1.7 * math.sin(turn)
        b.quad("jet", (-x, 0, -z), (x, 0, z), (x, 7.0, z), (-x, 7.0, -z), (0.01, 0, 0.99, 1), lit=False, wrap=(0, 0), both_sides=True)
    b.part("steam", origin=(0, 0, 0), copies=[(27.0, 24.0, 166.0)] * 3)
    ball(b, "chalk_white", (0, 0, 0), 1.0, sides=8, rings=5, color=(250, 226, 206))


def build_crane(b):
    """A crane in the bay that lifts a beam. Its hook is a model of its own, so that the game can swing it."""
    b.part("crane")
    x, z, top = 92.0, 72.0, 36.0
    b.box("lumber", (x, WATER, z), (9, 2.4, 9), 0.7, tile=9, color=WARM, top="bench")
    for k in range(4):
        a, c = ((-1.6, -1.6), (1.6, -1.6), (1.6, 1.6), (-1.6, 1.6))[k], ((1.6, -1.6), (1.6, 1.6), (-1.6, 1.6), (-1.6, -1.6))[k]
        b.beam("iron", (x + a[0], 1.4, z + a[1]), (x + a[0] * 0.8, top, z + a[1] * 0.8), 0.5, tile=8)
        for h in range(4):
            y0, y1 = 1.4 + h * 8.6, 1.4 + (h + 1) * 8.6
            b.beam("iron", (x + a[0], y0, z + a[1]), (x + c[0] * 0.9, y1, z + c[1] * 0.9), 0.24)
    b.box("iron", (x, top - 3.5, z), (4.2, 4.2, 4.2), 0.7, tile=4, color=WARM)
    tip, tail = np.array(HOOK) + (0, 13.0, 0), np.array((x + 9, top + 1.0, z - 8))
    for up in (0.0, 2.2):
        b.beam("iron", tail + (0, up, 0), tip + (0, up * 0.3, 0), 0.5, tile=8)
    for k in range(8):
        a = tail + (tip - tail) * k / 8 + (0, 2.2 * (1 - 0.7 * k / 8) if k % 2 else 0, 0)
        c = tail + (tip - tail) * (k + 1) / 8 + (0, 2.2 * (1 - 0.7 * (k + 1) / 8) if k % 2 == 0 else 0, 0)
        b.beam("iron", a, c, 0.24)
    b.part("hook", origin=(0, 0, 0), copies=[tuple(tip)])
    b.beam("iron", (0, 0, 0), (0, -9.4, 0), 0.2)
    b.box("iron", (0, -10.8, 0), (1.0, 1.4, 0.8), tile=4)
    b.beam("iron", (0, -10.8, 0), (-3.0, -13.0, 0), 0.12), b.beam("iron", (0, -10.8, 0), (3.0, -13.0, 0), 0.12)
    b.box("lumber", (0, -14.2, 0), (9.0, 1.2, 1.2), tile=5, color=WARM)


HOOK = (56.0, 24.0, 96.0)


SKY_TOP = (122, 124, 152)  # what the picture of the clouds ends in


SKY_LOW = (255, 196, 118)


def build_sky(b):
    """A golden evening."""
    b.part("sky", sky=True)
    low = SKY_LOW
    rings = [(330, -30, low), (330, 4, low), (327, 40, (230, 170, 130)), (318, 118, SKY_TOP), (200, 230, (92, 104, 144)), (0, 290, (80, 94, 138))]
    n = 20
    for (r0, y0, c0), (r1, y1, c1) in zip(rings, rings[1:]):
        for k in range(n):
            t0, t1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p = [(r0 * math.sin(t0), y0, r0 * math.cos(t0)), (r0 * math.sin(t1), y0, r0 * math.cos(t1)),
                 (r1 * math.sin(t1), y1, r1 * math.cos(t1)), (r1 * math.sin(t0), y1, r1 * math.cos(t0))]
            for tri, colors in (((0, 1, 2), (c0, c0, c1)), ((0, 2, 3), (c0, c1, c1))):
                if r1 or tri == (0, 1, 2):
                    b.triangle("white", [p[i] for i in tri], [(0.5, 0.5)] * 3, colors, normal=-np.mean([p[i] for i in tri], 0))
    b.part("clouds", sky=True)
    path = [(-318 * math.sin(2 * math.pi * k / n), 318 * math.cos(2 * math.pi * k / n)) for k in range(n + 1)]
    b.strip("clouds", path, 6, 128, 666, lit=False, uv_v=(0, 0.985), wrap=(1, 0), color=(255, 250, 244))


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
    outside = rect(-150, -100, 150, 250).difference(FIELD)
    ground(outside.intersection(fair), STRUCTURE, -0.05)
    ground(outside.difference(fair), STRUCTURE | FOUL_SIDE, -0.05)

    # The outfield walls. What is on top of them is out of the park.
    for path, top, depth in ((BRICK, BRICK_TOP, 3.4), (LUMBER, LUMBER_TOP, 6.0), (PEGBOARD, LEFT_TOP, 0.45)):
        wall(path, 0, top, WALL)
        wall(path, top, top + 0.02, STRUCTURE)
        slope(path, offset(path, depth), top + 0.02, top + 0.02, STRUCTURE)
        wall(offset(path, depth)[::-1], 0, top, STRUCTURE)
    # The walkway along the bay. The water beyond it is the ground outside.
    slope(offset(BRICK, 3.4), offset(BRICK, QUAY_DEPTH), QUAY_TOP, QUAY_TOP, STRUCTURE)
    wall(offset(BRICK, QUAY_DEPTH)[::-1], -0.05, QUAY_TOP, STRUCTURE)
    # Where a tall wall ends beside a lower one.
    for p, q, low, high, way in ((BRICK_END, offset(BRICK, 3.4)[-1], LUMBER_TOP, BRICK_TOP, np.subtract(DEEP, BRICK_END)),
                                 (CENTER, offset(LUMBER, 6.0)[-1], 0, LUMBER_TOP, np.subtract(LEFT_CENTER, CENTER))):
        c.quad((p[0], low, p[1]), (q[0], low, q[1]), (q[0], high, q[1]), (p[0], high, p[1]), STRUCTURE, (way[0], 0, way[1]))

    foul = STRUCTURE | FOUL_SIDE
    wall(FOUL, 0, FOUL_TOP, UNCLIMBABLE | FOUL_SIDE)
    slope(FOUL, offset(FOUL, 0.6), FOUL_TOP, FOUL_TOP, foul)
    inner = FOUL[1:-1]
    # The rows are ramps: up to the balcony, its front, the upper rows, the roof.
    slope(offset(inner, 0.6), offset(inner, 9.6), 2.2, 7.4, foul)
    wall(offset(inner, 7.6), 11.3, 12.8, foul)
    slope(offset(inner, 7.8), offset(inner, 15.3), 12.4, 16.9, foul)
    wall(offset(inner, 15.3), 7.4, 23.0, foul)
    slope(offset(inner, 6.0), offset(inner, 16.8), 19.7, 23.1, foul)
    wall(offset(inner, 5.9), 18.4, 19.8, foul)
    for path in (FOUL[-2:], FOUL[:2]):
        slope(offset(path, 0.6), offset(path, 8.1), 2.2, 6.6, foul)
        wall(offset(path, 8.1), 6.0, 8.4, foul)

    # The bleachers, the shed and what stands on the lumber's side.
    path = [LEFT_CENTER, LEFT, LEFT_POLE]
    slope(offset(path, 0.9), offset(path, 0.9 + 1.6 * BLEACHER_ROWS), LEFT_TOP + 1.0, LEFT_TOP + 1.0 + 0.95 * BLEACHER_ROWS, STRUCTURE)
    wall(offset(path, 0.9 + 1.6 * BLEACHER_ROWS), LEFT_TOP + 0.95 * BLEACHER_ROWS, LEFT_TOP + 0.95 * BLEACHER_ROWS + 5.2, STRUCTURE)
    m, f, right = shed_place()
    right = right if right[0] > 0 else -right
    p, q = m + right * 17.5, m - right * 17.5
    wall([tuple(p), tuple(q)], 0, 24.0, STRUCTURE)
    tower(-45.0, 116.0, 5.0, 24.0)
    # The poles, a little inside the corners so that they belong to fair ground.
    for (x, z), low in ((LEFT_POLE, LEFT_TOP), (RIGHT_POLE, BRICK_TOP)):
        r = 0.35
        square = [(x - r, z - r), (x - r, z + r), (x + r, z + r), (x + r, z - r), (x - r, z - r)]
        for (ax, az), (bx, bz) in zip(square, square[1:]):
            c.quad((ax, low, az), (bx, low, bz), (bx, 21.0, bz), (ax, 21.0, az), FOUL_LINE, ((ax + bx) / 2 - x, 0, (az + bz) / 2 - z))
    return c


FORMATS = {name: (CI8, False) for name in ("scoreboard", "crowd0", "crowd1", "crowd2", "fans", "saw_edge", "glow", "blade_shadow", "bulb", "grass_edge", "chalk",
                                           "flame", "jet")}
MIPMAPS = ("grass", "sawdust", "tread_plate", "dark_wood", "paving", "bricks", "lumber", "shed_wall", "siding", "shingles", "roof_iron", "waves", "bench", "seat", "foundry", "plates", "ruler", "crest")

# The pictures that the game changes come first in the file, as in src/game/mods/toolshed.c.
CROWD = ("crowd0", "crowd1", "crowd2", "fans")
FIRST = CROWD + ("scoreboard", "count0", "count1") + tuple(f"digit{k}" for k in range(10))


def lay_ground(parts):
    """Lowers the field a little, and what stands on it with it."""
    for part in parts:
        for corners in part.groups.values():
            for i, ((x, y, z), uv, color) in enumerate(corners):
                if part.name.startswith("field"):
                    corners[i] = ((x, y - SINK, z), uv, color)
                elif part.name in ("walls", "stands", "dugouts", "bleachers", "landmarks") and abs(y) < 1e-6:
                    corners[i] = ((x, -0.06, z), uv, color)


def build(game):
    b = Builder(sun=(-0.62, 1.0, -0.55), sun_color=(1.16, 0.88, 0.6), ambient=(0.78, 0.71, 0.68))
    foul = FOUL[1:-1]
    shapes = []
    for (p, q), (r, s) in zip(zip(foul, foul[1:]), zip(offset(foul, 16.8), offset(foul, 16.8)[1:])):
        shapes.append(b.shadow_of([(p[0], 2, p[1]), (q[0], 2, q[1]), (r[0], 23, r[1]), (s[0], 23, s[1]), (r[0], 0, r[1]), (s[0], 0, s[1])]))
    for path, height in ((BRICK, BRICK_TOP), (LUMBER, LUMBER_TOP), (PEGBOARD, LEFT_TOP), (FOUL[-2:], 3.0), (FOUL[:2], 3.0)):
        for p, q in zip(path, path[1:]):
            shapes.append(b.shadow_of([(p[0], y, p[1]) for y in (0, height)] + [(q[0], y, q[1]) for y in (0, height)]))
    shadows = unary_union(shapes)
    build_sky(b)
    build_surroundings(b, shadows)
    build_field(b, shadows)
    build_walls(b)
    build_quay(b)
    build_stands(b)
    build_dugouts(b)
    build_pennants(b)
    build_shed(b)
    build_landmarks(b)
    build_foundry(b)
    build_elements(b)
    build_crane(b)
    build_blocks(b)
    bro = Bro(game.file("hammer_bro/model_lod"))
    build_bros(b, bro)
    build_grandpa(b, bro)
    build_moving(b)
    koopa = Bro(game.file("magikoopa_blue/model_lod"))
    koopa_textures = {t[0][0] for t in koopa.triangles}
    build_kayaks(b, koopa)
    lay_ground(b.parts)
    images = textures(game)
    for number in {t[0][0] for t in bro.triangles}:
        images[f"bro{number}"] = game("hammer_bro/model_lod", number)
        images[f"grandpa{number}"] = brassy(images[f"bro{number}"], 64 if number == 14 else 32)
        for name, folder in (("red", "fire_bro"), ("blue", "boomerang_bro")):  # small, since they stand far out in the bay
            img = game(f"{folder}/model_lod", number)
            images[f"bro{number}_{name}"] = img.resize((64, 64), Image.BOX) if number == 14 else img
    for number in koopa_textures:
        images[f"koopa{number}"] = game("magikoopa_blue/model_lod", number)
        for name in KAYAKS if number in ROBES else ():
            images[f"koopa{number}" + (f"_{name}" if name != "blue" else "")] = game(f"magikoopa_{name}/model_lod", number).resize((32, 32), Image.BOX)
    for name, color in KAYAK_HULLS.items():
        images[f"hull_{name}"] = Image.new("RGBA", (8, 8), (*color, 255))
    for name, amounts in SOFT.items():
        images[name] = soften(images[name], *amounts)
    images["base_blade"] = base_blade(images["sawdust"], 2 * CORNER_RADIUS, SAWDUST_TILE)
    clouds = np.asarray(images["clouds"].convert("RGBA")).astype(float)
    # The clouds are lit by the evening sun, and the sky behind them goes from gold to blue instead of the game's deep blue.
    share = np.clip((clouds[..., :1] - 8) / 235, 0, 1)
    up = 1 - np.linspace(0, 1, len(clouds))[:, None, None]
    behind = SKY_LOW + (np.array((214, 160, 136)) - SKY_LOW) * np.minimum(1, up * 2.5) + (np.array(SKY_TOP) - (214, 160, 136)) * np.clip((up - 0.4) / 0.6, 0, 1)
    images["clouds"] = Image.fromarray(np.dstack([share * (255, 234, 196) + (1 - share) * behind, clouds[..., 3]]).astype(np.uint8))
    images["white"] = Image.new("RGBA", (8, 8), (255, 255, 255, 255))
    return b, {name: (img, *FORMATS.get(name, (CMPR, name in MIPMAPS))) for name, img in images.items()}
