"""Luigi's Mansion: Coors Field's walls at 85% of their distance, in the garden of the haunted house at night. The front of the
mansion is the tall wall in right field, and the scoreboard is a gravestone in the wood."""

import math
import os
import random

import numpy as np
import shapely
from PIL import Image, ImageDraw
from scipy.ndimage import binary_erosion, label
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

import haunted_furniture
import paper_fans
from mansion_textures import DIGIT_HEIGHT, LCD, LCD_DARK, SCOREBOARD, SLATE, SLATE_ROWS, SLATES, own_textures, pixel_text
from mesh import Builder, offset, resample
from pinthouse import soften
from stadium_file import CI8, CMPR, DIRT, FOUL as FOUL_SIDE, FOUL_LINE, GRASS, STRUCTURE, UNCLIMBABLE, WALL, Collision

FT = 0.3048 * 0.85  # one foot of the real park


def feet(x, z):
    return (x * FT, z * FT)


# The outfield wall of Coors Field, from the right field pole to the left field pole, with the real feet of each point from home.
# Right field is one straight wall: 350 at the pole, 358, 375 in right center, 424 in the corner. Center field is straight too,
# with 415 in its middle.
RIGHT_POLE = feet(247.5, 247.5)      # 350
RIGHT_CENTER = feet(160.0, 339.0)    # 375, where the out-of-town scoreboard ends and the bullpens begin
CENTER_RIGHT = feet(86.9, 415.0)     # 424
CENTER_LEFT = feet(-64.6, 415.0)     # 420
LEFT_CENTER = feet(-146.0, 361.6)    # 390
CORNER_END = feet(-216.0, 280.1)     # where the pavilion begins, and with it the low wall
LEFT_POLE = feet(-245.4, 245.4)      # 347
MANSION = [RIGHT_POLE, RIGHT_CENTER]
BULLPENS = [RIGHT_CENTER, CENTER_RIGHT]
GARDEN = [RIGHT_CENTER, CENTER_RIGHT, CENTER_LEFT, LEFT_CENTER]
LEFT = [LEFT_CENTER, CORNER_END, LEFT_POLE]
WALL_PATH = MANSION + GARDEN[1:] + LEFT[1:]
# The heights are the real ones since 2016: 16 feet 6 inches from the right field pole to the corner at 424, which in front of the
# bullpens is a wall of 7 feet 9 inches with a fence on it, 8 feet in center and left, and 13 feet in the left field corner.
HOUSE_TOP = 16.5 * 0.3048
PAD_TOP = 7.75 * 0.3048
WALL_TOP = 8 * 0.3048
CORNER_TOP = 13 * 0.3048
FOUL_TOP = 1.5

# The foul side of the field from the left field pole around home plate to the right field pole.
FOUL_LEFT = [LEFT_POLE, (-55.0, 43.0), (-37.0, 15.0), (-29.0, -5.0), (-19.0, -17.0), (-7.0, -22.0)]
FOUL = FOUL_LEFT + [(-x, z) for x, z in reversed(FOUL_LEFT[1:])] + [RIGHT_POLE]
FIELD = Polygon(FOUL + WALL_PATH[1:-1])

BASE = 19.4  # x and z of first base
BASES = [(0.0, 0.0), (BASE - 0.35, BASE), (0.0, 2 * BASE), (-BASE + 0.35, BASE)]
MOUND_RADIUS = 2.75
MOUND = [(MOUND_RADIUS, 0.0), (2.0, 0.15), (1.3, 0.22), (0.0, 0.22)]  # radius and height, as in the original parks
HOME_RADIUS, CORNER_RADIUS, GAP = 4.0, 3.4, 1.3
SINK = 0.02  # how far the field is drawn under the floor that players stand on, so that no foot goes through it

MOONLIGHT = (0.86, 0.95, 1.0)  # on the crowd
PALE = (255, 255, 250)
LOWER_ROWS, UPPER_ROWS, BLEACHER_ROWS = 6, 5, 7
HIDDEN = 60.0  # how far under its place a model waits that the game brings up


def frame(a, c, share):
    """A spot on the wall: (middle, the way into the field, the direction from right to left along the wall)."""
    a, c = np.array(a), np.array(c)
    along = (c - a) / np.linalg.norm(c - a)
    return a + (c - a) * share, np.array((-along[1], along[0])), along


def at_wall(spot, side, front, y):
    """side: along the wall, from right to left. front: into the field."""
    m, out, along = spot
    p = m + along * side + out * front
    return (p[0], y, p[1])


def flat_at(spot, side, front):
    x, _, z = at_wall(spot, side, front, 0)
    return (x, z)


# The crowd: paper cutouts of the official drawings from Paper Mario. The Boos laugh, then hide their faces.

paper_fans.FANS.update({
    "boo": ("PMCS_Boo_1.png", "PMCS_Boo_2.png", 64, 50),
    "dry_bones": ("DrybonesPMSS.png", None, 64, 55),
})
WIDE_FANS = ("boo", "dry_bones", "boo_dark")
NARROW_FANS = ("goomba", "shy_guy", "blue_toad", "green_toad")
SMALL = 3  # the narrow ones are 3 to 6
FAN_SHEET = (256, 320)
CROWD_ROWS = [
    [(0, 0), (64, 1), (128, 2), (192, SMALL), (224, SMALL + 1)],
    [(0, 0), (64, 1), (128, 2), (192, SMALL + 2), (224, SMALL + 3)],
    [(0, 0), (64, 1), (128, 2), (192, SMALL + 1), (224, SMALL)],
]
CROWD_PLACES = 4
FAN_SPACING = 0.66  # of their height


def violet(img):
    """A Boo in the glow of the ghosts."""
    a = np.asarray(img).astype(float)
    gray = (a[..., :3].max(-1) - a[..., :3].min(-1) < 26)[..., None]
    a[..., :3] = np.where(gray, a[..., :3] * (0.72, 0.74, 1.0), a[..., :3])
    return Image.fromarray(a.clip(0, 255).astype(np.uint8))


def crowd_textures(game):
    """Four pictures of each fan, which the game puts together into moving rows (src/game/mods/park_show.c)."""
    fans = {name: paper_fans.paper_fan(game.art, name) for name in ("boo", "dry_bones", *NARROW_FANS)}
    fans["boo_dark"] = [violet(v) for v in fans["boo"][::-1]]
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


def add_fans(b, path, y, size, bright, rng, spacing=FAN_SPACING, empty=None, only=None, empty_top=3.2):
    """A row of fans, each a picture of its own that the game turns toward the camera. only: the places they can have.
    empty: where nobody sits, in the rows below empty_top."""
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
            if empty is not None and y < empty_top and empty.covers(Point(x, z)):
                continue
            place = rng.choice(only or [k for k in (0, 0, 1, 2, 3, 3) if k == 3 or k != before])
            before = place
            u0, u1 = (place + 0.01) / CROWD_PLACES, (place + 0.99) / CROWD_PLACES
            if rng.random() < 0.5:
                u0, u1 = u1, u0
            b.quad(f"crowd{rng.randrange(3)}", (x - size / 2, y, z), (x + size / 2, y, z), (x + size / 2, y + size, z), (x - size / 2, y + size, z),
                   (u0, 0, u1, 1), tuple(int(bright * v) for v in MOONLIGHT), (0.8, 1.0), lit=False, wrap=(0, 0), normal=(0, 0, -1))
    b.current = before_part


def split_at_aisles(path, spots, half):
    """The parts of a path between its aisles. spots: how far along they are, from 0 to 1."""
    lengths = [math.dist(p, q) for p, q in zip(path, path[1:])]
    total, out, piece = sum(lengths), [], [path[0]]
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
    return out + [piece]


def stand(b, path, rows, low, rise, run, setback, size, seed, dark=1.0, aisles=(), empty=None, purple_row=None, empty_top=3.2):
    """Rows of benches with a crowd, and stairs between them. Returns the path and height of the top row's back."""
    rng = random.Random(seed)
    y, d = low, setback
    for row in range(rows):
        front, back = offset(path, d), offset(path, d + run)
        level = dark * (0.86 + 0.14 * row / max(1, rows - 1))
        tint, tex = tuple(int(v * level) for v in PALE), "purple" if row == purple_row else "seat"
        b.strip(tex, front, y - rise, y, 4.0, color=tint, dark=(0.6, 0.95))
        b.band(tex, front, back, y, y, 4.0, tint)
        for piece in split_at_aisles(offset(path, d + run * 0.55), aisles, 0.9):
            add_fans(b, piece, y - 0.05, size, int(252 * level), rng, empty=empty, only=(0,) if row == purple_row else None, empty_top=empty_top)
        y += rise
        d += run
    for s in aisles:
        a = split_at_aisles(offset(path, setback), (s,), 0.75)
        c = split_at_aisles(offset(path, d), (s,), 0.75)
        p, q, r, t = a[0][-1], a[1][0], c[1][0], c[0][-1]
        b.quad("bone", (p[0], low - rise + 0.1, p[1]), (q[0], low - rise + 0.1, q[1]), (r[0], y - rise + 0.1, r[1]), (t[0], y - rise + 0.1, t[1]),
               (0, 0, 0.9, rows * 1.0), tuple(int(v * dark) for v in (150, 158, 160)), normal=(0, 1, 0), lit=False)
    return offset(path, d), y - rise


def textures(game):
    out = own_textures()
    out.update(crowd_textures(game))
    out["haunted_screen"] = haunted_screen(game.art)
    out["crest"] = grass_crest(game.art)
    for name, (stadium, number) in {"grass": ("mario_stadium", 12), "plate": ("mario_stadium", 21), "base": ("mario_stadium", 22), "chalk": ("mario_stadium", 20)}.items():
        out[name] = game(stadium, number)
    return out


CREST = 256


def luigi_shape(folder):
    """Luigi's silhouette with the Poltergust raised, white on black."""
    art = Image.open(os.path.join(folder, "LMDM_Luigi_and_King_Boo_Silhouette.png")).convert("RGBA").getchannel("A")
    art.paste(0, (0, 0, 1500, 1250))  # King Boo's fingers
    art = art.crop((1105, 1110, 1995, 2162))  # without King Boo and the line of the floor
    art = art.crop(art.point(lambda v: 255 * (v > 128)).getbbox())
    # The few small holes in it look like dirt.
    holes, count = label(np.asarray(art) <= 128)
    sizes = np.bincount(holes.ravel(), minlength=count + 1)
    small = (holes > 0) & (sizes[holes] < 400)
    return Image.fromarray(np.where(small, 255, np.asarray(art)).astype(np.uint8))


def grass_crest(folder):
    """The field paint in center field: Luigi in one coat of white."""
    paint = luigi_shape(folder)
    border = 24
    sheet = Image.new("L", (paint.width + 2 * border, paint.height + 2 * border))
    sheet.paste(paint, (border, border))
    a = np.asarray(sheet.resize((CREST, CREST), Image.LANCZOS)).astype(float)
    blades = np.random.default_rng(5).random((CREST, CREST))
    blades = 0.5 * blades + 0.5 * np.roll(blades, 1, 0)
    green = np.array((74, 122, 72))
    rgb = np.array((226, 234, 222)) * (0.8 + 0.2 * blades)[..., None] * 0.84 + green * 0.16
    seen = a > 105 + 45 * blades
    rgb[~seen] = green
    return Image.fromarray(np.dstack([rgb, seen * 255.0]).clip(0, 255).astype(np.uint8))


# The field

SOFT = {"grass": (0.42, 0.6, 1.0), "grass_edge": (0.42, 0.7, 0.98), "dirt": (0.7, 0.7, 1.0), "base_stone": (0.8, 0.85, 1.0)}
GRASS_COLOR = (138, 194, 172)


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
    return dirt, turf, FIELD.difference(FIELD.buffer(-3.8, join_style=2))


CREST_Z, CREST_WIDTH, CREST_LENGTH = 73.0, 25.0, 35.0


def build_field(b):
    b.part("field", shadow=True)
    infield, turf, track = field_areas()
    lawn = FIELD.difference(track).difference(infield).difference(turf)
    stripes = []
    for k in range(-4, 5, 2):
        a, c = math.radians(11 * k - 5.5), math.radians(11 * k + 5.5)
        stripes.append((Polygon([(0, 0), (160 * math.sin(a), 160 * math.cos(a)), (160 * math.sin(c), 160 * math.cos(c))]).intersection(lawn).buffer(0), 0.88))
    b.ground([(infield, "dirt", 7.0, PALE, 0), (turf, "grass", 5.0, tuple(v * 0.92 for v in GRASS_COLOR), 0),
              (track, "dirt", 7.0, (222, 226, 236), 0), (lawn, "grass", 5.0, GRASS_COLOR, 0)], shapely.Polygon(), stripes)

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
    for (x, z), r in ((base, CORNER_RADIUS) for base in BASES[1:]):  # around home plate is only clay
        c = tuple(np.array((236, 240, 244)) * light)
        for k in range(4):
            t = [math.pi * (0.25 + 0.5 * (k + j)) for j in (0, 1)]
            corners = [(x, z)] + [(x + r * math.sqrt(2) * math.cos(v), z + r * math.sqrt(2) * math.sin(v)) for v in t]
            uv = [(0.5, 0.5)] + [(0.5 + 0.5 * math.sqrt(2) * math.cos(v), 0.5 + 0.5 * math.sqrt(2) * math.sin(v)) for v in t]
            b.triangle("base_stone", [(px, 0.02, pz) for px, pz in corners], uv, (c, c, c), (0, 0), (0, 1, 0))

    b.part("field_crest", shadow=True)
    x, z0, z1 = CREST_WIDTH / 2, CREST_Z - CREST_LENGTH / 2, CREST_Z + CREST_LENGTH / 2
    b.quad("crest", (-x, 0.035, z0), (x, 0.035, z0), (x, 0.035, z1), (-x, 0.035, z1), wrap=(0, 0), normal=(0, 1, 0), color=(226, 230, 232))

    b.part("field_lines", shadow=True)
    y, chalk = 0.03, (255, 255, 255)

    def line(x0, z0, x1, z1, width):
        length = math.hypot(x1 - x0, z1 - z0)
        nx, nz = -(z1 - z0) / length * width / 2, (x1 - x0) / length * width / 2
        b.quad("chalk", (x0 - nx, y, z0 - nz), (x1 - nx, y, z1 - nz), (x1 + nx, y, z1 + nz), (x0 + nx, y, z0 + nz), (0, 0.1, length / 2, 0.9), chalk, wrap=(1, 0), normal=(0, 1, 0))
    for s in (1, -1):
        pole = RIGHT_POLE if s > 0 else LEFT_POLE
        # The foul line is a braid of roots. It only looks like one: the ball rolls on as over chalk.
        start, end = np.array((s * 1.55, 1.55)), np.array(pole)
        length = math.dist(start, end)
        side = np.array((-(end - start)[1], (end - start)[0])) / length * 0.5
        near, far = start - side, start + side
        p = [(near[0], y, near[1]), (end[0] - side[0], y, end[1] - side[1]), (end[0] + side[0], y, end[1] + side[1]), (far[0], y, far[1])]
        b.quad("root_line", *p, (0, 0, round(length / 4), 1), (262, 262, 262), wrap=(1, 0), normal=(0, 1, 0))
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
    b.lathe("dirt", (0, 0, 18.4), MOUND, 18, (6, 0.4))
    b.box("base", (0, 0.21, 18.4), (0.7, 0.05, 0.2), tile=1)
    for x, z in ((BASE - 0.35, BASE), (0, 2 * BASE), (-BASE + 0.35, BASE)):
        b.box("base", (x, 0, z), (0.55, 0.14, 0.55), math.pi / 4, tile=0.55)


# The mansion

HOUSE = frame(RIGHT_POLE, RIGHT_CENTER, 0.5)
HALF = math.dist(RIGHT_POLE, RIGHT_CENTER) / 2
UPPER_BACK = 2.4  # how far the upper floors stand behind the wall
FLOOR = HOUSE_TOP + 0.9  # above the carved band
EAVES, RIDGE = 13.4, 21.5
RIDGE_BACK = 12.5
DORMERS = (-HALF * 0.62, 0.0, HALF * 0.62)
TOWER = (78.5, 71.0)
FRONT_YAW = math.atan2(HOUSE[1][0], HOUSE[1][1])


def eave_line():
    """The front edge of the roof from its right end to its left one, which rises over the three dormers: (side, y)."""
    out = [(-HALF - 2.6, EAVES - 1.5), (-HALF - 0.2, EAVES - 0.7)]
    for s in DORMERS:
        out += [(s - 3.5, EAVES), (s - 2.3, EAVES + 1.6), (s - 1.5, EAVES + 4.4), (s - 0.9, EAVES + 5.0), (s + 0.9, EAVES + 5.0), (s + 1.5, EAVES + 4.4), (s + 2.3, EAVES + 1.6), (s + 3.5, EAVES)]
    return out + [(HALF + 0.2, EAVES - 0.7), (HALF + 2.6, EAVES - 1.5)]


def lower_windows():
    return [s * way for way in (-1, 1) for s in (HALF * v for v in (0.31, 0.49, 0.67, 0.85))]


def upper_windows():
    return [s * way for way in (-1, 1) for s in (HALF * v for v in (0.28, 0.46, 0.64, 0.82))]


def picture_at(b, tex, spot, side, front, y, wide, tall, mirrored=False, color=PALE, lit=False):
    u = (1, 0, 0, 1) if mirrored else (0, 0, 1, 1)
    b.quad(tex, at_wall(spot, -side + wide / 2, front, y), at_wall(spot, -side - wide / 2, front, y), at_wall(spot, -side - wide / 2, front, y + tall), at_wall(spot, -side + wide / 2, front, y + tall),
           u, color, lit=lit, wrap=(0, 0), normal=(spot[1][0], 0, spot[1][1]))


def build_mansion(b):
    b.part("mansion", shadow=True)
    n = np.array((HOUSE[1][0], 0, HOUSE[1][1]))
    front = (flat_at(HOUSE, -HALF, 0), flat_at(HOUSE, HALF, 0))
    b.strip("siding", front, 0, HOUSE_TOP, 6.0, uv_v=(0, HOUSE_TOP / 6), dark=(0.8, 1.05))
    b.strip("bone", (flat_at(HOUSE, -HALF, 0.05), flat_at(HOUSE, HALF, 0.05)), 0, 0.5, 2.5, uv_v=(0, 0.3), dark=(0.7, 1))
    # The carved band is the top of the wall. What is behind it is a balcony.
    b.strip("trim", (flat_at(HOUSE, -HALF, 0.06), flat_at(HOUSE, HALF, 0.06)), HOUSE_TOP - 1.0, HOUSE_TOP, 4.0, color=(275, 275, 265))
    b.band("bone", [flat_at(HOUSE, -HALF, 0.06), flat_at(HOUSE, HALF, 0.06)], [flat_at(HOUSE, -HALF, -UPPER_BACK), flat_at(HOUSE, HALF, -UPPER_BACK)], HOUSE_TOP, HOUSE_TOP, 3.0)
    # The upper floors lean back a little, as if the house was drawn by somebody who shook.
    w = HALF - 0.4
    b.strip("siding", (flat_at(HOUSE, -w, -UPPER_BACK), flat_at(HOUSE, w, -UPPER_BACK)), HOUSE_TOP, EAVES, 6.0, uv_v=(0, (EAVES - HOUSE_TOP) / 6), lean=0.4, dark=(0.95, 1.1))
    b.strip("trim", (flat_at(HOUSE, -w, -UPPER_BACK - 0.2), flat_at(HOUSE, w, -UPPER_BACK - 0.2)), EAVES - 2.6, EAVES - 1.2, 5.6, color=(265, 265, 255))
    for side in lower_windows():
        picture_at(b, "window", HOUSE, side, 0.08, 1.25, 1.75, 2.35, side < 0, (225, 235, 235))
    for side in upper_windows():
        picture_at(b, "window", HOUSE, side, -UPPER_BACK + 0.02, HOUSE_TOP + 1.35, 2.15, 2.9, side < 0, (235, 245, 245))
    for side in (-2.35, 2.35):
        picture_at(b, "eye", HOUSE, side, -UPPER_BACK + 0.05, HOUSE_TOP + 1.2, 2.7, 3.5, side < 0, (310, 300, 280))
    # The front door, under a porch roof on two carved posts.
    picture_at(b, "door", HOUSE, 0, 0.1, 0.0, 3.6, 3.7, color=(235, 235, 235))
    for s in (-2.25, 2.25):
        x, _, z = at_wall(HOUSE, s, 0.15, 0)
        b.lathe("pillar", (x, 0, z), [(0.62, 0), (0.42, 0.7), (0.3, 1.8), (0.42, 3.0), (0.62, 3.6)], 8, (2, 1.2), (270, 275, 265))
    porch = [(-3.1, 3.55), (-1.6, 3.95), (0, 4.2), (1.6, 3.95), (3.1, 3.55)]
    for (s0, y0), (s1, y1) in zip(porch, porch[1:]):
        b.quad("bone", at_wall(HOUSE, s0, 0.75, y0), at_wall(HOUSE, s1, 0.75, y1), at_wall(HOUSE, s1, 0.75, y1 + 0.42), at_wall(HOUSE, s0, 0.75, y0 + 0.42), (0, 0, 0.7, 0.3), (285, 285, 275), normal=n)
        b.quad("shingles", at_wall(HOUSE, s0, 0.75, y0 + 0.42), at_wall(HOUSE, s1, 0.75, y1 + 0.42), at_wall(HOUSE, s1, 0, y1 + 0.75), at_wall(HOUSE, s0, 0, y0 + 0.75), (0, 0, 0.5, 0.3), PALE, normal=(0, 1, 0))
        b.quad("bone", at_wall(HOUSE, s0, 0.75, y0), at_wall(HOUSE, s1, 0.75, y1), at_wall(HOUSE, s1, 0, y1), at_wall(HOUSE, s0, 0, y0), (0, 0, 0.7, 0.3), (110, 120, 120), normal=(0, -1, 0))
    # Thick carved trunks at both ends.
    for s in (-1, 1):
        x, _, z = at_wall(HOUSE, s * (HALF + 0.5), -1.6, 0)
        b.lathe("pillar", (x, 0, z), [(2.3, 0), (2.0, 0.7), (1.45, 2.4), (1.15, 4.6), (1.4, 5.6), (1.0, 7.0), (0.95, 9.0), (1.3, 10.3), (1.0, 11.2), (1.7, EAVES - 0.6)], 9, (3, 4), (265, 272, 258))

    # The roof: from the wave along its front edge up to the ridge.
    line, out = eave_line(), 1.0  # how far it stands out before the upper floors
    edge = -UPPER_BACK + out
    ridge_half = HALF * 0.6

    def ridge(side):
        return at_wall(HOUSE, side / (HALF + 2.6) * ridge_half, -RIDGE_BACK, RIDGE)
    u = 0.0
    for (s0, y0), (s1, y1) in zip(line, line[1:]):
        a, c, d, e = at_wall(HOUSE, s0, edge, y0), at_wall(HOUSE, s1, edge, y1), ridge(s1), ridge(s0)
        length = math.hypot(s1 - s0, y1 - y0)
        way = np.cross(np.subtract(c, a), np.subtract(e, a))
        way = way / np.linalg.norm(way) * (1 if way[1] > 0 or (abs(way[1]) < 1e-6 and np.dot(way, n) > 0) else -1)
        # In two steps, so that it bends like the one on the box.
        m0, m1 = [np.array(p) * 0.5 + np.array(q) * 0.5 - (0, 1.0, 0) for p, q in ((a, e), (c, d))]
        for p, q, r, t, v0, v1 in ((a, c, m1, m0, 1.0, 2.0), (m0, m1, d, e, 0.0, 1.0)):
            b.quad("shingles", p, q, r, t, (u / 6, v0, (u + length) / 6, v1), (250, 255, 250), (0.9, 1.05), normal=way)
        # Its pale edge, and what is under it.
        up = np.array((0, 0.62, 0))
        b.quad("bone", at_wall(HOUSE, s0, edge + 0.06, y0 - 0.3), at_wall(HOUSE, s1, edge + 0.06, y1 - 0.3), np.add(at_wall(HOUSE, s1, edge + 0.06, y1 - 0.3), up), np.add(at_wall(HOUSE, s0, edge + 0.06, y0 - 0.3), up),
               (u / 2.5, 0, (u + length) / 2.5, 0.25), (330, 335, 315), normal=n)
        b.quad("siding", at_wall(HOUSE, s0, edge, y0 - 0.3), at_wall(HOUSE, s1, edge, y1 - 0.3), at_wall(HOUSE, s1, edge - 1.4, y1 - 0.3), at_wall(HOUSE, s0, edge - 1.4, y0 - 0.3), (0, 0, 0.4, 0.3), (120, 130, 140), normal=-way)
        u += length
    # The wall inside the waves, with a dormer window in each.
    for s in DORMERS:
        shape = [(s + dx, EAVES + dy) for dx, dy in ((-3.5, -1.3), (3.5, -1.3), (3.5, 0), (2.3, 1.6), (1.5, 4.4), (0.9, 5.0), (-0.9, 5.0), (-1.5, 4.4), (-2.3, 1.6), (-3.5, 0))]
        c = tuple(np.array((235, 240, 240)) * b.light(n))
        for t in shapely.constrained_delaunay_triangles(Polygon(shape)).geoms:
            pts = list(t.exterior.coords)[:3]
            b.triangle("siding", [at_wall(HOUSE, x, -UPPER_BACK - 0.35, y) for x, y in pts], [(x / 6, -y / 6) for x, y in pts], (c, c, c), normal=n)
        picture_at(b, "dormer", HOUSE, -s, -UPPER_BACK + 0.1, EAVES - 1.0, 4.3, 5.4, color=(235, 245, 240))
    # The sides and the back.
    back = -2 * RIDGE_BACK + UPPER_BACK
    ends = [at_wall(HOUSE, s * (HALF + 2.6), edge, EAVES - 1.5) for s in (-1, 1)] + [at_wall(HOUSE, s * (HALF + 2.6), back, EAVES - 1.5) for s in (-1, 1)]
    tops = [at_wall(HOUSE, s * ridge_half, -RIDGE_BACK, RIDGE) for s in (-1, 1)]
    for k, s in ((0, -1), (1, 1)):
        way = np.array((HOUSE[2][0], 0, HOUSE[2][1])) * s + (0, 0.7, 0)
        c = tuple(np.array((235, 245, 240)) * b.light(way / np.linalg.norm(way)))
        middle = np.array(tops[k]) * 0.5 + (np.array(ends[k]) + ends[k + 2]) * 0.25 - (0, 1.0, 0)
        bend = np.array(tops[k]) * 0.5 + np.array(ends[k]) * 0.5 - (0, 1.0, 0)  # where the roof of the front bends too
        for tri in ((ends[k], ends[k + 2], middle), (ends[k + 2], tops[k], middle), (tops[k], bend, middle), (bend, ends[k], middle)):
            b.triangle("shingles", tri, [(np.dot(p, (HOUSE[1][0], 0, HOUSE[1][1])) / 6, -p[1] / 6) for p in map(np.array, tri)], (c, c, c), normal=way)
        path = (flat_at(HOUSE, s * w, -UPPER_BACK), flat_at(HOUSE, s * w, back + 1))
        b.strip("siding", path if s > 0 else path[::-1], 0, EAVES - 1.2, 6.0, uv_v=(0, (EAVES - 1.2) / 6), dark=(0.7, 0.95))
    b.quad("shingles", ends[2], ends[3], tops[1], tops[0], (0, 0, 6, 3), normal=-n + (0, 0.5, 0))
    b.strip("siding", (flat_at(HOUSE, w, back + 1), flat_at(HOUSE, -w, back + 1)), 0, EAVES - 1.2, 6.0, uv_v=(0, 2))

    # The little tower on top and two chimneys.
    x, _, z = at_wall(HOUSE, 0, -RIDGE_BACK, 0)
    b.box("siding", (x, RIDGE - 0.8, z), (4.0, 3.4, 4.0), FRONT_YAW, tile=5)
    picture_at(b, "window_lit", HOUSE, 0, -RIDGE_BACK + 2.05, RIDGE + 0.2, 1.7, 2.1, color=(300, 290, 270))
    b.lathe("bone", (x, RIDGE + 2.3, z), [(4.0, -0.1), (4.0, 0.35)], 4, (6, 0.2), (300, 305, 290), arc=turned_square(), lit=True)
    b.lathe("shingles", (x, RIDGE + 2.6, z), [(4.0, 0.0), (2.5, 1.0), (1.3, 2.9), (0.55, 5.0), (0.03, 7.4)], 4, (6, 2), PALE, arc=turned_square())
    for s in (-1, 1):
        x, _, z = at_wall(HOUSE, s * ridge_half * 0.82, -RIDGE_BACK, 0)
        b.box("stones", (x, RIDGE - 1.0, z), (2.4, 3.0, 2.0), FRONT_YAW + 0.12 * s, tile=4)
        b.box("bone", (x, RIDGE + 2.0, z), (3.0, 0.55, 2.6), FRONT_YAW + 0.12 * s, tile=2)

    # A round tower at its right end, over the walkway.
    x, z = TOWER
    b.lathe("stones", (x, 0, z), [(5.2, 0), (4.9, 7.0)], 12, (8, 3), (235, 245, 245))
    b.lathe("bone", (x, 7.0, z), [(4.9, 0), (5.4, 0.1), (5.4, 0.6), (4.7, 0.8)], 12, (12, 0.4), (300, 305, 290))
    b.lathe("siding", (x, 7.6, z), [(4.6, 0), (4.4, 6.6), (5.0, 9.0)], 12, (5, 1.5), (255, 262, 262))
    b.lathe("trim", (x, 14.2, z), [(4.6, 0), (5.1, 2.4)], 12, (6, 1), (285, 290, 275))
    b.lathe("shingles", (x, 16.4, z), [(6.4, 0), (4.4, 2.2), (2.6, 5.4), (1.2, 9.0), (0.03, 13.5)], 12, (6, 4), PALE)
    b.lathe("bone", (x, 16.1, z), [(4.8, 0.1), (6.45, 0), (6.45, 0.45)], 12, (14, 0.3), (310, 315, 298))
    for k, name in ((-1, "window_lit"), (0, "window"), (1, "window_lit")):
        t = math.atan2(-x, 40 - z) + k * math.radians(60)
        f = (math.sin(t), math.cos(t))
        b.card(name, (x + 4.62 * f[0], 9.0, z + 4.62 * f[1]), 2.5, 3.6, f, color=(300, 290, 270) if name == "window_lit" else (235, 245, 245))

    # Each window of the front can light up: the game takes these from under the ground.
    b.part("light", origin=(0, 0, 0), copies=[tuple(np.subtract(at_wall(HOUSE, -s, -UPPER_BACK + 0.07, HOUSE_TOP + 1.35), (0, HIDDEN, 0))) for s in sorted(upper_windows())])
    f = np.array((HOUSE[1][0], 0, HOUSE[1][1]))
    r = np.array((-f[2], 0, f[0]))
    b.quad("window_lit", -r * 1.08, r * 1.08, r * 1.08 + (0, 2.9, 0), -r * 1.08 + (0, 2.9, 0), color=(300, 290, 270), lit=False, wrap=(0, 0), normal=f, both_sides=True)
    # Where a home run breaks through the boards.
    b.part("hole", origin=(0, 0, 0), copies=[(0, -HIDDEN, 0)])
    b.quad("hole", -r * 1.7 - (0, 1.7, 0), r * 1.7 - (0, 1.7, 0), r * 1.7 + (0, 1.7, 0), -r * 1.7 + (0, 1.7, 0), color=(255, 255, 255), lit=False, wrap=(0, 0), normal=f, both_sides=True)


def turned_square():
    """The angles of a lathe with four sides that makes it stand like the house."""
    start = -math.degrees(FRONT_YAW) + 45
    return (start, start + 360)


# The garden

def tube(b, tex, points, radii, sides=5, color=PALE, tile=2.0):
    """A crooked branch through the points."""
    rings = []
    for i, p in enumerate(points):
        d = np.subtract(points[min(i + 1, len(points) - 1)], points[max(i - 1, 0)])
        d = d / np.linalg.norm(d)
        e1 = np.cross(d, (0.3, 0.1, 1.0))
        e1 /= np.linalg.norm(e1)
        e2 = np.cross(d, e1)
        rings.append([(np.array(p) + (e1 * math.cos(t) + e2 * math.sin(t)) * radii[i], e1 * math.cos(t) + e2 * math.sin(t)) for t in np.linspace(0, 2 * math.pi, sides + 1)])
    v = 0.0
    for i, (low, high) in enumerate(zip(rings, rings[1:])):
        v2 = v + math.dist(points[i], points[i + 1]) / tile
        for k in range(sides):
            q = [low[k], low[k + 1], high[k + 1], high[k]]
            uv = [(2 * k / sides, v), (2 * (k + 1) / sides, v), (2 * (k + 1) / sides, v2), (2 * k / sides, v2)]
            shades = [tuple(np.array(color) * b.light(n)) for _, n in q]
            for tri in ((0, 1, 2), (0, 2, 3)):
                if radii[i + 1] > 0 or tri == (0, 1, 2):
                    b.triangle(tex, [q[j][0] for j in tri], [uv[j] for j in tri], [shades[j] for j in tri], normal=q[tri[0]][1] + q[tri[1]][1] + q[tri[2]][1])
        v = v2


def dead_tree(b, x, y, z, height, seed, color=PALE):
    """A bare tree that reaches for whoever walks by."""
    rng = random.Random(seed)
    lean = rng.uniform(0, 2 * math.pi)
    points, at, way = [], np.array((x, y - 0.3, z), float), np.array((0, 1.0, 0))
    for k in range(6):
        points.append(tuple(at))
        way = way + np.array((math.cos(lean + k * 1.3), 0, math.sin(lean + k * 1.3))) * 0.42
        way = way * (1, 0, 1) * 0.8 + (0, 1.0, 0)
        at = at + way / np.linalg.norm(way) * height / 6
    points.append(tuple(at))
    radii = [height * v for v in (0.12, 0.066, 0.055, 0.046, 0.034, 0.02, 0.0)]
    tube(b, "bark", points, radii, 6, color, height / 4)
    for k in (2, 3, 3, 4):
        t = rng.uniform(0, 2 * math.pi)
        base = np.array(points[k])
        out = np.array((math.cos(t), rng.uniform(0.25, 0.6), math.sin(t)))
        length = height * rng.uniform(0.3, 0.46)
        branch = [base, base + out * length * 0.45, base + out * length * 0.75 + (0, length * 0.12, 0), base + out * length * 0.92 + (0, length * 0.42, 0)]
        tube(b, "bark", branch, [height * v for v in (0.034, 0.024, 0.014, 0.0)], 4, color, height / 4)


def wood_tree(b, x, z, height, seed, thick=0.07):
    """A black tree of the haunted wood: a thick twisted trunk on claws of roots, and arms that reach forward."""
    rng = random.Random(seed)
    y = garden_height(LineString(GARDEN).distance(Point(x, z))) if -40 < x < 45 and z > 85 else 0.0
    color = (236, 240, 290)
    home = np.array((-x, 0, -z)) / math.hypot(x, z)
    side = np.array((-home[2], 0, home[0]))
    lean, turn = rng.uniform(-0.1, 0.1), rng.uniform(0, 6)
    spine = [np.array((x, y - 0.4, z)) + side * height * (lean * t * t + 0.035 * math.sin(5 * t + turn) * min(1, 3 * t)) + (0, height * t, 0) for t in (0, 0.07, 0.24, 0.42, 0.6, 0.78, 1.0)]
    radii = [height * thick * v for v in (1.5, 1.0, 0.86, 0.8, 0.6, 0.34, 0.0)]
    tube(b, "bark", spine, radii, 7, color, 4)
    for k in range(4):
        t = 2 * math.pi * k / 4 + rng.uniform(-0.4, 0.4)
        out = np.array((math.cos(t), 0, math.sin(t))) * height * thick
        tube(b, "bark", [spine[1] + (0, height * 0.03, 0) + out * 0.5, spine[1] + out * 1.6, spine[0] + out * 2.7], [height * thick * v for v in (0.5, 0.36, 0.0)], 4, color, 4)
    for k, way in ((3, -1), (3, 1), (4, -1), (4, 1), (5, rng.choice((-1, 1)))):
        out = side * way * rng.uniform(0.8, 1.0) + home * rng.uniform(-0.5, 0.6)
        length = height * rng.uniform(0.26, 0.4) * (1.1 if k == 3 else 0.9)
        rise = rng.uniform(0.0, 0.5)
        at = [spine[k], spine[k] + out * length * 0.45 + (0, length * rise * 0.5, 0), spine[k] + out * length * 0.72 + (0, length * (rise + 0.25), 0), spine[k] + out * length * 0.98 + (0, length * (rise + 0.1), 0)]
        w = radii[k] * 0.62
        tube(b, "bark", at, [w, w * 0.7, w * 0.42, 0.0], 5, color, 4)
        for up in (0.55, -0.1):  # claws
            tube(b, "bark", [at[2], at[2] + out * length * 0.16 + (0, length * up * 0.6, 0), at[2] + out * length * 0.22 + (0, length * up, 0)], [w * 0.4, w * 0.24, 0.0], 4, color, 4)


def torch(b, x, y, z, height=3.0):
    """A stone post with an iron bowl. The fire on it is a model of its own."""
    b.lathe("pillar", (x, y, z), [(0.55, 0), (0.3, 0.5), (0.22, height * 0.55), (0.34, height * 0.8), (0.24, height - 0.4)], 7, (2, 2), (250, 260, 250))
    b.lathe("iron", (x, y + height - 0.4, z), [(0.1, 0), (0.75, 0.35), (0.85, 0.6)], 8, color=(230, 240, 240), cap="iron")
    FLAMES.append((x, y + height + 0.1, z, 1.5))


FLAMES = []


def grave(b, x, y, z, size, yaw, tilt=0.0):
    """A gravestone with a round top."""
    c, s = math.cos(yaw), math.sin(yaw)

    def at(px, py, pz):
        px += py * tilt
        return (x + (px * c + pz * s) * size, y + py * size, z + (-px * s + pz * c) * size)
    outline = [(-0.6, 0), (0.6, 0), (0.62, 1.0)] + [(0.62 * math.cos(t), 1.0 + 0.45 * math.sin(t)) for t in np.linspace(0, math.pi, 6)[1:]]
    n = np.array((-s, 0, -c))
    color = tuple(np.array((265, 270, 258)) * b.light(n))
    for t in shapely.constrained_delaunay_triangles(Polygon(outline)).geoms:
        pts = list(t.exterior.coords)[:3]
        b.triangle("tomb", [at(px, py, -0.18) for px, py in pts], [((px + 0.66) / 1.32, 1 - py / 1.5) for px, py in pts], (color,) * 3, (0, 0), normal=n)
    for (x0, y0), (x1, y1) in zip(outline[1:], outline[2:] + outline[:1]):
        b.quad("tombstone", at(x0, y0, -0.18), at(x1, y1, -0.18), at(x1, y1, 0.22), at(x0, y0, 0.22), (0, 0, 0.5, 0.5), (235, 240, 230), normal=np.subtract(at((x0 + x1) / 2, (y0 + y1) / 2, 0), at(0, 0.7, 0)))
    b.box("tombstone", (x, y - 0.2, z), (1.6 * size, 0.42 * size, 0.85 * size), yaw, tile=2, color=(220, 226, 216))


HILL = [(0.7, WALL_TOP - 0.1), (8.0, 3.0), (17.0, 4.0), (36.0, 5.5)]  # how far behind the wall in center field, and how high


def garden_height(d):
    return float(np.interp(d, [p[0] for p in HILL], [p[1] for p in HILL]))


FOUNTAIN = (13.0, 116.5)
FOUNTAIN_TOP = 3.7


def build_garden(b):
    """The haunted wood right behind the wall in center field, with a path into it, some graves and the fountain."""
    b.part("garden")
    for (d0, y0), (d1, y1) in zip(HILL, HILL[1:]):
        b.band("grass", offset(GARDEN, d0), offset(GARDEN, d1), y0, y1, 6.0, (92, 134, 140))
    end = offset(GARDEN, HILL[-1][0])
    b.strip("stones", end[::-1], 0, HILL[-1][1], 6)
    for i in (0, -1):
        for (d0, y0), (d1, y1) in zip(HILL, HILL[1:]):
            p, q = offset(GARDEN, d0)[i], offset(GARDEN, d1)[i]
            b.strip("stones", (q, p) if i == 0 else (p, q), 0, (y1, y0) if i == 0 else (y0, y1), 6, both_sides=True)
    # A crooked path of pale stone slabs up the hill.
    rng = random.Random(8)
    previous = None
    for k in range(9):
        z = 109.4 + k * 1.75
        x = -7.0 + 3.0 * math.sin(k * 0.55)
        d = z - 107.0
        y = garden_height(d)
        b.box("tombstone", (x, y - 0.3, z), (3.6, 0.5, 1.5), 0.25 * math.cos(k * 0.55) + rng.uniform(-0.06, 0.06), tile=3, color=(246, 250, 240))
    for x in (-11.6, -1.6):
        torch(b, x, WALL_TOP - 0.1, 109.8, 3.2)

    # The fountain: three bowls, and water that runs from one to the next.
    fx, fz = FOUNTAIN
    y = FOUNTAIN_TOP
    b.lathe("stones", (fx, y - 1.6, fz), [(5.6, 0), (5.6, 2.3), (5.0, 2.4), (4.9, 1.9)], 14, (8, 1), (270, 280, 280))
    b.disc("water", (fx, y + 0.45, fz), 5.0, sides=14, color=(300, 300, 300), lit=False)
    b.lathe("pillar", (fx, y + 0.3, fz), [(1.3, 0), (0.7, 1.0), (0.9, 2.4), (0.5, 2.8)], 8, (3, 1), (260, 268, 258))
    b.lathe("tombstone", (fx, y + 2.6, fz), [(0.5, 0), (2.9, 0.7), (3.0, 1.0), (2.7, 1.0)], 12, (6, 1), (280, 285, 275))
    b.disc("water", (fx, y + 3.5, fz), 2.75, sides=12, color=(310, 310, 310), lit=False)
    b.lathe("pillar", (fx, y + 3.4, fz), [(0.6, 0), (0.36, 0.6), (0.4, 1.4)], 7, (2, 1), (260, 268, 258))
    b.lathe("tombstone", (fx, y + 4.7, fz), [(0.3, 0), (1.5, 0.45), (1.55, 0.7), (1.35, 0.7)], 10, (4, 1), (280, 285, 275))
    b.disc("water", (fx, y + 5.35, fz), 1.4, sides=10, color=(310, 310, 310), lit=False)
    for k in range(6):
        t = math.pi * k / 3
        for r0, y0, r1, y1, wide in ((2.95, 3.55, 3.5, 0.45, 0.55), (1.5, 5.3, 1.9, 3.5, 0.35)):
            c, s = math.cos(t), math.sin(t)
            b.quad("falls", (fx + r1 * c + s * wide, y + y1, fz + r1 * s - c * wide), (fx + r1 * c - s * wide, y + y1, fz + r1 * s + c * wide), (fx + r0 * c - s * wide, y + y0, fz + r0 * s + c * wide), (fx + r0 * c + s * wide, y + y0, fz + r0 * s - c * wide),
                   (0, 0, 0.5, 1), (300, 300, 300), lit=False, both_sides=True)

    # It shoots up after a home run.
    b.part("jet", origin=(0, 0, 0), copies=[(fx, y + 5.0 - HIDDEN, fz)])
    for t in (0, math.pi / 2):
        c, s = math.cos(t), math.sin(t)
        b.quad("falls", (-0.7 * c, 0, -0.7 * s), (0.7 * c, 0, 0.7 * s), (0.45 * c, 9, 0.45 * s), (-0.45 * c, 9, -0.45 * s), (0, 0, 0.5, 2), (310, 310, 310), lit=False, both_sides=True)
        for way in (-1, 1):
            b.quad("falls", (way * 2.8 * c, 3.5, way * 2.8 * s), (way * 2.2 * c, 3.0, way * 2.2 * s), (way * 0.2 * c, 8.2, way * 0.2 * s), (way * 0.3 * c, 9.4, way * 0.3 * s), (0, 0, 0.4, 1), (310, 310, 310), lit=False, both_sides=True)
    b.current = next(p for p in b.parts if p.name == "garden")

    # Graves between the trees.
    for x, z, size, turn, tilt in ((-17.5, 109.6, 1.25, 0.12, 0.1), (-25.5, 107.6, 1.1, 0.2, -0.12), (-30.5, 104.6, 1.2, 0.3, 0.1), (-35.5, 98.6, 1.1, 0.5, -0.06),
                                   (4.0, 109.6, 1.1, -0.05, 0.1), (24.5, 109.0, 1.2, -0.25, 0.1), (33.6, 101.5, 1.15, -0.4, -0.1)):
        d = LineString(GARDEN).distance(Point(x, z))
        grave(b, x, garden_height(d), z, 1.45 * size, turn, tilt)

    b.part("wood")
    for x, z, height, seed in WOOD:
        wood_tree(b, x, z, height, seed)


def build_far_wood(b):
    """Around the whole park the same wood as a picture, twice, so that it has no end and no gap shows what lies behind it."""
    b.part("far_wood")
    for reach, tall, start, color in ((0.0, 21.0, 0.3, (225, 228, 240)), (14.0, 30.0, 0.0, (255, 255, 255))):
        path = [((94.0 + reach) * math.sin(t), 38.0 + (94.0 + reach) * math.cos(t)) for t in np.radians(np.linspace(128, -128, 21))]
        b.strip("forest", path, -0.3, tall, tall * 2.0, uv_v=(0.01, 0.995), color=color, start=start, lit=False, wrap=(1, 0))


# x, z, height and seed. Those in front of the scoreboard, further left, are low.
WOOD = [(-15.0, 113.0, 17.0, 1), (-0.5, 112.6, 18.5, 2), (-22.5, 111.5, 13.0, 3), (6.2, 111.0, 13.5, 4),
        (20.0, 112.0, 17.5, 5), (27.5, 108.0, 14.5, 6), (33.0, 106.5, 18.0, 7), (39.0, 98.5, 13.0, 8),
        (-19.5, 119.0, 20.0, 9), (-10.5, 121.0, 19.0, 10), (3.0, 121.0, 21.0, 11), (13.5, 124.0, 20.0, 12), (25.0, 118.5, 21.0, 13), (40.0, 108.5, 20.0, 14),
        (-29.5, 107.0, 10.0, 15), (-36.5, 102.0, 9.0, 16), (-28.0, 121.0, 18.0, 17),
        (-68.0, 98.0, 16.0, 18), (-79.0, 87.0, 18.0, 19), (-86.0, 72.0, 16.0, 20), (-84.0, 52.0, 17.0, 21),
        (90.0, 84.0, 18.0, 22), (92.0, 64.0, 16.0, 23), (84.0, 48.0, 17.0, 24), (72.0, 98.0, 19.0, 25)]


def back_of_stand(b, top, y, high=2.0):
    """A low wall of boards with spikes on it behind the last row."""
    b.strip("siding", top, y, y + high, 4.0, uv_v=(0, high / 4))
    b.band("bone", top, offset(top, 0.5), y + high, y + high, 3)
    b.strip("fence", offset(top, 0.25), y + high, y + high + 1.5, 1.5, wrap=(1, 0), both_sides=True, lit=False, color=(210, 220, 230))
    b.strip("siding", offset(top, 0.5)[::-1], 0, y + high, 6.0, uv_v=(0, 3))


# The walls and the stands

def build_walls(b):
    b.part("walls", shadow=True)
    corner = [LEFT_POLE, CORNER_END][::-1]
    low = GARDEN[1:] + [CORNER_END]
    for path, top in ((BULLPENS, PAD_TOP), (low, WALL_TOP), (corner, CORNER_TOP)):
        b.strip("stones", path, 0, top, 4.0, uv_v=(0, top / 2), dark=(0.8, 1.02), color=(225, 238, 238))
        b.strip("bone", offset(path, -0.12), top - 0.34, top, 2.5, uv_v=(0, 0.25), color=(300, 305, 290))
        b.band("bone", offset(path, -0.12), offset(path, 0.7), top, top, 3.0, (250, 255, 245))
    # The tall fence in front of the bullpens: spikes between posts of carved wood.
    rail = offset(BULLPENS, 0.25)
    b.strip("fence", rail, PAD_TOP, HOUSE_TOP, 2.0, wrap=(1, 0), both_sides=True, lit=False, color=(250, 255, 262))
    posts = resample(rail, 5.4)
    for x, z in posts:
        b.lathe("pillar", (x, PAD_TOP, z), [(0.42, 0), (0.26, 0.4), (0.2, 1.5), (0.3, HOUSE_TOP - PAD_TOP - 0.1)], 6, (2, 1.4), (270, 275, 262))
        b.lathe("bone", (x, HOUSE_TOP - 0.1, z), [(0.42, 0), (0.42, 0.16), (0.02, 0.6)], 6, color=(270, 275, 262))
    p, q = CORNER_END, offset(corner, 0.7)[0]
    b.strip("stones", (q, p), WALL_TOP, CORNER_TOP, 4.0, both_sides=True)
    b.strip("stones", FOUL, 0, FOUL_TOP, 4.0, uv_v=(0, FOUL_TOP / 2), dark=(0.8, 1.05), color=(225, 238, 238))
    b.band("bone", offset(FOUL, -0.08), offset(FOUL, 0.5), FOUL_TOP, FOUL_TOP, 3.0, (250, 255, 245))


DUGOUTS = [((-36.4, 13.5), (-30.6, -1.0)), ((30.6, -1.0), (36.4, 13.5))]


def dugout_area():
    return unary_union([Polygon([*offset(d, -1.0), *offset(d, 2.6)[::-1]]) for d in DUGOUTS])


def build_stands(b):
    b.part("stands")
    foul = FOUL[1:-1]
    top, y = stand(b, foul, LOWER_ROWS, 2.2, 0.95, 1.5, 0.6, 2.3, 1, aisles=(0.1, 0.3, 0.5, 0.7, 0.9), empty=dugout_area())
    b.strip("siding", top, y, y + 4.6, 6.0, uv_v=(0, 0.77), dark=(0.7, 0.85))
    line = LineString(top)
    count = 14
    for k in range(count):
        # Windows look out between the two decks.
        p, q = (np.array(line.interpolate((k + 0.5) / count + d, normalized=True).coords[0]) for d in (-0.004, 0.004))
        n = np.array((-(q - p)[1], (q - p)[0])) / np.linalg.norm(q - p)
        c = (p + q) / 2 + n * 0.08
        b.card("window_lit" if k % 4 == 1 else "window", (c[0], y + 0.9, c[1]), 2.0, 2.6, n, color=(255, 246, 235) if k % 4 == 1 else (170, 185, 190))
    balcony = offset(foul, 7.6)
    deck = y + 4.4
    b.strip("trim", balcony, deck - 0.35, deck + 1.5, 7.0, color=(255, 258, 250))
    b.band("bone", balcony, offset(balcony, 0.3), deck + 1.5, deck + 1.5, 3)
    b.band("siding", balcony, offset(foul, 9.8), deck - 0.3, deck - 0.3, 5, color=(110, 120, 130), lit=False, under=True)
    top, y = stand(b, foul, UPPER_ROWS, deck + 1.0, 1.05, 1.5, 7.8, 2.3, 2, 0.94, aisles=(0.2, 0.4, 0.6, 0.8), purple_row=UPPER_ROWS - 2)
    back_of_stand(b, top, y)
    for i, facing in ((0, 1), (-1, -1)):
        front, back = foul[i], offset(top, 0.5)[i]
        for (p, q), low, high in (((front, back), 0, (2.2, 7.4)), ((balcony[i], back), 7.0, (deck + 1.5, y + 2.0))):
            b.strip("siding", (p, q) if facing < 0 else (q, p), low, high if facing < 0 else high[::-1], 6.0, both_sides=True)
        x, z = balcony[i]
        b.lathe("pillar", (x, 0, z), [(1.5, 0), (0.9, 1.5), (0.7, 5.0), (0.9, deck + 1.2), (1.2, deck + 2.2)], 8, (3, 3), (260, 268, 255))

    # The rows go on around both poles.
    for path, seed in ((FOUL[-2:], 11), (FOUL[:2], 12)):
        # A little further than the corner, where the stands bend away from each other.
        (px, pz), (qx, qz) = path if seed == 12 else path[::-1]
        more = (qx + (qx - px) * 0.13, qz + (qz - pz) * 0.13)
        stand(b, [path[0], more] if seed == 12 else [more, path[1]], 5, 2.2, 0.95, 1.5, 0.6, 2.3, seed, aisles=(0.5,))

    # The pavilion in left field. Its front rows are right behind the wall, so behind the low part of it they start lower. There
    # are two more of them, so that the back row is as high all along.
    b.part("bleachers")
    ends = []
    # Nobody sits so close to the wall between the two parts, or to the ends, that it cuts through them.
    clear = unary_union([LineString([p, offset(LEFT[:2] if p != LEFT_POLE else LEFT[1:], 16.0)[k]]).buffer(1.25 + (p == CORNER_END) * 0.3, cap_style=2)
                         for p, k in ((LEFT_CENTER, 0), (CORNER_END, 1), (LEFT_POLE, 1))])
    for (path, rows, first, rise), seed, aisles in zip(pavilion(), (3, 4), ((0.25, 0.5, 0.75), ())):
        top, y = stand(b, path, rows, first, rise, 1.6, 0.7, 2.3, seed, aisles=aisles, empty=clear, empty_top=99)
        back_of_stand(b, top, y)
        ends.append((path, first, offset(top, 0.5), y))
    (low, _, low_back, y), (corner, first, corner_back, _) = ends
    b.strip("siding", (low_back[0], low[0]), 0, (y + 2.0, WALL_TOP), 6.0, both_sides=True)
    b.strip("siding", (corner[-1], corner_back[-1]), 0, (CORNER_TOP, y + 2.0), 6.0, both_sides=True)
    # The step between the two parts: a wall of stone as thick as the one of the field, which climbs with the rows.
    way = np.subtract(corner[1], corner[0]) / math.dist(*corner)
    half = 0.3
    near, far = np.array(offset(corner, -0.02)[0]), np.array(corner_back[0])
    middle = (near + far) / 2
    heights = (CORNER_TOP, (CORNER_TOP + y + 2.0) / 2, y + 2.0)
    for (p, q), (h0, h1) in zip(((near, middle), (middle, far)), zip(heights, heights[1:])):
        for side in (-1, 1):
            e, f = tuple(p + way * side * half), tuple(q + way * side * half)
            b.strip("stones", (e, f), 0, (h0, h1), 4.0, uv_v=(0, h1 / 2), color=(225, 238, 238), both_sides=True)
        k = half + 0.12
        corners = [(v[0], h, v[1]) for v, h in ((p - way * k, h0), (q - way * k, h1), (q + way * k, h1), (p + way * k, h0))]
        b.quad("bone", *corners, (0, 0, math.dist(p, q) / 3, 0.28), (250, 255, 245), normal=(0, 1, 0), both_sides=True)
        for side in (-1, 1):
            e, f = p + way * side * k, q + way * side * k
            b.quad("bone", (e[0], h0 - 0.34, e[1]), (f[0], h1 - 0.34, f[1]), (f[0], h1, f[1]), (e[0], h0, e[1]), (0, 0, 3, 0.25), (300, 305, 290),
                   normal=(way[0] * side, 0, way[1] * side), both_sides=True)
    b.strip("stones", (tuple(near - way * half), tuple(near)), WALL_TOP, CORNER_TOP, 4.0, uv_v=(WALL_TOP / 2, CORNER_TOP / 2), color=(225, 238, 238), both_sides=True)
    e, f = near - way * k, near + way * k
    b.strip("bone", (tuple(e), tuple(f)), CORNER_TOP - 0.34, CORNER_TOP, 2.5, uv_v=(0, 0.25), color=(300, 305, 290), both_sides=True)
    b.strip("siding", (low_back[1], corner_back[0]), 0, y + 2.0, 6.0, both_sides=True)


def pavilion():
    """The seats in left field: (path, rows, height of the first, rise) behind the low wall and in the corner."""
    first, low = CORNER_TOP - 0.2, WALL_TOP - 0.2
    rise = 0.95
    last = first + rise * (BLEACHER_ROWS - 1)
    more = BLEACHER_ROWS + 2
    return [(LEFT[:2], more, low, (last - low) / (more - 1)), (LEFT[1:], BLEACHER_ROWS, first, rise)]


# Where the stands go around a foul pole: the pole, and the ways out of the field on its two sides, in degrees from x to z.
CORNERS = [(LEFT_POLE, 139.8, 202.6), (RIGHT_POLE, -23.3, 43.7)]
CORNER_INNER, CORNER_FLOOR = 1.4, 2.2 + 0.95 * 4
WALK_FRONT, WALK_BACK = 8.6, 13.4


def corner_arc(corner, radius, steps=4):
    """An arc around a pole, in the order of the stands' paths."""
    (x, z), a0, a1 = corner
    return [(x + radius * math.cos(t), z + radius * math.sin(t)) for t in np.radians(np.linspace(a0, a1, steps + 1))]


def build_corners(b):
    """The rows bend around the poles, and a walkway behind them leads from one stand to the next."""
    b.part("corners")
    for corner, seed in zip(CORNERS, (15, 16)):
        path = corner_arc(corner, CORNER_INNER)
        b.strip("bone", path, 0, 2.2, 3.0, both_sides=True)
        stand(b, path, 5, 2.2, 0.95, 1.5, 0.0, 2.3, seed)
        left = corner[0][0] < 0
        # The floor of the walkway. It goes on behind the lower rows of the foul side as far as the upper deck.
        inner, outer = corner_arc(corner, WALK_FRONT - 0.6), corner_arc(corner, WALK_BACK)
        side = FOUL[:2] if left else FOUL[-2:]
        inner = inner + [offset(side, WALK_FRONT - 0.6)[1]] if left else [offset(side, WALK_FRONT - 0.6)[0]] + inner
        outer = outer + [offset(side, WALK_BACK)[1]] if left else [offset(side, WALK_BACK)[0]] + outer
        b.band("stones", inner, outer, CORNER_FLOOR, CORNER_FLOOR, 5.0, (170, 186, 190))
        b.strip("fence", offset(inner, 0.7), CORNER_FLOOR, CORNER_FLOOR + 1.3, 1.5, wrap=(1, 0), both_sides=True, lit=False, color=(225, 235, 245))
        # The wall at its back has tall arches with a light in every other one.
        high = CORNER_FLOOR + 3.4
        b.strip("siding", outer, CORNER_FLOOR, high, 6.0, uv_v=(0, 0.6), color=(250, 255, 255))
        b.band("bone", offset(outer, -0.15), offset(outer, 0.6), high, high, 3)
        b.strip("bone", offset(outer, -0.15), high - 0.35, high, 2.5, uv_v=(0, 0.25), color=(300, 305, 290))
        b.strip("fence", offset(outer, 0.25), high, high + 1.5, 1.5, wrap=(1, 0), both_sides=True, lit=False, color=(210, 220, 230))
        b.strip("stones", offset(outer, 0.6)[::-1], 0, high, 5.0, uv_v=(0, high / 2.5), color=(200, 212, 214))
        for i, (p, q) in enumerate(zip(resample(outer, 3.6), resample(outer, 3.6)[1:])):
            n = np.array((-(q[1] - p[1]), q[0] - p[0])) / math.dist(p, q)
            c = (np.array(p) + q) / 2 + n * 0.08
            b.card("window_lit" if i % 2 else "window", (c[0], CORNER_FLOOR + 0.5, c[1]), 1.7, 2.3, n, color=(300, 290, 270) if i % 2 else (215, 225, 225))
        # Some are on their way.
        rng = random.Random(seed)
        add_fans(b, offset(inner, 2.6), CORNER_FLOOR, 2.3, 250, rng, spacing=1.5)
        for k in (1, 3):
            x, z = corner_arc(corner, WALK_FRONT + 0.4)[k]
            torch(b, x, CORNER_FLOOR, z, 2.9)


def build_dugouts(b):
    b.part("dugouts")
    for path in DUGOUTS:
        lid, front, back = offset(path, -0.75), offset(path, -0.25), offset(path, 2.4)
        b.strip("dugout", front, 0, 2.45, 4.9, lit=False, color=(235, 235, 245))
        b.strip("bone", lid, 2.3, 3.0, 2.5, uv_v=(0, 0.4), color=(280, 285, 270))
        b.band("shingles", lid, back, 3.0, 3.7, 5, color=PALE)
        b.band("siding", lid, front, 2.3, 2.3, 4, under=True)
        for i in (0, 1):
            b.strip("siding", (lid[i], back[i]) if i else (back[i], lid[i]), 0, (3.0, 3.7) if i else (3.7, 3.0), 4.0, both_sides=True)
        for p in resample(offset(path, -0.7), 5.0)[1:-1]:
            b.beam("bone", (p[0], 0, p[1]), (p[0], 2.3, p[1]), 0.2, color=(280, 285, 270))


# The scoreboard

BOARD = np.array((-47.0, 113.5))
BOARD_WIDTH, BOARD_BASE = 27.0, 14.5
BOARD_TOP, STRIP = 20.25, 8.3  # how high the screen is, and the innings in it
PANEL = BOARD_TOP - STRIP  # the picture over them
SCORE_X, SCORE_Y, SCORE_SIZE = 9.05, 11.35, (4.6, 5.0)  # the runs of the two teams in it
ROLL = math.radians(-2.5)


def build_scoreboard(b):
    """A gravestone as high as a house, held by the roots of the wood, with an old screen in it that glows."""
    b.part("scoreboard")
    f = -BOARD / np.linalg.norm(BOARD)
    right = np.array((-f[1], f[0]))  # as seen from home
    front = np.array((f[0], 0, f[1]))

    def at(x, y, back=0.0):
        x, y = x * math.cos(ROLL) - y * math.sin(ROLL), x * math.sin(ROLL) + y * math.cos(ROLL)
        p = BOARD + right * x - f * back
        return (p[0], BOARD_BASE + y, p[1])

    def way(x, y, out=0.0):
        n = np.array((right[0] * x, y, right[1] * x)) + front * out
        return n / np.linalg.norm(n)

    def picture(name, x0, y0, x1, y1, uv=(0, 0, 1, 1)):
        b.quad(name, at(x0, y0), at(x1, y0), at(x1, y1), at(x0, y1), uv, (270, 270, 270), lit=False, wrap=(0, 0), normal=front)
    half, top, low = BOARD_WIDTH / 2, BOARD_TOP, -BOARD_BASE - 0.5
    picture("scoreboard", -half, 0, half, STRIP, (0, 0, 1, SCOREBOARD[1] / (SCOREBOARD[1] + DIGIT_HEIGHT)))
    # The screen goes up into the round head of the stone, with the same edge of stone all around it.
    edge, start = 1.7, 11.35
    curve = [(math.cos(t), math.sin(t)) for t in np.linspace(0, math.pi, 15)]
    screen = [(-half, 0), (half, 0)] + [(half * x, start + (top - start) * y) for x, y in curve]
    hole = [(-half - 0.4, -0.4), (half + 0.4, -0.4)] + [((half + 0.4) * x, start + (top - start + 0.4) * y) for x, y in curve]
    wide = half + edge
    outline = [(-wide, low), (wide, low)] + [(wide * x, start + (top - start + edge) * y) for x, y in curve]
    face = [(-wide + 0.6, low), (wide - 0.6, low)] + [((wide - 0.6) * x, start + (top - start + edge - 0.6) * y) for x, y in curve]
    # The runs once more, large: the same slates of the texture as at the end of the innings.
    picture_area = Polygon([(-half, STRIP), (half, STRIP)] + screen[2:])
    for s, row in zip((-1, 1), SLATE_ROWS):
        x0, x1 = s * SCORE_X - SCORE_SIZE[0] / 2, s * SCORE_X + SCORE_SIZE[0] / 2
        y0, y1 = SCORE_Y - SCORE_SIZE[1] / 2, SCORE_Y + SCORE_SIZE[1] / 2
        u, v, all_rows = SLATES[9], row, SCOREBOARD[1] + DIGIT_HEIGHT
        picture("scoreboard", x0, y0, x1, y1, ((u + 0.5) / SCOREBOARD[0], (v + 0.5) / all_rows, (u + SLATE[0] - 0.5) / SCOREBOARD[0], (v + SLATE[1] - 0.5) / all_rows))
        picture_area = picture_area.difference(shapely.box(x0, y0, x1, y1))
    for t in shapely.constrained_delaunay_triangles(picture_area).geoms:
        pts = list(t.exterior.coords)[:3]
        b.triangle("haunted_screen", [at(x, y) for x, y in pts], [((x + half) / BOARD_WIDTH, (top - y) / PANEL) for x, y in pts], ((270, 270, 270),) * 3, (0, 0), front)

    def shade(points, n):
        light = b.light(n)
        return [tuple(np.array((250, 250, 250)) * light * (0.62 + 0.38 * min(1, max(0, (y - low) / 16)))) for _, y in points]
    front_stone = Polygon(face).difference(Polygon(hole))
    for t in shapely.constrained_delaunay_triangles(front_stone).geoms:
        pts = list(t.exterior.coords)[:3]
        b.triangle("slab", [at(x, y, -0.9) for x, y in pts], [(x / 9, -y / 9) for x, y in pts], shade(pts, front), normal=front)

    # Cracks that run in from its edge.
    for crack in ([(-2.0, -0.5), (-1.2, -3.0), (-2.4, -4.6), (-1.6, -7.0), (-2.3, -8.6)], [(9.0, -0.5), (8.2, -2.0), (9.0, -3.4), (8.4, -4.6)]):
        points, widths = [np.array(p) for p in crack], np.linspace(0.42, 0.0, len(crack))
        for (p, q), w0, w1 in zip(zip(points, points[1:]), widths, widths[1:]):
            d = np.subtract(q, p) / math.dist(p, q)
            n = np.array((-d[1], d[0])) / 2
            b.quad("slab", *(at(*v, -0.95) for v in (p - n * w0, q - n * w1, q + n * w1, p + n * w0)), (0, 0, 0.3, 0.05), (84, 80, 100), normal=front)

    def ring(inner, outer, back_in, back_out, out, sign=1):
        """The stone between two outlines with the same points."""
        u = 0.0
        for i in range(len(inner)):
            j = (i + 1) % len(inner)
            (ax, ay), (bx, by), (cx, cy), (dx, dy) = outer[i], outer[j], inner[j], inner[i]
            length = math.dist((ax, ay), (bx, by))
            if length < 0.01:
                continue
            n = way(sign * (by - ay) / length, -sign * (bx - ax) / length, out)
            c = shade(((ax, ay), (bx, by), (cx, cy), (dx, dy)), n)
            p = [at(ax, ay, back_out), at(bx, by, back_out), at(cx, cy, back_in), at(dx, dy, back_in)]
            uv = [(u / 9, 0.2), ((u + length) / 9, 0.2), ((u + length) / 9, 0), (u / 9, 0)]
            for tri in ((0, 1, 2), (0, 2, 3)):
                b.triangle("slab", [p[k] for k in tri], [uv[k] for k in tri], [c[k] for k in tri], normal=n)
            u += length
    ring(face, outline, -0.9, -0.2, 1.2)
    ring(outline, outline, -0.2, 3.2, 0.0)
    ring(screen, hole, 0.0, -0.9, 0.7, -1)
    back = [at(-wide, low, 3.2), at(wide, low, 3.2), at(wide * 0.9, start + 3, 3.2), at(-wide * 0.9, start + 3, 3.2)]
    b.quad("slab", *back, (0, 0, 3, 3), (130, 130, 140), normal=-front)
    # The steps it stands on.
    for w, h, out in ((wide + 2.6, 1.6, 2.6), (wide + 1.2, 3.2, 1.5)):
        y = low + 0.5 + h
        b.quad("slab", at(-w, low, -out), at(w, low, -out), at(w, y, -out), at(-w, y, -out), (0, 0, 4, 0.4), (190, 190, 196), normal=front)
        b.quad("slab", at(-w, y, -out), at(w, y, -out), at(w, y, 3.4), at(-w, y, 3.4), (0, 0, 4, 0.5), (235, 235, 240), normal=(0, 1, 0))
        for s in (-1, 1):
            b.quad("slab", at(s * w, low, -out), at(s * w, low, 3.4), at(s * w, y, 3.4), at(s * w, y, -out), (0, 0, 0.6, 0.4), (180, 180, 190), normal=way(s, 0))

    # The roots: up from the ground, around the sides and over the shoulders.
    def root(points, thick, color=(236, 236, 236)):
        points = [np.array(p, float) for p in points]
        smooth = []
        for i in range(len(points) - 1):
            p0, p1, p2, p3 = (points[min(max(i + k, 0), len(points) - 1)] for k in (-1, 0, 1, 2))
            for t in (0, 0.5):
                smooth.append(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
        smooth.append(points[-1])
        n = len(smooth) - 1
        tube(b, "root", [at(*p) for p in smooth], [thick * (1 - (i / n) ** 1.6) for i in range(n + 1)], 6, color, 3)
    e, g = -1.1, low
    root([(-20, g, -4), (-17.4, g + 2.4, -2.6), (-15.2, -8.0, e), (-14.2, -2.0, e), (-14.9, 3.0, e), (-14.2, 8.0, e), (-14.9, 12.0, -0.8), (-13.8, 15.6, -0.4), (-11.4, 18.2, 0.2), (-9.4, 19.4, -0.9)], 1.05)
    root([(-13, g, -5), (-12.4, g + 3.0, -2.0), (-10.0, -9.0, e), (-11.6, -5.0, e), (-8.0, -2.4, e), (-3.6, -1.4, e), (-1.0, -2.0, e)], 0.95)
    root([(-19, g, 3), (-17.0, -7.0, 2.0), (-16.4, 0.0, 1.0), (-15.4, 3.0, -1.0), (-14.4, 5.4, -1.5), (-14.6, 7.6, e)], 0.75, (206, 206, 210))
    root([(20, g, -4), (17.6, g + 2.6, -2.6), (15.0, -7.4, e), (14.4, -3.0, e), (15.0, 2.0, e), (14.2, 5.4, e), (14.7, 8.4, e), (14.2, 10.6, -0.9)], 1.05)
    root([(9, g, -5), (10.4, g + 3.0, -2.0), (12.4, -8.6, e), (9.6, -5.6, e), (6.0, -3.6, e), (4.2, -1.7, e), (7.4, -1.3, e)], 0.9)
    root([(19, g, 3), (17.0, -2.0, 2.0), (16.4, 7.0, 1.6), (15.4, 13.0, 0.8), (12.6, 18.0, 0.4), (8.8, 20.6, -0.2), (4.6, 21.6, -0.9), (2.2, 20.9, -1.1)], 0.95, (218, 218, 220))


def haunted_screen(folder):
    """What the upper part of the screen shows between the two scores: the outline of Luigi with the Poltergust, in big green pixels."""
    wide, tall = 256, 128
    across, up = wide / BOARD_WIDTH, tall / PANEL  # pixels to a meter
    shades = np.array((LCD, (24, 54, 54), (62, 146, 100), LCD_DARK))
    y, x = np.mgrid[0:tall, 0:wide]
    index = np.zeros((tall, wide), int)
    img = luigi_shape(folder)
    high = 10.4
    size = round(high * img.width / img.height * across), round(high * up)
    shape = np.zeros((tall, wide), bool)
    left, top = (wide - size[0]) // 2, round(0.95 * up)
    shape[top:top + size[1], left:left + size[0]] = np.asarray(img.resize(size, Image.BOX)) > 127
    inner = binary_erosion(shape, iterations=2)
    index[inner] = 1
    index[shape & ~inner] = 3
    lines = np.where(y % 2 == 0, 1.0, 0.9)[..., None]
    out = Image.fromarray((shades[index] * lines).astype(np.uint8)).resize((2 * wide, 2 * tall), Image.NEAREST).convert("RGBA")
    pen = ImageDraw.Draw(out)
    for s, name in zip((-1, 1), ("GUEST", "HOME")):
        x, y = wide + 2 * s * SCORE_X * across, 2 * (BOARD_TOP - SCORE_Y - SCORE_SIZE[1] / 2 - 1.3) * up
        pixel_text(pen, name, round(x) + 0.5, round(y) + 0.5, 3, (*LCD_DARK, 255))
    return out


# Around the park

def flame_shape(b, base=(0, 0, 0), size=1.0):
    x0, y0, z0 = base
    for turn in (0, math.pi / 2):
        x, z = 0.5 * size * math.cos(turn), 0.5 * size * math.sin(turn)
        b.quad("ghost_flame", (x0 - x, y0, z0 - z), (x0 + x, y0, z0 + z), (x0 + x, y0 + 1.6 * size, z0 + z), (x0 - x, y0 + 1.6 * size, z0 - z), (0.01, 0, 0.99, 1), color=(290, 290, 290), lit=False, wrap=(0, 0), both_sides=True)


def build_surroundings(b):
    b.part("ground")
    area = Point(0, 45).buffer(190, 12).difference(FIELD)
    b.ground([(area, "grass", 16.0, (84, 120, 130), -0.15)], shapely.Polygon())
    b.part("trees")
    for x, z, height, seed in ((-60, -20, 14, 38), (60, -20, 13, 39)):
        dead_tree(b, x, -0.2, z, 1.5 * height, seed, (150, 156, 190))
    # The foul poles: thin trees that wind around themselves, as pale as the roots of the foul lines.
    b.part("poles")
    for s in (-1, 1):
        x, z = (RIGHT_POLE if s > 0 else LEFT_POLE) + np.array((0.15 * s, 0.15))
        for k in range(3):
            heights = np.linspace(0, 20, 21)
            turns = [s * (2 * math.pi * (k / 3 + 2.6 * h / 20)) for h in heights]
            away = [0.27 - 0.005 * h + 0.9 * math.exp(-h * 1.1) for h in heights]
            tube(b, "root", [(x + a * math.cos(t), h - 0.1, z + a * math.sin(t)) for h, t, a in zip(heights, turns, away)], [0.3 - 0.007 * h for h in heights], 5, (262, 256, 236), 2)
            t = turns[-1] + 0.5  # a finger under the fire
            c, d = math.cos(t), math.sin(t)
            tube(b, "root", [(x + 0.1 * c, 19.7, z + 0.1 * d), (x + 0.95 * c, 20.5, z + 0.95 * d), (x + 1.05 * c, 21.4, z + 1.05 * d), (x + 0.7 * c, 22.2, z + 0.7 * d)], [0.17, 0.14, 0.09, 0.0], 4, (290, 284, 262), 2)
        for h, turn, long in ((6.4, 0.5, 1.5), (11.2, 2.4, 1.3), (15.6, 4.4, 1.2)):  # bare twigs
            c, d = math.cos(turn), math.sin(turn)
            tube(b, "root", [(x, h, z), (x + 0.6 * long * c, h + 0.35, z + 0.6 * long * d), (x + long * c, h + 1.1, z + long * d)], [0.16, 0.1, 0.0], 4, (270, 264, 244), 2)
        FLAMES.append((x, 20.4, z, 2.2))
    b.part("flame", origin=(0, 0, 0), copies=[(x, y, z, size) for x, y, z, size in FLAMES])
    flame_shape(b)


def build_sky(b):
    b.part("sky", sky=True)
    n = 20
    rings = [(330, -40, 0.0), (330, 60, 0.3), (300, 170, 0.6), (190, 260, 0.85), (0, 310, 0.99)]
    for (r0, y0, v0), (r1, y1, v1) in zip(rings, rings[1:]):
        for k in range(n):
            t0, t1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p = [(r0 * math.sin(t0), y0, r0 * math.cos(t0)), (r0 * math.sin(t1), y0, r0 * math.cos(t1)), (r1 * math.sin(t1), y1, r1 * math.cos(t1)), (r1 * math.sin(t0), y1, r1 * math.cos(t0))]
            uv = [(k * 0.25, 1 - v0), ((k + 1) * 0.25, 1 - v0), ((k + 1) * 0.25, 1 - v1), (k * 0.25, 1 - v1)]
            for tri in ((0, 1, 2), (0, 2, 3)):
                if r1 or tri == (0, 1, 2):
                    b.triangle("night", [p[i] for i in tri], [uv[i] for i in tri], ((255,) * 3,) * 3, normal=-np.mean([p[i] for i in tri], 0))
    b.part("moon", sky=True)
    b.card("moon", (-62, 78, 300), 52, 52, (0.2, -1), color=(262, 262, 262))
    b.part("forest", sky=True)
    n, r = 16, 215
    for k in range(n):
        t0, t1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        b.quad("forest", (r * math.sin(t0), -4, r * math.cos(t0)), (r * math.sin(t1), -4, r * math.cos(t1)), (r * math.sin(t1), 66, r * math.cos(t1)), (r * math.sin(t0), 66, r * math.cos(t0)),
               (k * 0.625, 0.01, (k + 1) * 0.625, 0.995), lit=False, wrap=(1, 0), both_sides=True)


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

    # The outfield wall. Over its edge is a home run, also on the mansion's balcony.
    corner = LEFT[1:]
    wall(MANSION, 0, HOUSE_TOP, WALL)
    wall(BULLPENS, 0, HOUSE_TOP, WALL)
    slope(BULLPENS, offset(BULLPENS, 0.4), HOUSE_TOP, HOUSE_TOP, STRUCTURE)
    wall(GARDEN[1:] + [CORNER_END], 0, WALL_TOP, WALL)
    wall(corner, 0, CORNER_TOP, WALL)
    slope(MANSION, offset(MANSION, UPPER_BACK), HOUSE_TOP, HOUSE_TOP, STRUCTURE)
    # Its upper floors and its roof don't stop the ball, which breaks into them (src/game/mods/luigis_mansion.c).
    for (d0, y0), (d1, y1) in zip([(0, WALL_TOP)] + HILL, HILL):
        slope(offset(GARDEN, d0), offset(GARDEN, d1), y0, y1, STRUCTURE)
    slope([LEFT_CENTER, CORNER_END], offset([LEFT_CENTER, CORNER_END], 0.7), WALL_TOP, WALL_TOP, STRUCTURE)
    slope(corner, offset(corner, 0.7), CORNER_TOP, CORNER_TOP, STRUCTURE)
    for path, rows, first, rise in pavilion():
        last, back = first + rise * (rows - 1), offset(path, 0.7 + 1.6 * rows)
        slope(offset(path, 0.7), back, first, last, STRUCTURE)
        wall(back, last, last + 4.0, STRUCTURE)
    f = -BOARD / np.linalg.norm(BOARD)
    side = np.array((-f[1], f[0])) * (BOARD_WIDTH / 2 + 2)
    ends = [tuple(BOARD - side), tuple(BOARD + side)]
    wall(ends if (ends[0][0] - ends[1][0]) > 0 else ends[::-1], 0, BOARD_BASE + STRIP + PANEL + 3, STRUCTURE)
    x, z = FOUNTAIN
    ring = [(x + 3.0 * math.sin(k * math.pi / 3), z + 3.0 * math.cos(k * math.pi / 3)) for k in range(7)]
    wall(ring, FOUNTAIN_TOP - 2, FOUNTAIN_TOP + 3.5, STRUCTURE)

    foul = STRUCTURE | FOUL_SIDE
    wall(FOUL, 0, FOUL_TOP, UNCLIMBABLE | FOUL_SIDE)
    slope(FOUL, offset(FOUL, 0.6), FOUL_TOP, FOUL_TOP, foul)
    inner = FOUL[1:-1]
    deck = 2.2 + 0.95 * (LOWER_ROWS - 1) + 4.4
    top = deck + 1.0 + 1.05 * (UPPER_ROWS - 1)
    slope(offset(inner, 0.6), offset(inner, 9.6), 2.2, 2.2 + 0.95 * (LOWER_ROWS - 1), foul)
    wall(offset(inner, 7.6), deck - 0.35, deck + 1.5, foul)
    slope(offset(inner, 7.8), offset(inner, 15.3), deck + 1.0, top, foul)
    wall(offset(inner, 15.3), 7.0, top + 4.0, foul)
    for path in (FOUL[-2:], FOUL[:2]):
        slope(offset(path, 0.6), offset(path, 8.1), 2.2, 6.0, foul)
        wall(offset(path, 8.1), 6.0, 10.0, foul)
    # The poles, a little inside the corners so that they belong to fair ground.
    for (x, z), low in ((LEFT_POLE, CORNER_TOP), (RIGHT_POLE, HOUSE_TOP)):
        r = 0.35
        square = [(x - r, z - r), (x - r, z + r), (x + r, z + r), (x + r, z - r), (x - r, z - r)]
        for (ax, az), (bx, bz) in zip(square, square[1:]):
            c.quad((ax, low, az), (bx, low, bz), (bx, 20.0, bz), (ax, 20.0, az), FOUL_LINE, ((ax + bx) / 2 - x, 0, (az + bz) / 2 - z))
    return c


# Where the furniture floats at first, in the order of haunted_furniture.PIECES. src/game/mods/luigis_mansion.c has the same places.
FURNITURE = [(27.4, 16.5, 64.4), (37.7, 15.5, 52.9), (0.0, 17.5, 82.0), (13.2, 14.5, 64.7), (-12.6, 15.0, 64.8), (-35.9, 15.8, 55.4), (-40.9, 16.4, 46.6)]


FORMATS = {name: (CI8, False) for name in ("scoreboard", "crowd0", "crowd1", "crowd2", "fans", "grass_edge", "chalk", "plate", "ghost_flame", "window", "window_lit", "eye", "fence", "haunt_eyes", "haunt_shadow", "mirror", "root_line", "hole")}
MIPMAPS = ("grass", "dirt", "siding", "shingles", "trim", "stones", "seat", "purple", "bone", "pillar", "bark", "root", "slab", "crest", "walnut", "dark_walnut", "velvet", "quilt")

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
                elif part.name in ("walls", "mansion", "stands", "dugouts", "bleachers") and abs(y) < 1e-6:
                    corners[i] = ((x, -0.06, z), uv, color)


def build(game):
    b = Builder(sun=(-0.45, 1.0, -0.75), sun_color=(0.86, 1.0, 1.08), ambient=(0.62, 0.72, 0.8))
    FLAMES.clear()
    build_sky(b)
    build_field(b)
    build_mansion(b)
    build_walls(b)
    build_garden(b)
    build_far_wood(b)
    build_stands(b)
    build_corners(b)
    build_dugouts(b)
    build_scoreboard(b)
    build_surroundings(b)
    haunted_furniture.build(b, FURNITURE)
    lay_ground(b.parts)
    images = {**textures(game), **haunted_furniture.textures()}
    for name, amounts in SOFT.items():
        images[name] = soften(images[name], *amounts)
    return b, {name: (img, *FORMATS.get(name, (CMPR, name in MIPMAPS))) for name, img in images.items()}
