"""The Pianta Pinthouse: Fenway Park's walls at 85% of their distance, as a beer hall by the sea."""

import math
import random

import numpy as np
import shapely
from PIL import Image
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

from character import Character, read_animation, turn_to
from mesh import Builder, offset, resample
from pinthouse_textures import DIGIT_HEIGHT, SCOREBOARD, own_textures
from rig import Rig
from stadium_file import CI8, CMPR, DIRT, FOUL as FOUL_SIDE, FOUL_LINE, GRASS, STRUCTURE, UNCLIMBABLE, WALL, Collision

FT = 0.3048 * 0.85  # one foot of the real park


def feet(x, z):
    return (x * FT, z * FT)


# The outfield wall from the left field pole to the right field pole.
LEFT_POLE = feet(-219.2, 219.2)
MONSTER_END = feet(-112, 362)
CENTER = feet(-57, 384)
TRIANGLE = feet(67, 415)
BULLPEN = feet(123, 368)
RIGHT_CENTER = feet(189, 330)
RIGHT = feet(219, 282)
RIGHT_POLE = feet(213.6, 213.6)
MONSTER_TOP = 37 * 0.3048  # its real height
CENTER_TOP = 5.0
BULLPEN_TOP = 2.6
RIGHT_TOP = 2.2
FOUL_TOP = 1.5

# The foul side of the field from the left field pole around home plate to the right field pole.
FOUL_LEFT = [LEFT_POLE, (-52.0, 40.0), (-37.0, 15.0), (-29.0, -5.0), (-19.0, -17.0), (-7.0, -22.0)]
FOUL = FOUL_LEFT + [(-x, z) for x, z in reversed(FOUL_LEFT[1:])] + [RIGHT_POLE]
FENCE = [LEFT_POLE, MONSTER_END, CENTER, TRIANGLE, BULLPEN, RIGHT_CENTER, RIGHT, RIGHT_POLE]
FIELD = Polygon(FOUL + FENCE[-2:0:-1])

CORNER_ROWS = 7  # of the seats around the foul poles
CORNER_SLANT = 0.72  # how much further each meter of rows reaches, beside the path of the rowdy seats' throws
MUG = (-7.0, 122.0)
PIANTA = (-32.0, 116.0)

BASE = 19.4  # x and z of first base
COASTERS = [(-19.0, 76.0), (19.0, 76.0)]  # in the gaps between the outfielders
COASTER_RADIUS, COASTER_TOP = 11.0, 0.05
MOUND_RADIUS = 2.75
MOUND = [(MOUND_RADIUS, 0.0), (2.0, 0.15), (1.3, 0.22), (0.0, 0.22)]  # radius and height, as in the original parks
SINK = 0.02  # how far the field is drawn under the floor that players stand on, so that no foot goes through it

HOME_RADIUS, CORNER_RADIUS = 4.0, 3.6
BASES = [(0.0, 0.0), (BASE, BASE), (0.0, 2 * BASE), (-BASE, BASE)]

FOAM = (330, 318, 290)  # over 255, so that foam stays bright in the shade
WOOD, AMBER, PLASTER = (255, 226, 190), (255, 214, 160), (318, 298, 262)


def corner_paths():
    """The seats that go on from the stands beside the bases, around the foul poles: (right field, left field).
    The right ones follow the wall like at Fenway, up to where the rowdy seats' throws to first base pass."""
    end = tuple(np.array(RIGHT) * 0.45 + np.array(RIGHT_CENTER) * 0.55)
    return [FOUL[-2], RIGHT_POLE, RIGHT, end], [LEFT_POLE, FOUL[1]]


FAN_SHEET = (256, 320)
# Who stands where in the three pictures of fans, as in crowdRows in src/game/mods/pinthouse.c: (left edge, kind).
# Each picture has four places: three Piantas, and two small fans together.
PINK, BLUE, YELLOW, SMALL = 0, 1, 2, 3  # the small ones are 3 to 6
CROWD_ROWS = [
    [(0, PINK), (64, BLUE), (128, YELLOW), (192, SMALL), (224, SMALL + 1)],
    [(0, PINK), (64, BLUE), (128, YELLOW), (192, SMALL + 2), (224, SMALL + 3)],
    [(0, PINK), (64, BLUE), (128, YELLOW), (192, SMALL + 1), (224, SMALL)],
]
CROWD_PLACES = 4
FAN_SPACING = 0.62  # of their height


def crowd_textures(game):
    """The Piantas and others with their mugs: four pictures of each, which the game puts together into moving fans.
    They come from the game's own crowd. Gives the pictures of the fans as they are at first, and the sheet with all of them."""
    source = game("mario_stadium", 3)

    def yellow(img):
        a = np.asarray(img).astype(float)
        skirt = (a[..., 1] > a[..., 0] * 1.15) & (a[..., 1] > a[..., 2] * 1.15)
        out = np.clip(a[..., [0, 0, 1]] * (1.2, 1.04, 0.42), 0, 255)
        out[skirt] = a[skirt][:, :3]
        return Image.fromarray(np.dstack([out, a[..., 3]]).astype(np.uint8))
    beer = Image.new("RGBA", (13, 15))
    px = beer.load()
    for y in range(15):
        for x in range(13):
            if x < 9 and y >= 4:
                px[x, y] = (110, 60, 16, 255) if x in (0, 8) or y == 14 else (255, 196, 60, 255) if x in (2, 5) else (238, 152, 24, 255)
            elif x < 10 and y < 5 and (y or 2 < x < 8):
                px[x, y] = (255, 252, 240, 255)
            elif x >= 9 and y in (6, 11) and x < 12 or x == 12 and 6 < y < 11:
                px[x, y] = (110, 60, 16, 255)

    def with_beer(img):
        """Puts a mug in the hand on the right, which is the highest thing at that side."""
        a = np.asarray(img)
        side = a[:, 50:, 3] > 128
        rows = np.flatnonzero(side.any(1))
        top = int(rows[0]) if len(rows) else 20
        img.alpha_composite(beer, (min(51, 50 + int(np.flatnonzero(side[top]).mean()) - 5), max(0, top - 7)))
        return img
    sheet = Image.new("RGBA", FAN_SHEET)
    for frame in range(4):
        cells = [source.crop((x, 256 + 64 * frame, x + 64, 320 + 64 * frame)) for x in (0, 128)]
        for kind, fan in ((PINK, cells[0]), (BLUE, cells[1]), (YELLOW, yellow(cells[0]))):
            sheet.paste(with_beer(fan.copy()), (64 * frame, 64 * kind))
        # A Shy Guy, two Toads and a Noki.
        for i, (column, row) in enumerate(((0, 0), (3, 0), (6, 0), (2, 4))):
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


def textures(game):
    """game(stadium, number) gives one of the original textures."""
    out = own_textures(game.icons)
    out.update(crowd_textures(game))
    for name, (stadium, number) in {
        "grass": ("mario_stadium", 12), "sand": ("mario_stadium", 115),
        "plate": ("mario_stadium", 21), "base": ("mario_stadium", 22),
        "clouds": ("yoshi_park", 1), "sea": ("mario_stadium", 116),
        "waves": ("mario_stadium", 127), "palm_leaf": ("mario_stadium", 70), "palm_trunk": ("mario_stadium", 71),
        "paving": ("peach_garden", 44),
    }.items():
        out[name] = game(stadium, number)
    return out


# The field is easy on the eyes: (how much color is left, how much contrast is left, brightness).
SOFT = {"grass": (0.66, 0.6, 1.0), "grass_edge": (0.66, 0.7, 1.0), "floor": (0.74, 0.55, 0.92), "lid": (0.68, 0.7, 0.95), "beer": (0.86, 0.8, 0.97),
        "coaster": (0.75, 0.8, 0.95), "bottle_cap": (0.78, 0.85, 0.95), "foam_drip": (0.8, 0.8, 0.94), "foam_line": (0.7, 0.8, 0.93)}


def soften(img, color, contrast, brightness):
    a = np.asarray(img.convert("RGBA")).astype(float)
    rgb, seen = a[..., :3], a[..., 3:] > 128
    rgb = rgb.mean(-1, keepdims=True) * (1 - color) + rgb * color
    middle = (rgb * seen).sum((0, 1)) / max(1, seen.sum())
    a[..., :3] = np.clip((middle + (rgb - middle) * contrast) * brightness, 0, 255)
    return Image.fromarray(a.astype(np.uint8))


def rect(x0, z0, x1, z1):
    return Polygon([(x0, z0), (x1, z0), (x1, z1), (x0, z1)])


def field_areas():
    """The infield, the turf inside the bases and the warning track."""
    home = Point(0, 0).buffer(HOME_RADIUS, 24)
    infield = Point(0, 18.4).buffer(29.0, 48).intersection(
        Polygon([(0, -3), (60, 57), (60, 80), (-60, 80), (-60, 57)]))
    inner = 1.3
    diamond = Polygon([(0, inner), (BASE - inner, BASE), (0, 2 * BASE - inner), (-(BASE - inner), BASE)])
    corners = unary_union([Point(p).buffer(CORNER_RADIUS, 20) for p in BASES])
    mound = Point(0, 18.4).buffer(MOUND_RADIUS, 24)
    turf = diamond.difference(corners).difference(mound)
    lanes = unary_union([LineString([(0, 0), (s * BASE, BASE)]).buffer(1.6) for s in (1, -1)])
    dirt = unary_union([infield, home, lanes]).difference(turf)
    track = FIELD.difference(FIELD.buffer(-3.8, join_style=2))
    return dirt, turf, track


def painted_mug(x, z, size):
    """A mug as painters put logos on real outfields: (outline, beer, foam)."""
    def at(points):
        return Polygon([(x + px * size, z + pz * size) for px, pz in points])

    def puff(px, pz, r):
        return Point(x + px * size, z + pz * size).buffer(r * size, 5)
    beer = at([(-0.5, -1), (0.5, -1), (0.58, 0.45), (-0.58, 0.45)])
    foam = unary_union([puff(*p) for p in ((-0.5, 0.55, 0.26), (-0.16, 0.68, 0.32), (0.22, 0.66, 0.3), (0.52, 0.52, 0.24))] +
                       [at([(-0.6, 0.35), (0.6, 0.35), (0.6, 0.6), (-0.6, 0.6)]), puff(-0.36, 0.3, 0.12), puff(0.1, 0.24, 0.14)])
    handle = at([(0.5, -0.65), (0.98, -0.55), (0.98, 0.2), (0.54, 0.3), (0.54, 0.08), (0.78, 0.02), (0.78, -0.38), (0.51, -0.44)])
    outline = unary_union([beer, foam, handle]).buffer(0.07 * size, 3)
    return outline, unary_union([beer, handle]).difference(foam), foam


def build_field(b, shadows):
    """A beer garden: a wooden floor for the infield, barrel lids around the bases, a checkered lawn like a tablecloth
    with a painted mug, and a warning track of beer."""
    b.part("field", shadow=True)
    infield, turf, track = field_areas()
    lawn = FIELD.difference(track).difference(infield)
    checks = [(rect(-70 + 14 * i, -30, -63 + 14 * i, 115), 0.91) for i in range(11)]
    checks += [(rect(-75, -23 + 14 * i, 75, -16 + 14 * i), 0.91) for i in range(10)]
    white = (255, 255, 255)
    lids = [(Point(p).buffer(r, 20), "lid", (*p, r), white, 0) for p, r in zip(BASES, (HOME_RADIUS, *(CORNER_RADIUS,) * 3))]
    outline, beer, foam = painted_mug(0.0, 88.0, 7.5)
    b.ground([*lids, (infield, "floor", 6.0, white, 0), (track, "beer", 7.0, white, 0), (foam, "foam", 6.0, FOAM, 0),
              (beer, "beer", 7.0, white, 0), (outline, "dark_wood", 4.0, (150, 130, 120), 0), (lawn, "grass", 5.0, (255, 255, 235), 0)],
             shadows, checks)

    # Grass blades that lap over the edges of the floor, and foam along the beer. The lids have a rim of their own.
    b.part("field_edges", shadow=True)
    round_lids = unary_union([lid[0] for lid in lids])
    for area in (lawn.difference(round_lids), turf.difference(round_lids)):
        for g in getattr(area, "geoms", [area]):
            for ring in (g.exterior, *g.interiors):
                points = list(ring.simplify(0.03).coords)
                if not ring.is_ccw:
                    points.reverse()
                outward = 1 if ring is g.exterior else -1
                u = 0.0
                for p, q in zip(points, points[1:]):
                    length = math.dist(p, q)
                    if length < 0.02:
                        continue
                    middle = Point((p[0] + q[0]) / 2, (p[1] + q[1]) / 2)
                    if round_lids.distance(middle) < 0.05:
                        continue
                    foamy = track.distance(middle) < 0.05
                    tex, w, tile, y = ("foam_drip", 1.3, 6.0, 0.018) if foamy else ("grass_edge", 0.5, 2.6, 0.015)
                    nx, nz = (q[1] - p[1]) / length * outward, -(q[0] - p[0]) / length * outward
                    level = 0.6 if shadows.covers(middle) else 1.0
                    color = (255 * level,) * 3 if foamy else tuple(np.array((255, 255, 235)) * level * 0.96)
                    u2 = u + length / tile
                    b.quad(tex, (p[0] + nx * w, y, p[1] + nz * w), (q[0] + nx * w, y, q[1] + nz * w),
                           (q[0], y, q[1]), (p[0], y, p[1]), (u, 0.04, u2, 0.95), color, lit=not foamy, wrap=(1, 0), normal=(0, 1, 0))
                    u = u2

    b.part("field_lines", shadow=True)
    y = 0.02

    def line(x0, z0, x1, z1, width):
        length = math.hypot(x1 - x0, z1 - z0)
        nx, nz = -(z1 - z0) / length * width / 2, (x1 - x0) / length * width / 2
        b.quad("foam_line", (x0 - nx, y, z0 - nz), (x1 - nx, y, z1 - nz), (x1 + nx, y, z1 + nz), (x0 + nx, y, z0 + nz),
               (0, 0, length / width / 4, 1), white, wrap=(1, 0), normal=(0, 1, 0))
    for s in (1, -1):
        pole = RIGHT_POLE if s > 0 else LEFT_POLE
        line(s * 1.55, 1.55, pole[0], pole[1], 0.42)
        # The boxes of the batter and the catcher, as large as in the game's own stadiums.
        for x in (0.84, 2.69):
            line(s * x, -1.51, s * x, 1.51, 0.27)
        for z in (-1.42, 1.42):
            line(s * 0.84, z, s * 2.69, z, 0.27)
        line(s * 1.17, -3.66, s * 1.17, -1.5, 0.27)
    line(-1.17, -3.57, 1.17, -3.57, 0.27)
    c = tuple(np.array(white) * b.light((0, 1, 0)))
    corners = [(-0.58, 1.17), (0.58, 1.17), (0.58, 0.6), (0.0, 0.02), (-0.58, 0.6)]
    for i in range(1, 4):
        tri = [corners[0], corners[i], corners[i + 1]]
        b.triangle("plate", [(x, 0.03, z) for x, z in tri], [((x + 0.58) / 1.16, (1.17 - z) / 1.15) for x, z in tri], (c, c, c), (0, 0), (0, 1, 0))

    # The mound, a giant bottle cap, and the bases.
    b.dome("bottle_cap", (0, 0, 18.4), MOUND, 24)
    b.box("base", (0, 0.21, 18.4), (0.7, 0.05, 0.2), tile=1)
    for x, z in ((BASE - 0.35, BASE), (0, 2 * BASE), (-BASE + 0.35, BASE)):
        b.box("base", (x, 0, z), (0.55, 0.14, 0.55), math.pi / 4, tile=0.55)


def ball(b, tex, center, radius, stretch=1.0, sides=8, rings=4, axis=(0, 1, 0), color=(255, 255, 255), uv=(1, 1)):
    """A ball, or an egg along the axis."""
    profile = [(radius * math.sin(math.pi * i / rings), -radius * stretch * math.cos(math.pi * i / rings)) for i in range(rings + 1)]
    b.lathe(tex, center, profile, sides, uv, color, axis)


def foam_puffs(b, path, y, size, step):
    rng = random.Random(len(path))
    for p in resample(path, step):
        r = size * rng.uniform(0.75, 1.3)
        profile = [(r, 0), (r * 0.8, r * 0.55), (0, r * 0.85)]
        b.lathe("foam", (p[0], y, p[1]), profile, 6, (1, 0.5), FOAM)


def barrel_fence(b, path, top):
    """Barrel staves with a head of foam that runs over the edge."""
    b.strip("barrel_wall", path, 0, top, top * 2, dark=(0.72, 1.05), color=(255, 240, 220))
    b.strip("foam_drip", offset(path, -0.06), top - 1.25, top + 0.02, 5.2, wrap=(1, 0), dark=(0.94, 1), lit=False)
    # The head is rounded: up, over and down the back.
    ring = [(-0.10, 0.0), (-0.22, 0.22), (-0.05, 0.48), (0.4, 0.6), (0.85, 0.46), (0.95, 0.0)]
    for (o0, y0), (o1, y1) in zip(ring, ring[1:]):
        b.band("foam", offset(path, o0), offset(path, o1), top + y0, top + y1, 3.0, FOAM, both_sides=y1 - y0 > 0.2)
    b.strip("dark_wood", offset(path, 0.9)[::-1], 0, top, 4)
    foam_puffs(b, offset(path, 0.4), top + 0.25, 0.75, 3.4)


def build_walls(b):
    b.part("walls", shadow=True)
    # Everything is laid from right to left, so the field is on the path's left.
    monster = [MONSTER_END, LEFT_POLE]
    b.strip("monster", monster, 0, MONSTER_TOP, 7.6, uv_v=(0, MONSTER_TOP / 7.6), dark=(0.66, 1.05))
    b.strip("foam_drip", offset(monster, -0.08), MONSTER_TOP - 1.9, MONSTER_TOP, 7.5, wrap=(1, 0), dark=(0.94, 1), lit=False)
    ring = [(-0.12, 0.0), (-0.3, 0.3), (-0.05, 0.62), (0.6, 0.72)]
    for (o0, y0), (o1, y1) in zip(ring, ring[1:]):
        b.band("foam", offset(monster, o0), offset(monster, o1), MONSTER_TOP + y0, MONSTER_TOP + y1, 3.0, FOAM, both_sides=y1 - y0 > 0.2)
    b.strip("dark_wood", offset(monster, 5.5)[::-1], 0, MONSTER_TOP + 0.6, 4)
    foam_puffs(b, offset(monster, 0.35), MONSTER_TOP + 0.35, 0.95, 4.2)
    b.band("bench", offset(monster, 0.6), offset(monster, 5.5), MONSTER_TOP + 0.7, MONSTER_TOP + 0.7, 4.0)
    # The ends of the Monster.
    for end, back in ((MONSTER_END, offset(monster, 5.5)[0]), (LEFT_POLE, offset(monster, 5.5)[1])):
        for side in ((end, back), (back, end)):
            if side[0] == (end if end == LEFT_POLE else back):
                b.strip("monster", side, 0, MONSTER_TOP + 0.6, 7.6, uv_v=(0, MONSTER_TOP / 7.6), dark=(0.66, 1.05))

    ax, az = np.array(MONSTER_END), np.array(LEFT_POLE)
    length = math.dist(ax, az)
    along = (ax - az) / length  # from the pole toward center, to the right for the batter
    facing = (along[1], -along[0])

    def board(tex, middle, y, width, height, out=0.12, uv=(0, 0, 1, 1)):
        c = az + along * middle
        b.card(tex, (c[0] + facing[0] * out, y, c[1] + facing[1] * out), width, height, facing, uv, color=(255, 255, 255))
    board("scoreboard", 16.2, 1.6, 26.0, 6.5, uv=(0, 0, 1, SCOREBOARD[1] / (SCOREBOARD[1] + DIGIT_HEIGHT)))
    board("beer_menu", 37.0, 0.7, 9.6, 9.6)
    # The ladder that Fenway has on its wall.
    for o in (-0.35, 0.35):
        c = az + along * (30.2 + o)
        b.beam("steel", (c[0] + facing[0] * 0.3, 3.5, c[1] + facing[1] * 0.3), (c[0] + facing[0] * 0.3, MONSTER_TOP, c[1] + facing[1] * 0.3), 0.1)
    for k in range(10):
        c0, c1 = az + along * 29.85, az + along * 30.55
        y = 3.9 + k * 0.8
        b.beam("steel", (c0[0] + facing[0] * 0.3, y, c0[1] + facing[1] * 0.3), (c1[0] + facing[0] * 0.3, y, c1[1] + facing[1] * 0.3), 0.08)

    barrel_fence(b, [TRIANGLE, CENTER, MONSTER_END], CENTER_TOP)
    barrel_fence(b, [RIGHT_CENTER, BULLPEN, TRIANGLE], BULLPEN_TOP)
    barrel_fence(b, [RIGHT_POLE, RIGHT, RIGHT_CENTER], RIGHT_TOP)
    # Where the tall wall meets the low one.
    end = offset([BULLPEN, TRIANGLE, CENTER], 0.95)[1]
    b.quad("barrel_wall", (*TRIANGLE[:1], BULLPEN_TOP, TRIANGLE[1]), (end[0], BULLPEN_TOP, end[1]), (end[0], CENTER_TOP + 0.4, end[1]),
           (TRIANGLE[0], CENTER_TOP + 0.4, TRIANGLE[1]), (0, 0, 0.3, 0.5), normal=(0.7, 0, -0.7))

    # The foul side: a low wall with the signs of those who pay for all this, and a padded amber rail.
    b.strip("ads", FOUL, 0, FOUL_TOP, -12.0, dark=(0.85, 1.1), wrap=(1, 0))
    b.band("brass", FOUL, offset(FOUL, 0.35), FOUL_TOP, FOUL_TOP, 2.0)


def slanted(path, distance, slant):
    """offset(), with the far end moved on by slant meters for each meter back."""
    out = offset(path, distance)
    way = np.subtract(path[-1], path[-2])
    out[-1] = tuple(np.array(out[-1]) + way / np.linalg.norm(way) * slant * distance)
    return out


def add_fans(b, path, y, size, bright, rng, empty=None):
    """A row of fans, each a picture of its own that the game turns toward the camera. empty: an area without any."""
    taken = [(sx, sz) for sx, sy, sz in rowdy_seats() if abs(sy - y) < 0.5]
    stands = b.current
    name = f"crowd_{size}"
    b.current = next((p for p in b.parts if p.name == name), None) or b.part(name, turning=size)
    before = None
    for p, q in zip(path, path[1:]):
        length = math.dist(p, q)
        count = max(1, round(length / (size * FAN_SPACING)))
        for i in range(count):
            t = (i + 0.5 + rng.uniform(-0.12, 0.12)) / count
            back = 0.09 * size * (-1) ** i
            x = p[0] + (q[0] - p[0]) * t + (q[1] - p[1]) / length * back
            z = p[1] + (q[1] - p[1]) * t - (q[0] - p[0]) / length * back
            if any(math.dist((x, z), seat) < 0.55 * size for seat in taken) or (empty is not None and empty.covers(Point(x, z))):
                continue
            place = rng.choice([k for k in (0, 0, 1, 1, 2, 2, 3) if k != before])
            before = place
            u0, u1 = (place + 0.01) / CROWD_PLACES, (place + 0.99) / CROWD_PLACES
            if rng.random() < 0.5:
                u0, u1 = u1, u0
            b.quad(f"crowd{rng.randrange(3)}", (x - size / 2, y, z), (x + size / 2, y, z), (x + size / 2, y + size, z), (x - size / 2, y + size, z),
                   (u0, 0, u1, 1), (bright,) * 3, (0.8, 1.0), lit=False, wrap=(0, 0), normal=(0, 0, -1))
    b.current = stands


def stair(b, p, n, d, run, y, rise, level):
    """One row's part of an aisle."""
    p, n, side = np.array(p), np.array(n), np.array((-n[1], n[0])) * 0.85

    def at(out, across, height):
        x, z = p + n * out + side * across
        return (x, height, z)
    stone = tuple(v * level for v in (232, 206, 160))
    b.quad("white", at(d, 1, y + 0.03), at(d, -1, y + 0.03), at(d + run, -1, y + 0.03), at(d + run, 1, y + 0.03), color=stone, normal=(0, 1, 0))
    b.quad("white", at(d - 0.02, 1, y - rise), at(d - 0.02, -1, y - rise), at(d - 0.02, -1, y + 0.03), at(d - 0.02, 1, y + 0.03), color=stone, dark=(0.7, 0.8), normal=(-n[0], 0, -n[1]))


def stand(b, path, rows, low, rise, run, setback, crowd_height, seed, extra_dark=1.0, slant=0.0, aisles=(), empty=None):
    """Rows of long beer hall benches with a crowd. Returns the path and height of the top row's back.
    aisles: stairs through the rows, (point on the path, direction away from the field). empty: more room without fans."""
    ways = [LineString([np.add(p, np.multiply(n, setback)), np.add(p, np.multiply(n, setback + rows * run))]).buffer(1.05, cap_style=2) for p, n in aisles]
    empty = unary_union(ways + ([empty] if empty is not None else [])) if ways or empty is not None else None
    rng = random.Random(seed)
    y, d = low, setback
    for p, n in aisles:
        # A rail along the middle of the stairs.
        ends = [(p[0] + n[0] * (d + run * k), y + rise * k, p[1] + n[1] * (d + run * k)) for k in (0.1, rows - 0.9)]
        b.beam("brass", *(np.add(v, (0, 0.85, 0)) for v in ends), 0.1)
        for v in ends:
            b.beam("brass", v, np.add(v, (0, 0.85, 0)), 0.1)
    for row in range(rows):
        front, back = slanted(path, d, slant), slanted(path, d + run, slant)
        level = extra_dark * (0.86 + 0.14 * row / max(1, rows - 1))
        tint = tuple(int(v * level) for v in WOOD)
        b.strip("bench", front, y - rise, y, 4.0, color=tint, dark=(0.6, 0.95))
        b.band("bench", front, back, y, y, 4.0, tint)
        bright = int(250 * level)
        add_fans(b, slanted(path, d + run * 0.55, slant), y - 0.05, crowd_height, bright, rng, empty)
        for p, n in aisles:
            stair(b, p, n, d, run, y, rise, level)
        y += rise
        d += run
    return slanted(path, d, slant), y - rise


# Where the stairs go through the rows behind the infield: (segment of the path, how far along it).
AISLES = [(0, 0.3), (0, 0.78), (1, 0.5), (2, 0.5), (3, 0.5), (4, 0.5), (5, 0.5), (6, 0.5), (7, 0.5), (8, 0.22), (8, 0.7)]
PRESS_SEGMENTS = (3, 4, 5)
DUGOUTS = [((-36.4, 13.5), (-30.6, -1.0)), ((30.6, -1.0), (36.4, 13.5))]
ROOF_RIDGE = 26.2


def aisle(path, k, t):
    a, c = np.array(path[k]), np.array(path[k + 1])
    way = (c - a) / np.linalg.norm(c - a)
    return a + (c - a) * t, (way[1], -way[0])


def dugout_area():
    return unary_union([Polygon([*offset(d, -1.0), *offset(d, 2.6)[::-1]]) for d in DUGOUTS])


def flag_places():
    return [(p[0], ROOF_RIDGE + 4.6, p[1]) for p in resample(offset(FOUL[1:-1], 16.5), 17)[1:-1:2]]


def build_dugouts(b):
    b.part("dugouts")
    for path, color in zip(DUGOUTS, (BLUE_TEAM, RED_TEAM)):
        front, back = offset(path, -0.25), offset(path, 2.4)
        b.strip("dugout", front, 0, 2.45, -7.3, lit=False, wrap=(1, 0))
        b.strip("white", offset(path, -0.75), 2.35, 2.95, 4, color=color)
        b.band("white", offset(path, -0.75), back, 2.95, 3.1, 4, color=tuple(v * 0.8 for v in color))
        b.band("dark_wood", offset(path, -0.75), front, 2.35, 2.35, 4, under=True)
        for p, q in ((path[0], 0), (path[1], 1)):
            i = q
            ends = (offset(path, -0.75)[i], back[i])
            b.strip("dark_wood", ends if i else ends[::-1], 0, 3.0, 4.0, both_sides=True)
        for p in resample(offset(path, -0.7), 3.8):
            b.beam("brass", (p[0], 0, p[1]), (p[0], 2.4, p[1]), 0.12)
        p, q = offset(path, -0.7)
        b.beam("brass", (p[0], 0.95, p[1]), (q[0], 0.95, q[1]), 0.1)
    for s in (-1, 1):
        b.disc("bottle_cap", (s * 18.5, 0.012, -4.5), 1.5, (0, 1, 0), 16)


BLUE_TEAM, RED_TEAM = (40, 110, 226), (232, 44, 38)


def house(b, x, z, width, height, depth, roof, tint):
    """A half-timbered house that looks at home plate."""
    yaw = math.atan2(-x, -z)
    out, side = np.array((math.sin(yaw), 0, math.cos(yaw))), np.array((math.cos(yaw), 0, -math.sin(yaw)))
    base, up = np.array((x, 0.0, z)), np.array((0, 1.0, 0))
    corners = [base + side * i * width / 2 + out * k * depth / 2 for i, k in ((-1, 1), (1, 1), (1, -1), (-1, -1))]
    for i, (p, q) in enumerate(zip(corners, corners[1:] + corners[:1])):
        if i == 2:
            continue  # nobody sees the back
        b.quad("timber", p, q, q + up * height, p + up * height, (0, 0, (width if i == 0 else depth) / 9, height / 9), tint, (0.8, 1), normal=(p + q) / 2 - base)
    peak = up * (height + width * 0.55)
    ridge = [base + out * k * (depth / 2 + 0.6) + peak for k in (1, -1)]
    for i in (-1, 1):
        low = [base + side * i * (width / 2 + 0.9) + out * k * (depth / 2 + 0.6) + up * (height - 0.6) for k in (1, -1)]
        b.quad(roof, low[0], low[1], ridge[1], ridge[0], (0, 0, depth / 7, width / 9), (255, 250, 240), normal=side * i + up * 0.9)
    p, q = corners[0] + up * height, corners[1] + up * height
    shade = tuple(np.array(tint) * 0.95)
    b.triangle("timber", (p, q, base + out * depth / 2 + peak), ((0, 0.4), (width / 9, 0.4), (width / 18, 0)), (shade,) * 3, normal=out)


def toad_house(b, x, z, size, cap):
    b.lathe("timber", (x, 0, z), [(0.62 * size, 0), (0.55 * size, 0.95 * size)], 12, (3, 1), (330, 322, 300))
    b.lathe(cap, (x, 0.85 * size, z), [(0.95 * size, 0), (1.05 * size, 0.2 * size), (0.92 * size, 0.55 * size), (0.55 * size, 0.85 * size), (0, 0.97 * size)], 14, (3, 1))


def build_town(b):
    """The streets around the park, with houses that look over the walls."""
    b.part("town")
    tints = [(330, 300, 250), (330, 262, 210), (300, 312, 300), (336, 318, 220), (330, 250, 240)]
    roofs = ("cap_red", "thatch", "cap_blue", "cap_green", "thatch", "cap_yellow")
    spots = [(-92, 92, 11, 17), (-83, 102, 10, 22), (-73, 110, 11, 18), (-63, 119, 10, 23), (-53, 126, 9, 19), (-44, 134, 9, 21),
             (70, 122, 11, 19), (80, 113, 10, 23), (89, 103, 11, 18), (97, 92, 10, 21), (102, 80, 11, 17), (104, 66, 10, 20)]
    for i, (x, z, width, height) in enumerate(spots):
        house(b, x, z, width, height, 10, roofs[i % 6], tints[i % 5])
    for x, z, size, cap in ((-20, 134, 8, "cap_red"), (52, 131, 9, "cap_yellow"), (40, 137, 6, "cap_blue"), (-98, 76, 9, "cap_green"), (98, 50, 9, "cap_red")):
        toad_house(b, x, z, size, cap)


def build_lights(b):
    places = [(-60, 2), (60, 2), (-74, 58), (75, 52), (-57, 111), (72, 108)]
    b.part("light_tower", origin=(0, 0, 0), copies=[(x, 0, z, 1.0, math.atan2(-x, 36 - z)) for x, z in places])
    b.lathe("steel", (0, 0, 0), [(0.9, 0), (0.5, 37)], 8, (1, 1))
    for y in (31.5, 34.5, 37.5):
        b.beam("steel", (-5, y, 0.2), (5, y, 0.2), 0.4)
    b.quad("lamps", (-5.2, 31, 0.6), (5.2, 31, 0.6), (5.2, 38, 0.2), (-5.2, 38, 0.2), (0, 0, 3, 2), lit=False, normal=(0, 0, 1))
    b.quad("dark_wood", (-5.2, 31, 0.5), (5.2, 31, 0.5), (5.2, 38, 0.1), (-5.2, 38, 0.1), (0, 0, 2, 1), (150, 150, 160), normal=(0, 0, -1))


WHEEL, WHEEL_RADIUS = (23.0, 21.0, 142.0), 15.0


def build_moving(b):
    """What src/game/mods/pinthouse.c moves by name: the big wheel, the airship, the flags and the boats."""
    b.part("wheel", origin=(0, 0, 0), copies=[WHEEL])
    count = 10
    ring = [np.array((math.sin(2 * math.pi * k / count), math.cos(2 * math.pi * k / count), 0)) * WHEEL_RADIUS for k in range(count + 1)]
    for p, q in zip(ring, ring[1:]):
        b.beam("red", p, q, 0.6)
        b.beam("yellow", (0, 0, 0), p, 0.35)
        b.lathe("barrel_wall", p + (0, 0, -1.6), [(1.5, 0), (1.85, 1.0), (1.85, 2.2), (1.5, 3.2)], 8, (1.5, 1), axis=(0, 0, 1))
        b.disc("keg_head", p + (0, 0, -1.62), 1.55, (0, 0, -1), 8)
    b.disc("coaster", (0, 0, -1.6), 3.0, (0, 0, -1), 16)

    b.part("airship", origin=(0, 0, 0), copies=[(0.0, 62.0, 170.0)])
    b.lathe("cap_red", (0, 0, -13), [(0, 0), (2.6, 1.6), (4.8, 6.0), (5.4, 12.0), (4.8, 18.0), (2.8, 23.5), (0, 26.0)], 14, (3, 2), axis=(0, 0, 1))
    b.box("bench", (0, -7.6, 0), (2.6, 2.2, 7.0), tile=3)
    for turn in range(4):
        out = np.array((math.sin(turn * math.pi / 2), math.cos(turn * math.pi / 2), 0))
        b.quad("yellow", out * 2.0 + (0, 0, -7), out * 1.0 + (0, 0, -13), out * 6.0 + (0, 0, -14), out * 6.0 + (0, 0, -10), both_sides=True, normal=(out[1], out[0], 0))
    for s in (-1, 1):
        b.quad("sign", (s * 5.6, -3.6, -s * 7), (s * 5.6, -3.6, s * 7), (s * 5.6, 3.4, s * 7), (s * 5.6, 3.4, -s * 7), lit=False, wrap=(0, 0), normal=(s, 0, 0))

    b.part("flag", origin=(0, 0, 0), copies=flag_places())
    for k in range(4):
        x0, x1 = k * 1.0, (k + 1) * 1.0
        z0, z1 = (0.0, 0.28, -0.1, -0.3, 0.1)[k:k + 2]
        b.quad("flag", (x0, -1.0, z0), (x1, -1.0, z1), (x1, 1.4, z1), (x0, 1.4, z0), (k / 4, 0, (k + 1) / 4, 1), (255,) * 3, wrap=(0, 0), both_sides=True)

    for tex, places in (("sail_yellow", [(-52, 190, 17), (95, 185, 14), (-24, 260, 13)]), ("sail_orange", [(38, 215, 15), (-100, 230, 15)])):
        b.part(tex.replace("sail", "boat"), origin=(0, 0, 0), copies=[(x, -1.5, z, size) for x, z, size in places])
        b.card(tex, (0, 0, 0), 1.0, 1.0, (0, -1))


def build_stands(b):
    b.part("stands")
    foul = FOUL[1:-1]
    # The lower rows with a row of food stands behind them, a balcony with the upper rows, then the thatched roof.
    ways = [aisle(foul, k, t) for k, t in AISLES]
    top, y = stand(b, foul, 6, 2.2, 0.95, 1.5, 0.6, 2.3, 1, aisles=ways, empty=dugout_area())
    b.strip("stalls", top, y, y + 5.2, -10.4, lit=False, wrap=(1, 0))
    balcony = offset(foul, 7.2)
    deck = y + 4.4
    b.strip("bench", balcony, deck, deck + 1.3, 5, color=AMBER, dark=(0.8, 1.05))
    b.strip("bunting", offset(balcony, -0.1), deck - 0.6, deck + 0.7, 6.0, wrap=(1, 0), lit=False)
    b.band("dark_wood", balcony, offset(foul, 9.8), deck, deck, 4, color=(150, 150, 150), lit=False, under=True)
    press = offset(foul, 7.0)[3:7]
    top, y = stand(b, foul, 5, deck + 1.0, 1.05, 1.5, 7.4, 2.3, 2, 0.92, aisles=[w for w, (k, _) in zip(ways, AISLES) if k not in PRESS_SEGMENTS],
                   empty=Polygon([*press[:], *offset(foul, 12.0)[3:7][::-1]]))
    b.strip("timber", top, y - 1, y + 6.0, 7.0, uv_v=(0, 1), dark=(0.8, 0.8), color=PLASTER)
    eave, ridge = offset(foul, 5.6), offset(foul, 16.5)
    roof = y + 3.0
    b.band("thatch", eave, ridge, roof, roof + 4.6, 5.0, (255, 246, 224))
    b.band("dark_wood", offset(foul, 5.65), ridge, roof - 0.35, roof + 4.2, 4, color=(120, 104, 92), lit=False, under=True)
    b.strip("awning", offset(foul, 5.5), roof - 1.9, roof + 0.1, 4.0, wrap=(1, 0), lit=False)
    b.strip("timber", ridge[::-1], 0, roof + 4.6, 14, uv_v=(0, 1.6))
    b.band("thatch", ridge, offset(foul, 22), roof + 4.6, roof + 1, 5.0, (240, 226, 200))
    for p in resample(offset(foul, 6.6), 11):
        b.box("dark_wood", (p[0], deck, p[1]), (0.45, roof - deck + 0.3, 0.45), tile=2, color=(255, 230, 205))
    # The press box behind home plate, and flagpoles on the ridge.
    b.strip("suites", press, deck + 1.3, deck + 4.9, -7.2, lit=False, wrap=(1, 0))
    b.strip("red", offset(press, -0.12), deck + 4.7, deck + 5.3, 4.0)
    b.band("bench", offset(press, -0.12), offset(press, 3.2), deck + 5.3, deck + 5.3, 4.0)
    for p, q in ((press[0], offset(press, 3.2)[0]), (offset(press, 3.2)[-1], press[-1])):
        b.strip("dark_wood", (q, p) if p == press[0] else (p, q), deck, deck + 5.3, 4.0)
    b.disc("coaster", (0, deck + 7.0, press[1][1] + 0.4), 2.0, (0, 0, 1), 20)
    for p in flag_places():
        b.beam("steel", (p[0], roof + 4.0, p[2]), (p[0], p[1] + 1.9, p[2]), 0.16)
    # The gable ends of the two wings.
    for path, facing in ((foul[0], 1), (foul[-1], -1)):
        front, back = (offset(foul, 0.0), offset(foul, 16.5))
        i = 0 if facing > 0 else -1
        p, q = front[i], back[i]
        ends = (q, p) if facing > 0 else (p, q)
        b.strip("timber", ends, 0, deck, 9.0, uv_v=(0, 1.2), dark=(0.75, 1), color=PLASTER, both_sides=True)
        hi = (roof + 4.4, roof - 0.5) if facing > 0 else (roof - 0.5, roof + 4.4)
        shift = [offset(foul, 7.2)[i], back[i]]
        b.strip("timber", (shift[1], shift[0]) if facing > 0 else shift, deck, hi, 9.0, dark=(0.9, 1), color=PLASTER, both_sides=True)

    # The lower rows go on around both foul poles.
    for path, seed in zip(corner_paths(), (11, 12)):
        b.strip("bench", path, FOUL_TOP - 0.4, 2.2, 4.0)
        top, y = stand(b, path, CORNER_ROWS, 2.2, 0.95, 1.5, 0.6, 2.3, seed, slant=CORNER_SLANT if seed == 11 else 0)
        b.strip("barrel_wall", top, y, y + 2.6, 5.2, dark=(0.8, 1.05))
        b.strip("dark_wood", offset(top, 0.8)[::-1], 0, y + 2.6, 4)
        b.band("foam", top, offset(top, 0.8), y + 2.6, y + 2.6, 3, FOAM)
        foam_puffs(b, offset(top, 0.4), y + 2.5, 0.8, 3.6)
        b.strip("bunting", offset(top, -0.12), y + 0.9, y + 2.6, 6.8, wrap=(1, 0), lit=False)
        ends = (path[-1], top[-1]) if seed == 11 else (top[0], path[0])
        b.strip("bench", ends if seed == 12 else ends[::-1], 0, (y + 2.6, 2.6), 5.0, both_sides=True)
        # Giant tap handles stand along the back.
        spots = resample(offset(top, 0.6), 12)[1:-1]
        for i, p in enumerate(spots):
            color = ("red", "yellow", "green", "blue")[i % 4]
            b.lathe("brass", (p[0], y + 2.4, p[1]), [(1.0, 0), (1.0, 0.7), (0.55, 1.1), (0.55, 2.0)], 10)
            b.lathe(color, (p[0], y + 4.2, p[1]), [(0.5, 0), (0.9, 0.7), (1.15, 2.6), (1.0, 3.6), (0, 4.2)], 10)

    # The rowdy seats behind the bullpens.
    b.part("bleachers")
    path = rowdy_path()
    b.strip("barrel_wall", path, 0, 3.4, 6.8, dark=(0.6, 1))
    b.strip("bunting", offset(path, -0.1), 1.9, 3.3, 6.0, wrap=(1, 0), lit=False)
    top, y = stand(b, path, 6, 3.4, 1.6, 2.2, 0.0, 3.9, 3)
    b.strip("dark_wood", offset(top, 0.2)[::-1], 0, y + 2, 4)
    b.strip("dark_wood", top, y, y + 1.6, 4)
    for i, order in ((0, -1), (-1, 1)):
        front, back = path[i], top[i]
        ends = (front, back) if i == 0 else (back, front)
        b.strip("dark_wood", ends, 0, (3.4, y + 1.6) if i == 0 else (y + 1.6, 3.4), 4.0)
    # The sign over the last row, between two warp pipes.
    left, right = np.array(top[2]), np.array(top[0])
    middle = np.array(top[1])
    f = -middle / np.linalg.norm(middle)
    side = np.array((-f[1], f[0]))
    for k in (-1, 1):
        p = middle + side * k * 14.5 - f * 1.5
        b.lathe("pipe", (p[0], 0, p[1]), [(1.7, 0), (1.7, y + 6.0)], 14, (2, 1))
        b.lathe("pipe", (p[0], y + 6.0, p[1]), [(1.7, 0), (2.2, 0), (2.2, 2.2), (1.6, 2.2)], 14, (2, 1), cap="dark_wood", cap_color=(20, 60, 20))
    b.card("sign", (middle[0] + f[0] * 0.3, y + 1.6, middle[1] + f[1] * 0.3), 25.0, 12.5, f)
    return [(p[0], y + 7, p[1]) for p in (left, right)], y


def string_lights(b, a, c, sag=2.0, count=12):
    """Light bulbs on a wire from a to c."""
    a, c = np.array(a, float), np.array(c, float)
    points = []
    for i in range(count + 1):
        t = i / count
        points.append(a + (c - a) * t - np.array((0, sag * 4 * t * (1 - t), 0)))
    for p, q in zip(points, points[1:]):
        b.beam("dark_wood", p, q, 0.07, color=(110, 100, 100), lit=False)
    for p in points[1:-1]:
        b.card("bulb", (p[0], p[1] - 0.95, p[2]), 1.0, 1.0, (-p[0], -p[2]))


def palm(b, x, z, height, seed, y=0.0):
    rng = random.Random(seed)
    lean = np.array((rng.uniform(-1, 1), rng.uniform(-1, 1))) * height * 0.13
    points, sides = [], 5
    for i in range(6):
        t = i / 5
        points.append(np.array((x + lean[0] * t * t, y + height * t, z + lean[1] * t * t)))
    for i, (p, q) in enumerate(zip(points, points[1:])):
        r0, r1 = 0.42 - 0.04 * i, 0.38 - 0.04 * i
        b.lathe("palm_trunk", p, [(r0, 0), (r1, np.linalg.norm(q - p))], sides, (2, 1.5), axis=q - p)
    head = points[-1]
    for ring, (count, droop, size) in enumerate(((9, 0.75, 4.6), (7, 0.15, 4.0))):
        for k in range(count):
            t = 2 * math.pi * (k + 0.5 * ring) / count + rng.uniform(-0.15, 0.15)
            out = np.array((math.cos(t), 0, math.sin(t)))
            side = np.array((-math.sin(t), 0, math.cos(t))) * size * 0.25
            spine = [head + out * size * s + np.array((0, size * (0.34 * math.sin(s * 2.6) - droop * s * s), 0)) for s in (0, 0.35, 0.7, 1.0)]
            for i, (p, q) in enumerate(zip(spine, spine[1:])):
                v0, v1 = 1 - [0, 0.35, 0.7, 1.0][i], 1 - [0, 0.35, 0.7, 1.0][i + 1]
                level = (0.78, 0.95, 1.08)[i] * (1.0 if ring else 0.82)
                b.quad("palm_leaf", p - side, p + side, q + side, q - side, (0, v1, 1, v0), tuple(int(v * level) for v in (235, 255, 215)),
                       wrap=(0, 0), normal=(0, 0.92, -0.38), both_sides=True)


def keg(b, center, axis, radius=1.0, length=2.6, cap=True):
    axis = np.array(axis, float) / np.linalg.norm(axis)
    start = np.array(center, float) - axis * length / 2  # the head is on the side that axis points to
    b.lathe("barrel_wall", start, [(radius * 0.84, 0), (radius * 0.98, length * 0.3), (radius * 0.98, length * 0.7), (radius * 0.84, length)], 8, (1.5, 1), axis=axis)
    if cap:
        b.disc("keg_head", start + axis * length, radius * 0.86, axis, 8)


def big_mug(b, x, z):
    """A mug with a face and too much foam."""
    r, h = 5.6, 17.0
    b.lathe("beer", (x, 0.6, z), [(r * 0.94, 0), (r * 0.98, h * 0.3), (r, h)], 20, (2, 1), lit=False, color=(255, 250, 242))
    for y in (0.0, 1.4, h - 1.6):
        b.lathe("brass", (x, y, z), [(r, 0), (r + 0.55, 0.2), (r + 0.55, 1.3), (r, 1.5)], 20, (4, 0.6))
    # The handle, a ring of short pipes.
    turns = [math.radians(-100 + 20 * k) for k in range(11)]
    points = [np.array((x - r + 0.4 - 4.6 * max(0, math.cos(t)), h * 0.52 + 5.0 * math.sin(t), z)) for t in turns]
    for p, q in zip(points, points[1:]):
        if np.linalg.norm(q - p) > 0.1:
            b.lathe("brass", p, [(1.05, 0), (1.05, np.linalg.norm(q - p) * 1.08)], 10, axis=q - p)
    # The foam: a cushion with fat puffs, some of them running down the side.
    b.lathe("foam", (x, h - 0.2, z), [(r * 1.02, 0), (r * 1.2, 1.4), (r * 1.05, 3.2), (r * 0.6, 4.6), (0, 5.0)], 18, (4, 2), color=FOAM)
    rng = random.Random(3)
    for k in range(11):
        t = 2 * math.pi * k / 11
        size = rng.uniform(1.9, 2.7)
        ball(b, "foam", (x + r * math.sin(t), h + rng.uniform(0.6, 1.4), z + r * math.cos(t)), size, color=FOAM, sides=7, rings=3)
    for t, low in ((2.45, 3.2), (3.75, 5.0), (4.3, 2.4)):
        ball(b, "foam", (x + (r - 0.2) * math.sin(t), h - low / 2, z + (r - 0.2) * math.cos(t)), 1.1, low / 1.5, color=FOAM, sides=6, rings=3)


# The rowdy Piantas, as in src/game/mods/pinthouse.c: the game's own Piantas, as they look from far away. Meters.
PIANTA_SIZE = 1.5  # times their size on the field: as tall as the ones in the pictures of the crowd around them
PIANTA_SKINS = ("blue", "red", "yellow")
PIANTA_GIANT = 6.4  # times as large as the rowdy ones
# Their bones, on the side that is to the right for who looks at them, then on the other one.
THROWING_ARM = (17, 18, 19, 20)
MUG_UPPER_ARM, MUG_FOREARM, MUG_HAND = 23, 24, 26
SHOULDER = np.array((0.42, -1.58, 0.0))  # in the model, y down
ROWDY_SHOULDER = (0.63, 2.37)
ROWDY_ARM = 1.05


# How they throw: CHARACTER_ANIM_THROW_FAR, with the pose in which they stand before and after it. Frames, and
# ROWDY_PITCH in the game is the one where the ball leaves the hand, 19 of the animation.
THROW_FAR = 0x1E
THROW_FRAMES = (0, 3, 6, 9, 12, 15, 17, 18, 19, 20, 21, 22, 24, 27, 30, 33, 36, 40, 44, 48, 52)
THROW_BLEND = 10
HIDDEN = 5000.0  # below the ground, out of every camera's sight
UNDER_SKIRT = (-1.0, -0.36)  # of the model's height, y down
BYSTANDER_TRIANGLES = 540
FOREARM = 18


def pianta_shapes(b, pianta, picked, points, normals, origin):
    for (texture, wrap_s, wrap_t), corners, uvs in pianta.triangles:
        if not picked(corners):
            continue
        places = [(points[k] - origin) * PIANTA_SIZE * (1, -1, 1) for k in corners]
        colors = [np.round(min(1.12, max(b.light(normals[k] * (1, -1, 1)))) * 48) / 48 * np.full(3, 236.0) for k in corners]
        front = np.cross(places[1] - places[0], places[2] - places[0])
        b.triangle(f"pianta{texture}", places, uvs, colors, (wrap_s, wrap_t), front)


def build_rowdies(b, pianta, throws):
    """The Piantas who throw home runs back, two or three of each color, looking toward -z, and the giant one behind center
    field. The game moves them and their right arms. All of them share the shapes of the blue one."""
    seats = rowdy_seats()

    # One arm bends to hold a mug. The other one is a model of its own that points straight up.
    turns = {MUG_UPPER_ARM: turn_to((-1, 0, 0), (-0.75, 0.55, -0.35)), MUG_FOREARM: turn_to((-1, 0, 0), (-0.15, -0.55, -0.85)),
             THROWING_ARM[0]: turn_to((1, 0, 0), (0, -1, 0))}
    share = pianta.share(THROWING_ARM)

    def is_arm(corners):
        return max(share[k] for k in corners) > 0.28

    def models(names, scale, places, **shapes):
        """The body, then the arm, which stands at the shoulder of the body."""
        points, normals, joints = pianta.pose(turns)
        hand = joints[MUG_HAND] * PIANTA_SIZE * (1, -1, 1)
        x, y = (v * scale for v in ROWDY_SHOULDER)
        like = shapes.pop("like", None)
        b.part(names, origin=(0, 0, 0), copies=places, scale=scale, like=like, **shapes)
        if not like:
            pianta_shapes(b, pianta, lambda c: not is_arm(c), points, normals, np.zeros(3))
            b.lathe("beer", hand + (0, -0.2, -0.22), [(0.25, 0), (0.28, 0.62)], 7, lit=False)
            b.lathe("foam", hand + (0, 0.38, -0.22), [(0.3, 0), (0.33, 0.15), (0, 0.32)], 6, color=FOAM)
        arms = [(px + x, py + y, pz) for px, py, pz in places] if not shapes.get("rig") else places
        b.part(f"{names}_arm", origin=(0, 0, 0), copies=arms, scale=scale, like=like and f"{like}_arm", **shapes)
        if not like:
            pianta_shapes(b, pianta, is_arm, points, normals, SHOULDER)

    def colors(kind, places, **shapes):
        for n, color in enumerate(PIANTA_SKINS):
            swap = {"pianta0": f"pianta0_{color}"} if n else {}
            models(f"{kind}_{color}", 1.0, places(n), like=f"{kind}_{PIANTA_SKINS[0]}" if n else None, swap=swap, **shapes)
    # The one who throws has all of the game's shapes. The others are many, and further away.
    rig = Rig()
    colors("thrower", lambda n: [(0.0, -HIDDEN, 0.0)], rig=rig)
    build_throw(rig, pianta, throws, turns, b.parts)
    pianta.triangles = [t for t in pianta.triangles if t[0][0] or not all(UNDER_SKIRT[0] < pianta.points[k][1] < UNDER_SKIRT[1] for k in t[1])]
    pianta.simplify(BYSTANDER_TRIANGLES)
    colors("rowdy", lambda n: seats[n::len(PIANTA_SKINS)])
    models("vendor", 0.66, [tuple(place[0]) for place in vendor_ways()], like="rowdy_blue", swap={"pianta0": "pianta0_yellow"})
    models("giant", PIANTA_GIANT, [(PIANTA[0], 0.0, PIANTA[1])], like="rowdy_blue")


def build_throw(rig, pianta, throw, turns, parts):
    """Fills the rig of the one who throws: the model at rest, and the bones during the throw."""
    turned, moved = pianta.turn(turns)
    standing = {}
    for bone in pianta.order:
        standing[bone] = np.eye(4)
        standing[bone][:3, :3] = turned[bone]
        standing[bone][:3, 3] = moved[bone] - turned[bone] @ pianta.joints[bone]

    def sized(matrices):
        out = {bone: m.copy() for bone, m in matrices.items()}
        for m in out.values():
            m[:3, 3] *= PIANTA_SIZE
        return out
    end = THROW_BLEND + THROW_FRAMES[-1]
    rig.keys = [(0, sized(standing)), *((THROW_BLEND + t, sized(pianta.move(throw, t))) for t in THROW_FRAMES), (end + THROW_BLEND, sized(standing))]

    def at_rest(place, bone):
        """For what belongs to one bone, from where it is when they stand (y up)."""
        return np.linalg.solve(rig.keys[0][1][bone], (*place * (1, -1, 1), 1.0))[:3], (bone, 1.0), (bone, 0.0)
    points, _, _ = pianta.pose(turns)
    for name, origin in (("thrower_blue", np.zeros(3)), ("thrower_blue_arm", SHOULDER)):
        part = next(p for p in parts if p.name == name)
        for (texture, *_), corners in part.groups.items():
            if not texture.startswith("pianta"):
                rig.points.update((p, at_rest(np.array(p), MUG_HAND)) for p, _, _ in corners)
        for k, point in enumerate(points):
            shares = sorted(zip(pianta.weights[k], pianta.order), reverse=True)[:2]
            whole = sum(share for share, _ in shares)
            if whole > 0:
                rig.points[tuple((point - origin) * PIANTA_SIZE * (1, -1, 1))] = pianta.points[k] * PIANTA_SIZE, *((bone, share / whole) for share, bone in shares)
    side, height = ROWDY_SHOULDER
    rig.hand = at_rest(np.array((side, height + ROWDY_ARM, 0.0)), FOREARM)


def build_landmarks(b, sign_ends, sign_y):
    b.part("landmarks")
    # The giant tap that fills a mug behind center field.
    x, z = MUG
    big_mug(b, x, z)
    px = x + 12.5
    b.lathe("brass", (px, 0, z), [(3.0, 0), (3.0, 1.2), (1.9, 2.2), (1.7, 28.0)], 10, (1, 1), cap="brass")
    b.lathe("brass", (px, 27.0, z), [(2.3, 0), (2.6, 1.0), (2.6, 2.6), (2.0, 3.6), (1.0, 4.4)], 10)
    b.lathe("brass", (px, 28.6, z), [(1.5, 0), (1.5, 10.0)], 10, axis=(-1, 0, 0))
    ball(b, "brass", (px - 10.2, 28.6, z), 1.9, sides=10, rings=4)
    b.lathe("brass", (px - 10.2, 28.2, z), [(1.5, 0), (1.5, 2.2), (1.15, 3.4), (1.3, 4.0)], 10, axis=(0, -1, 0))
    b.lathe("red", (px, 31.0, z), [(0.8, 0), (1.0, 1.0), (2.0, 5.0), (2.3, 7.6), (1.7, 9.2), (0, 9.8)], 10)
    b.lathe("brass", (px, 30.6, z), [(1.3, 0), (1.3, 0.9), (0.8, 1.3)], 8)
    b.disc("keg_head", (px, 37.4, z - 2.36), 1.7, (0, 0.05, -1), 14)
    # The beer it pours.
    b.lathe("beer", (px - 10.2, 24.4, z), [(0.6, 0), (0.75, 4.0)], 8, (0.5, 1.5), axis=(0, -1, 0), lit=False)

    # The foul poles are brass with a head of foam.
    for (x, z), low, height in ((RIGHT_POLE, 0, 19), (LEFT_POLE, 0, 24)):
        k = 0.1 if x > 0 else -0.1
        b.lathe("brass", (x + k, low, z + 0.1), [(0.26, 0), (0.26, height)], 8, color=(400, 380, 160))
        b.lathe("foam", (x, height - 0.2, z), [(0.3, 0), (0.95, 0.4), (0.8, 1.2), (0, 1.6)], 8, color=FOAM)

    # Kegs stacked in the bullpen.
    a, c = np.array(offset([RIGHT_CENTER, BULLPEN], 5.0)[0]), np.array(offset([RIGHT_CENTER, BULLPEN], 5.0)[1])
    along = (c - a) / np.linalg.norm(c - a)
    facing = np.array((along[1], 0, -along[0]))
    facing = facing if facing[2] < 0 else -facing
    for start in (2.0, 9.6):
        for level, count in enumerate((3, 2, 1)):
            for k in range(count):
                p = a + along * (start + 2.1 * (k + level / 2))
                keg(b, (p[0], 1.05 + 1.8 * level, p[1]), facing)
    a, c = np.array(offset([BULLPEN, TRIANGLE], 5.0)[0]), np.array(offset([BULLPEN, TRIANGLE], 5.0)[1])
    along = (c - a) / np.linalg.norm(c - a)
    facing = np.array((along[1], 0, -along[0]))
    facing = facing if facing[2] < 0 else -facing
    for start in (3.0, 9.4):
        for level, count in enumerate((2, 1)):
            for k in range(count):
                p = a + along * (start + 2.1 * (k + level / 2))
                keg(b, (p[0], 1.05 + 1.8 * level, p[1]), facing)

    # Tables under mushroom umbrellas on the Monster, and its row of palms.
    monster = [MONSTER_END, LEFT_POLE]
    seats = resample(offset(monster, 2.0), 7.6)
    rng = random.Random(5)
    deck = MONSTER_TOP + 0.7
    for i, p in enumerate(seats[1:-1]):
        umbrella(b, p, deck, i)
    line = offset(monster, 1.3)
    add_fans(b, line, deck, 2.3, 255, rng)
    # A terrace over the center field wall, in front of the mug and the big Pianta.
    wall = [TRIANGLE, CENTER, MONSTER_END]
    b.band("bench", offset(wall, 0.9), offset(wall, 4.6), CENTER_TOP, CENTER_TOP, 4.0)
    for i, p in enumerate(resample(offset(wall, 3.2), 9.5)[1:-1]):
        umbrella(b, p, CENTER_TOP, i + 1)
    for d in (1.7, 3.9):
        add_fans(b, offset(wall, d), CENTER_TOP, 2.3, 250, rng)
    # The stand of the big wheel.
    x, y, z = WHEEL
    for s in (-1, 1):
        for back in (-2.6, 2.6):
            b.beam("steel", (x + s * 8, 0, z + back), (x, y, z + back), 0.7)
    palms = [(p[0] + rng.uniform(-1.5, 1.5), p[1] + rng.uniform(-1.5, 1.5), rng.uniform(17, 21)) for p in resample(offset(monster, 10.0), 13.0)]
    palms += [(px, pz, rng.uniform(11, 17)) for px, pz in ((14, 126), (34, 129), (-48, 118), (84, 88), (88, 66), (90, 56), (-86, 66), (-84, 80), (64, 112))]

    # Bulbs from the sign to the poles and over the bleachers.
    p, q = sign_ends
    string_lights(b, (p[0], sign_y + 9, p[2]), (MUG[0] + 12.5, 24.0, MUG[1]), 3.5, 14)
    string_lights(b, (q[0], sign_y + 9, q[2]), (RIGHT_POLE[0], 18.6, RIGHT_POLE[1]), 3.5, 16)
    for post in (p, q):
        b.box("dark_wood", (post[0], 0, post[2]), (0.5, sign_y + 9, 0.5), tile=2)


    # Two palms, each in many places and sizes.
    for n in range(2):
        b.part(f"palm{n}", origin=(0, 0, 0), copies=[(px, 0.0, pz, height / 16.0, 2.4 * i) for i, (px, pz, height) in enumerate(palms) if i % 2 == n])
        palm(b, 0.0, 0.0, 16.0, 3 + n)


def umbrella(b, p, deck, i):
    """A table under a mushroom."""
    b.lathe("foam", (p[0], deck, p[1]), [(0.35, 0), (0.28, 3.4)], 6)
    b.lathe("bench", (p[0], deck + 1.0, p[1]), [(0.9, 0), (0.9, 0.12)], 8, cap="bench")
    cap = [(2.2, 0.25), (2.5, 0.6), (2.3, 1.3), (1.4, 2.0), (0, 2.3)]
    b.lathe(("cap_red", "cap_green", "cap_yellow", "cap_blue")[i % 4], (p[0], deck + 2.7, p[1]), cap, 8, (2, 1))


def build_coasters(b):
    """Models of their own, so the game can spin them. The rim is flat enough to run over."""
    for i, (x, z) in enumerate(COASTERS):
        b.part(f"coaster{i}")
        top = COASTER_TOP - 0.01
        b.lathe("dark_wood", (x, -SINK, z), [(COASTER_RADIUS + 0.3, 0.0), (COASTER_RADIUS, top + SINK)], 40, (20, 0.2))
        b.dome("coaster", (x, top, z), [(COASTER_RADIUS, 0.0), (0.0, 0.0)], 40, mirrored=i == 1)


def build_surroundings(b, shadows):
    b.part("beach")
    outside = rect(-170, -240, 170, 141).difference(FIELD)
    lot = Polygon(offset(FOUL, 23) + [(75, 60), (-75, 60)]).buffer(0).difference(FIELD)
    b.ground([(lot, "paving", 7.0, (240, 228, 210), -0.05), (outside, "sand", 9.0, (255, 244, 214), -0.05)], shadows, shadow_level=0.66)
    b.band("sand", [(-170, 141), (170, 141)], [(-170, 152), (170, 152)], -0.05, -1.2, 9.0, (250, 232, 196))
    for s in (-1, 1):
        b.band("sand", [(s * 170, -240), (s * 170, 141)][::s], [(s * 181, -240), (s * 181, 152)][::s], -0.05, -1.2, 9.0, (250, 232, 196))
    # The shallows go around the beach, with the open sea behind them.
    sea = -0.9
    shore = [(-176, -240), (-176, 143), (176, 143), (176, -240)]
    deep = [(-240, -240), (-240, 200), (240, 200), (240, -240)]
    b.band("sea", shore, deep, sea, sea, 60, lit=False, uv_v=(0.98, 0.0), color=(236, 250, 255))
    b.band("waves", [(-600, 200), (600, 200)], [(-600, 420), (600, 420)], sea, sea, 26, lit=False, color=(120, 190, 220))
    for s in (-1, 1):
        b.band("waves", [(s * 240, -240), (s * 240, 200)][::s], [(s * 600, -240), (s * 600, 200)][::s], sea, sea, 26, lit=False, color=(120, 190, 220))
    b.strip("foam", resample([(170, 145), (-170, 145)], 20), sea, sea + 0.4, 9, lit=False)
    for x, z, width, height in ((-165, 330, 190, 47), (150, 345, 230, 57), (330, 215, 200, 50), (-335, 190, 210, 52)):
        b.card("hills", (x, sea, z), width, height, (-x, -z))


def hazy(rgb):
    """A paler sky, for the clouds and what is above them."""
    return rgb * 0.7 + np.array((150, 192, 226)) * 0.3


def build_sky(b):
    b.part("sky", sky=True)
    low = (178, 222, 246)
    rings = [(330, -30, low), (330, 0, low), (326, 40, (150, 206, 244)), (318, 122, (8, 87, 197)), (200, 230, (4, 74, 178)), (0, 290, (2, 66, 165))]
    n = 24
    rings = [(r, y, tuple(hazy(np.array(c, float)))) for r, y, c in rings]
    for (r0, y0, c0), (r1, y1, c1) in zip(rings, rings[1:]):
        for k in range(n):
            t0, t1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p = [(r0 * math.sin(t0), y0, r0 * math.cos(t0)), (r0 * math.sin(t1), y0, r0 * math.cos(t1)),
                 (r1 * math.sin(t1), y1, r1 * math.cos(t1)), (r1 * math.sin(t0), y1, r1 * math.cos(t0))]
            for tri, colors in (((0, 1, 2), (c0, c0, c1)), ((0, 2, 3), (c0, c1, c1))):
                b.triangle("white", [p[i] for i in tri], [(0.5, 0.5)] * 3, colors, normal=-np.mean([p[i] for i in tri], 0))
    b.part("clouds", sky=True)
    path = [(-318 * math.sin(2 * math.pi * k / 24), 318 * math.cos(2 * math.pi * k / 24)) for k in range(25)]
    b.strip("clouds", path, -4, 128, 666, lit=False, uv_v=(0, 0.985), wrap=(1, 0))


def build_collision():
    c = Collision()
    up = np.array((0, 1.0, 0))

    def ground(area, kind, y=0.0):
        for t in shapely.constrained_delaunay_triangles(area).geoms:
            points = [(x, y, z) for x, z in list(t.exterior.coords)[:3]]
            if t.area > 1e-4:
                c.triangle(points, kind, up)

    def wall(path, low, high, kind):
        """An upright wall that stops what comes from the left of its path."""
        for (ax, az), (bx, bz) in zip(path, path[1:]):
            c.quad((ax, low, az), (bx, low, bz), (bx, high, bz), (ax, high, az), kind, (-(bz - az), 0, bx - ax))

    def slope(inner, outer, y0, y1, kind, normal=up):
        for a, b_, d, e in zip(inner, inner[1:], outer, outer[1:]):
            c.quad((a[0], y0, a[1]), (b_[0], y0, b_[1]), (e[0], y1, e[1]), (d[0], y1, d[1]), kind, normal)

    def tower(x, z, radius, top, kind, sides=8):
        ring = [(x + radius * math.sin(2 * math.pi * k / sides), z + radius * math.cos(2 * math.pi * k / sides)) for k in range(sides + 1)]
        wall(ring[::-1] if Polygon(ring).exterior.is_ccw else ring, 0, top, kind)
        for p, q in zip(ring, ring[1:]):
            c.triangle(((x, top, z), (p[0], top, p[1]), (q[0], top, q[1])), kind, up)

    fair = Polygon([(0, 0), (400, 400), (-400, 400)])
    dirt, _, track = field_areas()
    dirt = unary_union([dirt, track])
    # What stands up from the flat field: the mound and the coasters.
    raised = [((0, 18.4), MOUND, DIRT, 16)]
    raised += [(p, [(COASTER_RADIUS + 0.6, 0.0), (COASTER_RADIUS, COASTER_TOP), (0.0, COASTER_TOP)], GRASS, 24) for p in COASTERS]
    for (x, z), profile, kind, sides in raised:
        rings = [[(x + r * math.sin(2 * math.pi * k / sides), y, z + r * math.cos(2 * math.pi * k / sides)) for k in range(sides + 1)]
                 for r, y in profile]
        for low, high in zip(rings, rings[1:]):
            for k in range(sides):
                c.quad(low[k], low[k + 1], high[k + 1], high[k], kind, up)
    flat = FIELD.difference(unary_union([Polygon([(px, pz) for px, _, pz in ring[:-1]]) for ring in (
        [(x + profile[0][0] * math.sin(2 * math.pi * k / sides), 0, z + profile[0][0] * math.cos(2 * math.pi * k / sides)) for k in range(sides + 1)]
        for (x, z), profile, _, sides in raised)]))
    for area, kind in ((dirt.intersection(flat), DIRT), (flat.difference(dirt), GRASS)):
        ground(area.intersection(fair), kind)
        ground(area.difference(fair), kind | FOUL_SIDE)
    outside = rect(-170, -110, 170, 300).difference(FIELD)
    ground(outside.intersection(fair), STRUCTURE, -0.05)
    ground(outside.difference(fair), STRUCTURE | FOUL_SIDE, -0.05)

    # The Monster keeps the type of a normal wall, so that the Kongs can climb it.
    monster = [MONSTER_END, LEFT_POLE]
    for path, top in ((monster, MONSTER_TOP), ([TRIANGLE, CENTER, MONSTER_END], CENTER_TOP),
                      ([RIGHT_CENTER, BULLPEN, TRIANGLE], BULLPEN_TOP), ([RIGHT_POLE, RIGHT, RIGHT_CENTER], RIGHT_TOP)):
        wall(path, 0, top, WALL)
        depth = 5.5 if path == monster else 0.95
        slope(path, offset(path, depth), top + 0.5, top + 0.5, STRUCTURE)
        wall(path, top, top + 0.5, STRUCTURE)
        wall(offset(path, depth)[::-1], 0, top + 0.5, STRUCTURE)
    for p, q in ((MONSTER_END, offset(monster, 5.5)[0]),):
        c.quad((p[0], CENTER_TOP, p[1]), (q[0], CENTER_TOP, q[1]), (q[0], MONSTER_TOP, q[1]), (p[0], MONSTER_TOP, p[1]), STRUCTURE, (1, 0, 0.5))
    end = offset([BULLPEN, TRIANGLE, CENTER], 0.95)[1]
    c.quad((TRIANGLE[0], 0, TRIANGLE[1]), (end[0], 0, end[1]), (end[0], CENTER_TOP, end[1]), (TRIANGLE[0], CENTER_TOP, TRIANGLE[1]), STRUCTURE, (0.7, 0, -0.7))

    foul = STRUCTURE | FOUL_SIDE
    wall(FOUL, 0, FOUL_TOP, UNCLIMBABLE | FOUL_SIDE)
    inner = FOUL[1:-1]
    # The rows are ramps: up to the balcony, its front, the upper rows, the roof.
    slope(FOUL, offset(FOUL, 0.6), FOUL_TOP, FOUL_TOP, foul)
    slope(offset(inner, 0.6), offset(inner, 9.6), 2.2, 7.4, foul)
    wall(offset(inner, 7.2), 11.3, 12.6, foul)
    slope(offset(inner, 7.4), offset(inner, 14.9), 12.4, 16.9, foul)
    wall(offset(inner, 14.9), 7.4, 23.0, foul)
    slope(offset(inner, 5.6), offset(inner, 16.5), 19.5, 24.1, foul)
    wall(offset(inner, 5.6), 18.7, 19.5, foul)

    # The rows around the poles. What is past the right pole is fair.
    right, left = corner_paths()
    depth = 0.6 + 1.5 * CORNER_ROWS
    high = 2.2 + 0.95 * CORNER_ROWS
    for path, slant, spans in ((right, CORNER_SLANT, ((0, 2, foul), (1, 4, STRUCTURE))), (left, 0, ((0, 2, foul),))):
        front, back = slanted(path, 0.95, slant), slanted(path, depth, slant)
        for first, last, kind in spans:
            slope(front[first:last], back[first:last], 2.7, high, kind)
            wall(back[first:last], high, high + 3.0, kind)

    # The rowdy seats, the mug with its tap, and the big Pianta.
    path = rowdy_path()
    wall(path, 0, 3.4, STRUCTURE)
    slope(path, offset(path, 13.2), 3.6, 11.6, STRUCTURE)
    wall(offset(path, 13.2), 11.6, 16.0, STRUCTURE)
    tower(*MUG, 6.0, 21.0, STRUCTURE)
    tower(MUG[0] + 12.5, MUG[1], 1.8, 31.0, STRUCTURE)
    tower(*PIANTA, 6.5, 23.0, STRUCTURE)
    # The poles, a little inside the corners so that they belong to fair ground.
    for (x, z), low, top in ((LEFT_POLE, MONSTER_TOP, 24.0), (RIGHT_POLE, RIGHT_TOP, 19.0)):
        r = 0.35
        square = [(x - r, z - r), (x - r, z + r), (x + r, z + r), (x + r, z - r), (x - r, z - r)]
        for (ax, az), (bx, bz) in zip(square, square[1:]):
            c.quad((ax, low, az), (bx, low, bz), (bx, top, bz), (ax, top, az), FOUL_LINE, ((ax + bx) / 2 - x, 0, (az + bz) / 2 - z))
    return c


FORMATS = {name: (CI8, False) for name in ("scoreboard", "crowd0", "crowd1", "crowd2", "fans", "foam_drip", "bunting", "awning",
                                           "keg_head", "bulb", "glass", "sail_yellow", "sail_orange", "grass_edge", "palm_leaf",
                                           "foam_line", "plate", "hills")}  # the others are CMPR
MIPMAPS = ("stalls", "ads", "grass", "floor", "beer", "sand", "paving", "barrel_wall", "thatch", "timber", "monster", "waves")


# The pictures that the game changes come first in the file. The fans are written anew from the sheet with the
# fans, so those share their colors.
CROWD = ("crowd0", "crowd1", "crowd2", "fans")
FIRST = CROWD + ("scoreboard",)


def lay_ground(parts):
    """Lowers the field a little, and what stands on it with it."""
    for part in parts:
        for corners in part.groups.values():
            for i, ((x, y, z), uv, color) in enumerate(corners):
                if part.name.startswith("field"):
                    corners[i] = ((x, y - SINK, z), uv, color)
                elif part.name in ("walls", "stands", "bleachers", "landmarks") and abs(y) < 1e-6:
                    corners[i] = ((x, -0.06, z), uv, color)


def rowdy_path():
    """The front of the seats behind the bullpens."""
    path = offset([RIGHT_CENTER, BULLPEN, TRIANGLE], 8.5)
    return [(path[0][0] + 3.0, path[0][1] - 3.5), path[1], path[2]]


def vendor_ways():
    """Where those who sell beer go up and down, (x, y, z) at both ends: two aisles and the deck of the Monster.
    src/game/mods/pinthouse.c has the far ends."""
    foul = FOUL[1:-1]
    ways = []
    for k in (1, 7):
        p, n = aisle(foul, k, 0.5)
        ways.append([(p[0] + n[0] * d, y, p[1] + n[1] * d) for d, y in ((3.0, 3.5), (9.0, 7.2))])
    p, q = offset([MONSTER_END, LEFT_POLE], 3.6)
    ways.append([(p[0] + (q[0] - p[0]) * t, MONSTER_TOP + 0.7, p[1] + (q[1] - p[1]) * t) for t in (0.06, 0.94)])
    return ways


def rowdy_seats():
    """Where the rowdy Piantas stand in the first and the third row, (x, y, z)."""
    path = rowdy_path()
    seats = []
    for i, p in enumerate(resample([np.add(path[0], (-1.6, 1.2)), path[1], np.add(path[2], (1.6, -0.6))], 6.0)):
        row = 2 if i % 2 else 0
        out = np.array(p) / np.linalg.norm(p) * (1.0 + 2.2 * row)
        seats.append((p[0] + out[0], 3.4 + 1.6 * row, p[1] + out[1]))
    return seats


def build(game):
    b = Builder(sun=(0.5, 1.0, -0.62))
    foul = FOUL[1:-1]
    shapes = []
    for (p, q), (r, s) in zip(zip(foul, foul[1:]), zip(offset(foul, 16.5), offset(foul, 16.5)[1:])):
        shapes.append(b.shadow_of([(*p[:1], 2, p[1]), (q[0], 2, q[1]), (r[0], 24, r[1]), (s[0], 24, s[1]), (r[0], 0, r[1]), (s[0], 0, s[1])]))
    for path in corner_paths():
        for p, q in zip(path, path[1:]):
            shapes.append(b.shadow_of([(v[0], y, v[1]) for v in (p, q) for y in (0, 3.0)]))
    shapes.append(b.shadow_of([(LEFT_POLE[0], y, LEFT_POLE[1]) for y in (0, MONSTER_TOP)] + [(MONSTER_END[0], y, MONSTER_END[1]) for y in (0, MONSTER_TOP)]))
    for path, height in (([TRIANGLE, CENTER, MONSTER_END], CENTER_TOP), ([RIGHT_CENTER, BULLPEN, TRIANGLE], BULLPEN_TOP), ([RIGHT_POLE, RIGHT, RIGHT_CENTER], RIGHT_TOP)):
        for p, q in zip(path, path[1:]):
            shapes.append(b.shadow_of([(p[0], y, p[1]) for y in (0, height)] + [(q[0], y, q[1]) for y in (0, height)]))
    shadows = unary_union(shapes)
    build_sky(b)
    build_surroundings(b, shadows)
    build_field(b, shadows)
    build_coasters(b)
    build_walls(b)
    ends, y = build_stands(b)
    build_dugouts(b)
    build_town(b)
    build_lights(b)
    build_moving(b)
    build_landmarks(b, ends, y)
    build_rowdies(b, Character(game.file("pianta_blue/model_lod")), read_animation(game.file("pianta_blue/anim_fielding"), THROW_FAR))
    lay_ground(b.parts)
    images = textures(game)
    for name, amounts in SOFT.items():
        images[name] = soften(images[name], *amounts)
    images["timber"] = images["timber"].resize((128, 128), Image.LANCZOS)  # only seen from far away
    clouds = np.asarray(images["clouds"].convert("RGBA")).astype(float)
    images["clouds"] = Image.fromarray(np.dstack([np.clip(hazy(clouds[..., :3]), 0, 255), clouds[..., 3]]).astype(np.uint8))
    for number in range(3):
        images[f"pianta{number}"] = game("pianta_blue/model_lod", number)
    for color in PIANTA_SKINS[1:]:
        images[f"pianta0_{color}"] = game(f"pianta_{color}/model_lod", 0)
    images["white"] = Image.new("RGBA", (8, 8), (255, 255, 255, 255))
    return b, {name: (img, *FORMATS.get(name, (CMPR, name in MIPMAPS))) for name, img in images.items()}
