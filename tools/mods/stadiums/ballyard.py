"""Toadsworth's Ballyard: Wrigley Field's walls at 85% of their distance, as the ground of a private club. Brick under ivy with a
wire basket on top, a board that is turned by hand, and the houses across the street with seats on their roofs."""

import math
import os
import random

import numpy as np
import shapely
import shapely.ops
from PIL import Image, ImageDraw
from scipy.interpolate import CubicSpline
from scipy.ndimage import binary_closing, binary_erosion, binary_fill_holes, binary_opening, distance_transform_edt, label
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

import paper_fans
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


# The outfield wall of Wrigley Field, from the right field pole to the left field pole. Its signs say 353, 368, 400, 368 and 355,
# and the two notches beside the bleachers are known as 363 and 357. What is between them follows the outline of the park in the
# pybaseball package, checked against a photo by way of the bases. From a pole the wall runs straight across to the notch. There
# it turns toward the field, and turns again where the bleachers begin.
RIGHT_POLE, LEFT_POLE = feet(45, 353), feet(-45, 355)
RIGHT_NOTCH, LEFT_NOTCH = feet(33.4, 363), feet(-30.6, 357)
WALL_MARKS = [feet(*m) for m in ((32.2, 354), (27.9, 360), (23.6, 368), (19.6, 380), (15.7, 391), (11.7, 397.5), (7.7, 400), (3.6, 400), (-0.4, 396), (-4.4, 388),
                                 (-8.3, 378.5), (-12.6, 368), (-16.7, 361), (-21.2, 355), (-25.8, 351), (-30.0, 350))]
EYE_SIDES = (6.5, -8.0)  # degrees; between them a bank of clipped hedges keeps the batter's view calm


def get_angle(p):
    return math.degrees(math.atan2(p[0], p[1]))


def round_corner(before, corner, after, cut, steps=7):
    """A soft turn that begins and ends so far from the corner."""
    a, c, d = (np.array(p, float) for p in (before, corner, after))
    a, d = c + (a - c) * cut / np.linalg.norm(a - c), c + (d - c) * cut / np.linalg.norm(d - c)
    return [tuple(map(float, a * (1 - t) ** 2 + 2 * c * t * (1 - t) + d * t * t)) for t in np.linspace(0, 1, steps)]


def curve_wall():
    """The wall in three parts: to the right of the hedges, in front of them and to the left. Also the front of the bleachers
    in the same order, without the turns: beside a pole it is in front of the wall."""
    p = np.array(WALL_MARKS)
    way = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T) ** 0.5)]
    line = CubicSpline(way, p)(np.linspace(0, way[-1], 1500))
    first, last = (int(np.argmin([abs(get_angle(q) - a) for q in line])) for a in EYE_SIDES)
    parts = [[tuple(map(float, q)) for q in LineString(part).simplify(0.045).coords] for part in (line[:first + 1], line[first:last + 1], line[last:])]
    fronts, deep = [], []
    for k, pole, notch in ((0, RIGHT_POLE, RIGHT_NOTCH), (2, LEFT_POLE, LEFT_NOTCH)):
        part = parts[k][:: 1 if k == 0 else -1]
        turn = np.array(part[0])
        jog = math.dist(notch, turn)
        side = [pole] + round_corner(pole, notch, turn, 0.46 * jog) + round_corner(notch, turn, part[1], 0.46 * jog) + [q for q in part[1:] if math.dist(q, turn) > 0.6 * jog]
        parts[k] = side[:: 1 if k == 0 else -1]
        across = (np.array(pole) - notch) / math.dist(pole, notch)
        out = np.array((-across[1], across[0]))
        far = np.dot(out, np.array(notch) - turn)
        fronts.append(([tuple(map(float, np.array(pole) - out * far))] + part)[:: 1 if k == 0 else -1])
        deep.append(abs(far))
    return parts, fronts, deep


(RIGHT_SIDE, MIDDLE, LEFT_SIDE), (RIGHT_FRONT, LEFT_FRONT), WELLS_DEEP = curve_wall()
WALL_PATH = RIGHT_SIDE + MIDDLE[1:] + LEFT_SIDE[1:]
WALL_LINE = LineString(WALL_PATH)
# The heights are the real ones: 11 feet 6 inches in front of the bleachers, 15 feet in the corners. The basket leans out over the field, steep enough to see its mesh from home plate and from above.
WALL_TOP = 11.5 * 0.3048
CORNER_TOP = 15 * 0.3048
CAP = 0.4  # how far back the stone on top of it goes
TURNS = [(WALL_LINE.project(Point(side[k])), WALL_LINE.project(Point(side[j]))) for side, k, j in ((RIGHT_SIDE, 4, 10), (LEFT_SIDE, -5, -11))]


def get_top(p):
    """The height of the wall, which rises where it turns."""
    way = WALL_LINE.project(Point(p))
    (r0, r1), (l0, l1) = TURNS
    t = max(0.0, min(1.0, (r1 - way) / (r1 - r0)), min(1.0, (way - l1) / (l0 - l1)))
    return WALL_TOP + (CORNER_TOP - WALL_TOP) * t * t * (3 - 2 * t)


BASKET_PATH = [p for p in WALL_PATH if get_top(p) < WALL_TOP + 0.01]
BASKET_WIDTH, BASKET_LOW, BASKET_HIGH = 0.8, WALL_TOP - 0.08, WALL_TOP + 0.95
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
GUSTS = 9  # streaks of air in front of the big fans, three for each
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


def stand(b, path, rows, low, rise, run, setback, size, seed, dark=1.0, aisles=(), empty=None, empty_top=3.2, first=0.55):
    """first: how far back in it the first row of fans sits. Rows of green benches with a crowd, and stone stairs between them. Returns the path and height of the top row's back."""
    rng = random.Random(seed)
    y, d = low, setback
    for row in range(rows):
        front, back = offset(path, d), offset(path, d + run)
        level = dark * (0.86 + 0.14 * row / max(1, rows - 1))
        tint = (int(255 * level),) * 3
        b.strip("seat", front, y - rise, y, 2.4, color=tint, dark=(0.6, 0.95))
        b.band("green", front, back, y, y, 4.0, tint)
        for piece in split_at_aisles(offset(path, d + run * (0.55 if row else first)), aisles, 0.9):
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

PALE_STEEL = (132, 150, 138)  # the basket's frame, to stand out from the ivy
IVY_WIDTH = 6.3  # of one place for it
LEAVES = 10


def ivy_places():
    """Where thick ivy can grow, from right to left: how far along the wall it begins and ends."""
    length = LineString(WALL_PATH).length
    count = round(length / IVY_WIDTH)
    return [(length * k / count, length * (k + 1) / count) for k in range(count)]


def has_ivy(k):
    return IVY[k % len(IVY)] == "x"


# Which places have thick ivy, going from right to left. There a ball drops dead, off the bare bricks it bounces.
IVY = "x.xxx.xx.xxx.xxx.xxxxxx.x"


def spaced(path, step):
    """Points along a path at even distances. Two paths side by side get as many when their lengths are close."""
    line = LineString(path)
    count = round(LineString(BASKET_PATH).length / step)
    return [(p.x, p.y) for p in (line.interpolate(k / count, normalized=True) for k in range(count + 1))]


def build_walls(b):
    b.part("walls", shadow=True)
    tops = [get_top(p) for p in WALL_PATH]

    def along(tex, out, low, high, tile, uv_v, wrap=(1, 1), dark=(1, 1), start=0.0):
        """low, high: from the edge of the wall down, or from the ground up if they are not below 0."""
        path = offset(WALL_PATH, -out)
        for p, q, t0, t1 in zip(path, path[1:], tops, tops[1:]):
            heights = [tuple(t + v if v < 0 or v is EDGE else v for t in (t0, t1)) for v in (low, high)]
            start = b.strip(tex, (p, q), *heights, tile, uv_v=uv_v, wrap=wrap, dark=dark, start=start)
    EDGE = -1e-9
    along("bricks", 0.0, 0, -0.05, 4.0, (0, WALL_TOP / 4), dark=(0.82, 1.04))
    along("limestone", 0.06, 0, 0.42, 4.0, (0.02, 0.24), dark=(0.8, 1.0))
    along("molding", 0.14, -0.42, EDGE, 1.0, (0, 1))
    along("vines", 0.05, -3.3, -0.1, 7.0, (0, 1), wrap=(1, 0), dark=(0.9, 1.05), start=0.3)  # some runners grow everywhere
    u = 0.0
    for p, q, c, d, t0, t1 in zip(offset(WALL_PATH, -0.14), offset(WALL_PATH, -0.14)[1:], offset(WALL_PATH, CAP), offset(WALL_PATH, CAP)[1:], tops, tops[1:]):
        u2 = u + math.dist(p, q) / 4
        b.quad("limestone", (p[0], t0, p[1]), (q[0], t1, q[1]), (d[0], t1, d[1]), (c[0], t0, c[1]), (u, 0, u2, 0.21), normal=(0, 1, 0))
        u = u2
    b.strip("bricks", FOUL, 0, FOUL_TOP, 4.0, uv_v=(0, FOUL_TOP / 4), dark=(0.8, 1.05))
    b.strip("molding", offset(FOUL, -0.08), FOUL_TOP - 0.3, FOUL_TOP, 0.9, uv_v=(0, 0.8))
    b.band("limestone", offset(FOUL, -0.08), offset(FOUL, 0.5), FOUL_TOP, FOUL_TOP, 4.0)

    b.part("basket")
    outer = offset(BASKET_PATH, -BASKET_WIDTH)
    b.band("wire", BASKET_PATH, outer, BASKET_LOW, BASKET_HIGH, 0.9, both_sides=True, lit=False)
    for k in (0, -1):  # its ends, where the wall turns
        p, q = BASKET_PATH[k], outer[k]
        b.strip("wire", (p, q), (BASKET_LOW, BASKET_HIGH - 0.05), BASKET_HIGH, 0.9, both_sides=True, lit=False)
        b.beam("cream", (p[0], BASKET_HIGH, p[1]), (q[0], BASKET_HIGH, q[1]), 0.1, color=PALE_STEEL)
        b.beam("cream", (p[0], BASKET_LOW, p[1]), (p[0], BASKET_HIGH, p[1]), 0.1, color=PALE_STEEL)
    b.strip("cream", offset(outer, -0.03), BASKET_HIGH - 0.08, BASKET_HIGH + 0.08, 3, color=PALE_STEEL, both_sides=True, lit=False)
    for p, q in zip(spaced(BASKET_PATH, 3.6), spaced(outer, 3.6)):
        b.beam("cream", (p[0], BASKET_LOW + 0.1, p[1]), (q[0], BASKET_HIGH, q[1]), 0.1, color=PALE_STEEL)

    # Thick ivy bulges out of the wall.
    b.part("ivy")
    wall = LineString(WALL_PATH)
    for k, (start, end) in enumerate(ivy_places()):
        if not has_ivy(k):
            continue
        right, left = (has_ivy(j) if 0 <= j < len(ivy_places()) else False for j in (k - 1, k + 1))
        shares = np.linspace(0 if right else -0.1, 1 if left else 1.1, 6)
        points = [wall.interpolate(min(max(start + (end - start) * t, 0.02), wall.length - 0.02)) for t in shares]
        points = [(p.x, p.y) for p in points]
        # It leans against the stone at the top, and only gets thin where bare bricks follow.
        deep = [0.42 if right else 0.03, 0.42 if right else 0.36, 0.42, 0.42, 0.42 if left else 0.36, 0.42 if left else 0.03]
        foot = [offset(points, -d)[i] for i, d in enumerate(deep)]
        head = [offset(points, -min(d, 0.1))[i] for i, d in enumerate(deep)]
        # Where the next place has ivy too, it goes on without the ragged end of the picture.
        us = np.linspace(0.12 if right else 0, 0.88 if left else 1, 6)
        for i in range(5):
            p, q, c, d = foot[i], foot[i + 1], head[i + 1], head[i]
            t0, t1 = get_top(points[i]) - 0.4, get_top(points[i + 1]) - 0.4  # under the molding, which goes on above it
            way = np.array((-(q[1] - p[1]), 0, q[0] - p[0])) / math.dist(p, q)
            b.quad("ivy", (p[0], 0.1, p[1]), (q[0], 0.1, q[1]), (c[0], t1, c[1]), (d[0], t0, d[1]), (us[i], 0.0, us[i + 1], 0.97), (238, 238, 228), (0.8, 1.12), wrap=(0, 0), normal=way)

    b.part("leaf", origin=(0, 0, 0), copies=[(0, -60, 0, 1.0, 0.0)] * LEAVES)  # these fly when a ball hits the ivy
    b.quad("ivy", (-0.2, -0.16, 0), (0.2, -0.16, 0), (0.2, 0.16, 0), (-0.2, 0.16, 0), (0.4, 0.45, 0.47, 0.55), lit=False, wrap=(0, 0), both_sides=True)


# The big fans: antique desk fans of brass and cast iron, as tall as the wall. Each one looks out of the wall and turns from side to
# side. The game turns the heads and the blades, both around the x axis of their own, which is the way the air goes.

YARD_FAN_SIZE, YARD_FAN_OUT = 1.3, 2.4  # how much larger than below they are drawn, and how far from the wall they stand
YARD_FAN_RADIUS, YARD_FAN_HEIGHT = 1.42, 1.98


def yard_fans():
    """Where the wall is behind each fan, where the fan stands, and the middle of what it blows at."""
    fans = []
    for way, goal in ((TURNS[0][0] + 0.55 * (TURNS[0][1] - TURNS[0][0]), (0.0, 52.0)), (WALL_LINE.project(Point(feet(0.0, 400))), (0.0, 0.0)),
                      (TURNS[1][0] + 0.55 * (TURNS[1][1] - TURNS[1][0]), (0.0, 52.0))):
        p, before, after = (WALL_LINE.interpolate(way + d) for d in (0, -2.5, 2.5))
        along = np.array((after.x - before.x, after.y - before.y))
        inward = np.array((-along[1], along[0])) / np.hypot(*along)
        spot = np.array((p.x, p.y)) + inward * YARD_FAN_OUT
        to = np.array(goal) - spot
        fans.append((way, inward, spot, to / np.hypot(*to)))
    return fans


def build_yard_fans(b):
    places = [(x, 0, z, 1.0, math.atan2(-d[1], d[0])) for _, _, (x, z), d in yard_fans()]
    iron, brass = (150, 176, 158), (255, 236, 190)
    b.part("yard_fan_foot", origin=(0, 0, 0), copies=places, scale=YARD_FAN_SIZE, shadow=True)
    b.lathe("brass", (0, 0, 0), [(0.98, 0), (1.0, 0.06), (0.94, 0.12)], 16, color=brass)
    b.lathe("green", (0, 0, 0), [(0.93, 0.1), (0.86, 0.24), (0.5, 0.36), (0.2, 0.5), (0.15, 0.9), (0.2, 1.2)], 16, color=iron)
    b.lathe("brass", (0, 0, 0), [(0.2, 0.5), (0.27, 0.55), (0.2, 0.6)], 12, color=brass)
    heads = [(x, YARD_FAN_HEIGHT * YARD_FAN_SIZE, *more) for x, _, *more in places]
    r = YARD_FAN_RADIUS
    b.part("yard_fan_head", origin=(0, 0, 0), copies=heads, scale=YARD_FAN_SIZE)
    # The motor hangs behind the blades, over the foot.
    b.lathe("green", (-0.62, 0, 0), [(0.0, 0), (0.24, 0.03), (0.42, 0.16), (0.46, 0.4), (0.4, 0.66), (0.2, 0.74)], 12, color=iron, axis=(1, 0, 0))
    b.lathe("brass", (-0.62, 0, 0), [(0.465, 0.3), (0.49, 0.36), (0.465, 0.42)], 12, color=brass, axis=(1, 0, 0))
    b.beam("green", (0, -0.8, 0), (0, -0.35, 0), 0.3, color=iron)
    # The cage: a rim, wires bent back to the motor, and the swirl in front.
    b.lathe("brass", (0.42, 0, 0), [(r - 0.05, -0.06), (r + 0.03, 0.0), (r - 0.05, 0.06)], 28, color=brass, axis=(1, 0, 0))
    for k in range(14):
        t = 2 * math.pi * k / 14
        c, s = math.cos(t), math.sin(t)
        b.beam("brass", (0.4, r * c, r * s), (0.02, 0.8 * r * c, 0.8 * r * s), 0.035, color=brass)
        b.beam("brass", (0.02, 0.8 * r * c, 0.8 * r * s), (-0.12, 0.4 * c, 0.4 * s), 0.035, color=brass)
    ring = [(math.cos(2 * math.pi * k / 20), math.sin(2 * math.pi * k / 20)) for k in range(21)]
    for (c0, s0), (c1, s1) in zip(ring, ring[1:]):
        points = [(0.62, 0, 0), (0.44, r * c0, r * s0), (0.44, r * c1, r * s1)]
        b.triangle("fan_cage", points, [(0.5, 0.5), (0.5 + 0.485 * s0, 0.5 - 0.485 * c0), (0.5 + 0.485 * s1, 0.5 - 0.485 * c1)], [(255, 250, 235)] * 3, (0, 0))
    b.part("yard_fan_blades", origin=(0, 0, 0), copies=heads, scale=YARD_FAN_SIZE)
    b.lathe("brass", (0.1, 0, 0), [(0.2, 0), (0.2, 0.2), (0.1, 0.3), (0.0, 0.32)], 10, color=brass, axis=(1, 0, 0))
    for k in range(4):
        t = math.pi / 2 * k

        def at(radius, angle, x):
            return (0.22 + x, radius * math.cos(t + angle), radius * math.sin(t + angle))
        # Broad, round old blades, twisted so that they catch the light as they go around.
        for (r0, a0, a1, w0), (r1, a2, a3, w1), shade in (((0.18, -0.35, 0.35, 0.06), (0.62, -0.36, 0.42, 0.13), 0.86), ((0.62, -0.36, 0.42, 0.13), (1.06, -0.3, 0.42, 0.12), 1.0),
                                                          ((1.06, -0.3, 0.42, 0.12), (1.29, -0.1, 0.28, 0.06), 1.1)):
            corners = [at(r0, a0, -w0), at(r0, a1, w0), at(r1, a3, w1), at(r1, a2, -w1)]
            b.quad("brass", *corners, color=tuple(v * shade for v in brass), both_sides=True)
    b.part("gust", origin=(0, 0, 0), copies=[(0, -60, 0, 1.0, 0.0)] * GUSTS)
    for a, c in (((0, 0.17), (0, 0.17)), ((0.17, 0), (0.17, 0))):
        b.quad("gust", (-1.6, -a[0], -a[1]), (1.6, -c[0], -c[1]), (1.6, c[0], c[1]), (-1.6, a[0], a[1]), lit=False, alpha=190, wrap=(0, 0), both_sides=True)


# The bleachers in front of the board

def bleacher_parts():
    return [(RIGHT_SIDE, 21), (LEFT_SIDE, 22)]


# Behind the outfield wall is an open trench, then a second wall as high as the first and parallel to it. The fans sit behind that.
TRENCH, TRENCH_FLOOR = 2.0, WALL_TOP - 1.3
BLEACHER_LOW, BLEACHER_RISE, BLEACHER_RUN = WALL_TOP - 0.25, 0.95, 1.55


def topiary(b, x, y, z, size):
    """Box clipped into a mushroom."""
    b.lathe("cream", (x, y, z), [(0.62 * size, 0), (0.72 * size, 0.12 * size)], 8, color=(226, 214, 190))
    b.lathe("hedge", (x, y + 0.1 * size, z), [(0.42 * size, 0), (0.34 * size, 0.7 * size), (0.42 * size, 1.2 * size)], 8, (2, 1), (230, 240, 220))
    b.lathe("hedge", (x, y + 1.1 * size, z), [(0.3 * size, 0.04 * size), (1.12 * size, 0.0), (1.3 * size, 0.3 * size), (1.16 * size, 0.78 * size), (0.72 * size, 1.16 * size), (0.0, 1.32 * size)], 12, (5, 1.4), (255, 262, 240))


SETBACK = TRENCH + 0.3  # of the first row
LOW_ROWS = 2  # in the corners the second wall is where these would be


def build_bleachers(b):
    b.part("bleachers")
    for (path, seed), front in zip(bleacher_parts(), (RIGHT_FRONT, LEFT_FRONT)):
        length = LineString(front).length
        well = math.dist(*(front[:2] if path is RIGHT_SIDE else front[-2:])) / length
        ways = [well + (1 - well) * t for t in (0, 0.2, 0.4, 0.6, 0.8)] if path is RIGHT_SIDE else [(1 - well) * t for t in (0.2, 0.4, 0.6, 0.8, 1)]
        low_rows(b, front, ways, seed + 10)
        low = BLEACHER_LOW + BLEACHER_RISE * LOW_ROWS
        setback = SETBACK + BLEACHER_RUN * LOW_ROWS
        top, y = stand(b, front, BLEACHER_ROWS - LOW_ROWS, low, BLEACHER_RISE, BLEACHER_RUN, setback, 2.3, seed, aisles=ways, empty_top=99)
        b.strip("bricks", top, y, y + 1.1, 4.0, uv_v=(0, 0.28))
        b.band("limestone", offset(top, -0.1), offset(top, 0.5), y + 1.1, y + 1.1, 4)
        b.strip("rail", offset(top, 0.2), y + 1.1, y + 2.1, 2.0, wrap=(1, 0), both_sides=True, lit=False)
        b.strip("bricks", offset(top, 0.5)[::-1], 0, y + 1.1, 4.0, uv_v=(0, (y + 1.1) / 4))
        for k, way in ((0, 1), (-1, -1)):  # their ends, which climb with the rows
            by_pole = (k == 0) == (path is RIGHT_SIDE)
            p, q = second_wall()[k] if by_pole else offset(path, TRENCH)[k], offset(top, 0.5)[k]
            start = get_top(path[k])
            b.strip("bricks", (q, p) if way > 0 else (p, q), 0, (y + 1.1, start) if way > 0 else (start, y + 1.1), 4.0, uv_v=(0, 1.5), both_sides=True)
            b.beam("limestone", (p[0], start, p[1]), (q[0], y + 1.1, q[1]), 0.4, 0.2)
    build_second_wall(b)
    build_middle(b)


def second_wall():
    """From pole to pole, always as far behind the first wall."""
    edge = LineString(FIELD.buffer(TRENCH, 6).exterior.coords)
    first, last = (Point(offset(WALL_PATH, TRENCH)[k]) for k in (0, -1))
    ring = Polygon(edge).exterior if shapely.LinearRing(edge).is_ccw else shapely.LinearRing(list(edge.coords)[::-1])
    a, c = ring.project(first), ring.project(last)
    around = LineString([*ring.coords, *list(ring.coords)[1:]])
    return list(shapely.ops.substring(around, a, c if c > a else c + ring.length).simplify(0.03).coords)


def trench_area():
    return Polygon([(0, 0), *second_wall()]).buffer(0).difference(FIELD.buffer(CAP - 0.05))


def low_rows(b, front, aisles, seed):
    """The rows that the second wall cuts off where it turns."""
    rng = random.Random(seed)
    seats = FIELD.buffer(TRENCH + 0.2, 6)

    def left(path, more=0.0):
        rest = LineString(path).difference(seats.buffer(more) if more else seats)
        return [list(part.coords) for part in getattr(rest, "geoms", [rest]) if part.length > 0.3]
    for row in range(LOW_ROWS):
        y, d = BLEACHER_LOW + BLEACHER_RISE * row, SETBACK + BLEACHER_RUN * row
        level = 0.86 + 0.02 * row
        for part in left(offset(front, d)):
            b.strip("seat", part, y - BLEACHER_RISE, y, 2.4, color=(int(255 * level),) * 3, dark=(0.6, 0.95))
        floor = Polygon([*offset(front, d - (0 if row else 0.3)), *offset(front, d + BLEACHER_RUN)[::-1]]).difference(seats)
        b.ground([(floor, "green", 4.0, (int(255 * level),) * 3, y)], shapely.Polygon())
        for piece in split_at_aisles(offset(front, d + BLEACHER_RUN * (0.55 if row else 0.3)), aisles, 0.9):
            for part in left(piece, 0.1):
                add_fans(b, part, y - 0.05, 2.3, int(252 * level), rng, empty_top=99)
    low, high = BLEACHER_LOW - BLEACHER_RISE + 0.1, BLEACHER_LOW + BLEACHER_RISE * (LOW_ROWS - 1) + 0.1
    for way in aisles:
        a, c = (split_at_aisles(offset(front, SETBACK + d), (way,), 0.75) for d in (0, BLEACHER_RUN * LOW_ROWS))
        p, q, r, t = a[0][-1], a[1][0], c[1][0], c[0][-1]
        if not seats.intersects(LineString([p, q])):
            b.quad("limestone", (p[0], low, p[1]), (q[0], low, q[1]), (r[0], high, r[1]), (t[0], high, t[1]), (0, 0, 0.9, LOW_ROWS), (205,) * 3, normal=(0, 1, 0), lit=False)


def build_second_wall(b):
    line = second_wall()
    b.ground([(trench_area(), "limestone", 4.0, (150, 146, 142), TRENCH_FLOOR)], shapely.Polygon())
    behind = offset(WALL_PATH, CAP)[::-1]
    for p, q in zip(behind, behind[1:]):
        b.strip("bricks", (p, q), TRENCH_FLOOR, (get_top(p), get_top(q)), 4.0, uv_v=(0, 0.25), color=(170,) * 3)
    front, back, u = offset(line, -0.1), offset(line, 0.3), 0.0
    for k, (p, q) in enumerate(zip(line, line[1:])):
        t0, t1 = get_top(p), get_top(q)
        b.strip("bricks", (p, q), TRENCH_FLOOR, (t0 - 0.02, t1 - 0.02), 4.0, uv_v=(0, (t0 - TRENCH_FLOOR) / 4), dark=(0.7, 1.05), start=u)
        b.strip("molding", front[k : k + 2], (t0 - 0.26, t1 - 0.26), (t0, t1), 0.9, uv_v=(0, 0.8), start=u)
        a, c, d, e = front[k], front[k + 1], back[k + 1], back[k]
        u2 = u + math.dist(p, q) / 4
        b.quad("limestone", (a[0], t0, a[1]), (c[0], t1, c[1]), (d[0], t1, d[1]), (e[0], t0, e[1]), (u, 0, u2, 0.1), normal=(0, 1, 0))
        b.strip("bricks", (back[k + 1], back[k]), BLEACHER_LOW - 0.1, (t1, t0), 4.0, uv_v=(0, 0.2))
        u = u2
    for k in (0, -1):  # the ends of the trench, at the poles
        b.strip("bricks", (WALL_PATH[k], line[k]) if k else (line[k], WALL_PATH[k]), TRENCH_FLOOR, CORNER_TOP, 4.0, uv_v=(0, 0.5), both_sides=True)


# In the middle a bank of clipped hedges climbs between the bleachers, as dark behind the pitcher as Wrigley's. Above it the
# upper bleachers go on to the board.

HEDGE_TIERS = 6
HEDGE_LOW, HEDGE_RISE, HEDGE_DEEP = WALL_TOP + 0.4, 1.0, 13.6
UPPER_LOW, UPPER_BLEACHERS = HEDGE_LOW + HEDGE_RISE * (HEDGE_TIERS - 1) + 1.1, 6


def middle_path(d):
    """In front of the board, so far behind the wall. It ends right at the bleachers on both sides."""
    return [offset(RIGHT_SIDE, d)[-1]] + offset(MIDDLE, d)[1:-1] + [offset(LEFT_SIDE, d)[0]]


def build_middle(b):
    b.part("hedges", shadow=True)
    depths = np.linspace(TRENCH + 0.3, HEDGE_DEEP, HEDGE_TIERS + 1)
    y = WALL_TOP - 0.1
    for k, (d0, d1) in enumerate(zip(depths, depths[1:])):
        top = HEDGE_LOW + HEDGE_RISE * k
        b.strip("hedge", middle_path(d0), y, top, 3.0, uv_v=(0, (top - y) / 3), dark=(0.62, 1.0))
        b.band("hedge", middle_path(d0), middle_path(d1), top, top, 3.0, (250, 255, 235))
        y = top
    for tier, spots in ((1, (0.1, 0.3, 0.5, 0.7, 0.9)), (3, (0.2, 0.4, 0.6, 0.8))):
        line = LineString(middle_path((depths[tier] + depths[tier + 1]) / 2 - 0.1))
        for t in spots:
            p = line.interpolate(t, normalized=True)
            topiary(b, p.x, HEDGE_LOW + HEDGE_RISE * tier - 0.05, p.y, 0.95)

    b.part("bleachers_top")
    path = middle_path(HEDGE_DEEP)
    b.strip("bricks", path, y, UPPER_LOW, 4.0, uv_v=(0, 0.28))
    b.strip("molding", offset(path, -0.08), UPPER_LOW - 0.3, UPPER_LOW, 0.9, uv_v=(0, 0.8))
    b.band("limestone", offset(path, -0.1), offset(path, 0.5), UPPER_LOW, UPPER_LOW, 4)
    top, y = stand(b, path, UPPER_BLEACHERS, UPPER_LOW + 0.3, BLEACHER_RISE, BLEACHER_RUN, 0.4, 2.3, 23, aisles=(0.25, 0.5, 0.75), empty_top=99)
    back = offset(top, 0.5)
    b.strip("bricks", top, y, y + 1.1, 4.0, uv_v=(0, 0.28))
    b.band("limestone", offset(top, -0.1), back, y + 1.1, y + 1.1, 4)
    b.strip("rail", offset(top, 0.2), y + 1.1, y + 2.1, 2.0, wrap=(1, 0), both_sides=True, lit=False)
    b.strip("bricks", back[::-1], 0, y + 1.1, 4.0, uv_v=(0, (y + 1.1) / 4))
    for k, way in ((0, 1), (-1, -1)):
        p, q = path[k], back[k]
        ends = (y + 1.1, UPPER_LOW + 0.3)
        b.strip("bricks", (q, p) if way > 0 else (p, q), 0, ends if way > 0 else ends[::-1], 4.0, uv_v=(0, 3.2), both_sides=True)
        b.beam("limestone", (p[0], ends[1], p[1]), (q[0], ends[0], q[1]), 0.4, 0.2)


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

BOARD = np.array(((MIDDLE[0][0] + MIDDLE[-1][0]) / 2, 129.0))
BOARD_WIDTH, BOARD_LOW = 31.0, 20.0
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
    # The Toad who changes the slates stands on the lower edge. The game takes him to the right one and hides him after that.
    x0, _, z0 = at(0, 0, 0.32)
    b.part("keeper", origin=(0, 0, 0), copies=[(x0, low, z0, 1.0, 0.0)])
    b.quad("fans", (-0.9, 0, 0), (0.9, 0, 0), (0.9, 3.6, 0), (-0.9, 3.6, 0), (0.5, 0.6, 0.625, 0.8), lit=False, wrap=(0, 0), normal=(0, 0, -1), both_sides=True)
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


CORNERS = [(LEFT_POLE, out_of(*LEFT_SIDE[-2:]), out_of(*FOUL[:2])), (RIGHT_POLE, out_of(*FOUL[-2:]), out_of(*RIGHT_SIDE[:2]))]


def corner_arc(corner, radius, steps=4):
    """An arc around a pole, in the order of the stands' paths."""
    (x, z), a0, a1 = corner
    a1 = a0 + (a1 - a0) % 360
    return [(x + radius * math.cos(t), z + radius * math.sin(t)) for t in np.radians(np.linspace(a0, a1, steps + 1))]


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
    ring = [[(r * math.sin(t), r * math.cos(t)) for t in np.radians(np.linspace(58, -58, 25))] for r in (134.0, 141.0)]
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
    behind = offset(WALL_PATH, 0.7)
    for p, q, d, e in zip(WALL_PATH, WALL_PATH[1:], behind, behind[1:]):
        t0, t1 = get_top(p), get_top(q)
        c.quad((p[0], 0, p[1]), (q[0], 0, q[1]), (q[0], t1, q[1]), (p[0], t0, p[1]), WALL, (-(q[1] - p[1]), 0, q[0] - p[0]))
        c.quad((p[0], t0, p[1]), (q[0], t1, q[1]), (e[0], t1, e[1]), (d[0], t0, d[1]), STRUCTURE, up)
    slope(offset(BASKET_PATH, -BASKET_WIDTH), BASKET_PATH, BASKET_HIGH, BASKET_LOW, STRUCTURE)
    # The big fans fill what is between them and the wall, so that no ball gets behind one, and it rolls off their tops.
    for way, inward, spot, _ in yard_fans():
        along = np.array((inward[1], -inward[0]))  # to the right for someone who looks out of the wall
        front = [spot + inward * 0.6 + along * s for s in (1.55, -1.55)]
        back = [WALL_LINE.interpolate(way + s) for s in (-3.3, 3.3)]
        back = sorted((np.array((q.x, q.y)) - inward * 0.05 for q in back), key=lambda q: -float(np.dot(q, along)))
        for (p, q) in ((back[0], front[0]), (front[0], front[1]), (front[1], back[1])):
            out = (p + q) / 2 - (back[0] + back[1]) / 2
            t0, t1 = (3.5 if any(e is f_ for f_ in front) else get_top(e) + 1.0 for e in (p, q))
            c.quad((p[0], 0, p[1]), (q[0], 0, q[1]), (q[0], t1, q[1]), (p[0], t0, p[1]), UNCLIMBABLE, (out[0], 0, out[1]))
        t = [get_top(e) + 1.0 for e in back]
        c.quad((front[0][0], 3.5, front[0][1]), (front[1][0], 3.5, front[1][1]), (back[1][0], t[1], back[1][1]), (back[0][0], t[0], back[0][1]), UNCLIMBABLE, up)
    for path in (RIGHT_FRONT, LEFT_FRONT):
        # Beside the poles its front end lies under the field, behind the wall.
        last, back = BLEACHER_LOW + BLEACHER_RISE * (BLEACHER_ROWS - 1), offset(path, SETBACK + BLEACHER_RUN * BLEACHER_ROWS)
        middle = SETBACK + BLEACHER_RUN * LOW_ROWS
        main = path[1:] if path is RIGHT_FRONT else path[:-1]
        slope(offset(main, TRENCH), offset(main, middle), WALL_TOP, BLEACHER_LOW + BLEACHER_RISE * LOW_ROWS, STRUCTURE)
        slope(offset(path, middle), back, BLEACHER_LOW + BLEACHER_RISE * LOW_ROWS, last, STRUCTURE)
        wall(back, last, last + 2.1, STRUCTURE)
    slope(middle_path(TRENCH), middle_path(HEDGE_DEEP), WALL_TOP, UPPER_LOW, STRUCTURE)
    ground(trench_area(), STRUCTURE, TRENCH_FLOOR)
    line = second_wall()
    for p, q in zip(line, line[1:]):
        c.quad((p[0], TRENCH_FLOOR, p[1]), (q[0], TRENCH_FLOOR, q[1]), (q[0], get_top(q), q[1]), (p[0], get_top(p), p[1]), STRUCTURE, (-(q[1] - p[1]), 0, q[0] - p[0]))
    for front, deep in ((RIGHT_FRONT[:2], WELLS_DEEP[0]), (LEFT_FRONT[-2:], WELLS_DEEP[1])):
        slope(offset(front, deep + TRENCH), offset(front, SETBACK + BLEACHER_RUN * LOW_ROWS), CORNER_TOP, BLEACHER_LOW + BLEACHER_RISE * LOW_ROWS, STRUCTURE)
    path = middle_path(HEDGE_DEEP)
    slope(path, offset(path, 9.7), UPPER_LOW, UPPER_LOW + BLEACHER_RISE * (UPPER_BLEACHERS - 1) + 0.3, STRUCTURE)
    f = -BOARD / np.linalg.norm(BOARD)
    side = np.array((-f[1], f[0])) * (BOARD_WIDTH / 2 + 1.2)
    ends = [tuple(BOARD + side), tuple(BOARD - side)]
    wall(ends if ends[0][0] > ends[1][0] else ends[::-1], WALL_TOP, BOARD_TOP + 0.7, STRUCTURE)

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


FORMATS = {name: (CI8, False) for name in ("scoreboard", "crowd0", "crowd1", "crowd2", "fans", "grass_edge", "chalk", "plate", "rail", "wire", "awning", "clock", "pennant", "marquee", "board_head", "headphones", "fan_cage", "gust")}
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
    build_yard_fans(b)
    build_bleachers(b)
    build_headphones(b)
    build_scoreboard(b)
    build_stands(b)
    build_corners(b)
    build_dugouts(b)
    build_houses(b)
    lay_ground(b.parts)
    images = textures(game)
    images["headphones"] = headphones_fan(game.art)
    for name, amounts in SOFT.items():
        images[name] = soften(images[name], *amounts)
    return b, {name: (img, *FORMATS.get(name, (CMPR, name in MIPMAPS))) for name, img in images.items()}


if __name__ == "__main__":
    # The tables of src/game/mods/ballyard.c.
    print("static const VecXZ wallCorners[] = {")
    corners = [f"{{ {x:.2f}f, {z:.2f}f }}" for x, z in WALL_PATH]
    for k in range(0, len(corners), 6):
        print("    " + ", ".join(corners[k : k + 6]) + ",")
    print("};")
    print("static const u8 ivyPlaces[] = { " + ", ".join(str(int(has_ivy(k))) for k in range(len(ivy_places()))) + " };")
    print("static const YardFan yardFans[YARD_FAN_COUNT] = {")
    for _, _, (x, z), (dx, dz) in yard_fans():
        print(f"    {{ {x:.2f}f, {z:.2f}f, {math.degrees(math.atan2(-dz, dx)):.1f}f }},")
    print("};")
    f = -BOARD / np.linalg.norm(BOARD)
    print("fan:", headphones_place(), "foul wall:", FOUL[0], FOUL[1])
    print("board:", BOARD, "right:", (-f[1], f[0]), "width, low, strip:", BOARD_WIDTH, BOARD_LOW, STRIP)
