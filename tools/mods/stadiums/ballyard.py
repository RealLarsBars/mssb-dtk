"""Toadsworth's Ballyard: Wrigley Field's walls at 85% of their distance, as the ground of a private club. Brick under ivy with a
wire basket on top, a board that is turned by hand, and the houses across the street with seats on their roofs."""

import math
import os
import random

import numpy as np
import shapely
from PIL import Image, ImageDraw
from scipy.ndimage import binary_closing, binary_erosion, binary_fill_holes, binary_opening, distance_transform_edt, label
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

import paper_fans
from bro import Bro
from ballyard_textures import BOARD_HEAD, HEAD_SCORE, SCOREBOARD, own_textures
from luigis_mansion import split_at_aisles
from mesh import Builder, offset, resample
from pinthouse import soften
from pinthouse_textures import DIGIT_HEIGHT, SLATE, SLATE_ROWS, SLATES
from stadium_file import CI8, CMPR, DIRT, FOUL as FOUL_SIDE, FOUL_LINE, GRASS, STRUCTURE, UNCLIMBABLE, WALL, Collision

FT = 0.3048 * 0.85  # one foot of the real park


def feet(angle, distance):
    """A spot of the real park: degrees from the line to center field, to the right, and feet from home plate."""
    t = math.radians(angle)
    return (distance * FT * math.sin(t), distance * FT * math.cos(t))


# The outfield wall of Wrigley Field, from the right field pole to the left field pole. Its marks are 353, 368, 400, 368 and 355.
# The bleachers bulge into the field, so between them and each pole lies a well, where the wall is further away.
RIGHT_POLE = feet(45, 353)
RIGHT_WELL = feet(37.6, 371)
RIGHT_JUT = feet(36.4, 363)
LEFT_JUT = feet(-36.4, 360)
LEFT_WELL = feet(-37.6, 368)
LEFT_POLE = feet(-45, 355)
BLEACHERS = [RIGHT_JUT, feet(29.5, 362), feet(22.5, 368), feet(14, 383), feet(6, 400), feet(0, 393), feet(-8, 385), feet(-15, 376), feet(-22.5, 368), feet(-29.5, 362), LEFT_JUT]
RIGHT_CORNER = [RIGHT_POLE, RIGHT_WELL, RIGHT_JUT]
LEFT_CORNER = [LEFT_JUT, LEFT_WELL, LEFT_POLE]
WALL_PATH = RIGHT_CORNER + BLEACHERS[1:] + LEFT_CORNER[1:]
# The heights are the real ones: 11 feet 6 inches in front of the bleachers, 15 feet in the corners. The basket is 42 inches wide.
WALL_TOP = 11.5 * 0.3048
CORNER_TOP = 15 * 0.3048
BASKET_WIDTH, BASKET_LOW, BASKET_HIGH = 42 * 0.0254, WALL_TOP - 2 * 0.3048, WALL_TOP + 0.25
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

SUNLIGHT = (1.0, 0.97, 0.9)  # on the crowd
WHITE = (255, 255, 255)
LOWER_ROWS, UPPER_ROWS, BLEACHER_ROWS = 6, 5, 8
STREET = -0.15


# The crowd: the members and their Toads, paper cutouts of the official drawings from Paper Mario.

paper_fans.FANS.update({
    "goldbob": ("Goldbob.png", None, 64, 56),
    "pennington": ("PMTTYD_NS_Pennington_Sprite.png", None, 64, 48),
    "toadette": ("PMTTYD_Toadette_Sprite.png", None, 64, 50),
    "toodles": ("Toodles.png", None, 32, 48),
    "toad_red": ("Toad_red_PMTOK_sprite.png", None, 32, 46),
    "toad_blue": ("Toad_blue_PMTOK_sprite.png", None, 32, 46),
    "toad_green": ("Toad_green_PMTOK_sprite.png", None, 32, 46),
})
WIDE_FANS = ("goldbob", "pennington", "toadette")
NARROW_FANS = ("toodles", "toad_red", "toad_blue", "toad_green")
SMALL = 3  # the narrow ones are 3 to 6
FAN_SHEET = (256, 320)
CROWD_ROWS = [
    [(0, 0), (64, SMALL + 1), (96, SMALL + 2), (128, SMALL), (160, SMALL + 3), (192, SMALL + 2), (224, SMALL + 1)],
    [(0, 1), (64, SMALL + 3), (96, SMALL + 1), (128, SMALL + 2), (160, SMALL), (192, SMALL + 1), (224, SMALL + 3)],
    [(0, 2), (64, SMALL + 2), (96, SMALL), (128, SMALL + 3), (160, SMALL + 1), (192, SMALL + 3), (224, SMALL + 2)],
]
CROWD_PLACES = 4
FAN_SPACING = 0.74  # of their height


def crowd_textures(game):
    """Four pictures of each fan, which the game puts together into moving rows (src/game/mods/park_show.c)."""
    fans = {name: paper_fans.paper_fan(game.art, name) for name in WIDE_FANS + NARROW_FANS}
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


def add_fans(b, path, y, size, bright, rng, spacing=FAN_SPACING, empty=None, empty_top=3.2):
    """A row of fans, each a picture that the game turns toward the camera. empty: where nobody sits, in the rows below empty_top."""
    before_part = b.current
    name = f"crowd_{size}"
    b.current = next((p for p in b.parts if p.name == name), None) or b.part(name, turning=size)
    before = None
    for p, q in zip(path, path[1:]):
        length = math.dist(p, q)
        count = max(1, round(length / (size * spacing)))
        for i in range(count):
            t = (i + 0.5 + rng.uniform(-0.12, 0.12)) / count
            back = 0.07 * size * (-1) ** i
            x = p[0] + (q[0] - p[0]) * t + (q[1] - p[1]) / length * back
            z = p[1] + (q[1] - p[1]) * t - (q[0] - p[0]) / length * back
            if empty is not None and y < empty_top and empty.covers(Point(x, z)):
                continue
            place = rng.choice([k for k in (0, 1, 2, 3, 1, 2, 3) if k != before])
            before = place
            u0, u1 = (place + 0.01) / CROWD_PLACES, (place + 0.99) / CROWD_PLACES
            if rng.random() < 0.5:
                u0, u1 = u1, u0
            b.quad(f"crowd{rng.randrange(3)}", (x - size / 2, y, z), (x + size / 2, y, z), (x + size / 2, y + size, z), (x - size / 2, y + size, z),
                   (u0, 0, u1, 1), tuple(int(bright * v) for v in SUNLIGHT), (0.8, 1.0), lit=False, wrap=(0, 0), normal=(0, 0, -1))
    b.current = before_part


def stand(b, path, rows, low, rise, run, setback, size, seed, dark=1.0, aisles=(), empty=None, empty_top=3.2):
    """Rows of green benches with a crowd, and stone stairs between them. Returns the path and height of the top row's back."""
    rng = random.Random(seed)
    y, d = low, setback
    for row in range(rows):
        front, back = offset(path, d), offset(path, d + run)
        level = dark * (0.86 + 0.14 * row / max(1, rows - 1))
        tint = (int(255 * level),) * 3
        b.strip("seat", front, y - rise, y, 2.4, color=tint, dark=(0.6, 0.95))
        b.band("green", front, back, y, y, 4.0, tint)
        for piece in split_at_aisles(offset(path, d + run * 0.55), aisles, 0.9):
            add_fans(b, piece, y - 0.05, size, int(252 * level), rng, empty=empty, empty_top=empty_top)
        y += rise
        d += run
    for s in aisles:
        a = split_at_aisles(offset(path, setback), (s,), 0.75)
        c = split_at_aisles(offset(path, d), (s,), 0.75)
        p, q, r, t = a[0][-1], a[1][0], c[1][0], c[0][-1]
        b.quad("limestone", (p[0], low - rise + 0.1, p[1]), (q[0], low - rise + 0.1, q[1]), (r[0], y - rise + 0.1, r[1]), (t[0], y - rise + 0.1, t[1]),
               (0, 0, 0.9, rows * 1.0), (int(205 * dark),) * 3, normal=(0, 1, 0), lit=False)
    return offset(path, d), y - rise


# The field

CREST = 256


def grass_crest(folder):
    """The field paint in center field: Toadsworth's head, cut out of the official drawing, in one coat of white."""
    art = Image.open(os.path.join(folder, "PMTTYD_NS_Toadsworth_Sprite.png")).convert("RGBA")
    art = art.crop(art.getchannel("A").point(lambda v: 255 * (v > 128)).getbbox())
    a = np.asarray(art).astype(float)
    h, w = a.shape[:2]
    y, x = np.mgrid[0:h, 0:w]
    x, y = x / w, y / h
    # Without his body: what is under the mustache.
    seen = (a[..., 3] > 128) & (y < 0.735) & ~((x < 0.27) & (y > 0.545)) & ~((y > 0.70) & ((x < 0.30) | (x > 0.62))) & ~((y > 0.665) & (x > 0.7))
    light = a[..., :3].mean(-1)
    red = a[..., 0] - a[..., 2]
    spots = (red > 74) & (light < 170) & (y < 0.52)
    outline = light < 92
    # The face is bare grass too, so that glasses and mustache stand out.
    skin = (red > 50) & (light > 120) & (y > 0.4) & (x > 0.3)
    paint = seen & ~spots & ~outline & ~skin
    # The rim of the cap goes all around, also where a spot reaches it.
    cap = binary_fill_holes(seen & (y < 0.6) & ((a[..., 3] > 128)))
    rim = cap & ~binary_erosion(cap, iterations=round(w * 0.034)) & (y < 0.5)
    paint = binary_opening(paint, iterations=3) | rim
    labels, count = label(paint)
    sizes = np.bincount(labels.ravel())
    paint &= sizes[labels] > 0.0016 * w * h
    # He looks to one side in the drawing. The paint looks straight ahead: the right halves of cap and face, mirrored.
    labels, count = label(paint)
    middles = [(k, y[labels == k].mean(), x[labels == k].mean()) for k in range(1, count + 1)]
    hat = max(middles, key=lambda m: (labels == m[0]).sum())[0]
    face = [m for m in middles if m[0] != hat and m[1] < 0.68]
    beard = max(face, key=lambda m: m[1])[0]
    lenses = [m[2] for m in face if m[0] != beard]
    whole_hat = binary_closing(np.pad(labels == hat, 40), iterations=round(w * 0.015))[40:-40, 40:-40]
    straight = np.zeros((h, 2 * w), bool)
    for area, axis in ((whole_hat, (x[labels == hat].min() + x[labels == hat].max()) / 2), (np.isin(labels, [m[0] for m in face]), sum(lenses) / len(lenses))):
        half = area[:, round(axis * w):]
        straight[:, w:w + half.shape[1]] |= half
        straight[:, w - half.shape[1]:w] |= half[:, ::-1]
    paint = straight
    ys, xs = np.nonzero(paint)
    img = Image.fromarray((paint * 255).astype(np.uint8)).crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    side = round(max(img.size) * 1.08)
    sheet = Image.new("L", (side, side))
    sheet.paste(img, ((side - img.width) // 2, (side - img.height) // 2))
    m = np.asarray(sheet.resize((CREST, CREST), Image.LANCZOS)).astype(float)
    blades = np.random.default_rng(5).random((CREST, CREST))
    blades = 0.5 * blades + 0.5 * np.roll(blades, 1, 0)
    green = np.array((92, 132, 62))
    rgb = np.array((240, 238, 220)) * (0.84 + 0.16 * blades)[..., None] * 0.86 + green * 0.14
    on = m > 105 + 45 * blades
    rgb[~on] = green
    return Image.fromarray(np.dstack([rgb, on * 255.0]).clip(0, 255).astype(np.uint8))


def textures(game):
    out = own_textures()
    out.update(crowd_textures(game))
    out["crest"] = grass_crest(game.art)
    for name, (stadium, number) in {"grass": ("mario_stadium", 12), "plate": ("mario_stadium", 21), "base": ("mario_stadium", 22), "chalk": ("mario_stadium", 20)}.items():
        out[name] = game(stadium, number)
    return out


SOFT = {"grass": (0.56, 0.5, 1.02), "grass_edge": (0.56, 0.65, 1.0), "dirt": (0.72, 0.7, 1.0), "mosaic": (0.85, 0.75, 1.0)}
GRASS_COLOR = (222, 226, 196)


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


CREST_Z, CREST_SIZE = 72.0, 26.0
MOWN = 11.0  # how wide the mower's stripes are


def build_field(b):
    b.part("field", shadow=True)
    infield, turf, track = field_areas()
    lawn = FIELD.difference(track).difference(infield).difference(turf)
    stripes = []
    c = math.sqrt(0.5)
    for way in (1, -1):  # mown twice, crosswise
        lanes = []
        for k in range(-9, 16, 2):
            lo, hi = MOWN * k, MOWN * (k + 1)
            corners = [(lo, -150), (hi, -150), (hi, 150), (lo, 150)]
            lanes.append(Polygon([(way * (c * u - c * v), c * u + c * v) for u, v in corners]))
        stripes.append((unary_union(lanes).intersection(lawn).buffer(0), 0.9))
    b.ground([(infield, "dirt", 7.0, WHITE, 0), (turf, "grass", 5.0, tuple(v * 0.96 for v in GRASS_COLOR), 0),
              (track, "dirt", 7.0, (236, 226, 220), 0), (lawn, "grass", 5.0, GRASS_COLOR, 0)], shapely.Polygon(), stripes)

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
            b.triangle("mosaic", [(px, 0.02, pz) for px, pz in corners], uv, (shade,) * 3, (0, 0), (0, 1, 0))

    b.part("field_crest", shadow=True)
    x, z0, z1 = CREST_SIZE / 2, CREST_Z - CREST_SIZE * 0.62, CREST_Z + CREST_SIZE * 0.62
    b.quad("crest", (-x, 0.035, z0), (x, 0.035, z0), (x, 0.035, z1), (-x, 0.035, z1), wrap=(0, 0), normal=(0, 1, 0), color=(232, 232, 224))

    b.part("field_lines", shadow=True)
    y, chalk = 0.03, (255, 255, 255)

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


# The outfield wall

IVY_WIDTH = 7.2  # of one cushion of ivy, which is a little wider than its place


def ivy_places():
    """Where a cushion of ivy can grow: (middle, the way into the field, height of the wall), from right to left."""
    out = []
    for path, top in ((RIGHT_CORNER[:2], CORNER_TOP), (BLEACHERS, WALL_TOP), (LEFT_CORNER[1:], CORNER_TOP)):
        for a, c in zip(path, path[1:]):
            length = math.dist(a, c)
            count = max(1, round(length / (IVY_WIDTH - 0.9)))
            way = (-(c[1] - a[1]) / length, (c[0] - a[0]) / length)
            for k in range(count):
                t = (k + 0.5) / count
                out.append(((a[0] + (c[0] - a[0]) * t, a[1] + (c[1] - a[1]) * t), way, top))
    return out


# Which places have thick ivy, going from right to left. There a ball drops dead, off the bare bricks it bounces.
IVY = "x.xx.x.xx..xx.x.xx.x.xx.x"


def build_walls(b):
    b.part("walls", shadow=True)
    for path, top in ((RIGHT_CORNER, CORNER_TOP), (BLEACHERS, WALL_TOP), (LEFT_CORNER, CORNER_TOP)):
        b.strip("bricks", path, 0, top, 4.0, uv_v=(0, top / 4), dark=(0.82, 1.04))
        b.strip("limestone", offset(path, -0.06), 0, 0.42, 4.0, uv_v=(0.02, 0.24), dark=(0.8, 1.0))
        if top == CORNER_TOP:
            b.strip("molding", offset(path, -0.14), top - 0.42, top, 1.0)
            b.band("limestone", offset(path, -0.14), offset(path, 0.7), top, top, 4.0)
        else:
            b.band("limestone", path, offset(path, 0.7), top, top, 4.0)
        # Some runners grow everywhere.
        b.strip("vines", offset(path, -0.05), top - 3.3, top - 0.1, 7.0, wrap=(1, 0), dark=(0.9, 1.05), start=0.3)
    for (x, z) in (RIGHT_JUT, LEFT_JUT):  # the step from the low wall up to the high one
        p = (x, z)
        path = RIGHT_CORNER[1:] if p == RIGHT_JUT else LEFT_CORNER[:2]
        b.strip("bricks", path[::-1], WALL_TOP, CORNER_TOP, 4.0, uv_v=(0, 0.25))
    b.strip("bricks", FOUL, 0, FOUL_TOP, 4.0, uv_v=(0, FOUL_TOP / 4), dark=(0.8, 1.05))
    b.strip("molding", offset(FOUL, -0.08), FOUL_TOP - 0.3, FOUL_TOP, 0.9, uv_v=(0, 0.8))
    b.band("limestone", offset(FOUL, -0.08), offset(FOUL, 0.5), FOUL_TOP, FOUL_TOP, 4.0)

    b.part("basket")
    outer = offset(BLEACHERS, -BASKET_WIDTH)
    b.band("wire", BLEACHERS, outer, BASKET_LOW, BASKET_HIGH, 1.6, both_sides=True, lit=False)
    b.strip("steel", offset(outer, -0.03), BASKET_HIGH - 0.07, BASKET_HIGH + 0.07, 3, both_sides=True)
    for p, q in zip(resample(BLEACHERS, 6.5), resample(outer, 6.5)):
        b.beam("steel", (p[0], BASKET_LOW - 0.03, p[1]), (q[0], BASKET_HIGH, q[1]), 0.07)

    places = ivy_places()
    shown = [IVY[i % len(IVY)] == "x" for i in range(len(places))]
    for name, high in (("ivy_low", WALL_TOP), ("ivy_high", CORNER_TOP)):
        copies = [(m[0], 0.0, m[1], 1.0, math.atan2(-way[0], -way[1])) for (m, way, top), on in zip(places, shown) if on and top == high]
        b.part(name, origin=(0, 0, 0), copies=copies)
        # It bulges out of the wall. The copy at angle 0 looks toward home plate.
        w, deep = IVY_WIDTH / 2, 0.38
        bend = [(-w, 0.03, 0.0), (-w * 0.55, deep, 0.225), (w * 0.55, deep, 0.775), (w, 0.03, 1.0)]
        for (x0, d0, u0), (x1, d1, u1) in zip(bend, bend[1:]):
            n = np.array((d0 - d1, 0.0, -(x1 - x0)))
            n = n / np.linalg.norm(n)
            b.quad("ivy", (x0, 0.1, -d0), (x1, 0.1, -d1), (x1, high - 0.02, -d1 * 0.8), (x0, high - 0.02, -d0 * 0.8), (u0, 0.0, u1, 0.97),
                   (238, 238, 228), (0.8, 1.12), wrap=(0, 0), normal=n)


# The bleachers in front of the board

EYE = (4, 6)  # the pieces of BLEACHERS in the middle, where a bank of clipped hedges keeps the batter's view calm


def bleacher_parts():
    return [(BLEACHERS[:EYE[0] + 1], 21), (BLEACHERS[EYE[1]:], 22)]


BLEACHER_LOW, BLEACHER_RISE, BLEACHER_RUN = WALL_TOP - 0.2, 0.95, 1.55


def topiary(b, x, y, z, size):
    """Box clipped into a mushroom."""
    b.lathe("cream", (x, y, z), [(0.62 * size, 0), (0.72 * size, 0.12 * size)], 8, color=(226, 214, 190))
    b.lathe("hedge", (x, y + 0.1 * size, z), [(0.42 * size, 0), (0.34 * size, 0.7 * size), (0.42 * size, 1.2 * size)], 8, (2, 1), (230, 240, 220))
    b.lathe("hedge", (x, y + 1.1 * size, z), [(0.3 * size, 0.04 * size), (1.12 * size, 0.0), (1.3 * size, 0.3 * size), (1.16 * size, 0.78 * size), (0.72 * size, 1.16 * size), (0.0, 1.32 * size)], 12, (5, 1.4), (255, 262, 240))


def build_bleachers(b):
    b.part("bleachers")
    for path, seed in bleacher_parts():
        top, y = stand(b, path, BLEACHER_ROWS, BLEACHER_LOW, BLEACHER_RISE, BLEACHER_RUN, 0.7, 2.3, seed, aisles=(0.24, 0.5, 0.76), empty_top=99)
        b.strip("bricks", top, y, y + 1.1, 4.0, uv_v=(0, 0.28))
        b.band("limestone", offset(top, -0.1), offset(top, 0.5), y + 1.1, y + 1.1, 4)
        b.strip("rail", offset(top, 0.2), y + 1.1, y + 2.1, 2.0, wrap=(1, 0), both_sides=True, lit=False)
        b.strip("bricks", offset(top, 0.5)[::-1], 0, y + 1.1, 4.0, uv_v=(0, (y + 1.1) / 4))
        for k, way in ((0, 1), (-1, -1)):  # their ends, which climb with the rows
            p, q = path[k], offset(top, 0.5)[k]
            b.strip("bricks", (q, p) if way > 0 else (p, q), 0, (y + 1.1, WALL_TOP) if way > 0 else (WALL_TOP, y + 1.1), 4.0, uv_v=(0, 1.5), both_sides=True)
            rail = [(p[0], p[1]), (q[0], q[1])]
            b.beam("limestone", (rail[0][0], WALL_TOP, rail[0][1]), (rail[1][0], y + 1.1, rail[1][1]), 0.4, 0.2)
    # The bank of hedges in the middle.
    b.part("hedges", shadow=True)
    middle = BLEACHERS[EYE[0]:EYE[1] + 1]
    b.strip("hedge", offset(middle, 0.75), WALL_TOP - 0.1, WALL_TOP + 0.9, 3.0, dark=(0.7, 1.0))
    steps = [(0.75, WALL_TOP + 0.9), (3.4, WALL_TOP + 0.9), (3.4, WALL_TOP + 2.2), (6.2, WALL_TOP + 2.2), (6.2, WALL_TOP + 3.6), (13.0, WALL_TOP + 3.6)]
    for (d0, y0), (d1, y1) in zip(steps, steps[1:]):
        if d0 == d1:
            b.strip("hedge", offset(middle, d0), y0, y1, 3.0, dark=(0.68, 1.0))
        else:
            b.band("hedge", offset(middle, d0), offset(middle, d1), y0, y1, 3.0, (250, 255, 235))
    line = LineString(offset(middle, 2.2))
    for t in (0.1, 0.29, 0.71, 0.9):
        p = line.interpolate(t, normalized=True)
        topiary(b, p.x, WALL_TOP + 0.85, p.y, 1.25)


# The founder, cast in bronze from his own model in the game

FOUNDER_SIZE = 4.2
FOUNDER_WAY = 4.85  # behind the wall
CANE_ARM, HIP_ARM = (17, 18), (23, 24)  # shoulder and elbow


def turn_about(axis, degrees):
    axis, t = np.array(axis, float) / np.linalg.norm(axis), math.radians(degrees)
    k = np.array(((0, -axis[2], axis[1]), (axis[2], 0, -axis[0]), (-axis[1], axis[0], 0)))
    return np.eye(3) + math.sin(t) * k + (1 - math.cos(t)) * k @ k


def bronze(img):
    """A picture of him as old bronze, green where the rain runs."""
    a = np.asarray(img.convert("RGBA").resize((min(img.width, 32), min(img.height, 32)), Image.BOX)).astype(float)
    light = np.clip(a[..., :3] @ (0.35, 0.5, 0.15) / 255, 0, 1)[..., None]
    out = np.array((52, 48, 36)) * (1 - light) + np.array((142, 138, 96)) * light
    return Image.fromarray(np.dstack([out, a[..., 3]]).clip(0, 255).astype(np.uint8))


def founder_model(game):
    return Bro(game.file("toadsworth/model_lod"))


def build_founder(b, model):
    b.part("founder")
    middle = LineString(offset(BLEACHERS[EYE[0]:EYE[1] + 1], FOUNDER_WAY)).interpolate(0.5, normalized=True)
    x, z = middle.x, middle.y
    base = WALL_TOP + 2.2
    p, q = BLEACHERS[EYE[0]], BLEACHERS[EYE[1]]
    angle = math.atan2(p[1] - q[1], p[0] - q[0])
    for wide, deep, low, high in ((4.0, 2.7, 0, 0.3), (3.4, 2.3, 0.3, 1.2), (3.8, 2.6, 1.2, 1.4)):
        b.box("limestone", (x, base + low, z), (wide, high - low, deep), angle, tile=4, color=(236, 230, 218))
    b.box("brass", (x + math.sin(angle) * 1.17, base + 0.5, z - math.cos(angle) * 1.17), (1.7, 0.5, 0.06), angle, tile=3)
    y = base + 1.4
    down = lambda way, a, forward: turn_about((0, 1, 0), -way * forward) @ turn_about((0, 0, 1), way * a)
    turns = {CANE_ARM[0]: down(1, 38, 62), CANE_ARM[1]: down(1, 24, 80), HIP_ARM[0]: down(-1, 52, -8), HIP_ARM[1]: turn_about((0, 0, 1), -128)}
    points, normals, joints = model.pose(turns)
    flip = np.array((1, -1, 1))
    points, normals = points * flip * FOUNDER_SIZE + (x, y, z), normals * flip
    shades = [tuple(np.array((255, 255, 250)) * b.light(n) * 1.05) for n in normals]
    for (texture, wrap_s, wrap_t), corners, uvs in model.triangles:
        p = points[corners]
        front = np.cross(p[1] - p[0], p[2] - p[0])
        if np.linalg.norm(front) > 1e-9:
            b.triangle(f"founder{texture}", p, uvs, [shades[k] for k in corners], (wrap_s, wrap_t), normals[corners].sum(0))
    # His cane has a mushroom for a handle.
    hand = joints[CANE_ARM[1] + 1] * flip * FOUNDER_SIZE + (x, y, z)
    top = hand[1] - y + 0.35
    b.lathe("brass", (hand[0], y, hand[2] - 0.1), [(0.13, 0), (0.1, top)], 7, color=(150, 150, 130))
    b.lathe("brass", (hand[0], y + top - 0.1, hand[2] - 0.1), [(0.12, 0), (0.42, 0.02), (0.44, 0.2), (0.26, 0.46), (0.0, 0.54)], 9, color=(160, 160, 138))


# The fan with the headphones, in the first row by the left field line

HEADPHONES_WAY, HEADPHONES_SIZE = 9.0, 3.0  # from the pole, along the wall


def headphones_place():
    p, q = np.array(FOUL[0]), np.array(FOUL[1])
    way = (q - p) / np.linalg.norm(q - p)
    spot = p + way * HEADPHONES_WAY + np.array((way[1], -way[0])) * 0.9
    return (spot[0], FOUL_TOP + 0.35, spot[1]), math.atan2(way[1], -way[0])


def headphones_fan(folder):
    """A Toad from Paper Mario: The Origami King who reaches up, with headphones over his cap."""
    colors, mask = paper_fans._figure(os.path.join(folder, "DJ_Toad_PMTOK_sprite.png"))
    h, w = mask.shape
    pad = round(h * 0.09)
    img = Image.new("RGBA", (w + 2 * pad, h + 2 * pad))
    img.paste(Image.fromarray(np.dstack([colors, (mask * 255).astype(np.uint8)])), (pad, pad))
    pen = ImageDraw.Draw(img)

    def at(x, y):
        return (pad + x * w, pad + y * h)
    ink, black, gray = (22, 20, 20, 255), (52, 52, 56, 255), (128, 128, 134, 255)
    arc = [(0.53 + 0.475 * math.cos(t), 0.36 - 0.385 * math.sin(t)) for t in np.linspace(-0.12, math.pi + 0.12, 40)]
    for wide, color in ((0.062, ink), (0.034, black)):
        points = [at(*p) for p in arc]
        pen.line(points, fill=color, width=round(wide * h), joint="curve")
    for s in (-1, 1):
        cx, cy = 0.53 + s * 0.46, 0.43
        for grow, color in ((0.0, ink), (0.02, black), (0.052, gray)):
            x0, y0 = at(cx - 0.105 + grow, cy - 0.115 + grow)
            x1, y1 = at(cx + 0.105 - grow, cy + 0.115 - grow)
            pen.ellipse([x0, y0, x1, y1], fill=color)
    a = np.asarray(img)
    # Twice as sharp as the others, since he is somebody to look at.
    solid_ = a[..., 3] > 128
    far = distance_transform_edt(~np.pad(solid_, 40))
    near = distance_transform_edt(~np.pad(solid_, 40), return_distances=False, return_indices=True)
    rgb = np.pad(a[..., :3], ((40, 40), (40, 40), (0, 0)))[near[0], near[1]]
    edge = h * 0.022
    out = np.where((far > 0)[..., None], 240, rgb).astype(np.uint8)
    sheet = Image.fromarray(np.dstack([out, ((far <= edge) * 255).astype(np.uint8)]))
    sheet = sheet.crop(sheet.getchannel("A").getbbox())
    side = max(sheet.size)
    whole = Image.new("RGBA", (side, side))
    whole.paste(sheet, ((side - sheet.width) // 2, side - sheet.height))
    small = np.asarray(whole.convert("RGBa").resize((128, 128), Image.BOX).convert("RGBA")).copy()
    small[..., 3] = np.where(small[..., 3] > 110, 255, 0)
    small[small[..., 3] == 0, :3] = 236
    return Image.fromarray(small)


def build_headphones(b):
    (x, y, z), angle = headphones_place()
    b.part("headphones", origin=(0, 0, 0), copies=[(x, y, z, 1.0, angle)])
    w = HEADPHONES_SIZE / 2
    b.quad("headphones", (-w, 0, 0), (w, 0, 0), (w, 2 * w, 0), (-w, 2 * w, 0), color=(255, 250, 238), lit=False, wrap=(0, 0), normal=(0, 0, -1), both_sides=True)


# The board

BOARD = np.array(((BLEACHERS[4][0] + BLEACHERS[6][0]) / 2, 116.0))
BOARD_WIDTH, BOARD_LOW = 31.0, 13.4
STRIP = BOARD_WIDTH * SCOREBOARD[1] / SCOREBOARD[0]
HEAD = BOARD_WIDTH * BOARD_HEAD[1] / BOARD_HEAD[0]
BOARD_TOP = BOARD_LOW + STRIP + HEAD


def build_scoreboard(b):
    b.part("scoreboard")
    f = -BOARD / np.linalg.norm(BOARD)
    right = np.array((-f[1], f[0]))
    front = np.array((f[0], 0, f[1]))

    def at(x, y, out=0.0):
        p = BOARD + right * -x * -1 + f * out
        return (p[0], y, p[1])

    def picture(name, x0, y0, x1, y1, uv=(0, 0, 1, 1), out=0.0, wrap=(0, 0), color=(268, 268, 262)):
        b.quad(name, at(x0, y0, out), at(x1, y0, out), at(x1, y1, out), at(x0, y1, out), uv, color, lit=False, wrap=wrap, normal=front)
    half, low, seam = BOARD_WIDTH / 2, BOARD_LOW, BOARD_LOW + STRIP
    rows = SCOREBOARD[1] + DIGIT_HEIGHT
    picture("scoreboard", -half, low, half, seam, (0, 0, 1, SCOREBOARD[1] / rows))
    picture("board_head", -half, seam, half, BOARD_TOP)
    unit = BOARD_WIDTH / BOARD_HEAD[0]
    x, y, wide, tall = HEAD_SCORE
    for s, row in zip((-1, 1), SLATE_ROWS):  # the runs once more, large: the same slates as at the end of the innings
        x0 = s * x * unit - (wide * unit if s < 0 else 0)
        y1 = BOARD_TOP - y * unit
        u = SLATES[9]
        picture("scoreboard", x0, y1 - tall * unit, x0 + wide * unit, y1, ((u + 0.5) / SCOREBOARD[0], (row + 0.5) / rows, (u + SLATE[0] - 0.5) / SCOREBOARD[0], (row + SLATE[1] - 0.5) / rows), 0.03)

    # The steel around it. Its ends are round, and it stands on brick piers behind the hedges.
    def edge(x0, y0, x1, y1, out, deep, tex="steel", color=(255, 255, 255)):
        c = at((x0 + x1) / 2, 0, out - deep / 2)
        b.box(tex, (c[0], y0, c[2]), (x1 - x0, y1 - y0, deep), math.atan2(-f[0], -f[1]), tile=4, color=color)
    edge(-half - 0.5, low - 0.55, half + 0.5, low, 0.35, 2.4)
    edge(-half - 0.5, BOARD_TOP, half + 0.5, BOARD_TOP + 0.5, 0.35, 2.4)
    edge(-half - 0.7, BOARD_TOP + 0.5, half + 0.7, BOARD_TOP + 0.75, 0.55, 2.8, "cream", (240, 234, 214))
    for s in (-1, 1):
        x0, _, z0 = at(s * half, 0, -0.85)
        b.lathe("steel", (x0, low - 0.55, z0), [(1.2, 0), (1.2, BOARD_TOP + 0.5 - low + 0.55)], 12, (4, 4), (255, 255, 255))
        b.lathe("cream", (x0, BOARD_TOP + 0.5, z0), [(1.45, 0), (1.45, 0.25)], 12, color=(240, 234, 214), cap="cream")
    b.quad("steel", at(half, low - 0.5, -2), at(-half, low - 0.5, -2), at(-half, BOARD_TOP, -2), at(half, BOARD_TOP, -2), (0, 0, 8, 4), (190, 190, 190), normal=-front)
    for px in (-11.5, -4, 4, 11.5):
        c = at(px, 0, -1.0)
        b.box("bricks", (c[0], 0, c[2]), (2.0, low - 0.55, 1.6), math.atan2(-f[0], -f[1]), tile=4)

    # The clock sits on its upper edge, on a little pediment.
    cy, r = BOARD_TOP - 0.45, 3.0
    for (x0, y0, x1, y1) in ((-5.6, BOARD_TOP + 0.75, 5.6, BOARD_TOP + 1.5), (-4.3, BOARD_TOP + 1.5, 4.3, BOARD_TOP + 2.2)):
        edge(x0, y0, x1, y1, 0.3, 2.0, "steel")
    c = at(0, cy, 0.5)
    b.lathe("brass", at(0, cy, -1.0), [(r + 0.18, 0), (r + 0.18, 1.55)], 20, (8, 1), (215, 215, 215), axis=front)
    picture("clock", -r - 0.2, cy - r - 0.2, r + 0.2, cy + r + 0.2, out=0.58, color=(262, 262, 258))
    # Three flagpoles. The flags are models of their own, so that they can turn with the wind.
    flags = []
    for px, high in ((-10.5, 6.2), (0, 9.5), (10.5, 6.2)):
        x0, _, z0 = at(px, 0, -1.0)
        base = BOARD_TOP + 0.7
        b.lathe("cream", (x0, base, z0), [(0.14, 0), (0.08, high)], 6, color=(245, 240, 225))
        b.lathe("brass", (x0, base + high, z0), [(0.03, 0), (0.24, 0.2), (0.24, 0.32), (0.0, 0.5)], 7)
        flags.append((x0, base + high - 1.1, z0, 1.0, 0.0))
    b.part("flag", origin=(0, 0, 0), copies=flags)
    for k in range(3):  # it hangs in a wave
        x0, x1 = 0.08 + 1.35 * k, 0.08 + 1.35 * (k + 1)
        z0, z1 = 0.22 * math.sin(k * 1.9), 0.22 * math.sin((k + 1) * 1.9)
        b.quad("pennant", (x0, -0.95, z0), (x1, -0.95, z1), (x1, 0.95, z1), (x0, 0.95, z0), (k / 3, 0, (k + 1) / 3, 1), (255, 255, 250), wrap=(0, 0), both_sides=True)


# The grandstand

DUGOUTS = [((-36.4, 13.5), (-30.6, -1.0)), ((30.6, -1.0), (36.4, 13.5))]
DECK = 2.2 + 0.95 * (LOWER_ROWS - 1) + 4.4
ROOF_FRONT, ROOF_BACK = DECK + 9.4, DECK + 11.4


def dugout_area():
    return unary_union([Polygon([*offset(d, -1.0), *offset(d, 2.6)[::-1]]) for d in DUGOUTS])


def column(b, x, z, low, high, size=0.34):
    """An iron column, painted cream, with a brass ring."""
    b.lathe("cream", (x, low, z), [(size * 1.7, 0), (size * 1.7, 0.35), (size, 0.6), (size * 0.8, high - low - 0.9), (size * 1.9, high - low)], 8, color=(240, 234, 216))
    b.lathe("brass", (x, high - 1.15, z), [(size * 0.86, 0), (size * 1.15, 0.08), (size * 0.86, 0.16)], 8)


def awning_edge(b, path, y, high=1.15, lean=-0.35):
    b.strip("awning", path, y - high, y, 2.4, wrap=(1, 0), both_sides=True, lit=False, lean=lean, uv_v=(0, 0.99))


def build_stands(b):
    b.part("stands")
    foul = FOUL[1:-1]
    top, y = stand(b, foul, LOWER_ROWS, 2.2, 0.95, 1.5, 0.6, 2.3, 1, aisles=(0.1, 0.3, 0.5, 0.7, 0.9), empty=dugout_area())
    b.strip("club_wall", top, y, y + 4.6, 9.2, dark=(0.85, 0.95), wrap=(1, 0))
    balcony = offset(foul, 7.6)
    b.strip("molding", offset(balcony, -0.1), DECK - 0.45, DECK, 1.2)
    b.strip("green", balcony, DECK, DECK + 0.55, 3)
    b.strip("rail", balcony, DECK + 0.55, DECK + 1.5, 1.9, wrap=(1, 0), both_sides=True, lit=False)
    b.strip("brass", balcony, DECK + 1.45, DECK + 1.58, 3, both_sides=True)
    b.band("panel", balcony, offset(foul, 9.8), DECK - 0.4, DECK - 0.4, 5, color=(170, 160, 150), lit=False, under=True)
    top, y = stand(b, foul, UPPER_ROWS, DECK + 1.0, 1.05, 1.5, 7.8, 2.3, 2, 0.94, aisles=(0.2, 0.4, 0.6, 0.8))
    b.strip("club_wall", top, y, y + 4.2, 8.4, dark=(0.75, 0.9), wrap=(1, 0))
    b.strip("bricks", offset(top, 0.5)[::-1], 0, ROOF_BACK, 4.0, uv_v=(0, ROOF_BACK / 4))
    # The roof over the upper deck, with a striped awning along its edge.
    front, back = offset(foul, 9.2), offset(top, 1.2)
    b.band("slates", front, back, ROOF_FRONT, ROOF_BACK, 5.0)
    b.band("panel", front, back, ROOF_FRONT - 0.3, ROOF_BACK - 0.3, 5.0, (170, 160, 150), lit=False, under=True)
    b.strip("molding", offset(front, -0.05), ROOF_FRONT - 0.45, ROOF_FRONT + 0.1, 1.2)
    awning_edge(b, offset(front, -0.1), ROOF_FRONT - 0.4)
    for p in resample(offset(foul, 9.7), 9.0):
        column(b, *p, DECK + 1.6, ROOF_FRONT - 0.3)
    for i in (0, -1):
        lower = [foul[i], offset(foul, 9.6)[i]]
        upper = [balcony[i], offset(top, 0.5)[i]]
        for (p, q), low, high in ((lower, 0, (2.2, DECK)), (upper, DECK - 0.4, (DECK + 1.5, y + 1.2))):
            flip = i == 0
            b.strip("bricks", (q, p) if flip else (p, q), low, high[::-1] if flip else high, 4.0, uv_v=(0, (high[1] - low) / 4), both_sides=True)

    # The name of the park over the clubhouse behind home plate.
    b.part("marquee")
    y0 = ROOF_FRONT + 0.2
    wide = 24.0
    z = front[len(front) // 2 - 1][1]
    b.quad("marquee", (wide / 2, y0, z + 0.3), (-wide / 2, y0, z + 0.3), (-wide / 2, y0 + wide / 4, z + 0.3), (wide / 2, y0 + wide / 4, z + 0.3), color=(262, 262, 256), lit=False, wrap=(0, 0), normal=(0, 0, 1))
    for s in (-1, 1):  # the struts that hold it from behind
        for px in (3.5, 9.5):
            b.beam("steel", (s * px, y0 + 3.6, z + 0.2), (s * px, y0 + 0.6, z - 3.0), 0.16)

    # The rows go on along the lines as far as the poles.
    b.part("line_seats")
    for path, seed in ((FOUL[-2:], 11), (FOUL[:2], 12)):
        x, _, z = headphones_place()[0]
        stand(b, path, 5, 2.2, 0.95, 1.5, 0.6, 2.3, seed, aisles=(0.5,), empty=Point(x, z).buffer(1.9), empty_top=2.5)


# Where the stands go around a foul pole.
CORNER_INNER, CORNER_FLOOR = 1.4, 2.2 + 0.95 * 4
WALK_FRONT, WALK_BACK = 8.6, 13.4


def out_of(p, q):
    """The way out of the field for a path from p to q, in degrees from x to z."""
    return math.degrees(math.atan2(-(q[0] - p[0]), q[1] - p[1]))


CORNERS = [(LEFT_POLE, out_of(LEFT_WELL, LEFT_POLE), out_of(*FOUL[:2])), (RIGHT_POLE, out_of(*FOUL[-2:]), out_of(RIGHT_POLE, RIGHT_WELL))]


def corner_arc(corner, radius, steps=4):
    """An arc around a pole, in the order of the stands' paths."""
    (x, z), a0, a1 = corner
    a1 = a0 + (a1 - a0) % 360
    return [(x + radius * math.cos(t), z + radius * math.sin(t)) for t in np.radians(np.linspace(a0, a1, steps + 1))]


def corner_seats():
    """The rows behind the high wall in the two corners: (path, first height, rise)."""
    return [(RIGHT_CORNER[:2], CORNER_TOP - 0.2, 0.95), (LEFT_CORNER[1:], CORNER_TOP - 0.2, 0.95)]


def build_corners(b):
    """The rows bend around the poles, and a terrace behind them leads from one stand to the next."""
    b.part("corners")
    for corner, seed in zip(CORNERS, (15, 16)):
        path = corner_arc(corner, CORNER_INNER)
        b.strip("limestone", path, 0, 2.2, 4.0, both_sides=True)
        stand(b, path, 5, 2.2, 0.95, 1.5, 0.0, 2.3, seed)
        left = corner[0][0] < 0
        inner, outer = corner_arc(corner, WALK_FRONT - 0.6), corner_arc(corner, WALK_BACK)
        side = FOUL[:2] if left else FOUL[-2:]
        inner = inner + [offset(side, WALK_FRONT - 0.6)[1]] if left else [offset(side, WALK_FRONT - 0.6)[0]] + inner
        outer = outer + [offset(side, WALK_BACK)[1]] if left else [offset(side, WALK_BACK)[0]] + outer
        # And on behind the corner as far as the bleachers.
        rim = LEFT_CORNER[1:] if left else RIGHT_CORNER[:2]
        more = np.subtract(*(rim if left else rim[::-1])) / math.dist(*rim) * 1.6
        near, far = (tuple(offset(rim, d)[0 if left else 1] + more) for d in (WALK_FRONT - 0.6, WALK_BACK))
        inner, outer = ([near] + inner, [far] + outer) if left else (inner + [near], outer + [far])
        b.band("limestone", inner, outer, CORNER_FLOOR, CORNER_FLOOR, 5.0, (228, 222, 212))
        b.strip("rail", offset(inner, 0.7), CORNER_FLOOR, CORNER_FLOOR + 1.1, 2.0, wrap=(1, 0), both_sides=True, lit=False)
        high = CORNER_FLOOR + 4.4
        b.strip("club_wall", outer, CORNER_FLOOR, high, 8.8, wrap=(1, 0))
        b.strip("molding", offset(outer, -0.15), high - 0.3, high + 0.15, 1.2)
        awning_edge(b, offset(outer, -1.7), high - 0.35)
        b.band("awning", offset(outer, -1.7), outer, high - 0.35, high + 0.05, 2.4, both_sides=True, uv_v=(0.05, 0.6), lit=False)
        b.strip("bricks", offset(outer, 0.5)[::-1], 0, high + 0.15, 4.0, uv_v=(0, high / 4))
        b.band("slates", outer, offset(outer, 0.5), high + 0.15, high + 0.15, 4)
        rng = random.Random(seed)
        add_fans(b, offset(inner, 2.6), CORNER_FLOOR, 2.3, 250, rng, spacing=1.5)
    for (path, low, rise), seed in zip(corner_seats(), (17, 18)):
        top, y = stand(b, path, 4, low, rise, 1.5, 0.7, 2.3, seed, empty_top=99)
        b.strip("bricks", top, y, y + 1.1, 4.0, uv_v=(0, 0.28))
        b.band("limestone", offset(top, -0.1), offset(top, 0.5), y + 1.1, y + 1.1, 4)
        b.strip("rail", offset(top, 0.2), y + 1.1, y + 2.1, 2.0, wrap=(1, 0), both_sides=True, lit=False)
        b.strip("bricks", offset(top, 0.5)[::-1], 0, y + 1.1, 4.0, uv_v=(0, y / 4))
        for k, way in ((0, 1), (-1, -1)):
            p, q = path[k], offset(top, 0.5)[k]
            b.strip("bricks", (q, p) if way > 0 else (p, q), 0, (y + 1.1, CORNER_TOP) if way > 0 else (CORNER_TOP, y + 1.1), 4.0, uv_v=(0, 1.5), both_sides=True)


def build_dugouts(b):
    b.part("dugouts")
    for path in DUGOUTS:
        lid, front, back = offset(path, -0.75), offset(path, -0.25), offset(path, 2.4)
        b.strip("dugout", front, 0, 2.45, 4.9, lit=False, color=(250, 246, 240))
        b.strip("molding", lid, 2.45, 3.0, 1.2)
        awning_edge(b, offset(lid, -0.05), 2.5, 0.7, 0)
        b.band("slates", lid, back, 3.0, 3.6, 4)
        b.band("panel", lid, front, 2.4, 2.4, 4, under=True, lit=False, color=(150, 140, 130))
        for i in (0, 1):
            b.strip("bricks", (lid[i], back[i]) if i else (back[i], lid[i]), 0, (3.0, 3.6) if i else (3.6, 3.0), 4.0, both_sides=True, uv_v=(0, 0.8))
        for p in resample(offset(path, -0.65), 5.0)[1:-1]:
            b.lathe("cream", (p[0], 0, p[1]), [(0.2, 0), (0.11, 0.3), (0.09, 2.1), (0.2, 2.45)], 6, color=(240, 234, 216))


# Across the street

HOUSES = [  # degrees from center field, the distance of their front, width, height, kind, and what is on the roof
    (-50, 143, 15, 19, 1, "attic"), (-43, 142, 14, 17, 0, "seats"), (-36.5, 142, 15, 20, 2, "attic"), (-30, 142, 15.5, 17.5, 1, "seats"), (-23.5, 143, 14, 19.5, 0, "attic"), (-17.3, 145, 14.5, 17, 2, "seats"),
    (17.3, 145, 14.5, 17.5, 0, "seats"), (23.5, 143, 14, 20, 1, "attic"), (30, 142, 15.5, 17, 2, "seats"), (36.5, 142, 15, 19.5, 0, "attic"), (43, 142, 14, 17, 1, "seats"), (50, 143, 15, 19, 2, "attic"),
]


def build_houses(b):
    b.part("houses")
    for n, (angle, away, wide, high, kind, roof) in enumerate(HOUSES):
        t = math.radians(angle)
        front = np.array((-math.sin(t), -math.cos(t)))
        middle = np.array((away * math.sin(t), away * math.cos(t)))
        side = np.array((-front[1], front[0]))
        left, right = middle - side * wide / 2, middle + side * wide / 2
        deep = 13.0
        if (left - right) @ side > 0:
            left, right = right, left
        ends = [tuple(left), tuple(right)]
        wall = [tuple(right), tuple(left)]
        # A strip shows its left side, so the front runs from the right end to the left one as seen from the park.
        a, c = wall if np.cross((*np.subtract(wall[1], wall[0]), 0), (*front, 0))[2] > 0 else ends
        b.strip(f"house{kind}", (a, c), STREET, high, wide, lit=False, color=(255, 250, 240), dark=(0.88, 1.0), wrap=(0, 0))
        back_a, back_c = tuple(np.array(a) - front * deep), tuple(np.array(c) - front * deep)
        tex = "limestone" if kind == 1 else "bricks"
        b.strip(tex, (back_a, a), STREET, high, 5.0, uv_v=(0, high / 5), color=(225, 215, 205))
        b.strip(tex, (c, back_c), STREET, high, 5.0, uv_v=(0, high / 5), color=(225, 215, 205))
        way = (np.array(c) - a) / wide

        def spot(along, back):
            p = np.array(a) + way * along - front * back
            return (p[0], p[1])
        if roof == "attic":  # a mansard of slate with dormers
            rows = [(0.4, high), (2.6, high + 4.2), (deep / 2, high + 5.2)]
            for (d0, y0), (d1, y1) in zip(rows, rows[1:]):
                p, q, r, s = spot(d0 * 0.6, d0), spot(wide - d0 * 0.6, d0), spot(wide - d1 * 0.6, d1), spot(d1 * 0.6, d1)
                b.quad("slates", (p[0], y0, p[1]), (q[0], y0, q[1]), (r[0], y1, r[1]), (s[0], y1, s[1]), (0, 0, wide / 5, 1), normal=np.array((front[0], 0.7, front[1])))
            for s in (0, 1):
                p, q, r, u = spot(s * wide + (0.24 if not s else -0.24), 0.4), spot(s * wide + (0.24 if not s else -0.24), deep), spot(s * wide + (3.9 if not s else -3.9), deep / 2), spot(s * wide + (1.56 if not s else -1.56), 2.6)
                n_ = np.array((*(way * (1 if s else -1)), 0))
                b.quad("slates", (p[0], high, p[1]), (q[0], high, q[1]), (r[0], high + 5.2, r[1]), (u[0], high + 4.2, u[1]), (0, 0, 2, 1), normal=(n_[0], 0.7, n_[1]))
            for along in (wide * 0.27, wide * 0.73):
                p, q = spot(along - 1.1, 0.7), spot(along + 1.1, 0.7)
                b.quad(f"house{kind}", (p[0], high + 0.5, p[1]), (q[0], high + 0.5, q[1]), (q[0], high + 3.3, q[1]), (p[0], high + 3.3, p[1]), (0.375, 0.135, 0.625, 0.325), lit=False, wrap=(0, 0), normal=(front[0], 0, front[1]))
                m = spot(along, 0.55)
                yaw = math.atan2(-front[0], -front[1])
                b.box("slates", (m[0] - front[0] * 0.9, high + 3.3, m[1] - front[1] * 0.9), (2.8, 0.35, 2.4), yaw, tile=4)
        else:  # benches under an awning, as on the roofs around Wrigley Field
            p, q = spot(0, 0), spot(wide, 0)
            b.band("limestone", [p, q], [spot(0, deep), spot(wide, deep)], high, high, 5)
            b.strip("rail", (spot(0.2, 0.3), spot(wide - 0.2, 0.3)), high, high + 1.0, 2.0, wrap=(1, 0), both_sides=True, lit=False)
            inside = [spot(1.0, 1.0), spot(wide - 1.0, 1.0)]
            stand(b, inside, 3, high + 1.0, 1.0, 1.7, 0.4, 2.9, 40 + n, empty_top=0)
            cover = high + 7.2
            fore, rear = [spot(0.5, 0.8), spot(wide - 0.5, 0.8)], [spot(0.5, 8.5), spot(wide - 0.5, 8.5)]
            b.band("awning", fore, rear, cover, cover + 1.6, 3.0, uv_v=(0.02, 0.62), both_sides=True, lit=False)
            awning_edge(b, fore, cover, 1.3, 0)
            b.strip("panel", rear, high, cover + 1.6, 5.0, color=(220, 210, 200))
            for p in fore:
                b.lathe("cream", (p[0], high, p[1]), [(0.16, 0), (0.12, cover - high)], 6)
        for along in (1.6, wide - 1.6):  # chimneys
            p = spot(along, deep - 3)
            b.box("bricks", (p[0], high, p[1]), (1.8, 7.0, 1.8), -t, tile=4, color=(225, 215, 210))
            b.box("limestone", (p[0], high + 7.0, p[1]), (2.2, 0.4, 2.2), -t, tile=4)

    # The street in front of them, with lamps.
    b.part("street")
    ring = [[(r * math.sin(t), r * math.cos(t)) for t in np.radians(np.linspace(58, -58, 25))] for r in (131.0, 141.0)]
    b.band("limestone", *ring, STREET + 0.05, STREET + 0.05, 5.0, (150, 144, 140))
    for angle in (-44, -37, -30, -23.5, 23.5, 30, 37, 44):
        t = math.radians(angle)
        x, z = 130 * math.sin(t), 130 * math.cos(t)
        b.lathe("green", (x, STREET, z), [(0.3, 0), (0.12, 0.7), (0.09, 4.6), (0.4, 4.9)], 6)
        b.lathe("cream", (x, 4.75, z), [(0.3, 0), (0.45, 1.0)], 6, color=(330, 296, 214), lit=False)
        b.lathe("green", (x, 5.75, z), [(0.6, 0), (0.0, 0.7)], 6)
    b.strip("hedge", [(158 * math.sin(t), 158 * math.cos(t)) for t in np.radians(np.linspace(20, -20, 9))], STREET, 9.0, 6.0, dark=(0.6, 0.9))

    b.part("elms")
    rng = random.Random(9)

    def tree(x, z, size, y=STREET):
        b.card("elm", (x, y, z), size, size, (-x, 10 - z), color=(255, 250, 238))
    # Between the bleachers and the houses, and behind the houses.
    for angle in (-47, -40, -33.5, -26.5, -20.5, 20.5, 26.5, 33.5, 40, 47):
        t = math.radians(angle)
        tree(134.5 * math.sin(t), 134.5 * math.cos(t), rng.uniform(10.5, 13.5))
    for k in range(9):
        t = math.radians(-14 + 3.5 * k)
        tree((150 + 5 * (k % 2)) * math.sin(t), (150 + 5 * (k % 2)) * math.cos(t), rng.uniform(19, 24))
    for k in range(34):
        t = math.radians(56 + (360 - 112) * k / 33)
        r = 112 + 9 * (k % 2)
        tree(r * math.sin(t), 22 + r * math.cos(t), rng.uniform(22, 28))


def build_surroundings(b):
    b.part("ground")
    area = Point(0, 45).buffer(230, 12).difference(FIELD)
    b.ground([(area, "grass", 16.0, (196, 200, 170), STREET)], shapely.Polygon())
    b.part("poles")
    for s in (-1, 1):  # green like the rest of the ironwork, with a lantern on top
        x, z = (RIGHT_POLE if s > 0 else LEFT_POLE) + np.array((0.12 * s, 0.12))
        b.lathe("limestone", (x, 0, z), [(0.75, 0), (0.75, 0.9), (0.45, 1.2)], 8, (3, 0.4))
        b.lathe("brass", (x, 1.2, z), [(0.42, 0), (0.42, 0.25), (0.3, 0.4)], 8)
        b.lathe("cream", (x, 1.5, z), [(0.26, 0), (0.2, 18.0)], 8, (2, 8), (300, 292, 262))
        for y in (7.0, 12.5, 18.0):
            b.lathe("brass", (x, y, z), [(0.22, 0), (0.36, 0.12), (0.36, 0.3), (0.22, 0.42)], 8)
        b.lathe("steel", (x, 19.4, z), [(0.2, 0), (0.7, 0.3), (0.7, 0.45)], 6)
        b.lathe("cream", (x, 19.85, z), [(0.5, 0), (0.68, 1.5)], 6, color=(330, 296, 214), lit=False)
        b.lathe("steel", (x, 21.3, z), [(0.95, 0), (0.5, 0.6), (0.14, 0.75), (0.0, 1.3)], 6)


def build_sky(b):
    b.part("sky", sky=True)
    n = 24
    rings = [(330, -40, 0.0), (330, 14, 0.04), (322, 90, 0.42), (280, 180, 0.72), (170, 260, 0.93), (0, 300, 0.99)]
    for (r0, y0, v0), (r1, y1, v1) in zip(rings, rings[1:]):
        for k in range(n):
            t0, t1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p = [(r0 * math.sin(t0), y0, r0 * math.cos(t0)), (r0 * math.sin(t1), y0, r0 * math.cos(t1)), (r1 * math.sin(t1), y1, r1 * math.cos(t1)), (r1 * math.sin(t0), y1, r1 * math.cos(t0))]
            uv = [(k * 0.25, 1 - v0), ((k + 1) * 0.25, 1 - v0), ((k + 1) * 0.25, 1 - v1), (k * 0.25, 1 - v1)]
            for tri in ((0, 1, 2), (0, 2, 3)):
                if r1 or tri == (0, 1, 2):
                    b.triangle("sky", [p[i] for i in tri], [uv[i] for i in tri], ((255,) * 3,) * 3, normal=-np.mean([p[i] for i in tri], 0))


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
    outside = Polygon([(-150, -100), (150, -100), (150, 250), (-150, 250)]).difference(FIELD)
    ground(outside.intersection(fair), STRUCTURE, -0.05)
    ground(outside.difference(fair), STRUCTURE | FOUL_SIDE, -0.05)

    # The outfield wall. What lands behind its edge or in the basket is a home run.
    for path, top in ((RIGHT_CORNER, CORNER_TOP), (BLEACHERS, WALL_TOP), (LEFT_CORNER, CORNER_TOP)):
        wall(path, 0, top, WALL)
        slope(path, offset(path, 0.7), top, top, STRUCTURE)
    slope(offset(BLEACHERS, -BASKET_WIDTH), BLEACHERS, BASKET_HIGH, BASKET_LOW, STRUCTURE)
    for path, _ in bleacher_parts():
        last, back = BLEACHER_LOW + BLEACHER_RISE * (BLEACHER_ROWS - 1), offset(path, 0.7 + BLEACHER_RUN * BLEACHER_ROWS)
        slope(offset(path, 0.7), back, BLEACHER_LOW, last, STRUCTURE)
        wall(back, last, last + 2.1, STRUCTURE)
    middle = BLEACHERS[EYE[0]:EYE[1] + 1]
    slope(offset(middle, 0.7), offset(middle, 13.0), WALL_TOP + 0.6, WALL_TOP + 4.0, STRUCTURE)
    f = -BOARD / np.linalg.norm(BOARD)
    side = np.array((-f[1], f[0])) * (BOARD_WIDTH / 2 + 1.2)
    ends = [tuple(BOARD + side), tuple(BOARD - side)]
    wall(ends if ends[0][0] > ends[1][0] else ends[::-1], WALL_TOP, BOARD_TOP + 0.7, STRUCTURE)
    for path, low, rise in corner_seats():
        last, back = low + rise * 3, offset(path, 6.7)
        slope(offset(path, 0.7), back, low, last, STRUCTURE)
        wall(back, last, last + 2.1, STRUCTURE)

    foul = STRUCTURE | FOUL_SIDE
    wall(FOUL, 0, FOUL_TOP, UNCLIMBABLE | FOUL_SIDE)
    slope(FOUL, offset(FOUL, 0.6), FOUL_TOP, FOUL_TOP, foul)
    inner = FOUL[1:-1]
    top = DECK + 1.0 + 1.05 * (UPPER_ROWS - 1)
    slope(offset(inner, 0.6), offset(inner, 9.6), 2.2, 2.2 + 0.95 * (LOWER_ROWS - 1), foul)
    wall(offset(inner, 7.6), DECK - 0.35, DECK + 1.5, foul)
    slope(offset(inner, 7.8), offset(inner, 15.3), DECK + 1.0, top, foul)
    wall(offset(inner, 15.3), 7.0, top + 4.0, foul)
    slope(offset(inner, 9.2), offset(inner, 16.5), ROOF_FRONT, ROOF_BACK, foul)
    for path in (FOUL[-2:], FOUL[:2]):
        slope(offset(path, 0.6), offset(path, 8.1), 2.2, 6.0, foul)
        wall(offset(path, 8.1), 6.0, 10.0, foul)
    # The poles, a little inside the corners so that they belong to fair ground.
    for x, z in (LEFT_POLE, RIGHT_POLE):
        r = 0.35
        square = [(x - r, z - r), (x - r, z + r), (x + r, z + r), (x + r, z - r), (x - r, z - r)]
        for (ax, az), (bx, bz) in zip(square, square[1:]):
            c.quad((ax, CORNER_TOP, az), (bx, CORNER_TOP, bz), (bx, 20.0, bz), (ax, 20.0, az), FOUL_LINE, ((ax + bx) / 2 - x, 0, (az + bz) / 2 - z))
    return c


FORMATS = {name: (CI8, False) for name in ("scoreboard", "crowd0", "crowd1", "crowd2", "fans", "grass_edge", "chalk", "plate", "rail", "wire", "awning", "clock", "pennant", "marquee", "board_head", "headphones")}
MIPMAPS = ("grass", "dirt", "bricks", "limestone", "molding", "seat", "panel", "hedge", "slates", "club_wall", "house0", "house1", "house2", "crest", "mosaic")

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
                elif part.name in ("walls", "stands", "dugouts", "bleachers", "corners") and abs(y) < 1e-6:
                    corners[i] = ((x, -0.06, z), uv, color)


def build(game):
    b = Builder(sun=(-0.75, 1.0, -0.55), sun_color=(1.02, 0.92, 0.74), ambient=(0.66, 0.67, 0.72))
    build_sky(b)
    build_surroundings(b)
    build_field(b)
    build_walls(b)
    build_bleachers(b)
    founder = founder_model(game)
    build_founder(b, founder)
    build_headphones(b)
    build_scoreboard(b)
    build_stands(b)
    build_corners(b)
    build_dugouts(b)
    build_houses(b)
    lay_ground(b.parts)
    images = textures(game)
    for number in {t[0][0] for t in founder.triangles}:
        images[f"founder{number}"] = bronze(game("toadsworth/model_lod", number))
    images["headphones"] = headphones_fan(game.art)
    for name, amounts in SOFT.items():
        images[name] = soften(images[name], *amounts)
    return b, {name: (img, *FORMATS.get(name, (CMPR, name in MIPMAPS))) for name, img in images.items()}
