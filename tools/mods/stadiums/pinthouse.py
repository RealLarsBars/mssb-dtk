"""The Pianta Pinthouse: Fenway Park's walls at 85% of their distance, as a beer hall by the sea."""

import math
import random

import numpy as np
import shapely
from PIL import Image
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

from mesh import Builder, offset, resample
from pinthouse_textures import own_textures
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

BASE = 19.4  # x and z of first base
COASTER = (-2.0, 74.0)
COASTER_RADIUS = 9.0

FOAM = (330, 318, 290)  # over 255, so that foam stays bright in the shade
WOOD, AMBER, PLASTER = (255, 226, 190), (255, 214, 160), (318, 298, 262)


def crowd_textures(game):
    """Rows of cheering Piantas with their mugs, put together from the game's own crowd pictures."""
    sheet = game("mario_stadium", 2)
    pink = sheet.crop((0, 64, 58, 126)), sheet.crop((194, 192, 256, 254))
    blue = sheet.crop((134, 62, 186, 126)), sheet.crop((62, 192, 128, 254))
    small = [sheet.crop(b) for b in ((0, 0, 32, 64), (128, 0, 160, 64), (96, 0, 128, 64), (66, 64, 94, 126))]

    def recolor(img, order, gain):
        a = np.asarray(img).astype(float)
        skirt = (a[..., 1] > a[..., 0] * 1.15) & (a[..., 1] > a[..., 2] * 1.15)
        b = np.clip(a[..., order] * gain, 0, 255)
        b[skirt] = a[skirt][:, :3]
        return Image.fromarray(np.dstack([b, a[..., 3]]).astype(np.uint8))
    yellow = [recolor(i, [0, 0, 1], (1.2, 1.04, 0.42)) for i in pink]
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
    out = {}
    lines = (("p", "s", "b", "y", "p", "b"), ("b", "p", "s", "y", "b", "p"), ("y", "b", "p", "s", "p", "b"))
    for n, line in enumerate(lines):
        rng = random.Random(n)
        img = Image.new("RGBA", (256, 64))
        for i, kind in enumerate(line):
            fan = {"p": pink, "b": blue, "y": yellow}.get(kind)
            fan = rng.choice(fan) if fan else rng.choice(small)
            x, y = i * 43 - 8 + rng.randint(-3, 3), 64 - fan.height + rng.randint(-1, 3)
            for wrap in (0, 256, -256):
                layer = Image.new("RGBA", img.size)
                layer.paste(fan, (x + wrap, y))
                if kind != "s":
                    layer.paste(beer, (x + wrap + (0 if i % 2 else fan.width - 14), y + 2 + rng.randint(0, 0)), beer)
                img.alpha_composite(layer)
        out[f"crowd{n}"] = img
    return out


def textures(game):
    """game(stadium, number) gives one of the original textures."""
    out = own_textures()
    out.update(crowd_textures(game))
    for name, (stadium, number) in {
        "grass": ("mario_stadium", 12), "dirt": ("mario_stadium", 11), "sand": ("mario_stadium", 115),
        "chalk": ("mario_stadium", 20), "plate": ("mario_stadium", 21), "base": ("mario_stadium", 22),
        "clouds": ("yoshi_park", 1), "sea": ("mario_stadium", 116),
        "waves": ("mario_stadium", 127), "hills": ("mario_stadium", 130), "island": ("mario_stadium", 131),
        "palm_leaf": ("mario_stadium", 70), "palm_trunk": ("mario_stadium", 71),
        "paving": ("peach_garden", 44),
    }.items():
        out[name] = game(stadium, number)
    return out


def rect(x0, z0, x1, z1):
    return Polygon([(x0, z0), (x1, z0), (x1, z1), (x0, z1)])


def field_areas():
    """The dirt, the turf inside the bases and the warning track."""
    home = Point(0, 0).buffer(4.0, 24)
    infield = Point(0, 18.4).buffer(29.0, 48).intersection(
        Polygon([(0, -3), (60, 57), (60, 80), (-60, 80), (-60, 57)]))
    inner = 1.3
    diamond = Polygon([(0, inner), (BASE - inner, BASE), (0, 2 * BASE - inner), (-(BASE - inner), BASE)])
    corners = unary_union([Point(p).buffer(3.6, 20) for p in ((0, 0), (BASE, BASE), (0, 2 * BASE), (-BASE, BASE))])
    mound = Point(0, 18.4).buffer(2.75, 24)
    turf = diamond.difference(corners).difference(mound)
    lanes = unary_union([LineString([(0, 0), (s * BASE, BASE)]).buffer(1.6) for s in (1, -1)])
    dirt = unary_union([infield, home, lanes]).difference(turf)
    track = FIELD.difference(FIELD.buffer(-3.8, join_style=2))
    return dirt, turf, track


def build_field(b, shadows):
    b.part("field", shadow=True)
    dirt, turf, track = field_areas()
    lawn = FIELD.difference(track).difference(dirt)
    stripes = [(rect(-70 + 14 * i, -30, -63 + 14 * i, 115), 0.84) for i in range(11)]
    b.ground([(dirt, "dirt", 5.0, (255, 236, 220), 0), (track, "dirt", 5.0, (244, 220, 200), 0), (lawn, "grass", 5.0, (255, 255, 235), 0)],
             shadows, stripes)

    # Grass blades that lap over the edges of the dirt.
    b.part("field_edges", shadow=True)
    for area in (lawn, turf):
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
                    nx, nz = (q[1] - p[1]) / length * outward, -(q[0] - p[0]) / length * outward
                    u2, w = u + length / 2.6, 0.5
                    level = 0.6 if shadows.covers(Point((p[0] + q[0]) / 2, (p[1] + q[1]) / 2)) else 1.0
                    color = tuple(np.array((255, 255, 235)) * level * 0.96)
                    y = 0.015
                    b.quad("grass_edge", (p[0] + nx * w, y, p[1] + nz * w), (q[0] + nx * w, y, q[1] + nz * w),
                           (q[0], y, q[1]), (p[0], y, p[1]), (u, 0.04, u2, 0.95), color, wrap=(1, 0), normal=(0, 1, 0))
                    u = u2

    b.part("field_lines", shadow=True)
    y, chalk = 0.02, (255, 255, 255)

    def line(x0, z0, x1, z1, width):
        length = math.hypot(x1 - x0, z1 - z0)
        nx, nz = -(z1 - z0) / length * width / 2, (x1 - x0) / length * width / 2
        b.quad("chalk", (x0 - nx, y, z0 - nz), (x1 - nx, y, z1 - nz), (x1 + nx, y, z1 + nz), (x0 + nx, y, z0 + nz),
               (0, 0.1, length / 2, 0.9), chalk, wrap=(1, 0), normal=(0, 1, 0))
    for s in (1, -1):
        pole = RIGHT_POLE if s > 0 else LEFT_POLE
        line(s * 1.2, 1.2, pole[0], pole[1], 0.26)
        for x in (0.75, 2.05):
            line(s * x, -1.0, s * x, 1.7, 0.16)
        for z in (-1.0, 1.7):
            line(s * 0.75, z, s * 2.05, z, 0.16)
    line(-0.75, -2.6, 0.75, -2.6, 0.16)
    for s in (1, -1):
        line(s * 0.75, -2.6, s * 0.75, -1.3, 0.16)
    c = tuple(np.array(chalk) * b.light((0, 1, 0)))
    corners = [(-0.58, 1.17), (0.58, 1.17), (0.58, 0.6), (0.0, 0.02), (-0.58, 0.6)]
    for i in range(1, 4):
        tri = [corners[0], corners[i], corners[i + 1]]
        b.triangle("plate", [(x, 0.03, z) for x, z in tri], [((x + 0.58) / 1.16, (1.17 - z) / 1.15) for x, z in tri], (c, c, c), (0, 0), (0, 1, 0))

    # The mound and the bases.
    b.lathe("dirt", (0, 0, 18.4), [(2.75, 0), (1.9, 0.14), (0.9, 0.25), (0, 0.25)], 20, (6, 1), (255, 232, 214))
    b.box("base", (0, 0.24, 18.4), (0.7, 0.05, 0.2), tile=1)
    for x, z in ((BASE - 0.35, BASE), (0, 2 * BASE), (-BASE + 0.35, BASE)):
        b.box("base", (x, 0, z), (0.55, 0.14, 0.55), math.pi / 4, tile=0.55)


def barrel_fence(b, path, top):
    """Barrel staves with a head of foam that runs over the edge."""
    b.strip("barrel_wall", path, 0, top, top * 2, dark=(0.72, 1.05), color=(255, 240, 220))
    b.strip("foam_drip", offset(path, -0.06), top - 1.25, top + 0.02, 5.2, wrap=(1, 0), dark=(0.94, 1), lit=False)
    # The head is rounded: up, over and down the back.
    ring = [(-0.10, 0.0), (-0.22, 0.22), (-0.05, 0.48), (0.4, 0.6), (0.85, 0.46), (0.95, 0.0)]
    for (o0, y0), (o1, y1) in zip(ring, ring[1:]):
        b.band("foam", offset(path, o0), offset(path, o1), top + y0, top + y1, 3.0, FOAM, both_sides=y1 - y0 > 0.2)
    b.strip("dark_wood", offset(path, 0.9)[::-1], 0, top, 4)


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

    def board(tex, middle, y, width, height, out=0.12):
        c = az + along * middle
        b.card(tex, (c[0] + facing[0] * out, y, c[1] + facing[1] * out), width, height, facing, color=(255, 255, 255))
    board("scoreboard", 17.0, 1.0, 22.0, 5.5)
    board("beer_menu", 36.5, 1.0, 9.0, 9.0)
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

    # The foul side: low wooden boards with a padded amber rail.
    b.strip("dark_wood", FOUL, 0, FOUL_TOP, 3.0, dark=(0.7, 1.15), color=(255, 230, 205))
    b.band("brass", FOUL, offset(FOUL, 0.35), FOUL_TOP, FOUL_TOP, 2.0)


def stand(b, path, rows, low, rise, run, setback, crowd_height, seed, extra_dark=1.0):
    """Rows of long beer hall benches with a crowd. Returns the path and height of the top row's back."""
    rng = random.Random(seed)
    y, d = low, setback
    for row in range(rows):
        front, back = offset(path, d), offset(path, d + run)
        level = extra_dark * (0.86 + 0.14 * row / max(1, rows - 1))
        tint = tuple(int(v * level) for v in WOOD)
        b.strip("bench", front, y - rise, y, 4.0, color=tint, dark=(0.6, 0.95))
        b.band("bench", front, back, y, y, 4.0, tint)
        bright = int(250 * level)
        # Each stretch of a row gets another picture, so that no pattern shows.
        seats = resample(offset(path, d + run * 0.55), crowd_height * 4)
        for p, q in zip(seats, seats[1:]):
            tile = math.dist(p, q)
            b.strip(f"crowd{rng.randrange(3)}", [p, q], y - 0.05, y + crowd_height, tile, color=(bright,) * 3, lit=False,
                    start=rng.random(), wrap=(1, 0), dark=(0.8, 1.0))
        y += rise
        d += run
    return offset(path, d), y - rise


def build_stands(b):
    b.part("stands")
    foul = FOUL[1:-1]
    # The lower rows, a timber balcony with the upper rows, then the thatched roof.
    top, y = stand(b, foul, 6, 2.2, 0.95, 1.5, 0.6, 2.3, 1)
    b.strip("timber", top, y, y + 5.2, 5.2, uv_v=(0, 0.5), dark=(0.7, 1.0), color=PLASTER)
    balcony = offset(foul, 7.2)
    deck = y + 4.4
    b.strip("bench", balcony, deck, deck + 1.3, 5, color=AMBER, dark=(0.8, 1.05))
    b.strip("bunting", offset(balcony, -0.1), deck - 0.6, deck + 0.7, 6.0, wrap=(1, 0), lit=False)
    b.band("dark_wood", balcony, offset(foul, 9.8), deck, deck, 4, color=(150, 150, 150), lit=False, under=True)
    top, y = stand(b, foul, 5, deck + 1.0, 1.05, 1.5, 7.4, 2.3, 2, 0.92)
    b.strip("timber", top, y - 1, y + 6.0, 7.0, uv_v=(0, 1), dark=(0.8, 0.8), color=PLASTER)
    eave, ridge = offset(foul, 5.6), offset(foul, 16.5)
    roof = y + 3.0
    b.band("thatch", eave, ridge, roof, roof + 4.6, 5.0, (255, 246, 224))
    b.band("dark_wood", offset(foul, 5.65), ridge, roof - 0.35, roof + 4.2, 4, color=(120, 104, 92), lit=False, under=True)
    b.strip("thatch", eave, roof - 0.8, roof + 0.02, 5.0, uv_v=(0, 0.25), dark=(0.7, 1))
    b.strip("timber", ridge[::-1], 0, roof + 4.6, 14, uv_v=(0, 1.6))
    b.band("thatch", ridge, offset(foul, 22), roof + 4.6, roof + 1, 5.0, (240, 226, 200))
    for p in resample(offset(foul, 6.6), 11):
        b.box("dark_wood", (p[0], deck, p[1]), (0.45, roof - deck + 0.3, 0.45), tile=2, color=(255, 230, 205))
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

    # The rowdy seats behind the bullpens, with bigger Piantas.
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
    # Two posts with the sign between them, over the last row.
    left, right = np.array(top[2]), np.array(top[0])
    middle = np.array(top[1])
    f = -middle / np.linalg.norm(middle)
    side = np.array((-f[1], f[0]))
    for s in (-1, 1):
        p = middle + side * s * 11 + f * 0.4 * -1
        b.box("dark_wood", (p[0], 0, p[1]), (0.9, y + 11.5, 0.9), math.atan2(f[0], f[1]), tile=3, color=(255, 230, 205))
        b.lathe("foam", (p[0], y + 11.3, p[1]), [(0.2, 0), (0.9, 0.3), (0.8, 1.0), (0, 1.3)], 8, color=FOAM)
    b.card("sign", (middle[0] + f[0] * 0.3, y + 4.4, middle[1] + f[1] * 0.3), 22.0, 5.5, f)
    b.card("dark_wood", (middle[0] - f[0] * 0.1, y + 4.4, middle[1] - f[1] * 0.1), 22.0, 5.5, -f, (0, 0, 5, 1), wrap=(1, 1))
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
    points, sides = [], 7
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
    b.lathe("barrel_wall", start, [(radius * 0.84, 0), (radius * 0.98, length * 0.3), (radius * 0.98, length * 0.7), (radius * 0.84, length)], 12, (1.5, 1), axis=axis)
    if cap:
        b.disc("keg_head", start + axis * length, radius * 0.86, axis, 14)


def pint(b, x, z, base, top, height, fill=0.84, head=0.09):
    """A tapered glass of beer: the beer, its foam, then the clear rim."""
    def r(t):
        return base + (top - base) * t
    b.lathe("beer", (x, 0.4, z), [(r(0.0) * 0.97, 0), (r(fill) * 0.97, height * fill)], 20, (2, 1), lit=False, color=(250, 244, 236))
    b.lathe("steel", (x, 0, z), [(r(0) * 1.06, 0), (r(0) * 1.06, 0.5), (r(0) * 0.98, 0.9)], 20, (3, 0.5))
    f, t = height * fill, fill + head
    b.lathe("foam", (x, 0.4, z), [(r(fill) * 0.975, f), (r(t) * 1.0, height * t), (r(t) * 0.8, height * t + base * 0.55), (r(t) * 0.3, height * t + base * 0.8), (0, height * t + base * 0.8)], 20, (5, 2), color=FOAM)
    b.lathe("glass", (x, 0.4, z), [(r(t), height * t), (r(1) * 1.02, height)], 20, (2, 1), lit=False)


def build_landmarks(b, sign_ends, sign_y):
    b.part("landmarks")
    # The giant tap that fills a pint behind center field.
    x, z = -9.0, 121.0
    pint(b, x, z, 4.0, 5.6, 21.0)
    px = x + 11.5
    b.lathe("brass", (px, 0, z), [(2.6, 0), (2.6, 1.0), (1.5, 1.8), (1.25, 28.0), (1.25, 28.0)], 16, (1, 1), cap="brass")
    b.lathe("brass", (px, 27.0, z), [(1.9, 0), (2.1, 0.9), (1.9, 1.8), (1.9, 3.4), (0.8, 4.0)], 16)
    b.lathe("brass", (px, 28.6, z), [(1.15, 0), (1.15, 9.4)], 14, axis=(-1, 0, 0))
    b.lathe("brass", (px - 9.6, 29.8, z), [(1.35, 0), (1.35, 2.4), (0.85, 3.9), (0.7, 5.4)], 14, axis=(-0.12, -1, 0))
    b.lathe("red", (px, 31.0, z), [(0.6, 0), (0.75, 1.0), (1.5, 6.0), (1.7, 8.0), (1.2, 9.0), (0, 9.3)], 14, color=(255, 255, 255))
    b.lathe("brass", (px, 30.6, z), [(0.95, 0), (0.95, 0.8), (0.55, 1.1)], 12)
    b.disc("keg_head", (px, 36.6, z - 1.72), 1.15, (0, 0.05, -1), 14)
    # The beer it pours.
    b.lathe("beer", (px - 10.25, 24.6, z), [(0.42, 0), (0.55, 5.6)], 8, (0.5, 1.5), axis=(0.03, -1, 0), lit=False)

    # The right field foul pole is a pint glass, the left one is brass with a foam cap.
    pint(b, RIGHT_POLE[0] + 1.1, RIGHT_POLE[1] + 0.6, 0.85, 1.35, 9.0)
    b.lathe("brass", (RIGHT_POLE[0] + 0.1, 0, RIGHT_POLE[1] + 0.1), [(0.16, 0), (0.16, 19)], 8, color=(400, 380, 160))
    b.lathe("brass", (LEFT_POLE[0] - 0.1, 0, LEFT_POLE[1] + 0.1), [(0.2, 0), (0.2, 24)], 8, color=(400, 380, 160))
    for p, y in ((RIGHT_POLE, 19), (LEFT_POLE, 24)):
        b.lathe("foam", (p[0], y - 0.2, p[1]), [(0.2, 0), (0.6, 0.3), (0.55, 0.8), (0, 1.1)], 8, color=FOAM)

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

    # The outdoor bar behind the right field corner: a long counter with three taps under a thatched roof.
    a, c = np.array(offset([RIGHT_POLE, RIGHT], 5.0)[0]), np.array(offset([RIGHT_POLE, RIGHT], 5.0)[1])
    middle, along = (a + c) / 2 + np.array((1.5, 1.5)), (c - a) / np.linalg.norm(c - a)
    yaw = math.atan2(along[0], along[1])
    bar = 15.0

    def spot(s, d):  # s along the bar, d toward the field
        return middle + along * s + np.array((-along[1], along[0])) * d
    b.box("barrel_wall", (*(lambda p: (p[0], 0, p[1]))(middle),), (1.8, 4.2, bar), yaw, tile=4.2)
    b.box("bench", (middle[0], 4.2, middle[1]), (2.8, 0.3, bar + 1.0), yaw, tile=4, color=(255, 240, 220))
    for s, color in ((-4.5, "red"), (0, "green"), (4.5, "blue")):
        p = spot(s, 0)
        b.lathe("brass", (p[0], 4.5, p[1]), [(0.45, 0), (0.26, 0.25), (0.26, 2.0), (0.34, 2.1), (0.34, 2.4)], 10)
        q = spot(s, 0.9)
        b.beam("brass", (p[0], 6.3, p[1]), (q[0], 6.2, q[1]), 0.28)
        b.beam("brass", (q[0], 6.3, q[1]), (q[0], 5.7, q[1]), 0.26)
        b.lathe(color, (p[0], 6.8, p[1]), [(0.12, 0), (0.42, 1.5), (0.3, 1.9), (0, 2.0)], 8)
    for s in (-6.6, -2.8, -1.7, 1.8, 2.8, 6.5):
        p = spot(s, 0.8)
        b.lathe("beer", (p[0], 4.5, p[1]), [(0.36, 0), (0.4, 0.9)], 9, (1, 1), lit=False)
        b.lathe("foam", (p[0], 5.35, p[1]), [(0.42, 0), (0.5, 0.2), (0.3, 0.45), (0, 0.5)], 9, color=FOAM)
    for s in (-bar / 2, bar / 2):
        for d in (-2.6, 1.6):
            p = spot(s, d)
            b.box("dark_wood", (p[0], 0, p[1]), (0.4, 9.6, 0.4), yaw, tile=2, color=(255, 230, 205))
    ends = [spot(s, 0) for s in (-bar / 2 - 1.2, bar / 2 + 1.2)]
    front, back = [spot(s, 3.0) for s in (-bar / 2 - 1.2, bar / 2 + 1.2)], [spot(s, -3.6) for s in (-bar / 2 - 1.2, bar / 2 + 1.2)]
    b.band("thatch", front, ends, 9.0, 12.2, 5)
    b.band("thatch", back, ends, 9.0, 12.2, 5)
    fans = [spot(s, -2.0) for s in (-bar / 2, bar / 2)]
    b.strip("crowd1", fans, 1.6, 7.4, 23.0, lit=False, wrap=(1, 0), color=(235, 235, 235))

    # Tables with umbrellas on the Monster, and its row of palms.
    monster = [MONSTER_END, LEFT_POLE]
    seats = resample(offset(monster, 2.0), 7.6)
    rng = random.Random(5)
    deck = MONSTER_TOP + 0.7
    for i, p in enumerate(seats[1:-1]):
        b.lathe("dark_wood", (p[0], deck, p[1]), [(0.12, 0), (0.12, 3.4)], 6)
        b.lathe("bench", (p[0], deck + 1.0, p[1]), [(0.9, 0), (0.9, 0.12)], 10, cap="bench")
        b.lathe(("red", "green", "blue")[i % 3], (p[0], deck + 3.0, p[1]), [(1.9, 0), (1.0, 0.7), (0, 1.1)], 10)
    line = offset(monster, 1.3)
    for p, q in zip(resample(line, 9.2), resample(line, 9.2)[1:]):
        b.strip(f"crowd{rng.randrange(3)}", [p, q], deck, deck + 2.4, 9.2, lit=False, wrap=(1, 0), start=rng.random())
    for i, p in enumerate(resample(offset(monster, 11.0), 8.0)):
        palm(b, p[0] + rng.uniform(-1.5, 1.5), p[1] + rng.uniform(-1.5, 1.5), rng.uniform(17, 22), i)
    for i, (px, pz) in enumerate(((-31, 112), (-24, 118), (20, 128), (28, 133), (-44, 116), (74, 92), (82, 82), (78, 66), (86, 60), (-86, 70), (-78, 84), (66, 104))):
        palm(b, px, pz, rng.uniform(11, 17), 40 + i)

    # Bulbs from the sign to the poles and over the bleachers.
    p, q = sign_ends
    string_lights(b, (p[0], sign_y + 9, p[2]), (2.5, 24.0, 121.0), 3.5, 14)
    string_lights(b, (q[0], sign_y + 9, q[2]), (RIGHT_POLE[0], 18.6, RIGHT_POLE[1]), 3.5, 16)
    for post in (p, q):
        b.box("dark_wood", (post[0], 0, post[2]), (0.5, sign_y + 9, 0.5), tile=2)


def build_coaster(b):
    """Its own model, so the game can spin it. The rim is flat enough to run over."""
    b.part("coaster")
    b.lathe("dark_wood", (COASTER[0], 0, COASTER[1]), [(COASTER_RADIUS + 0.25, 0.0), (COASTER_RADIUS, 0.05)], 40, (20, 0.2))
    b.disc("coaster", (COASTER[0], 0.05, COASTER[1]), COASTER_RADIUS, (0, 1, 0), 40, (255, 250, 240))


def build_surroundings(b, shadows):
    b.part("beach")
    outside = rect(-170, -110, 170, 141).difference(FIELD)
    lot = Polygon(offset(FOUL, 23) + [(75, 60), (-75, 60)]).buffer(0).difference(FIELD)
    b.ground([(lot, "paving", 7.0, (240, 228, 210), -0.05), (outside, "sand", 9.0, (255, 244, 214), -0.05)], shadows, shadow_level=0.66)
    b.band("sand", [(-170, 141), (170, 141)], [(-170, 152), (170, 152)], -0.05, -1.2, 9.0, (250, 232, 196))
    sea = -0.9
    b.band("sea", [(-320, 146), (0, 143), (320, 146)], [(-320, 200), (0, 200), (320, 200)], sea, sea, 60, lit=False, uv_v=(0.98, 0.0), color=(236, 250, 255))
    b.band("waves", [(-600, 200), (600, 200)], [(-600, 420), (600, 420)], sea, sea, 26, lit=False, color=(120, 190, 220))
    for s in (-1, 1):
        b.band("waves", [(s * 170, -110), (s * 170, 146)], [(s * 420, -110), (s * 420, 200)], sea, sea, 26, lit=False, color=(120, 190, 220))
    b.strip("foam", resample([(170, 145), (-170, 145)], 20), sea, sea + 0.4, 9, lit=False)
    b.card("island", (-150, sea, 330), 170, 48, (0.35, -1), color=(215, 232, 240))
    b.card("hills", (150, sea, 380), 300, 40, (-0.3, -1), color=(225, 238, 246))
    for x, z, size, tex in ((-52, 190, 17, "sail_yellow"), (38, 215, 15, "sail_orange"), (-100, 230, 15, "sail_orange"), (95, 185, 14, "sail_yellow"), (-24, 260, 13, "sail_yellow")):
        b.card(tex, (x, sea - 0.6, z), size, size, (-x, -z))


def build_sky(b):
    b.part("sky", sky=True)
    low = (178, 222, 246)
    rings = [(330, -30, low), (330, 0, low), (326, 40, (150, 206, 244)), (318, 122, (8, 87, 197)), (200, 230, (4, 74, 178)), (0, 290, (2, 66, 165))]
    n = 24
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
    for area, kind in ((dirt, DIRT), (FIELD.difference(dirt), GRASS)):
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

    # The rowdy seats, the pint with its tap, and the bar.
    path = rowdy_path()
    wall(path, 0, 3.4, STRUCTURE)
    slope(path, offset(path, 13.2), 3.6, 11.6, STRUCTURE)
    wall(offset(path, 13.2), 11.6, 16.0, STRUCTURE)
    tower(-9.0, 121.0, 4.8, 23.0, STRUCTURE)
    tower(2.5, 121.0, 1.4, 31.0, STRUCTURE)
    # The poles, a little inside the corners so that they belong to fair ground.
    for (x, z), low, top in ((LEFT_POLE, MONSTER_TOP, 24.0), (RIGHT_POLE, RIGHT_TOP, 19.0)):
        r = 0.35
        square = [(x - r, z - r), (x - r, z + r), (x + r, z + r), (x + r, z - r), (x - r, z - r)]
        for (ax, az), (bx, bz) in zip(square, square[1:]):
            c.quad((ax, low, az), (bx, low, bz), (bx, top, bz), (ax, top, az), FOUL_LINE, ((ax + bx) / 2 - x, 0, (az + bz) / 2 - z))
    return c


FORMATS = {name: (CI8, False) for name in ("scoreboard", "beer_menu", "sign", "coaster", "crowd0", "crowd1", "crowd2", "foam_drip", "bunting",
                                           "keg_head", "bulb", "glass", "sail_yellow", "sail_orange", "grass_edge", "palm_leaf", "clouds",
                                           "chalk", "plate", "island", "hills", "beer")}
MIPMAPS = ("grass", "dirt", "sand", "paving", "barrel_wall", "thatch", "timber", "monster", "waves")


def rowdy_path():
    """The front of the seats behind the bullpens."""
    path = offset([RIGHT_CENTER, BULLPEN, TRIANGLE], 8.5)
    return [(path[0][0] + 3.0, path[0][1] - 3.5), path[1], path[2]]


def build(game):
    b = Builder(sun=(0.5, 1.0, -0.62))
    foul = FOUL[1:-1]
    shapes = []
    for (p, q), (r, s) in zip(zip(foul, foul[1:]), zip(offset(foul, 16.5), offset(foul, 16.5)[1:])):
        shapes.append(b.shadow_of([(*p[:1], 2, p[1]), (q[0], 2, q[1]), (r[0], 24, r[1]), (s[0], 24, s[1]), (r[0], 0, r[1]), (s[0], 0, s[1])]))
    shapes.append(b.shadow_of([(LEFT_POLE[0], y, LEFT_POLE[1]) for y in (0, MONSTER_TOP)] + [(MONSTER_END[0], y, MONSTER_END[1]) for y in (0, MONSTER_TOP)]))
    for path, height in (([TRIANGLE, CENTER, MONSTER_END], CENTER_TOP), ([RIGHT_CENTER, BULLPEN, TRIANGLE], BULLPEN_TOP), ([RIGHT_POLE, RIGHT, RIGHT_CENTER], RIGHT_TOP)):
        for p, q in zip(path, path[1:]):
            shapes.append(b.shadow_of([(p[0], y, p[1]) for y in (0, height)] + [(q[0], y, q[1]) for y in (0, height)]))
    shadows = unary_union(shapes)
    build_sky(b)
    build_surroundings(b, shadows)
    build_field(b, shadows)
    build_coaster(b)
    build_walls(b)
    ends, y = build_stands(b)
    build_landmarks(b, ends, y)
    images = textures(game)
    images["white"] = Image.new("RGBA", (8, 8), (255, 255, 255, 255))
    return b, {name: (img, *FORMATS.get(name, (CMPR, name in MIPMAPS))) for name, img in images.items()}
