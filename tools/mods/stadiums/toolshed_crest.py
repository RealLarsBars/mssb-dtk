"""The crest on the grass of the Hammer Bros. Toolshed: a cartoon of a Hammer Bro with his hammer up, in a saw blade.

Everything is drawn here on a square of 512 with bold ink around flat colors, one shade and one light, like the emblems
of the game's teams. x goes right, y down."""

import math

import numpy as np
from PIL import Image, ImageDraw
from shapely import affinity
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

SIZE, FINE = 512, 3
MIDDLE = (256, 262)
INK = (38, 28, 24)
SKIN, SKIN_SHADE, SKIN_LIGHT = (246, 190, 44), (214, 140, 28), (255, 222, 104)
GREEN, GREEN_SHADE, GREEN_LIGHT = (44, 150, 62), (24, 104, 48), (112, 200, 96)
WHITE, WHITE_SHADE = (246, 242, 228), (196, 190, 178)
CREAM, CREAM_SHADE = (248, 224, 152), (218, 180, 102)
STEEL, STEEL_SHADE, STEEL_LIGHT = (158, 166, 176), (104, 110, 122), (222, 228, 232)
WOOD, WOOD_SHADE, WOOD_LIGHT = (196, 122, 58), (146, 82, 38), (230, 164, 92)


def spline(points, closed=True):
    """A smooth line through the points. Those with a third number are corners."""
    out, n = [], len(points)
    for i in range(n if closed else n - 1):
        a, b = points[i], points[(i + 1) % n]
        before, after = points[(i - 1) % n], points[(i + 2) % n]
        first, last = not closed and i == 0, not closed and i == n - 2
        p, q = np.array(a[:2], float), np.array(b[:2], float)
        length = np.linalg.norm(q - p)

        def slope(back, at, ahead):
            way = np.array(ahead[:2], float) - np.array(back[:2], float)
            return way / max(np.linalg.norm(way), 1e-9) * length
        start = q - p if len(a) > 2 or first else slope(before, a, b)
        end = q - p if len(b) > 2 or last else slope(a, b, after)
        for t in np.linspace(0, 1, 14, endpoint=False):
            out.append(tuple(p * (2 * t**3 - 3 * t**2 + 1) + start * (t**3 - 2 * t**2 + t) + q * (3 * t**2 - 2 * t**3) + end * (t**3 - t**2)))
    if not closed:
        out.append(tuple(points[-1][:2]))
    return out


def shape(*points):
    return Polygon(spline(points)).buffer(0)


def limb(*spots):
    """A round limb through the spots (x, y, radius)."""
    line = spline([s[:2] for s in spots], closed=False)
    radii = np.interp(np.arange(len(line)), np.arange(len(spots)) * 14, [s[2] for s in spots])
    circles = [Point(p).buffer(r) for p, r in zip(line, radii)]
    return unary_union([a.union(b).convex_hull for a, b in zip(circles, circles[1:])])


def oval(x, y, across, down, turn=0):
    return affinity.rotate(affinity.scale(Point(x, y).buffer(1, 32), across, down), turn)


def stroke(points, wide, thin=0.25):
    """A line of ink that gets thinner toward both ends."""
    line = spline(points, closed=False)
    return limb(*((x, y, wide / 2 * (thin + (1 - thin) * math.sin(math.pi * i / (len(line) - 1)))) for i, (x, y) in enumerate(line)))


class Drawing:
    def __init__(self):
        self.image = Image.new("RGBA", (SIZE * FINE,) * 2)
        self.pen = ImageDraw.Draw(self.image)

    def fill(self, area, color):
        for part in getattr(area, "geoms", [area]):
            if part.geom_type == "Polygon" and not part.is_empty:
                mask = Image.new("L", self.image.size)
                pen = ImageDraw.Draw(mask)
                pen.polygon([(x * FINE, y * FINE) for x, y in part.exterior.coords], fill=255)
                for hole in part.interiors:
                    pen.polygon([(x * FINE, y * FINE) for x, y in hole.coords], fill=0)
                self.image.paste((*color, 255), (0, 0), mask)

    def add(self, area, color, *inside, line=6):
        """An area with ink around it. inside: more areas and their colors, which end at the edge of this one."""
        self.fill(area.buffer(line), INK)
        self.fill(area, color)
        for part, paint in inside:
            self.fill(part.intersection(area), paint)


def saw(radius, depth, teeth, turn):
    points = []
    for k in range(teeth):
        t = 2 * math.pi * k / teeth + turn
        for r, a in ((radius, t), (radius - depth, t + 2 * math.pi / teeth * 0.62)):
            points.append((MIDDLE[0] + r * math.cos(a), MIDDLE[1] + r * math.sin(a)))
    return Polygon(points)


def draw_crest():
    d = Drawing()
    disc = Point(MIDDLE).buffer(172, 64)
    # The blade, and the glow of the forge in rays behind him.
    blade = saw(238, 32, 18, 0.1)
    d.add(blade, WHITE, (Point(MIDDLE).buffer(190, 64), WHITE_SHADE), line=8)
    rays = []
    for k in range(14):
        a = 2 * math.pi * k / 14 + 0.12
        rays.append((Polygon([MIDDLE, *((MIDDLE[0] + 200 * math.cos(a + v), MIDDLE[1] + 200 * math.sin(a + v)) for v in (0, 0.22))]), (248, 164, 58)))
    d.add(disc, (222, 100, 40), *rays, line=8)
    behind = d.image.copy()

    # The shell and the body.
    d.add(shape((196, 330), (172, 380), (176, 470), (400, 470), (398, 380), (366, 326)), GREEN,
          (shape((176, 380), (172, 480), (230, 480), (206, 380)), GREEN_SHADE))
    d.add(shape((212, 326), (192, 380), (196, 470), (380, 470), (380, 380), (352, 326)), WHITE,
          (shape((190, 370), (190, 480), (226, 480), (216, 370)), WHITE_SHADE))
    d.add(shape((230, 320), (214, 380), (218, 470), (360, 470), (358, 380), (338, 320)), CREAM,
          (shape((200, 300), (200, 480), (246, 480), (242, 400), (290, 366), (370, 352), (370, 300)), CREAM_SHADE), line=5)
    d.fill(stroke([(222, 390), (290, 402), (356, 390)], 6), INK)

    # The ring cuts off the body. The head and the arms come out of it.
    window = Image.new("L", d.image.size)
    ImageDraw.Draw(window).ellipse([(c + s * 172) * FINE for s in (-1, 1) for c in MIDDLE], fill=255)
    d.image.paste(behind, (0, 0), window.point(lambda v: 255 - v))

    # The head: skin, then the open beak, the eyes and the helmet.
    d.add(shape((214, 210), (208, 272), (240, 322), (300, 342), (356, 326), (384, 270), (382, 190), (300, 160)), SKIN,
          (shape((200, 240), (232, 290), (290, 322), (370, 330), (300, 360), (200, 340)), SKIN_SHADE))
    jaw = shape((296, 300), (320, 346), (366, 360), (408, 344), (424, 306), (360, 296))
    d.add(jaw, SKIN, (shape((296, 326), (340, 340), (400, 334), (430, 310), (410, 370), (320, 372)), SKIN_SHADE))
    mouth = shape((286, 288, 1), (340, 300), (430, 284, 1), (416, 322), (372, 340), (322, 328))
    d.add(mouth, (118, 24, 28), (oval(368, 336, 40, 20, -8), (228, 84, 72)), line=5)
    d.add(shape((282, 286), (292, 254), (330, 238), (380, 234), (424, 248), (446, 276), (432, 296, 1), (390, 302), (340, 306), (300, 300)), SKIN,
          (shape((276, 286), (330, 294), (390, 290), (450, 270), (440, 312), (280, 318)), SKIN_SHADE),
          (oval(386, 249, 28, 7, 4), SKIN_LIGHT))
    for x, y in ((398, 262), (424, 264)):
        d.fill(oval(x, y, 4, 6, 20), INK)
    d.fill(stroke([(276, 274), (278, 288), (288, 298)], 8), INK)  # the corner of the grin

    for x, y, across, down, look, lid in ((302, 216, 25, 42, 9, ((262, 168), (262, 186), (336, 212), (336, 160))),
                                          (353, 214, 22, 40, -4, ((326, 160), (326, 210), (384, 184), (384, 160)))):
        eye = oval(x, y, across, down)
        d.add(eye, (255, 255, 255), (oval(x + look, y + 13, 14, 22), (40, 120, 200)), (oval(x + look + 1, y + 15, 8.5, 15), INK),
              (oval(x + look - 4, y + 6, 4.5, 6), (255, 255, 255)), (Polygon(lid).buffer(6), INK), (Polygon(lid), SKIN_SHADE), line=5)

    d.add(shape((196, 214, 1), (194, 150), (228, 96), (296, 70), (360, 90), (396, 140), (402, 178, 1), (300, 190)), GREEN,
          (shape((180, 220), (190, 120), (222, 100), (222, 150), (250, 180), (400, 170), (400, 210), (200, 230)), GREEN_SHADE),
          (oval(296, 100, 40, 11, -4), GREEN_LIGHT))
    d.add(shape((190, 206, 1), (238, 176), (300, 166), (360, 160), (404, 156, 1), (416, 184, 1), (372, 190), (334, 204), (290, 192), (240, 204), (196, 234, 1)), WHITE,
          (shape((190, 222), (240, 192), (290, 182), (334, 193), (372, 179), (420, 172), (416, 200), (336, 216), (200, 244)), WHITE_SHADE))
    d.add(shape((194, 214), (222, 200), (252, 212), (258, 252), (240, 288), (212, 280), (196, 250)), WHITE,
          (shape((186, 230), (210, 262), (240, 276), (262, 240), (262, 300), (190, 300)), WHITE_SHADE))
    d.add(oval(227, 240, 12, 14), INK, line=1)

    # The arm with the hammer.
    d.add(limb((214, 372, 25), (164, 384, 26), (134, 336, 24), (134, 276, 23)), SKIN,
          (limb((222, 394, 14), (160, 406, 18), (116, 346, 13), (114, 274, 9)), SKIN_SHADE), (limb((150, 334, 4), (150, 300, 4)), SKIN_LIGHT))
    hand, turn = (132, 240), -9

    def placed(area):
        """From the way of the hammer, with the hand at 0, 0 and the head up."""
        return affinity.translate(affinity.rotate(area, turn, origin=(0, 0)), *hand)

    def box(x0, y0, x1, y1, round_=0):
        return Polygon([(x0, y0), (x1, y0), (x1, y1), (x0, y1)]).buffer(-round_).buffer(round_)

    def add(area, color, *inside, line=6):
        d.add(placed(area), color, *((placed(a), c) for a, c in inside), line=line)
    add(Polygon([(-10, -120), (10, -120), (14, 58), (-14, 58)]).union(box(-18, 50, 18, 70, 7)), WOOD,
        (box(4, -130, 30, 80), WOOD_SHADE), (box(-9, -120, -4, 50), WOOD_LIGHT))
    # A sledge: a thick middle, two necks and two faces.
    top, low = -190, -106
    for side in (-1, 1):
        neck = box(min(side * 26, side * 58), top + 11, max(side * 26, side * 58), low - 11)
        add(neck, STEEL_SHADE, (box(-90, top, 90, top + 34), STEEL))
        face = box(min(side * 54, side * 79), top - 3, max(side * 54, side * 79), low + 3, 9)
        add(face, STEEL, (box(-100, low - 24, 100, low + 9), STEEL_SHADE), (box(-100, top - 9, 100, top + 14), STEEL_LIGHT))
    add(box(-34, top - 2, 34, low + 2, 8), STEEL, (box(-60, low - 26, 60, low + 9), STEEL_SHADE), (box(-60, top - 9, 60, top + 16), STEEL_LIGHT),
        (Polygon([(8, top - 9), (24, top - 9), (2, low + 9), (-14, low + 9)]), STEEL_LIGHT))
    # The fist: the back of the hand, three fingers around the handle, and the thumb across the lowest ones.
    add(shape((-28, -34), (0, -42), (30, -36), (42, -4), (36, 34), (0, 42), (-28, 34), (-34, 0)), SKIN, (box(24, -50, 60, 60), SKIN_SHADE))
    for y in (27, 1, -25):
        add(limb((-24, y + 2, 13), (0, y - 1, 14), (20, y, 14)), SKIN,
            (limb((-36, y + 15, 7), (0, y + 13, 7), (30, y + 14, 7)), SKIN_SHADE), (limb((-18, y - 5, 2.5), (-4, y - 7, 2.5)), SKIN_LIGHT), line=5)
    add(limb((36, 30, 15), (26, 8, 14), (8, -8, 12)), SKIN, (limb((50, 40, 12), (36, 22, 5), (14, 4, 4)), SKIN_SHADE), (limb((22, -3, 2.5), (14, -10, 2.5)), SKIN_LIGHT), line=5)

    # The other fist, held toward us: three fingers curled in, and the thumb across them.
    d.add(limb((340, 404, 24), (374, 424, 26), (404, 404, 26)), SKIN, (limb((334, 426, 12), (376, 450, 16), (420, 430, 12)), SKIN_SHADE))
    d.add(shape((376, 356), (414, 342), (452, 352), (466, 386), (454, 420), (414, 430), (380, 418), (368, 386)), SKIN,
          (shape((362, 404), (414, 414), (474, 396), (460, 440), (376, 440)), SKIN_SHADE))
    for x, y in ((448, 376), (418, 372), (388, 374)):
        d.add(limb((x, y - 14, 15), (x - 1, y + 16, 14)), SKIN, (limb((x + 13, y - 12, 5), (x + 11, y + 30, 7)), SKIN_SHADE), (oval(x - 4, y - 19, 6, 3.5, -10), SKIN_LIGHT), line=5)
    d.add(limb((374, 398, 14), (400, 410, 14), (430, 404, 13)), SKIN, (limb((366, 414, 9), (402, 423, 6), (436, 416, 5)), SKIN_SHADE), (limb((392, 402, 2.5), (406, 404, 2.5)), SKIN_LIGHT), line=5)

    return d.image


if __name__ == "__main__":
    import sys
    draw_crest().save(sys.argv[1])
