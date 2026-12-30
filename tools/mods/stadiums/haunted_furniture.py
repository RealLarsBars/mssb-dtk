"""The haunted furniture of Luigi's Mansion: what floats over the outfield, knocks hits about and slams down.

Each piece is a model with its middle at the origin and its front toward home plate (-z). src/game/mods/luigis_mansion.c moves
them, and its table has the sizes in PIECES."""

import math

import numpy as np
import shapely
from PIL import Image
from shapely.geometry import Polygon

from mansion_textures import carved, line, shadow, solid, spiral, wood_sheet
from toolshed_textures import Sheet, blur, rect, shape

WALNUT, DARK_WALNUT = [(116, 70, 62), (104, 60, 56), (124, 78, 66)], [(82, 48, 54), (74, 42, 50)]
GOLD, VELVET = (226, 178, 84), (150, 40, 66)

# Width, height and depth, in meters. The game's table of them is in the same order.
PIECES = {"wardrobe": (3.8, 5.6, 2.0), "piano": (4.6, 3.4, 3.6), "clock": (1.9, 5.6, 1.5), "bed": (3.6, 3.2, 5.2), "armchair": (3.4, 3.8, 3.0),
          "bookcase": (3.8, 5.2, 1.5), "dresser": (3.8, 4.6, 1.8)}


def walnut():
    return wood_sheet(64, 64, 4, WALNUT, 201, True).done(0.7)


def dark_walnut():
    return wood_sheet(64, 64, 3, DARK_WALNUT, 205, False).done(0.7)


def knob(s, x, y, r=3.2):
    m = s.mask(lambda d, k: d.ellipse([(x - r) * k, (y - r) * k, (x + r) * k, (y + r) * k], fill=255))
    shadow(s, m, 2)
    s.put(m, GOLD, 6)


def wardrobe_door():
    """One leaf: a tall panel with a carved scroll, crooked like all in the house."""
    w, h = 64, 128
    s = wood_sheet(w, h, 4, WALNUT, 211)
    rim = np.maximum(s.mask(rect(0, 0, w, h)) - s.mask(shape([(9, 13), (54, 8), (56, 116), (8, 120)])), 0)
    carved(s, rim, 212, (140, 84, 66), 5, 1.5)
    ring = s.mask(line([(15, 22), (48, 18), (50, 70), (14, 74)], 3.4, True))
    curl = np.maximum(s.mask(line(spiral(32, 42, 13, 1.4, math.pi / 2), 4)), s.mask(line(spiral(32, 98, 12, 1.4, -math.pi / 2, -1), 4)))
    m = np.maximum(ring, curl)
    shadow(s, m, 2)
    carved(s, m, 213, (206, 154, 84), 5, 1)
    knob(s, 55, 66)
    return s.done(0.8, wrap=False)


def drawers():
    """Three drawers with brass handles."""
    w, h = 128, 64
    s = wood_sheet(w, h, 3, DARK_WALNUT, 221, False)
    for k, (y0, y1) in enumerate(((3, 21), (23, 41), (43, 61))):
        tilt = (1.5, -1.2, 1)[k]
        m = s.mask(shape([(5, y0 + tilt), (123, y0 - tilt / 2), (123, y1 + tilt / 2), (5, y1)]))
        shadow(s, m, 2)
        carved(s, m, 222 + k, (138, 84, 66), 5, 1.5)
        for x in (36, 92):
            handle = s.mask(line([(x - 9, (y0 + y1) / 2 - 2), (x - 5, (y0 + y1) / 2 + 4), (x + 5, (y0 + y1) / 2 + 4), (x + 9, (y0 + y1) / 2 - 2)], 3.4))
            shadow(s, handle, 2)
            s.put(handle, GOLD, 7)
    return s.done(0.8, wrap=False)


def books():
    """Four shelves of old books, some of them leaning."""
    w, h = 128, 128
    s = Sheet(w, h, (40, 26, 36))
    rng = np.random.default_rng(231)
    colors = [(150, 48, 58), (64, 110, 104), (84, 66, 128), (178, 132, 70), (62, 84, 132), (120, 60, 96), (92, 116, 70)]
    for row in range(4):
        base = 32 * row + 28
        x = 6.0
        while x < w - 14:
            if rng.random() < 0.1:
                x += rng.uniform(5, 9)
                continue
            wide, tall, lean = rng.uniform(6, 11), rng.uniform(17, 24), rng.choice([0, 0, 0, 3.5, -3])
            m = s.mask(shape([(x, base), (x + wide - 0.8, base), (x + wide - 0.8 + lean, base - tall), (x + lean, base - tall)]))
            color = np.array(colors[rng.integers(len(colors))], float)
            s.put(m, color * rng.uniform(0.85, 1.1))
            s.high = s.high * (1 - m) + 6 * np.clip(blur(m, 4) * 2 - 0.9, 0, 1) * m
            for t in (0.2, 0.8):
                y = base - tall * t
                s.put(s.mask(line([(x + 1 + lean * t, y), (x + wide - 2 + lean * t, y)], 1.8)), (222, 184, 104))
            x += wide + abs(lean) * 0.6
        carved(s, s.mask(rect(0, base, w, base + 5)), 232 + row, (138, 84, 66), 5, 1)
    for x in (0, w - 6):
        carved(s, s.mask(rect(x, 0, x + 6, h)), 239, (138, 84, 66), 5, 1)
    return s.done(0.8, wrap=False)


def velvet():
    """Red cloth with buttons."""
    w = 64
    s = Sheet(w, w)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / s.size[0]
    a = np.abs(np.sin(math.pi * 2 * (x + y))) * np.abs(np.sin(math.pi * 2 * (x - y)))
    s.color[:] = np.array(VELVET) * (0.62 + 0.5 * np.sqrt(a))[..., None]
    s.high = 5 * np.sqrt(a)
    return s.done(0.8)


def quilt():
    """Patches of purple and green, sewn by hand."""
    w = 64
    s = Sheet(w, w)
    for j in range(2):
        for i in range(2):
            m = s.mask(rect(i * 32 + 1, j * 32 + 1, i * 32 + 31, j * 32 + 31, 5))
            s.put(m, ((132, 88, 176), (74, 142, 128))[(i + j) % 2])
            s.high = s.high + 5 * np.clip(blur(m, 12) * 2 - 0.9, 0, 1) * m
            star = [(i * 32 + 16 + r * math.sin(t), j * 32 + 16 - r * math.cos(t)) for t, r in zip(np.linspace(0, 2 * math.pi, 9)[:-1], (9, 4) * 4)]
            s.put(s.mask(shape(star)), (232, 214, 150))
    return s.done(0.7)


def keys():
    """A piano's keys, which are also its teeth."""
    w, h = 128, 32
    s = Sheet(w, h, (40, 26, 36))
    for k in range(10):
        x = k * 12.8
        m = s.mask(rect(x + 0.7, 0, x + 12.1, 30 - 2 * (k % 3), 2))
        s.put(m, (244, 236, 208), 4)
    for k in (0, 1, 3, 4, 5, 7, 8):
        s.put(s.mask(rect(k * 12.8 + 9.2, 0, k * 12.8 + 16.4, 17, 1)), (44, 32, 46), 7)
    return s.done(0.7, wrap=False)


def clock_face():
    """The door of the clock: its face, and the pendulum under it."""
    w, h = 64, 128
    s = wood_sheet(w, h, 4, WALNUT, 251)
    rim = np.maximum(1 - s.mask(rect(5, 5, w - 5, h - 5, 5)), 0)
    carved(s, rim, 252, (140, 84, 66), 5, 1.5)
    edge = s.mask(lambda d, k: d.ellipse([7 * k, 9 * k, 57 * k, 59 * k], fill=255))
    face = s.mask(lambda d, k: d.ellipse([12 * k, 14 * k, 52 * k, 54 * k], fill=255))
    shadow(s, edge, 2)
    s.put(edge, GOLD, 6)
    s.put(face, (244, 234, 196), 3)
    for k in range(12):
        t = k * math.pi / 6
        s.put(s.mask(line([(32 + 15 * math.sin(t), 34 - 15 * math.cos(t)), (32 + 18 * math.sin(t), 34 - 18 * math.cos(t))], 2.4)), (62, 40, 56))
    s.put(s.mask(line([(32, 34), (27, 24)], 3.4)), (62, 40, 56))
    s.put(s.mask(line([(32, 34), (32, 18)], 2.6)), (62, 40, 56))
    glass = s.mask(shape([(16, 68), (48, 68), (45, 118), (19, 118)]))
    s.put(glass, (34, 24, 40), -2)
    s.put(s.mask(line([(32, 68), (36, 100)], 2.6)) * glass, GOLD, 4)
    knob(s, 37, 104, 7)
    return s.done(0.8, wrap=False)


def mirror():
    w, h = 96, 64
    s = Sheet(w, h, (62, 40, 56))
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / s.size[0]
    outer = s.mask(lambda d, k: d.ellipse([2 * k, 2 * k, 94 * k, 62 * k], fill=255))
    inner = s.mask(lambda d, k: d.ellipse([11 * k, 10 * k, 85 * k, 54 * k], fill=255))
    carved(s, outer, 261, (206, 154, 84), 6, 2)
    shine = np.clip(1 - np.abs(x - y * 0.6 - 0.35) * 5, 0, 1) + 0.6 * np.clip(1 - np.abs(x - y * 0.6 - 0.75) * 9, 0, 1)
    s.put(inner, np.array((86, 128, 156)) * (0.8 + 0.7 * shine)[..., None], 0)
    s.alpha = outer
    return solid(s.done(0.8, wrap=False), (150, 100, 60))


def haunt_eyes():
    """What opens on the piece that is awake: two slanted eyes that glow."""
    w, h = 64, 32
    s = Sheet(w, h, (255, 120, 40))
    total = np.zeros(s.size)
    for way in (-1, 1):
        def place(points):
            return s.mask(shape([(32 + way * x, y) for x, y in points]))
        outer = place([(3, 15), (27, 2), (30, 14), (24, 27), (10, 28)])
        inner = place([(7, 17), (25, 7), (27, 14), (22, 24), (11, 25)])
        s.put(outer, (240, 74, 40))
        s.put(inner, (255, 236, 110))
        s.put(place([(13, 14), (18, 11), (18, 23), (13, 24)]), (70, 16, 40))
        total = np.maximum(total, outer)
    s.alpha = total
    return solid(s.done(0, 0, wrap=False), (240, 74, 40))


def haunt_shadow():
    w = 64
    y, x = np.mgrid[0:w, 0:w] - (w - 1) / 2
    a = np.clip((w / 2 - 2 - np.hypot(x, y)) / 9, 0, 1) * 150
    return Image.fromarray(np.dstack([np.full((w, w), 14.0), np.full((w, w), 10.0), np.full((w, w), 34.0), a]).astype(np.uint8), "RGBA")


def textures():
    return {"walnut": walnut(), "dark_walnut": dark_walnut(), "wardrobe_door": wardrobe_door(), "drawers": drawers(), "books": books(), "velvet": velvet(), "quilt": quilt(),
            "keys": keys(), "clock_face": clock_face(), "mirror": mirror(), "haunt_eyes": haunt_eyes(), "haunt_shadow": haunt_shadow(), "gold": Image.new("RGBA", (8, 8), (*GOLD, 255)),
            "inside": Image.new("RGBA", (8, 8), (26, 16, 34, 255))}


# Shapes. All of it swells and leans a little, as drawn by the people who drew the house.

def block(b, tex, low, high, front=None, top=None, tile=2.0, color=(255, 255, 255), dark=(0.8, 1.06), back=True):
    """A box between two flat rectangles: (y, x0, x1, z0, z1). front: a picture for its face toward -z."""
    (y0, a0, a1, c0, c1), (y1, d0, d1, e0, e1) = low, high
    p = [(a0, y0, c0), (a1, y0, c0), (a1, y0, c1), (a0, y0, c1)]
    q = [(d0, y1, e0), (d1, y1, e0), (d1, y1, e1), (d0, y1, e1)]
    middle = np.mean(p + q, 0)
    for k in range(4):
        if k == 2 and not back:
            continue
        m = (k + 1) % 4
        face = [p[k], p[m], q[m], q[k]]
        n = np.cross(np.subtract(p[m], p[k]), np.subtract(q[k], p[k]))
        n = n / np.linalg.norm(n)
        n = n if np.dot(n, np.mean(face, 0) - middle) > 0 else -n
        if k == 0 and front:
            # Seen from the front, x+ is on the right.
            b.quad(front, *face, (0, 0, 1, 1), color, dark, wrap=(0, 0), normal=n)
        else:
            b.quad(tex, *face, (0, 0, math.dist(p[k], p[m]) / tile, (y1 - y0) / tile), color, dark, normal=n)
    b.quad(top or tex, *q, (0, 0, (d1 - d0) / tile, (e1 - e0) / tile), color, (dark[1],) * 2, normal=(0, 1, 0))
    b.quad(tex, *p, (0, 0, (a1 - a0) / tile, (c1 - c0) / tile), tuple(0.62 * v for v in color), normal=(0, -1, 0))


def feet(b, y, x, z, height=0.5, size=0.3):
    """Four claws of brass."""
    for sx in (-1, 1):
        for sz in (-1, 1):
            b.lathe("gold", (sx * x, y, sz * z), [(size * 0.75, 0), (size, height * 0.35), (size * 0.5, height * 0.7), (size * 0.8, height)], 6)


def crown(b, tex, y, wide, deep, high, color=(255, 255, 255)):
    """A wave of carved wood on top, with a ball of brass in the middle."""
    line_ = [(-1, 0.1), (-0.86, 0.5), (-0.6, 0.3), (-0.3, 0.75), (0, 1.0), (0.3, 0.75), (0.6, 0.3), (0.86, 0.5), (1, 0.1)]
    for (x0, t0), (x1, t1) in zip(line_, line_[1:]):
        x0, x1 = x0 * wide / 2, x1 * wide / 2
        for z, way in ((-deep / 2, -1), (deep / 2, 1)):
            b.quad(tex, (x0, y, z), (x1, y, z), (x1, y + t1 * high, z), (x0, y + t0 * high, z), (x0 / 2, 0, x1 / 2, high / 2), color, normal=(0, 0, way))
        b.quad(tex, (x0, y + t0 * high, -deep / 2), (x1, y + t1 * high, -deep / 2), (x1, y + t1 * high, deep / 2), (x0, y + t0 * high, deep / 2), (0, 0, 0.4, 0.3), tuple(1.15 * v for v in color),
               normal=(-(t1 - t0) * high, x1 - x0, 0))


def ball(b, x, y, z, r):
    b.lathe("gold", (x, y - r, z), [(0.02, 0), (0.75 * r, 0.35 * r), (r, r), (0.75 * r, 1.65 * r), (0.02, 2 * r)], 7, color=(262, 262, 262))


# Where the doors of the wardrobe and the lid of the piano turn, from the middle of the piece. The game has the same numbers.
HINGE_X, HINGE_Z = PIECES["wardrobe"][0] / 2 - 0.22, -0.72
LID_Y, LID_Z = 0.77, PIECES["piano"][2] / 2


def at(place, more):
    return tuple(p + q for p, q in zip(place, more))


def build_wardrobe(b, copies):
    w, h, d = PIECES["wardrobe"]
    y, x, z = -h / 2, w / 2, d / 2
    b.part("wardrobe", origin=(0, 0, 0), copies=copies)
    feet(b, y, x - 0.5, z - 0.4)
    block(b, "dark_walnut", (y + 0.45, -x, x, -z, z), (y + 1.0, -x + 0.15, x - 0.15, -z + 0.12, z - 0.12))
    # Its body has no front: behind the doors it is dark in there.
    top = h / 2 - 1.0
    block(b, "walnut", (y + 1.0, -x + 0.3, x - 0.3, -z + 0.3, z - 0.15), (top, -x + 0.12, x - 0.12, -z + 0.3, z - 0.1), "inside")
    block(b, "dark_walnut", (top, -x - 0.05, x + 0.05, -z - 0.05, z), (top + 0.35, -x + 0.1, x - 0.1, -z + 0.08, z - 0.1))
    crown(b, "walnut", top + 0.35, w - 0.3, d * 0.5, 0.62)
    ball(b, 0, h / 2 - 0.02, 0, 0.2)
    # The doors turn around their outer edges.
    for name, way in (("wardrobe_left", -1), ("wardrobe_right", 1)):
        b.part(name, origin=(0, 0, 0), copies=[at(copies[0], (way * HINGE_X, 0, HINGE_Z))])
        wide, y0, y1 = HINGE_X, y + 1.02, top - 0.02
        for depth, normal, tex in ((-0.1, -1, "wardrobe_door"), (0.02, 1, "dark_walnut")):
            b.quad(tex, (0, y0, depth), (-way * wide, y0, depth), (-way * wide, y1, depth), (0, y1, depth), (0, 0, 1, 1), wrap=(0, 0), normal=(0, 0, normal))
        b.quad("walnut", (-way * wide, y0, -0.1), (-way * wide, y0, 0.02), (-way * wide, y1, 0.02), (-way * wide, y1, -0.1), (0, 0, 0.1, 2), normal=(-way, 0, 0))


def build_piano(b, copies):
    """A grand piano. Its lid is a jaw."""
    w, h, d = PIECES["piano"]
    y, x, z = -h / 2, w / 2, d / 2
    b.part("piano", origin=(0, 0, 0), copies=copies)
    outline = [(-x, -z + 0.7), (x, -z + 0.7), (x, 0.1), (x - 0.5, 0.75), (0.7, 0.95), (0.1, 1.5), (-0.5, z), (-x + 0.4, z), (-x, z - 0.4)]
    low, high = -0.3, 0.75

    def body(y0, y1, tex, color=(255, 255, 255), grow=1.0):
        points = [(px * grow, pz * grow) for px, pz in outline]
        for p, q in zip(points, points[1:] + points[:1]):
            n = (q[1] - p[1], 0, -(q[0] - p[0]))
            b.quad(tex, (p[0], y0, p[1]), (q[0], y0, q[1]), (q[0], y1, q[1]), (p[0], y1, p[1]), (0, 0, math.dist(p, q) / 2, (y1 - y0) / 2), color, (0.8, 1.05), normal=n)
        for t in shapely.constrained_delaunay_triangles(Polygon(points)).geoms:
            pts = list(t.exterior.coords)[:3]
            for level, way, shade in ((y1, 1, 1.0), (y0, -1, 0.5)):
                c = tuple(np.array(color) * b.light((0, way, 0)) * shade)
                b.triangle(tex, [(px, level, pz) for px, pz in pts], [(px / 2, pz / 2) for px, pz in pts], (c, c, c), normal=(0, way, 0))
    body(low, high, "dark_walnut")
    # The keys stick out like a lower jaw.
    block(b, "dark_walnut", (low, -x, x, -z, -z + 0.75), (low + 0.5, -x, x, -z, -z + 0.75))
    b.quad("keys", (-x + 0.2, low + 0.42, -z - 0.04), (x - 0.2, low + 0.42, -z - 0.04), (x - 0.2, low + 0.98, -z + 0.6), (-x + 0.2, low + 0.98, -z + 0.6), wrap=(0, 0), normal=(0, 1, -1), color=(262, 262, 262), lit=False)
    for s in (-1, 1):
        block(b, "walnut", (low, s * x - 0.18, s * x + 0.18, -z - 0.05, -z + 0.8), (low + 0.95, s * x - 0.14, s * x + 0.14, -z + 0.1, -z + 0.8))
    for px, pz in ((-x + 0.6, -z + 1.0), (x - 0.6, -z + 1.0), (-x + 1.1, z - 0.7)):
        b.lathe("walnut", (px, y + 0.25, pz), [(0.14, 0), (0.22, 0.4), (0.34, 1.0), (0.3, low - y - 0.25)], 6, (2, 1))
        ball(b, px, y + 0.2, pz, 0.2)
    # The lid turns around its back edge.
    b.part("piano_lid", origin=(0, 0, 0), copies=[at(copies[0], (0, LID_Y, LID_Z))])
    outline = [(px * 1.03, pz - z) for px, pz in outline]
    body(0, 0.16, "walnut", (270, 262, 262))
    front = -d + 0.7
    b.quad("keys", (x, -0.42, front), (-x, -0.42, front), (-x, 0.02, front), (x, 0.02, front), (0, 1, 1, 0), wrap=(0, 0), lit=False, both_sides=True)


def build_clock(b, copies):
    w, h, d = PIECES["clock"]
    y, x, z = -h / 2, w / 2, d / 2
    b.part("clock", origin=(0, 0, 0), copies=copies)
    feet(b, y, x - 0.3, z - 0.3, 0.4, 0.24)
    block(b, "dark_walnut", (y + 0.35, -x, x, -z, z), (y + 1.1, -x + 0.12, x - 0.12, -z + 0.1, z - 0.1))
    top = h / 2 - 0.95
    block(b, "walnut", (y + 1.1, -x + 0.3, x - 0.3, -z + 0.2, z - 0.2), (top, -x + 0.05, x - 0.05, -z + 0.1, z - 0.1), "clock_face")
    block(b, "dark_walnut", (top, -x - 0.05, x + 0.05, -z - 0.05, z), (top + 0.28, -x + 0.05, x - 0.05, -z + 0.05, z - 0.1))
    crown(b, "walnut", top + 0.28, w - 0.1, d * 0.6, 0.6)
    ball(b, 0, h / 2 - 0.02, 0, 0.17)


def build_bed(b, copies):
    w, h, d = PIECES["bed"]
    y, x, z = -h / 2, w / 2, d / 2
    b.part("bed", origin=(0, 0, 0), copies=copies)
    block(b, "dark_walnut", (y + 0.35, -x + 0.15, x - 0.15, -z + 0.1, z - 0.1), (y + 0.85, -x + 0.05, x - 0.05, -z + 0.1, z - 0.1))
    # The mattress swells, and so does the pillow.
    a, c = y + 0.85, y + 1.55
    block(b, "quilt", (a, -x + 0.02, x - 0.02, -z + 0.25, z - 0.3), (c, -x + 0.1, x - 0.1, -z + 0.3, z - 0.3), tile=1.7)
    block(b, "quilt", (c, -x + 0.1, x - 0.1, -z + 0.3, z - 0.3), (c + 0.22, -x + 0.6, x - 0.6, -z + 0.9, z - 0.8), tile=1.7)
    block(b, "white", (c + 0.05, -1.1, 1.1, z - 1.35, z - 0.35), (c + 0.5, -0.95, 0.95, z - 1.1, z - 0.4), color=(232, 226, 214))
    for front, pz, top in ((True, -z + 0.12, y + 1.9), (False, z - 0.12, h / 2 - 0.75)):
        block(b, "walnut", (y + 0.35, -x + 0.1, x - 0.1, pz - 0.1, pz + 0.1), (top, -x + 0.05, x - 0.05, pz - 0.1, pz + 0.1))
        crown(b, "dark_walnut", top, w - 0.2, 0.26, 0.55 if front else 0.7)
        for s in (-1, 1):
            b.lathe("walnut", (s * (x - 0.05), y, pz), [(0.16, 0), (0.22, 0.4), (0.15, 0.9), (0.2, top - y + 0.2)], 6, (2, 2))
            ball(b, s * (x - 0.05), top + 0.32, pz, 0.24)


def build_armchair(b, copies):
    w, h, d = PIECES["armchair"]
    y, x, z = -h / 2, w / 2, d / 2
    b.part("armchair", origin=(0, 0, 0), copies=copies)
    feet(b, y, x - 0.4, z - 0.4, 0.5, 0.28)
    block(b, "walnut", (y + 0.45, -x + 0.1, x - 0.1, -z + 0.15, z - 0.1), (y + 0.8, -x + 0.05, x - 0.05, -z + 0.1, z - 0.1))
    block(b, "velvet", (y + 0.8, -x + 0.5, x - 0.5, -z + 0.12, z - 0.5), (y + 1.35, -x + 0.55, x - 0.55, -z + 0.08, z - 0.5), tile=1.3)
    block(b, "velvet", (y + 1.35, -x + 0.55, x - 0.55, -z + 0.08, z - 0.5), (y + 1.55, -x + 0.8, x - 0.8, -z + 0.35, z - 0.5), tile=1.3)
    for s in (-1, 1):
        a, c = sorted((s * x, s * (x - 0.62)))
        block(b, "velvet", (y + 0.8, a, c, -z + 0.2, z - 0.3), (y + 1.95, a, c, -z + 0.12, z - 0.3), tile=1.3)
        b.lathe("velvet", (s * (x - 0.3), y + 1.95, z - 0.4), [(0.38, 0), (0.42, 0.3), (0.42, d - 0.75), (0.34, d - 0.5)], 7, (2, 2), axis=(0, 0, -1), cap="walnut")
    top = h / 2 - 0.55
    block(b, "velvet", (y + 0.8, -x + 0.35, x - 0.35, z - 0.75, z), (top, -x + 0.1, x - 0.1, z - 0.55, z + 0.0), tile=1.3)
    crown(b, "walnut", top, w - 0.15, 0.6, 0.55)
    ball(b, 0, h / 2, z - 0.3, 0.17)


def build_bookcase(b, copies):
    w, h, d = PIECES["bookcase"]
    y, x, z = -h / 2, w / 2, d / 2
    b.part("bookcase", origin=(0, 0, 0), copies=copies)
    block(b, "dark_walnut", (y, -x, x, -z, z), (y + 0.45, -x + 0.12, x - 0.12, -z + 0.12, z - 0.1))
    top = h / 2 - 0.95
    block(b, "walnut", (y + 0.45, -x + 0.25, x - 0.25, -z + 0.2, z - 0.1), (top, -x + 0.1, x - 0.1, -z + 0.12, z - 0.1), "books")
    block(b, "dark_walnut", (top, -x - 0.05, x + 0.05, -z - 0.05, z), (top + 0.3, -x + 0.08, x - 0.08, -z + 0.06, z - 0.1))
    crown(b, "walnut", top + 0.3, w - 0.2, d * 0.6, 0.62)
    ball(b, 0, h / 2, 0, 0.18)


def build_dresser(b, copies):
    w, h, d = PIECES["dresser"]
    y, x, z = -h / 2, w / 2, d / 2
    b.part("dresser", origin=(0, 0, 0), copies=copies)
    feet(b, y, x - 0.4, z - 0.35, 0.45, 0.26)
    block(b, "walnut", (y + 0.4, -x + 0.2, x - 0.2, -z + 0.18, z - 0.1), (y + 2.3, -x + 0.05, x - 0.05, -z + 0.08, z - 0.05), "drawers")
    block(b, "dark_walnut", (y + 2.3, -x - 0.05, x + 0.05, -z, z), (y + 2.52, -x + 0.05, x - 0.05, -z + 0.08, z - 0.05))
    wide, tall = 3.2, h - 2.45
    b.quad("mirror", (-wide / 2, y + 2.45, z - 0.35), (wide / 2, y + 2.45, z - 0.35), (wide / 2, y + 2.45 + tall, z - 0.2), (-wide / 2, y + 2.45 + tall, z - 0.2), wrap=(0, 0), normal=(0, 0, -1), color=(250, 250, 250), both_sides=True)
    for s in (-1, 1):
        ball(b, s * (x - 0.35), y + 2.72, -z + 0.35, 0.2)


SPLINTERS = 6
BUILDERS = (build_wardrobe, build_piano, build_clock, build_bed, build_armchair, build_bookcase, build_dresser)


def build(b, places):
    """places: where each piece floats when the park is loaded, one for each of PIECES."""
    for make, place in zip(BUILDERS, places):
        make(b, [place])
    b.part("haunt_eyes", origin=(0, 0, 0), copies=[(0, -30, 0)])
    b.quad("haunt_eyes", (-1.1, -0.55, 0), (1.1, -0.55, 0), (1.1, 0.55, 0), (-1.1, 0.55, 0), wrap=(0, 0), lit=False, both_sides=True)
    # What is left of a piece that breaks: boards that fly apart.
    b.part("haunt_splinter", origin=(0, 0, 0), copies=[(0, -30, 0)] * SPLINTERS)
    block(b, "walnut", (-0.75, -0.3, 0.3, -0.09, 0.09), (0.75, -0.2, 0.34, -0.07, 0.07), tile=1.5)
    # And what flies when a home run breaks into the house.
    b.part("haunt_glass", origin=(0, 0, 0), copies=[(0, -30, 0)] * SPLINTERS)
    b.triangle("white", [(-0.34, -0.2, 0), (0.3, -0.12, 0), (-0.05, 0.42, 0)], [(0, 0), (1, 0), (0, 1)], ((190, 232, 255), (240, 250, 255), (150, 206, 246)))
    b.part("haunt_shingle", origin=(0, 0, 0), copies=[(0, -30, 0)] * SPLINTERS)
    block(b, "shingles", (-0.5, -0.4, 0.4, -0.07, 0.07), (0.5, -0.4, 0.4, -0.07, 0.07), tile=3.0)
    b.part("haunt_shadow", origin=(0, 0, 0), copies=[(x, 0.06, z) for x, _, z in places])
    b.quad("haunt_shadow", (-1, 0, -1), (1, 0, -1), (1, 0, 1), (-1, 0, 1), wrap=(0, 0), lit=False, normal=(0, 1, 0))
