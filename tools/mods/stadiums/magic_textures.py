"""The Magikoopa Magic House's own textures, drawn in code. Nothing here comes from the game.

The park is a wizard's study at night: walnut, plum velvet, old gold and candlelight. Nothing else is bright, so that the
ball stands out."""

import math

import numpy as np
from PIL import Image

from hand_letters import cut_word, grow
from pinthouse_textures import DIGIT, DIGIT_HEIGHT, LAMP, LAMP_Y, LAMPS, NARROW_DIGIT, SCOREBOARD, SLATE, SLATE_ROWS, SLATES, grass_edge
from toolshed_textures import OVER, Sheet, blur, boards, clear, flame, glow, light, rect, shape

WALNUT, PALE_WALNUT, DARK_WALNUT = (112, 72, 48), (146, 98, 64), (66, 42, 34)
PLUM, DEEP_PLUM = (98, 66, 122), (74, 50, 98)
GOLD, PALE_GOLD, DARK_GOLD = (204, 160, 82), (246, 216, 146), (128, 88, 44)
NIGHT, MOON = (42, 38, 84), (244, 232, 190)
BOOKS = [(132, 52, 52), (54, 78, 118), (62, 98, 74), (152, 112, 62), (92, 62, 112), (168, 142, 104), (62, 58, 78), (112, 66, 48)]


def star(x, y, r, turn=0.0, points=5, inner=0.45):
    return shape([(x + (r if k % 2 == 0 else r * inner) * math.sin(turn + math.pi * k / points),
                   y - (r if k % 2 == 0 else r * inner) * math.cos(turn + math.pi * k / points)) for k in range(2 * points)])


def moon(s, x, y, r, turn=0.5):
    """A crescent's mask."""
    yy, xx = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    a = np.clip((r - np.hypot(xx - x, yy - y)) * OVER + 0.5, 0, 1)
    c = np.clip((r * 0.86 - np.hypot(xx - x - r * 0.5 * math.cos(turn), yy - y + r * 0.5 * math.sin(turn))) * OVER + 0.5, 0, 1)
    return a * (1 - c)


def gilded(s, mask, seed, color=GOLD, high=3.0):
    """Old gold: worn flat paint with a round edge."""
    n = s.noise(max(4, s.w // 14), max(4, s.h // 14), seed)
    s.put(mask, np.array(color, float) * (0.84 + 0.28 * n)[..., None])
    s.high = s.high * (1 - mask) + (high * np.clip(blur(mask, OVER) * 2 - 0.9, 0, 1) + n) * mask


def word(s, text, left, right, top, foot, seed=1, **more):
    """The mask of a word cut by hand."""
    img, places = cut_word(s.size[::-1], text, left, right, top, foot, OVER, seed, **more)
    return np.asarray(img).astype(float) / 255, places


def book_row(s, x0, x1, top, foot, seed, wide=(9, 19)):
    """A shelf of books, some of them leaning or lying."""
    rng = np.random.default_rng(seed)
    x = x0
    before = -1
    s.put(s.mask(rect(x0, top, x1, foot)), (34, 24, 26), 0)
    while x < x1 - wide[0] * 0.6:
        w = min(rng.uniform(*wide), x1 - x)
        k = rng.integers(len(BOOKS))
        k = (k + 1) % len(BOOKS) if k == before else k
        before = k
        color = np.array(BOOKS[k], float) * rng.uniform(0.86, 1.1)
        up = top + (foot - top) * rng.uniform(0.06, 0.3)
        m = s.mask(rect(x + 0.4, up, x + w - 0.4, foot, 1.2))
        # A round spine.
        xx = np.mgrid[0:s.size[0], 0:s.size[1]][1] / OVER
        across = np.clip((xx - x) / w, 0, 1)
        s.put(m, color * (0.6 + 0.5 * np.sin(math.pi * across) ** 0.7)[..., None], 2 + 3 * np.sin(math.pi * across))
        for t in ((0.16, 0.8) if rng.random() < 0.6 else (0.12, 0.2, 0.74)):
            y = up + (foot - up) * t
            s.put(s.mask(rect(x + 1.2, y, x + w - 1.2, y + 1.6)), np.array(GOLD) * 0.9)
        if w > 12 and rng.random() < 0.5:
            y = up + (foot - up) * 0.46
            s.put(s.mask(star(x + w / 2, y, w * 0.24)) if rng.random() < 0.6 else moon(s, x + w / 2, y, w * 0.24), np.array(GOLD) * 0.95)
        x += w


def hush(s, share, to=(74, 48, 48)):
    """Pulls the colors of a sheet together, so that what is behind the players stays behind them."""
    s.color = s.color * (1 - share) + np.array(to, float) * share


def bookcase():
    """The low cases along the walls of the room."""
    s = Sheet(256, 256)
    boards(s, 8, [WALNUT, (100, 64, 44)], 11)
    for row in range(4):
        for col in range(2):
            book_row(s, 128 * col + 9, 128 * col + 119, 64 * row + 5, 64 * row + 56, 20 + 7 * row + col)
    for col in range(3):
        gilded(s, s.mask(rect(128 * col - 1.2, 0, 128 * col + 1.2, 256)), 41, DARK_GOLD)
    hush(s, 0.6)
    return s.done(0.6)


def wallpaper():
    """The walls over the cases: dusty wine red with wide stripes that hardly show, so that a fly ball and the crowd stand out."""
    s = Sheet(64, 64)
    x = np.mgrid[0:s.size[0], 0:s.size[1]][1] / OVER
    m = np.clip((np.abs(x - 32) - 16) * 1.0 + 0.5, 0, 1)[..., None]
    s.color = (np.array((98, 58, 66)) * m + np.array((91, 53, 61)) * (1 - m)) * (0.96 + 0.08 * s.noise(24, 24, 45))[..., None]
    return s.done(0.4)


def wall_shelf():
    """The outfield wall: one row of great old books, with a rail over it."""
    s = Sheet(256, 128)
    boards(s, 5, [WALNUT], 51)
    book_row(s, 5, 251, 18, 112, 58, (22, 40))
    gilded(s, s.mask(rect(0, 2, 256, 8)), 61)
    gilded(s, s.mask(rect(0, 114, 256, 117)), 62, DARK_GOLD)
    hush(s, 0.42)
    return s.done(0.7)


def carpet():
    """Plum with a harlequin pattern so soft that it doesn't flicker."""
    s = Sheet(128, 128)
    y, x = np.mgrid[0:256, 0:256] / 128.0  # two diamonds across
    d = np.abs((x % 1) - 0.5) + np.abs((y % 1) - 0.5)
    m = blur(np.clip((0.5 - d) * 60 + 0.5, 0, 1), 1)
    pile = s.noise(64, 64, 71) * 0.6 + s.noise(20, 20, 72) * 0.4
    s.color = (np.array(PLUM) * m[..., None] + np.array(DEEP_PLUM) * (1 - m[..., None])) * (0.84 + 0.3 * pile)[..., None]
    line = np.clip(1 - np.abs(0.5 - d) * 44, 0, 1)
    s.put(line * 0.55, GOLD)
    return s.done(0.6)


def dust():
    """The infield: fine sand with a little stardust in it."""
    s = Sheet(128, 128)
    n = s.noise(5, 5, 81) * 0.5 + s.noise(17, 17, 82) * 0.3 + s.noise(60, 60, 83) * 0.2
    s.color = np.array((176, 136, 126)) * (0.86 + 0.28 * n)[..., None]
    s.high = 1.5 * n
    rng = np.random.default_rng(84)
    for _ in range(26):
        s.put(s.mask(star(rng.uniform(4, 124), rng.uniform(4, 124), rng.uniform(1.0, 1.9), rng.uniform(0, 6), 4, 0.35)), (226, 200, 170))
    return s.done(0.6)


def rug():
    """The round rug around a base: night blue with a ring of stars and moons."""
    w = 256
    s = Sheet(w, w, NIGHT)
    c = w / 2
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER - c
    r = np.hypot(x, y)
    s.alpha = np.clip((c - 1 - r) * 2, 0, 1)
    pile = s.noise(90, 90, 91)
    s.color = np.array((78, 66, 128)) * (0.84 + 0.3 * pile)[..., None]

    def ring(a, b):
        return np.clip((r - a) * 2, 0, 1) * np.clip((b - r) * 2, 0, 1)
    gilded(s, ring(116, 125), 92, high=1)
    s.put(ring(80, 112), np.array(DEEP_PLUM) * 0.95)
    gilded(s, ring(77, 80), 93, high=1)
    for k in range(12):
        t = 2 * math.pi * k / 12
        px, py = c + 96 * math.sin(t), c - 96 * math.cos(t)
        gilded(s, s.mask(star(px, py, 12, t)) if k % 2 else moon(s, px, py, 11, math.pi / 2 - t), 94 + k, high=1)
    # The big star in the middle, of lines like the circle of a spell.
    for k in range(8):
        a, b = (2 * math.pi * (k + q) / 8 for q in (0, 3))
        p, q = np.array((math.sin(a), -math.cos(a))) * 72, np.array((math.sin(b), -math.cos(b))) * 72
        n = np.array((p[1] - q[1], q[0] - p[0])) / np.linalg.norm(p - q) * 1.6
        gilded(s, s.mask(shape([tuple(v + c) for v in (p - n, q - n, q + n, p + n)])), 110 + k, high=1)
    return clear(s.done(0.6, wrap=False), (150, 116, 60))


def mound():
    s = Sheet(128, 128)
    y, x = np.mgrid[0:256, 0:256] / 128 - 1
    n = s.noise(9, 9, 121) * 0.6 + s.noise(40, 40, 122) * 0.4
    s.color = np.array((180, 140, 128)) * (0.86 + 0.26 * n)[..., None] * (1.06 - 0.16 * np.hypot(x, y))[..., None]
    return s.done(0.5, wrap=False)


def panel():
    """Walnut panels with a gold line, for the low walls and balconies."""
    s = Sheet(128, 64)
    boards(s, 3, [WALNUT, (104, 66, 46)], 131)
    for x in (0, 64):
        m = s.mask(rect(x + 6, 9, x + 58, 56, 2))
        s.put(m, high=0)
        s.put(s.mask(rect(x + 9, 12, x + 55, 53, 2)), high=2.5)
        inner = s.mask(rect(x + 12, 15, x + 52, 50, 2)) - s.mask(rect(x + 13.6, 16.6, x + 50.4, 48.4, 2))
        s.put(np.clip(inner, 0, 1), np.array(GOLD) * 0.92)
    gilded(s, s.mask(rect(0, 0, 128, 3.5)), 133)
    return s.done(1.0)


def walnut():
    s = Sheet(128, 128)
    boards(s, 6, [WALNUT, (102, 64, 44), PALE_WALNUT, (108, 70, 48)], 141)
    return s.done(0.9)


def gold():
    s = Sheet(64, 64)
    n = s.noise(5, 5, 151) * 0.6 + s.noise(20, 20, 152) * 0.4
    s.color = np.array(GOLD) * (0.8 + 0.4 * n)[..., None]
    s.high = n
    return s.done(0.8)


def velvet():
    """The benches."""
    s = Sheet(64, 64)
    x = np.mgrid[0:128, 0:128][1] / 128
    fold = 0.5 + 0.5 * np.cos(2 * math.pi * x * 4)
    s.color = np.array((106, 62, 118)) * (0.74 + 0.34 * fold + 0.1 * s.noise(24, 24, 161))[..., None]
    s.high = fold * 2
    return s.done(0.7)


def pipe():
    """An organ pipe, all the way around and from its foot to its top."""
    s = Sheet(64, 128)
    x, y = np.mgrid[0:256, 0:128][1] / 128, np.mgrid[0:256, 0:128][0] / 256
    shine = 0.62 + 0.5 * np.exp(-((x - 0.36) / 0.1) ** 2) + 0.18 * np.exp(-((x - 0.72) / 0.08) ** 2)
    s.color = np.array((206, 158, 84)) * (shine * (0.94 + 0.12 * s.noise(3, 18, 171)))[..., None]
    for t in (0.03, 0.1, 0.9):
        s.put(np.clip(1 - np.abs(y - t) * 90, 0, 1), DARK_GOLD, rise=2)
    return s.done(0.6, wrap=False)


def felt():
    """The hat: night blue felt with patches in the shape of stars and moons."""
    s = Sheet(256, 128)
    n = s.noise(80, 40, 181) * 0.6 + s.noise(9, 5, 182) * 0.4
    s.color = np.array((70, 56, 138)) * (0.8 + 0.36 * n)[..., None]
    for k, (x, y, r) in enumerate(((30, 34, 13), (78, 88, 17), (128, 30, 15), (170, 92, 13), (214, 40, 18), (238, 104, 10), (24, 104, 10), (120, 104, 9))):
        m = s.mask(star(x, y, r, 0.3 * k)) if k % 2 else moon(s, x, y, r, 0.6 + k)
        gilded(s, m, 183 + k, (226, 196, 118), 2)
    return s.done(0.8)


def crystal():
    """What is inside the crystal ball: mist that turns, and a few stars."""
    w, h = 256, 128
    s = Sheet(w, h)
    y, x = np.mgrid[0:2 * h, 0:2 * w] / (2 * h)
    a = s.noise(6, 4, 201)
    b = s.noise(8, 5, 202)
    swirl = 0.5 + 0.5 * np.sin(2 * math.pi * (x + 1.6 * a + 0.8 * y) * 2 + 3 * b)
    s.color = np.array((86, 60, 168)) * (1 - swirl[..., None]) + np.array((150, 196, 232)) * swirl[..., None]
    s.color = s.color * (0.7 + 0.5 * b)[..., None]
    rng = np.random.default_rng(203)
    for k in range(18):
        s.put(s.mask(star(rng.uniform(8, w - 8), rng.uniform(18, h - 18), rng.uniform(2, 5), 0, 4, 0.28)), (255, 246, 220))
    return s.done(0)


def moon_window():
    """A round window with the moon in it. The light in the room is from here and from the candles."""
    w = 256
    s = Sheet(w, w, (36, 48, 104))
    c = w / 2
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER - c
    r = np.hypot(x, y)
    s.color = np.array((52, 66, 134)) * (1.25 - 0.45 * (y / c + 1) / 2)[..., None]
    s.color += np.array((96, 100, 96)) * np.exp(-(np.hypot(x + 6, y + 4) / 60) ** 2)[..., None]
    m = moon(s, c - 6, c - 2, 56, 0.35)
    s.put(m, np.array(MOON) * (0.92 + 0.12 * s.noise(9, 9, 211))[..., None])
    rng = np.random.default_rng(212)
    for _ in range(16):
        t, q = rng.uniform(0, 6.28), rng.uniform(66, 98)
        s.put(s.mask(star(c + q * math.cos(t), c + q * math.sin(t), rng.uniform(1.6, 4.4), 0, 4, 0.3)), (240, 236, 214))
    s.put(np.clip((r - 104) * 2, 0, 1), WALNUT, 5)
    for k in range(4):
        t = math.pi * k / 4
        d = np.abs(x * math.cos(t) + y * math.sin(t))
        s.put(np.clip((1.7 - d) * 2, 0, 1) * (r > 62), DARK_WALNUT, 4)
    for a, b in ((61, 64.5), (102, 106), (121, 126)):
        gilded(s, np.clip((r - a) * 2, 0, 1) * np.clip((b - r) * 2, 0, 1), 213, high=6)
    s.alpha = np.clip((c - 1 - r) * 2, 0, 1)
    return clear(s.done(0.8, wrap=False), DARK_WALNUT)


def ceiling():
    """The vault: night blue, with stars painted on it a long time ago."""
    s = Sheet(256, 256)
    n = s.noise(5, 5, 221) * 0.6 + s.noise(20, 20, 222) * 0.4
    s.color = np.array((50, 44, 96)) * (0.76 + 0.44 * n)[..., None]
    rng = np.random.default_rng(223)
    spots = []
    while len(spots) < 30:
        p = rng.uniform(12, 244, 2)
        if all(np.hypot(*(p - q)) > 30 for q in spots):
            spots.append(p)
            s.put(s.mask(star(*p, rng.choice((3, 4, 7)), rng.uniform(0, 1), 5 if rng.random() < 0.6 else 4, 0.38)), np.array((222, 186, 112)) * rng.uniform(0.75, 1.05))
    hush(s, 0.5, (58, 50, 112))  # a fly ball must not get lost among the stars
    return s.done(0.2)


def iron():
    s = Sheet(64, 64)
    n = s.noise(6, 6, 231) * 0.6 + s.noise(20, 20, 232) * 0.4
    s.color = np.array((70, 68, 84)) * (0.76 + 0.44 * n)[..., None]
    s.high = 2 * n
    return s.done(0.9)


def brew():
    """What is in the cauldron."""
    s = Sheet(64, 64)
    n = s.noise(5, 5, 241)
    s.color = np.array((72, 190, 96)) * (0.7 + 0.5 * n)[..., None]
    rng = np.random.default_rng(242)
    y, x = np.mgrid[0:128, 0:128] / 2
    for _ in range(11):
        cx, cy, r = rng.uniform(8, 56), rng.uniform(8, 56), rng.uniform(2.5, 6.5)
        d = np.hypot(x - cx, y - cy)
        s.put(np.clip((r - d) * 2, 0, 1), (126, 226, 120))
        s.put(np.clip(1 - np.abs(d - r), 0, 1), (210, 255, 170))
    return s.done(0.4)


def cover():
    """The front of a great book, white leather that the park colors, with gold corners and lines."""
    s = Sheet(64, 64)
    n = s.noise(14, 14, 251)
    s.color = np.full((128, 128, 3), 214.0) * (0.84 + 0.24 * n)[..., None]
    s.high = n * 1.5
    for a in (4, 55):
        gilded(s, s.mask(rect(0, a, 64, a + 3)), 252)
    return s.done(0.8)


def pages():
    s = Sheet(32, 32)
    y = np.mgrid[0:64, 0:64][0]
    s.color = np.array((226, 206, 166)) * (0.82 + 0.2 * ((y // 3) % 2) + 0.08 * s.noise(8, 16, 261))[..., None]
    return s.done(0)


def baseball():
    """A ball that only looks like one. The game's own ball shows hardly any red from afar, so the seams are thin and pale."""
    s = Sheet(64, 32)
    y, x = np.mgrid[0:64, 0:128]
    s.color = np.full((64, 128, 3), 246.0)
    seam = np.abs(y - 32 - 17 * np.sin(2 * math.pi * x / 64))
    s.put(np.clip(2.2 - seam, 0, 1), (226, 158, 152))
    return s.done(0)


_HAT_A = (0.92, [(.28, .34), (.36, .06), (.58, -.24), (.92, -.12), (.68, -.02), (.62, .30), (.80, .70), (.98, .72), (.95, .84), (.70, .86), (.72, 1.0), (.55, 1.0), (.51, .87), (.36, .87),
                 (.32, 1.0), (.14, 1.0), (.18, .86), (-.04, .84), (-.02, .72), (.17, .70)], [[(.43, .42), (.50, .66), (.36, .66)]])
_BALL_O = (0.90, [(.45 + .46 * math.sin(2 * math.pi * k / 18), .5 - .5 * math.cos(2 * math.pi * k / 18)) for k in range(18)],
           [[(.55 + .25 * math.sin(2 * math.pi * k / 14), .40 - .27 * math.cos(2 * math.pi * k / 14)) for k in range(14)]])


def sign():
    """The park's name in worn gold on the cover of a book. The A wears a wizard's hat, and there is a crescent for an O."""
    w, h = 512, 128
    s = Sheet(w, h)
    n = s.noise(80, 20, 271) * 0.5 + s.noise(12, 4, 272) * 0.5
    s.color = np.array((66, 46, 98)) * (0.76 + 0.44 * n)[..., None]
    s.high = n * 2
    edge = s.mask(rect(5, 5, w - 5, h - 5, 6)) - s.mask(rect(9, 9, w - 9, h - 9, 4))
    gilded(s, np.clip(edge, 0, 1), 273)
    for x in (30, w - 30):
        gilded(s, s.mask(star(x, 64, 15, 0.1)), 274)
    text = "MAGIC HOUSE"
    letters, _ = word(s, text, 54, w - 54, lambda u: 32 - 7 * math.sin(math.pi * u), lambda u: 101 + 4 * math.sin(math.pi * u), 6, swap={1: _HAT_A, 7: _BALL_O}, middle=True, stretch=1.2, gap=0.05)
    whole = Image.fromarray((letters * 255).astype(np.uint8))
    back = np.asarray(grow(whole, 3 * OVER)).astype(float) / 255
    for k in range(7, 0, -1):
        s.put(np.roll(back, (k, round(k * 0.7)), (0, 1)), (24, 14, 34), 0)
    s.put(back, (40, 22, 48), 1)
    gone = np.clip((0.24 - s.noise(90, 26, 275)) * 9, 0, 1) * 0.6
    s.put(letters, np.array((232, 194, 112)) * (0.92 + 0.14 * s.noise(9, 60, 276))[..., None], 3)
    s.put(letters * gone, DARK_GOLD)
    s.put(np.clip(letters - np.roll(letters, 3, 0), 0, 1), PALE_GOLD)
    return s.done(0.7, wrap=False)


PAPER, INK, RED_INK = (222, 200, 156), (64, 40, 46), (140, 44, 44)


def scoreboard():
    """The page of a book with the score, and the digits and lamps for the game under it. All places are those of the
    Pinthouse's, so that the game writes on it the same way."""
    width, height = SCOREBOARD
    s = Sheet(width, height)
    n = s.noise(12, 4, 281) * 0.6 + s.noise(60, 16, 282) * 0.4
    s.color = np.array((58, 42, 80)) * (0.8 + 0.4 * n)[..., None]
    gilded(s, np.clip(s.mask(rect(4, 4, width - 4, height - 4, 5)) - s.mask(rect(8, 8, width - 8, height - 8, 3)), 0, 1), 283)
    for i, (x, label) in enumerate(zip(SLATES, "123456789RHE")):
        m, _ = word(s, label, x + 4, x + SLATE[0] - 4, 15, 28, i, middle=True, stretch=1.0)
        s.put(m, PALE_GOLD if i < 9 else GOLD)
    for y, name in zip(SLATE_ROWS, ("GUEST", "HOME")):
        s.put(word(s, name, 38, 126, y + 3, y + SLATE[1] - 3, y, middle=True, stretch=1.15)[0], PALE_GOLD)
        for x in SLATES:
            s.put(s.mask(rect(x - 0.5, y - 0.5, x + SLATE[0] + 0.5, y + SLATE[1] + 0.5, 2)), DARK_GOLD, 2)
            s.put(s.mask(rect(x + 1.2, y + 1.2, x + SLATE[0] - 1.2, y + SLATE[1] - 1.2, 1.4)), PAPER, 1)
    for label, (x, _) in LAMPS.items():
        wide = {"BALL": 40, "STRIKE": 58, "OUT": 32}[label]
        s.put(word(s, label, x - 6 - wide, x - 6, LAMP_Y - 1, LAMP_Y + LAMP + 1, x, stretch=1.1)[0], PALE_GOLD)
    out = Image.new("RGBA", (width, height + DIGIT_HEIGHT), (58, 42, 80, 255))
    out.paste(s.done(0.6, 0.2, wrap=False), (0, 0))
    k, x = 4, 0
    for size in (DIGIT, NARROW_DIGIT):
        for ink in (INK, RED_INK):
            for digit in "0123456789":
                cell = Image.new("RGBA", (20 * k, DIGIT_HEIGHT * k), (*PAPER, 255))
                m, _ = cut_word(cell.size, digit, 2.4, 17.6, 3, 21, k, int(digit), middle=True, stretch=1.15)
                cell.paste((*ink, 255), (0, 0), m)
                cell = cell.crop((int(1.7 * k), 0, int(18.3 * k), DIGIT_HEIGHT * k))
                out.paste(cell.resize((size, DIGIT_HEIGHT), Image.LANCZOS), (x, height))
                x += size
    yy, xx = np.mgrid[0:LAMP * k, 0:LAMP * k] / k + 0.5 / k - LAMP / 2
    r = np.hypot(xx, yy)
    for n, color in enumerate(((36, 26, 50), (150, 220, 240), (250, 206, 110), (236, 104, 92))):
        a = np.full((LAMP * k, LAMP * k, 3), (58.0, 42.0, 80.0))
        for q, c in ((5.4, DARK_GOLD), (4.2, color)) + (((2.0, (255, 250, 232)),) if n else ()):
            m = np.clip((q - r) * k, 0, 1)[..., None]
            a = a * (1 - m) + np.array(c) * m
        out.paste(Image.fromarray(a.astype(np.uint8)).convert("RGBA").resize((LAMP, LAMP), Image.LANCZOS), (x + LAMP * (n % 2), height + LAMP * (n // 2)))
    off = out.crop((x, height, x + LAMP, height + LAMP))
    for left, count in LAMPS.values():
        for n in range(count):
            out.paste(off, (left + (LAMP + 3) * n, LAMP_Y))
    return out


def rim():
    """A balcony's edge: a fringe of plum with gold tassels."""
    s = Sheet(64, 32)
    y, x = np.mgrid[0:64, 0:128] / 2
    wave = 17 + 9 * np.sin(math.pi * ((x % 32) / 32))
    s.alpha = np.clip((wave - y) * 2, 0, 1)
    s.color = np.array((112, 60, 112)) * (0.8 + 0.3 * s.noise(20, 8, 291))[..., None]
    s.put(np.clip(1.6 - np.abs(wave - 2.4 - y), 0, 1), GOLD)
    s.put(s.mask(rect(0, 0, 64, 4)), GOLD)
    return clear(s.done(0.6, wrap=False), GOLD)


def flat(color):
    return Image.new("RGBA", (8, 8), (*color, 255))


def own_textures():
    out = {f.__name__: f() for f in (bookcase, wallpaper, wall_shelf, carpet, dust, rug, mound, panel, walnut, gold, velvet, pipe, felt, crystal,
                                     moon_window, ceiling, iron, brew, cover, pages, baseball, sign, scoreboard, rim, flame, glow)}
    out["grass_edge"] = grass_edge()
    out["wax"] = flat((240, 226, 196))
    out["dark"] = flat((22, 14, 22))
    out["white"] = flat((255, 255, 255))
    return out


if __name__ == "__main__":
    import sys
    images = own_textures()
    sheet = Image.new("RGB", (1560, 1300), (90, 90, 90))
    x = y = row = 0
    for img in images.values():
        if x + img.width > 1560:
            x, y, row = 0, y + row + 6, 0
        sheet.paste(img, (x, y), img)
        x, row = x + img.width + 6, max(row, img.height)
    sheet.save(sys.argv[1])
