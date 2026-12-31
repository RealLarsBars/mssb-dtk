"""Toadsworth's car: a green open tourer from the twenties with brass lamps, a bulb horn, and him
at the wheel as a Paper Mario cutout that always looks at the camera. It drives along the
outfield wall of Toadsworth's Ballyard (src/game/mods/ballyard_car.c). x is the way it drives, y is up and +z is its left side."""

import math

import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt
from shapely.geometry import LineString, Point

from mesh import offset

GREEN, BRASS, LEATHER, IRON = (225, 276, 238), (262, 243, 196), (150, 92, 58), (96, 100, 98)
WHEEL_RADIUS, WHEEL_WIDE = 0.56, 0.2
WHEELS = [(1.55, 0.98), (1.55, -0.98), (-1.45, 0.98), (-1.45, -0.98)]  # ahead, to the left
DRIVER = (-0.36, 1.12, 0.2)  # the middle of his lower edge, inside the car
DRIVER_SIZE, DRIVER_CUT = 1.9, 0.86

LANE = 2.6  # from the wall to the middle of the car
TURN = 4.2  # radius of the turns at both ends
END = 32.0  # from the foul poles to where it starts to turn
STEP = 3.0


def turn_about(axis, degrees):
    axis, t = np.array(axis, float) / np.linalg.norm(axis), math.radians(degrees)
    k = np.array(((0, -axis[2], axis[1]), (axis[2], 0, -axis[0]), (-axis[1], axis[0], 0)))
    return np.eye(3) + math.sin(t) * k + (1 - math.cos(t)) * k @ k


# The way it goes

def route(wall):
    """A closed line, points of about STEP between them: along the wall, a turn over the grass, and back in the same lane.
    wall: from the right pole to the left one."""
    middle = np.array((0.0, 30.0))
    lane = LineString(wall)
    for side in (LANE, -LANE):
        line = LineString(offset(list(lane.coords), side))
        if line.distance(Point(middle)) < lane.distance(Point(middle)):
            break
    # Smooth: the jogs of the wall in the corners become soft bends that keep their distance.
    points = np.array([line.interpolate(d).coords[0] for d in np.arange(END, line.length - END, 0.5)])
    for _ in range(3):
        kernel = np.ones(17) / 17
        padded = np.concatenate([np.repeat(points[:1], 8, 0) * 2 - points[8:0:-1], points, np.repeat(points[-1:], 8, 0) * 2 - points[-2:-10:-1]])
        points = np.stack([np.convolve(padded[:, k], kernel, "valid") for k in (0, 1)], 1)
    push = max(0.0, LANE - 0.25 - min(lane.distance(Point(p)) for p in points))
    assert push < 0.6, push

    def loop(path):
        """Drives on from the end of the lane: a turn over the grass of more than half a circle, and then to the lane the other way
        round, always at a point a bit ahead of it. The curve, and what is left of the lane."""
        place, back = path[-1].copy(), path[::-1]
        way = path[-1] - path[-4]
        heading = math.atan2(way[1], way[0])
        away = middle - place
        side = 1 if way[0] * away[1] > way[1] * away[0] else -1
        turned, curve, most = 0.0, [], 0.2 / TURN
        while True:
            near = np.argmin(np.linalg.norm(back - place, axis=1))
            if turned < math.pi + 0.55:
                step = most
                turned += step
            else:
                goal = back[min(near + 10, len(back) - 1)] - place
                step = side * ((math.atan2(goal[1], goal[0]) - heading + math.pi) % (2 * math.pi) - math.pi)
                step = max(-most, min(most, step))
                if np.linalg.norm(back[near] - place) < 0.12 and abs(step) < 0.02:
                    return np.array(curve[::2]), back[near + 1 :]
            heading += side * step
            place = place + 0.2 * np.array((math.cos(heading), math.sin(heading)))
            curve.append(place)
            assert len(curve) < 1000
    turn, back = loop(points)
    last, forth = loop(back)
    start = np.argmin(np.linalg.norm(points - forth[0], axis=1))
    whole = np.concatenate([points[start:], turn, back, last])
    ring = LineString(np.concatenate([whole, whole[:1]]))
    count = round(ring.length / STEP)
    return np.array([ring.interpolate(k * ring.length / count).coords[0] for k in range(count)]), ring.length / count


# Its look

def wheel():
    """Cream spokes in a black tire."""
    n = 256
    y, x = np.mgrid[0:n, 0:n] / n * 2 - 1 + 1 / n
    r, t = np.hypot(x, y), np.arctan2(y, x)
    spokes = np.abs((t * 12 / (2 * math.pi)) % 1 - 0.5) * 2 * math.pi * r / 12 < 0.045
    out = np.zeros((n, n, 4))
    out[...] = (30, 32, 30, 255)
    out[(r < 0.74)] = (22, 26, 24, 255)
    out[(r < 0.74) & spokes] = (236, 226, 198, 255)
    out[(r > 0.68) & (r < 0.76)] = (236, 226, 198, 255)
    out[(r > 0.9)] = (58, 58, 56, 255)
    out[r < 0.2] = (188, 150, 82, 255)
    out[r < 0.1] = (236, 206, 140, 255)
    return Image.fromarray(out.astype(np.uint8)).resize((64, 64), Image.BOX)


def grille():
    """The front of the radiator: thin dark slats."""
    n = 32
    out = np.zeros((n, n, 4))
    out[...] = (40, 40, 36, 255)
    out[:, ::4] = (150, 124, 74, 255)
    out[:, 1::4] = (96, 80, 50, 255)
    return Image.fromarray(out.astype(np.uint8))


def _loft(b, tex, rings, color, close=(False, False)):
    """A skin over cross sections, each a list of points (x, y, z) from the lower left over the top to the lower right."""
    rings = [np.array(r, float) for r in rings]
    middle = np.mean(np.concatenate(rings), 0)
    normals = []
    for i, r in enumerate(rings):
        before, after = rings[max(i - 1, 0)], rings[min(i + 1, len(rings) - 1)]
        row = []
        for k in range(len(r)):
            n = np.cross(after[k] - before[k], r[min(k + 1, len(r) - 1)] - r[max(k - 1, 0)])
            n = n / (np.linalg.norm(n) or 1)
            row.append(n if n @ (r[k] - (r[k][0], middle[1] - 0.4, 0)) >= 0 else -n)
        normals.append(row)
    for i in range(len(rings) - 1):
        for k in range(len(rings[i]) - 1):
            corners = [(i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1)]
            p = [rings[a][c] for a, c in corners]
            shade = [tuple(np.array(color) * b.light(normals[a][c])) for a, c in corners]
            uv = [(q[0] / 2, q[1] / 2 + q[2] / 2) for q in p]
            out = sum(normals[a][c] for a, c in corners)
            for t in ((0, 1, 2), (0, 2, 3)):
                b.triangle(tex, [p[j] for j in t], [uv[j] for j in t], [shade[j] for j in t], normal=out)
    for on, ring, way in ((close[0], rings[0], rings[0][0] - rings[1][0]), (close[1], rings[-1], rings[-1][0] - rings[-2][0])):
        if on:
            face = np.array((np.sign(way[0]), 0, 0))
            c = tuple(np.array(color) * b.light(face))
            for k in range(1, len(ring) - 1):
                b.triangle(tex, (ring[0], ring[k], ring[k + 1]), [(q[1] / 2, q[2] / 2) for q in (ring[0], ring[k], ring[k + 1])], (c, c, c), normal=face)


def _arch(x, low, top, wide, round_=0.3):
    """A cross section with round shoulders."""
    r = min(round_, wide, top - low)
    half = [(low, wide), (top - r, wide), (top - 0.3 * r, wide - 0.3 * r), (top, wide - r)]
    return [(x, y, z) for y, z in half] + [(x, y, -z) for y, z in reversed(half)]


def _fender(b, x, z, start, end):
    """A band that arches over a wheel, from one angle to the other: 0 is ahead, 90 is up."""
    r, wide = WHEEL_RADIUS + 0.13, 0.36
    spots = [math.radians(a) for a in np.linspace(start, end, 9)]
    for a, c in zip(spots, spots[1:]):
        p, q = (np.array((x + r * math.cos(t), WHEEL_RADIUS + r * math.sin(t), z)) for t in (a, c))
        s = np.array((0, 0, wide / 2))
        n = (p + q) / 2 - (x, WHEEL_RADIUS, z)
        n /= np.linalg.norm(n)
        b.quad("green", p - s, q - s, q + s, p + s, (0, 0, 0.2, 0.2), tuple(v * 0.8 for v in GREEN), normal=n)
        b.quad("green", p - s, q - s, q + s, p + s, (0, 0, 0.2, 0.2), tuple(v * 0.35 for v in GREEN), normal=-n)
        for side in (1, -1):
            up = n * 0.07
            b.quad("green", p + s * side - up, q + s * side - up, q + s * side, p + s * side, (0, 0, 0.2, 0.1), tuple(v * 0.9 for v in GREEN), normal=(0, 0, side))


def driver(path):
    """Toadsworth from Paper Mario down to his vest, cut out of paper with a light edge like the crowd."""
    img = Image.open(path).convert("RGBA")
    img = img.crop((0, 0, img.width, round(DRIVER_CUT * img.height)))
    a = np.pad(np.asarray(img), ((40, 0), (40, 40), (0, 0)))
    solid = a[..., 3] > 128
    far, near = distance_transform_edt(~solid, return_indices=True)
    rgb = np.where((far > 0)[..., None], 240, a[..., :3]).astype(np.uint8)
    sheet = Image.fromarray(np.dstack([rgb, ((far <= img.height * 0.024) * 255).astype(np.uint8)]))
    left, top, right, _ = sheet.getchannel("A").getbbox()
    sheet = sheet.crop((left, top, right, sheet.height))
    side = max(sheet.size)
    whole = Image.new("RGBA", (side, side))
    whole.paste(sheet, ((side - sheet.width) // 2, side - sheet.height))
    small = np.asarray(whole.convert("RGBa").resize((128, 128), Image.BOX).convert("RGBA")).copy()
    small[..., 3] = np.where(small[..., 3] > 110, 255, 0)
    small[small[..., 3] == 0, :3] = 236
    return Image.fromarray(small)


def build_car(b, place, angle):
    """place: (x, z) where it starts, angle: radians, as copies have it."""
    x, z = place
    b.part("car_body", origin=(0, 0, 0), copies=[(x, 0, z, 1.0, angle)])
    # A soft shadow on the ground.
    for grow, alpha in ((0.35, 46), (0.0, 70)):
        ring = [(math.copysign(abs(math.cos(t)) ** 0.4, math.cos(t)) * (2.65 + grow), math.copysign(abs(math.sin(t)) ** 0.4, math.sin(t)) * (1.1 + grow)) for t in np.linspace(0, 2 * math.pi, 21)]
        for p, q in zip(ring, ring[1:]):
            b.triangle("steel", [(0, 0.05, 0), (p[0], 0.05, p[1]), (q[0], 0.05, q[1])], [(0.5, 0.5)] * 3, [(8, 14, 8, alpha)] * 3, normal=(0, 1, 0))
    # The frame, the hood behind a brass radiator, and the open body with a round tail.
    b.box("steel", (0.05, 0.42, 0), (4.2, 0.2, 1.0), tile=2, color=IRON)
    _loft(b, "green", [_arch(2.12, 0.6, 1.42, 0.44, 0.22), _arch(1.4, 0.6, 1.46, 0.5, 0.24), _arch(0.72, 0.6, 1.5, 0.62, 0.26), _arch(0.42, 0.58, 1.56, 0.84, 0.28)], GREEN)
    _loft(b, "brass", [_arch(2.1, 0.55, 1.5, 0.5, 0.24), _arch(2.26, 0.55, 1.5, 0.5, 0.24)], BRASS, (True, True))
    b.quad("car_grille", (2.275, 0.62, 0.4), (2.275, 0.62, -0.4), (2.275, 1.36, -0.4), (2.275, 1.36, 0.4), (0, 0, 3, 1), (255, 250, 236), normal=(1, 0, 0))
    b.lathe("brass", (2.18, 1.5, 0), [(0.11, 0), (0.11, 0.07), (0.05, 0.1), (0.07, 0.2), (0.0, 0.26)], 8, color=BRASS)
    for s in (1, -1):  # the straps of the hood and its slits
        for k in range(5):
            b.quad("steel", (0.95 + 0.17 * k, 0.8, s * 0.6), (1.03 + 0.17 * k, 0.8, s * 0.6), (1.03 + 0.17 * k, 1.15, s * 0.58), (0.95 + 0.17 * k, 1.15, s * 0.58), (0, 0, 0.1, 0.2), (70, 90, 78), normal=(0, 0, s))
    outline = [(0.42, 0.84), (0.1, 0.92), (-1.3, 0.92), (-1.85, 0.8), (-2.15, 0.5)]
    tops = [1.56, 1.42, 1.42, 1.5, 1.5]
    for s in (1, -1):
        for (p, t0), (q, t1) in zip(zip(outline, tops), zip(outline[1:], tops[1:])):
            n = np.array((-(q[1] - p[1]), 0, (q[0] - p[0]))) * -1
            n = n / np.linalg.norm(n) * (1, 1, s)
            b.quad("green", (p[0], 0.5, s * p[1]), (q[0], 0.5, s * q[1]), (q[0], t1, s * q[1]), (p[0], t0, s * p[1]), (0, 0, 0.7, 0.5), GREEN, (0.72, 1.05), normal=n)
            inner = [np.array((v[0], 0, s * (v[1] - 0.12))) for v in (p, q)]
            b.quad("cream", inner[0] + (0, 0.7, 0), inner[1] + (0, 0.7, 0), inner[1] + (0, t1, 0), inner[0] + (0, t0, 0), (0, 0, 0.7, 0.5), LEATHER, (0.5, 0.8), normal=-n)
            b.quad("cream", inner[0] + (0, t0, 0), inner[1] + (0, t1, 0), (q[0], t1, s * q[1]), (p[0], t0, s * p[1]), (0, 0, 0.7, 0.1), LEATHER, normal=(0, 1, 0))
        b.beam("brass", (0.35, 1.06, s * 0.9), (-1.3, 1.06, s * 0.935), 0.045, color=BRASS)
        b.box("steel", (0.05, 0.36, s * 1.0), (1.95, 0.07, 0.36), tile=2, color=(120, 104, 84))  # the running board
        _fender(b, WHEELS[0][0], s * 1.0, 20, 205)
        _fender(b, WHEELS[2][0], s * 1.0, -20, 170)
        b.lathe("brass", (2.05, 1.12, s * 0.72), [(0.05, 0), (0.16, 0.05), (0.23, 0.2), (0.24, 0.3)], 12, color=BRASS, axis=(1, 0, 0), cap="cream", cap_color=(255, 252, 232))
        b.beam("brass", (2.1, 0.7, s * 0.6), (2.15, 0.95, s * 0.72), 0.06, color=BRASS)
        b.beam("brass", (0.52, 1.5, s * 0.74), (0.28, 2.12, s * 0.74), 0.05, color=BRASS)  # the frame of the windshield
    b.quad("green", (-2.15, 0.5, 0.5), (-2.15, 0.5, -0.5), (-2.15, 1.5, -0.5), (-2.15, 1.5, 0.5), (0, 0, 0.5, 0.5), GREEN, (0.72, 1.05), normal=(-1, 0, 0))
    b.beam("brass", (0.28, 2.12, 0.76), (0.28, 2.12, -0.76), 0.05, color=BRASS)
    b.quad("cream", (0.5, 1.52, -0.73), (0.5, 1.52, 0.73), (0.28, 2.1, 0.73), (0.28, 2.1, -0.73), (0, 0, 0.2, 0.2), (214, 232, 236), lit=False, alpha=58, both_sides=True)
    b.quad("cream", (0.3, 0.72, -0.8), (0.3, 0.72, 0.8), (-2.0, 0.72, 0.6), (-2.0, 0.72, -0.6), (0, 0, 1, 1), tuple(v * 0.45 for v in LEATHER), normal=(0, 1, 0))
    for front, high in ((-0.62, 1.52), (-1.72, 1.6)):  # two benches
        b.box("cream", (front + 0.18, 0.72, 0), (0.62, 0.3, 1.5 if front > -1 else 1.2), tile=1, color=LEATHER)
        _loft(b, "cream", [[(front - 0.28 + d, y, w) for y, w in ((0.7, 0.72), (high - 0.1, 0.72), (high, 0.6), (high, -0.6), (high - 0.1, -0.72), (0.7, -0.72))] for d in (0, 0.2)], LEATHER, (True, True))
    b.lathe("cream", (-2.0, 1.55, -0.62), [(0.0, 0), (0.17, 0.02), (0.2, 0.1), (0.2, 1.14), (0.17, 1.22), (0.0, 1.24)], 9, color=(222, 204, 168), axis=(0, 0, 1))  # the folded top
    b.lathe("car_wheel", (-2.36, 1.02, 0), [(0.5, 0), (0.5, 0.18)], 14, (4, 0.05), (90, 90, 86), axis=(1, 0, 0))  # the spare wheel
    b.disc("car_wheel", (-2.36, 1.02, 0), 0.5, (-1, 0, 0), 14)
    # The steering wheel, and the horn with its bulb on the driver's side.
    wx, wy, wz = 0.12, 1.5, DRIVER[2]
    ring = [np.array((wx + 0.1 * math.sin(t), wy + 0.26 * math.sin(t), wz + 0.28 * math.cos(t))) for t in np.linspace(0, 2 * math.pi, 11)]
    for p, q in zip(ring, ring[1:]):
        b.beam("steel", p, q, 0.05, color=(120, 84, 62))
    b.beam("steel", (wx, wy, wz), (0.5, 1.2, wz), 0.05, color=IRON)
    b.lathe("brass", (0.55, 1.42, 1.04), [(0.04, 0), (0.05, 0.42), (0.1, 0.56), (0.2, 0.68), (0.21, 0.7)], 10, color=BRASS, axis=(1, 0.06, 0.05), cap="steel", cap_color=(40, 36, 30))
    b.lathe("steel", (0.55, 1.42, 1.04), [(0.0, -0.3), (0.1, -0.26), (0.12, -0.15), (0.08, -0.04), (0.04, 0.0)], 8, color=(70, 62, 58), axis=(1, 0.06, 0.05))

    c, s = math.cos(angle), math.sin(angle)
    wheels = [(x + a * c + w * s, WHEEL_RADIUS, z - a * s + w * c, 1.0, angle) for a, w in WHEELS]
    b.part("car_wheel", origin=(0, 0, 0), copies=wheels)
    r, half = WHEEL_RADIUS, WHEEL_WIDE / 2
    b.lathe("steel", (0, 0, -half), [(r, 0), (r, WHEEL_WIDE)], 14, color=(56, 56, 54), axis=(0, 0, 1))
    for side in (1, -1):
        b.disc("car_wheel", (0, 0, side * half), r, (0, 0, side), 14, (255, 252, 244))

    # He is a model of his own, which the game turns toward the camera.
    px, py, pz = DRIVER
    b.part("car_driver", origin=(0, 0, 0), copies=[(x + px * c + pz * s, py, z - px * s + pz * c, 1.0, 0.0)])
    w = DRIVER_SIZE / 2
    b.quad("car_driver", (-w, 0, 0), (w, 0, 0), (w, 2 * w, 0), (-w, 2 * w, 0), color=(255, 250, 238), lit=False, wrap=(0, 0), normal=(0, 0, -1), both_sides=True)
