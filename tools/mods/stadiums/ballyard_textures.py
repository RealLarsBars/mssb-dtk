"""The textures of Toadsworth's Ballyard, drawn in code. Nothing here comes from the game.

The park is a private club that has been in the family for a hundred years: weathered brick under ivy, limestone, racing green
paint, mahogany and brass that nobody polishes any more. No gold, no bright colors: the only loud things are the members."""

import math

import numpy as np
from PIL import Image, ImageDraw

from hand_letters import cut_word
from mansion_textures import line, shadow, solid
from pinthouse_textures import DIGIT, DIGIT_HEIGHT, LAMP, LAMP_Y, LAMPS, NARROW_DIGIT, SCOREBOARD, SLATE, SLATE_ROWS, SLATES, grass_edge
from toolshed_textures import OVER, Sheet, blur, boards, brick_sheet, rect, shape

BRICK = (150, 84, 66)
LIME, PALE_LIME = (206, 192, 160), (232, 222, 194)
GREEN, DEEP_GREEN, LEAF = (34, 72, 54), (22, 50, 40), (70, 112, 50)
MAHOGANY = ((104, 52, 34), (92, 44, 30), (112, 58, 38))
BRASS, DARK_BRASS = (188, 150, 82), (118, 88, 46)
CREAM = (238, 228, 200)
CLAY = (176, 118, 84)


def grid(s):
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    return x, y


def plain(color, seed=1, spread=0.16, size=32):
    s = Sheet(size, size)
    s.color = np.array(color, float) * (1 - spread / 2 + spread * (0.6 * s.noise(4, 4, seed) + 0.4 * s.noise(11, 11, seed + 1)))[..., None]
    return s.done(0, 0)


def bricks():
    s = brick_sheet(128, 16, 8, BRICK, 7)
    return s.done(0.7, 0.25)


def limestone():
    """Large smooth blocks, a little stained."""
    s = Sheet(128, 128, (150, 136, 110))
    rng = np.random.default_rng(3)
    rough = s.noise(20, 20, 4) * 0.6 + s.noise(50, 50, 5) * 0.4
    for r in range(4):
        for k in range(2):
            x = k * 64 + (32 if r % 2 else 0)
            for ox in (0, -128):
                m = s.mask(rect(x + ox + 0.8, r * 32 + 0.8, x + ox + 63.2, r * 32 + 31.2, 1.5))
                s.put(m, np.array(LIME) * rng.uniform(0.94, 1.05) * (0.88 + 0.2 * rough)[..., None])
                s.high += m * 2.5
    s.high = blur(s.high, OVER * 0.5) + rough * 0.7
    s.tint(0.9 + 0.16 * s.noise(3, 4, 6))
    return s.done(0.6, 0.25)


def molding():
    """A cut stone edge: a round, a groove and a row of small blocks."""
    s = Sheet(64, 32, LIME)
    x, y = grid(s)
    s.tint(0.9 + 0.16 * s.noise(12, 6, 8))
    s.high = 4 * np.sqrt(np.clip(1 - ((y - 6) / 6) ** 2, 0, 1)) + 2.5 * (y > 14) * (y < 26) * (np.abs((x / 16) % 1 - 0.5) < 0.3) + 1.5 * (y > 27)
    s.high = blur(s.high, OVER * 0.4)
    return s.done(0.9, 0.5)


# Leaves

def leaves(s, places, rng, size, tones):
    """Paints one leaf after the other, the lowest first."""
    for x, y in places:
        r = size * rng.uniform(0.75, 1.2)
        turn = math.pi / 2 + rng.normal(0, 0.7)
        tone = np.array(tones[rng.integers(len(tones))]) * rng.uniform(0.78, 1.16)
        # Three points, like the ivy of an old wall.
        spots = [(1.0, 0), (0.55, 0.5), (0.85, 0.95), (0.4, 1.7), (0.5, 2.6), (0.3, math.pi), (0.5, -2.6), (0.4, -1.7), (0.85, -0.95), (0.55, -0.5)]
        points = [(x + r * a * math.cos(t + turn), y + r * a * math.sin(t + turn)) for a, t in spots]
        for ox in (-s.w, 0, s.w):
            if -2 * r < x + ox < s.w + 2 * r:
                yield [(px + ox, py) for px, py in points], tone, (x + ox, y, r, turn)


def paint_leaves(img, items, over=4):
    pen = ImageDraw.Draw(img)
    for points, tone, (x, y, r, turn) in items:
        dark = tuple(int(v) for v in (tone * 0.42).clip(0, 255))
        pen.polygon([(px * over + 0.12 * r * over, py * over + 0.24 * r * over) for px, py in points], fill=(*dark, 255))
        pen.polygon([(px * over, py * over) for px, py in points], fill=(*(int(v) for v in tone.clip(0, 255)), 255))
        light = tuple(int(v) for v in (tone * 1.3 + 10).clip(0, 255))
        pen.line([((x - r * 0.25 * math.cos(turn)) * over, (y - r * 0.25 * math.sin(turn)) * over), ((x + r * 0.75 * math.cos(turn)) * over, (y + r * 0.75 * math.sin(turn)) * over)], fill=(*light, 255), width=max(1, round(over * 0.5)))


IVY_TONES = ((62, 104, 44), (78, 122, 52), (50, 88, 42), (92, 132, 60), (58, 98, 50))


def ivy(thick=True):
    """What grows on the wall. thick: a whole cushion of leaves with a ragged foot; else some runners with brick between them."""
    w, h = 256, 128
    s = Sheet(w, h)
    rng = np.random.default_rng(12 if thick else 13)
    img = Image.new("RGBA", (w * 4, h * 4), (40, 62, 32, 0))
    pen = ImageDraw.Draw(img)
    x = np.arange(w)
    wave = 9 * np.sin(2 * math.pi * x / w * 2 + 1) + 6 * np.sin(2 * math.pi * x / w * 5) + 4 * np.sin(2 * math.pi * x / w * 9 + 2)
    if thick:
        foot = 106 + wave
        # The two ends are ragged too, so that a piece can stand alone.
        body = [(10 + 5 * math.sin(k * 1.9), k * 6) for k in range(20)]
        shape_ = [(px * 4, py * 4) for px, py in body] + [(px * 4, (foot[px] - 6) * 4) for px in range(14, w - 14, 4)] + [((w - px) * 4, py * 4) for px, py in body[::-1]]
        pen.polygon(shape_, fill=(38, 62, 34, 255))
        places = []
        for _ in range(1500):
            px, py = rng.uniform(5, w - 5), rng.uniform(-2, 118)
            side = min(px, w - px)
            if py < foot[int(px)] - 3 and side > 9 + 5 * math.sin(py / 6 * 1.9) * (1 if px < w / 2 else -1):
                places.append((px, py))
        places.sort(key=lambda p: -p[1] + rng.uniform(-14, 14))
        paint_leaves(img, leaves(s, places, rng, 5.4, IVY_TONES))
    else:
        places = []
        for k in range(13):
            px, py = rng.uniform(0, w), -2.0
            end = rng.uniform(30, 122)
            way = 0.0
            trail = [(px, py)]
            while py < end:
                way = 0.8 * way + rng.normal(0, 0.8)
                px, py = px + way, py + rng.uniform(2.2, 3.6)
                trail.append((px, py))
                for _ in range(2 if py < end * 0.6 else 1):
                    places.append((px + rng.normal(0, 4.2), py + rng.normal(0, 2)))
            for ox in (-w, 0, w):
                pen.line([((a + ox) * 4, b * 4) for a, b in trail], fill=(76, 58, 40, 255), width=5)
        for _ in range(230):
            places.append((rng.uniform(0, w), abs(rng.normal(0, 7))))
        places.sort(key=lambda p: -p[1])
        paint_leaves(img, leaves(s, [(p[0] % w, p[1]) for p in places], rng, 4.6, IVY_TONES))
    small = img.convert("RGBa").resize((w, h), Image.BOX).convert("RGBA")
    return solid(small, (46, 72, 38))


def hedge():
    """Clipped box."""
    s = Sheet(64, 64)
    n = s.noise(9, 9, 31) * 0.35 + s.noise(18, 18, 32) * 0.4 + s.noise(31, 31, 33) * 0.25
    s.color = np.array((58, 92, 48)) * (0.6 + 0.8 * n)[..., None]
    s.high = 4 * n
    return s.done(0.7)


def elm():
    """An old tree: clouds of leaves on a dark trunk."""
    w, h = 128, 128
    rng = np.random.default_rng(41)
    k = 4
    img = Image.new("RGBA", (w * k, h * k), (52, 78, 40, 0))
    pen = ImageDraw.Draw(img)
    pen.polygon([(57 * k, 128 * k), (60 * k, 84 * k), (69 * k, 84 * k), (73 * k, 128 * k)], fill=(74, 58, 44, 255))
    for x, y in ((38, 60), (90, 58), (64, 50), (48, 44), (82, 42)):
        pen.line([(65 * k, 94 * k), (x * k, y * k)], fill=(70, 54, 42, 255), width=4 * k)
    clouds = [(64, 24, 22), (38, 38, 21), (90, 36, 22), (24, 58, 19), (104, 58, 19), (64, 46, 26), (44, 66, 21), (84, 66, 21), (16, 74, 11), (112, 74, 11)]
    dots = []
    for cx, cy, r in clouds:
        pen.ellipse([(cx - r * 0.86) * k, (cy - r * 0.7) * k, (cx + r * 0.86) * k, (cy + r * 0.7) * k], fill=(46, 74, 38, 255))
        for _ in range(int(r * 11)):
            t, q = rng.uniform(0, 2 * math.pi), math.sqrt(rng.random())
            dx, dy = q * math.cos(t), q * math.sin(t)
            dots.append((cy + dy * r * 0.8 + rng.normal(0, 5), cx + dx * r, cy + dy * r * 0.8, 0.98 - 0.42 * dy + 0.12 * dx * -1))
    dots.sort(key=lambda d: -d[0])
    for _, x, y, light in dots:
        r = rng.uniform(1.8, 3.4)
        c = np.array((88, 122, 54)) * light * rng.uniform(0.82, 1.12)
        pen.ellipse([(x - r) * k, (y - r * 0.8) * k, (x + r) * k, (y + r * 0.8) * k], fill=(*(int(v) for v in c.clip(0, 255)), 255))
    return solid(img.convert("RGBa").resize((w, h), Image.BOX).convert("RGBA"), (56, 84, 42))


# Wood, paint and brass

def panel():
    """Mahogany paneling, waxed for a century."""
    s = Sheet(128, 128)
    boards(s, 6, MAHOGANY, 51, vertical=True, wear=0.3)
    s.high *= 0.25
    x, y = grid(s)
    for x0, y0, x1, y1 in ((8, 8, 56, 78), (72, 8, 120, 78), (8, 88, 56, 120), (72, 88, 120, 120)):
        outer, inner = s.mask(rect(x0, y0, x1, y1, 2)), s.mask(rect(x0 + 6, y0 + 6, x1 - 6, y1 - 6, 2))
        s.put(outer * (1 - inner), high=-2.4)
        s.put(inner, high=1.6)
    s.high = blur(s.high, OVER * 0.8)
    s.tint(1.0 + 0.12 * np.sin(2 * math.pi * x / 128))
    return s.done(0.8, 0.5)


def seats():
    """The front of a row: green slats with an iron foot at each end."""
    s = Sheet(64, 32, (20, 34, 28))
    n = s.noise(24, 5, 61)
    for y0 in (1, 8.5, 16):
        m = s.mask(rect(1.5, y0, 62.5, y0 + 6, 1.5))
        s.put(m, np.array(GREEN) * 1.3 * (0.86 + 0.26 * n)[..., None], 3)
    for x0 in (0, 61):
        s.put(s.mask(rect(x0, 0, x0 + 3, 32)), (44, 44, 42), 4)
    s.high = blur(s.high, OVER * 0.5)
    return s.done(0.7)


def awning():
    """Canvas in the colors of the club, with a scalloped edge."""
    w, h = 64, 64
    s = Sheet(w, h)
    x, y = grid(s)
    stripe = (x // 16) % 2
    fold = 0.92 + 0.1 * np.cos(2 * math.pi * x / 16)
    s.color = np.where(stripe[..., None] > 0, np.array(CREAM), np.array(GREEN) * 1.25) * (fold * (0.94 + 0.1 * s.noise(5, 7, 71)))[..., None]
    s.color = np.where((np.abs(y - 45) < 0.9)[..., None], np.array(BRASS, float), s.color)
    foot = 52 + 11 * np.sqrt(np.clip(1 - ((x % 16 - 8) / 8) ** 2, 0, 1))
    s.tint(np.where(y > 46, 0.88, 1.0))
    s.alpha = (y < foot).astype(float)
    return solid(s.done(0, 0, wrap=False), GREEN)


def iron_rail():
    """A cast iron railing with a mushroom in every bay."""
    w, h = 64, 32
    s = Sheet(w, h, (28, 44, 38))
    m = np.maximum(s.mask(rect(0, 1, 64, 4)), s.mask(rect(0, 28, 64, 31)))
    for x in (0, 62):
        m = np.maximum(m, s.mask(rect(x, 0, x + 2, 32)))
    for x in (9, 53):
        m = np.maximum(m, s.mask(rect(x, 3, x + 2, 29)))
    cap = s.mask(lambda d, k: d.pieslice([19 * k, 6 * k, 45 * k, 30 * k], 180, 360, fill=255))
    cap = cap * (1 - s.mask(lambda d, k: d.ellipse([28 * k, 9 * k, 36 * k, 15 * k], fill=255)))
    m = np.maximum(m, np.maximum(cap, s.mask(rect(28, 18, 36, 29, 2))))
    s.alpha = m
    s.high = m * 2
    s.tint(1.0 + 0.5 * m * (1 - grid(s)[1] / 40))
    return solid(s.done(0.6), (28, 44, 38))


def wire():
    """The basket on top of the wall."""
    color = (128, 146, 134)  # not as dark as the ivy, or nobody sees it from home plate
    s = Sheet(32, 32, color)
    x, y = grid(s)
    a, b = np.abs(((x + y) / 16) % 1 - 0.5), np.abs(((x - y) / 16) % 1 - 0.5)
    s.alpha = ((a > 0.42) | (b > 0.42)).astype(float)
    return solid(s.done(0, 0), color)


def fan_cage():
    """The front of a big old fan: brass wires that swirl from the hub to the rim, and nothing between them."""
    s = Sheet(128, 128, BRASS)
    x, y = grid(s)
    r, t = np.hypot(x - 64, y - 64), np.arctan2(y - 64, x - 64)
    spokes = 20
    off = np.abs(((t + 0.9 * (r / 62) ** 1.3) * spokes / (2 * math.pi)) % 1 - 0.5) * 2 * math.pi * np.maximum(r, 1) / spokes
    wires = (off < 0.95) & (r > 14) & (r < 62)
    rings = (np.abs(r - 60) < 2.6) | (np.abs(r - 38) < 1.1)
    hub = r < 15
    s.alpha = (wires | rings | hub).astype(float)
    shine = 0.86 + 0.5 * np.clip(np.cos(t + 2.2), 0, 1) ** 3
    s.color = np.array(BRASS) * 1.12 * shine[..., None]
    s.put((np.abs(r - 13.5) < 1.2).astype(float), np.array(BRASS) * 0.5)
    s.put((r < 10).astype(float), np.array(GREEN) * 1.15)
    s.put((np.abs(r - 6) < 0.8).astype(float), np.array(BRASS) * 1.3)
    return solid(s.done(0, 0), tuple(int(v) for v in np.array(BRASS)))


def gust():
    """A streak of moving air, thin at both ends."""
    x, y = np.meshgrid(np.linspace(0, 1, 64), np.linspace(-1, 1, 16))
    line = np.exp(-((y - 0.3 * np.sin(5 * x)) / 0.3) ** 2) * np.sin(math.pi * x) ** 1.2
    out = np.full((16, 64, 4), 255.0)
    out[..., 3] = 200 * line
    return Image.fromarray(out.astype(np.uint8), "RGBA")


def framed(s, x0, y0, x1, y1, lit, stone=PALE_LIME, arch=0.0):
    """A sash window in a frame of stone."""
    def outline(grow):
        points = [(x0 - grow, y1 + grow), (x0 - grow, y0)]
        if arch:
            points += [((x0 + x1) / 2 - ((x1 - x0) / 2 + grow) * math.cos(t), y0 - (arch + grow) * math.sin(t)) for t in np.linspace(0, math.pi, 13)]
        else:
            points += [(x0 - grow, y0 - grow), (x1 + grow, y0 - grow)]
        return points + [(x1 + grow, y0), (x1 + grow, y1 + grow)]
    x, y = grid(s)
    outer, inner = s.mask(shape(outline(3.2))), s.mask(shape(outline(0)))
    shadow(s, outer, 1.5, 0.4, 1.5)
    s.put(outer, np.array(stone) * (0.92 + 0.14 * s.noise(9, 9, 81))[..., None], 3)
    if lit:
        fire = np.clip(1 - np.hypot((x - (x0 + x1) / 2) / (x1 - x0), (y - y1) / (y1 - y0) / 1.3), 0, 1)[..., None]
        s.put(inner, np.array((222, 150, 72)) * (1 - fire) + np.array((255, 220, 148)) * fire, 0)
    else:
        sky = np.clip(((x - x0) * 0.5 + (y1 - y)) / (y1 - y0) - 0.35, 0, 1)[..., None]
        s.put(inner, np.array((54, 66, 74)) * (1 - sky) + np.array((158, 176, 180)) * sky, 0)
    mx, my = (x0 + x1) / 2, y0 + (y1 - y0) * 0.48
    bars = np.maximum.reduce([s.mask(rect(mx - 0.9, y0 - arch, mx + 0.9, y1)), s.mask(rect(x0, my - 1.2, x1, my + 1.2)), s.mask(rect(x0, (y1 + my) / 2 - 0.7, x1, (y1 + my) / 2 + 0.7))])
    s.put(bars * inner, CREAM, 1.5)
    s.put(s.mask(rect(x0 - 5, y1 + 2, x1 + 5, y1 + 6, 1)), stone, 5)


def club_wall():
    """Between the two decks of the grandstand: tall windows of the members' lounge in mahogany."""
    s = Sheet(256, 128)
    boards(s, 12, MAHOGANY, 91, vertical=True, wear=0.3)
    s.high *= 0.25
    x, y = grid(s)
    s.put(s.mask(rect(0, 112, 256, 128)), np.array(MAHOGANY[1]) * 0.8, 3)
    s.put(s.mask(rect(0, 0, 256, 9)), np.array(LIME) * 0.95, 4)
    for k in range(4):
        framed(s, 16 + 64 * k, 36, 48 + 64 * k, 102, k in (0, 2, 3), CREAM, 14)
        lamp = 64 * (k + 1) % 256
        for ox in (0, 256):
            glow = np.exp(-(((x - lamp + ox) / 11) ** 2 + ((y - 46) / 15) ** 2))
            s.color += np.array((120, 78, 30)) * glow[..., None]
            s.put(s.mask(lambda d, q: d.ellipse([(lamp - ox - 3.2) * q, 40 * q, (lamp - ox + 3.2) * q, 50 * q], fill=255)), (255, 232, 172), 3)
            s.put(s.mask(rect(lamp - ox - 1, 50, lamp - ox + 1, 60)), BRASS, 3)
    return s.done(0.6, 0.35)


def townhouse(kind):
    """The houses across the street. They have been in good families for a while."""
    w, h = 128, 256
    if kind == 0:
        s = Sheet(w, h)
        big = brick_sheet(256, 40, 20, (142, 78, 62), 101)
        s.color, s.high = big.color[:, :w * OVER].copy(), big.high[:, :w * OVER] * 0.5
    elif kind == 1:
        s = Sheet(w, h, (208, 196, 166))
        y = grid(s)[1]
        s.tint((0.92 + 0.14 * s.noise(6, 12, 102)) * np.where(y % 16 < 1, 0.86, 1))
    else:
        s = Sheet(w, h)
        big = brick_sheet(256, 40, 20, (112, 66, 60), 103)
        s.color, s.high = big.color[:, :w * OVER].copy(), big.high[:, :w * OVER] * 0.5
    stone = PALE_LIME if kind != 1 else (226, 216, 190)
    # The cornice, and a band under it.
    s.put(s.mask(rect(0, 0, w, 14)), np.array(stone), 6)
    s.put(s.mask(rect(0, 11, w, 14)), np.array(stone) * 0.6, 3)
    for k in range(10):
        s.put(s.mask(rect(k * 12.8 + 4, 13, k * 12.8 + 9, 20, 1)), np.array(stone) * 0.94, 5)
    s.put(s.mask(rect(0, 184, w, 190)), np.array(stone) * 0.95, 4)
    lit = {0: (1, 5), 1: (3, 4), 2: (0, 2, 4)}[kind]
    n = 0
    for row, (y0, y1, arch) in enumerate(((40, 76, 0), (100, 150, 8 if kind else 0))):
        for x0 in (12, 52, 92):
            framed(s, x0, y0, x0 + 24, y1, n in lit, stone, arch)
            n += 1
    # The ground floor: a door with a fan light, and two windows.
    framed(s, 12, 206, 36, 238, False, stone)
    framed(s, 92, 206, 116, 238, kind == 1, stone)
    s.put(s.mask(shape([(46, 256), (46, 212)] + [(64 - 18 * math.cos(t), 212 - 14 * math.sin(t)) for t in np.linspace(0, math.pi, 12)] + [(82, 212), (82, 256)])), np.array(stone), 5)
    s.put(s.mask(rect(51, 216, 77, 256)), ((38, 74, 58), (92, 40, 34), (34, 50, 70))[kind], 1)
    s.put(s.mask(lambda d, k: d.pieslice([52 * k, 201 * k, 76 * k, 227 * k], 180, 360, fill=255)), (240, 196, 118), 1)
    s.put(s.mask(lambda d, k: d.ellipse([71 * k, 236 * k, 74 * k, 239 * k], fill=255)), BRASS, 3)
    if kind != 1:  # ivy up one side
        rng = np.random.default_rng(104 + kind)
        img = Image.new("RGBA", (w * 4, h * 4))
        side = kind == 2
        places = [((rng.exponential(10) if side else w - rng.exponential(10)), rng.uniform(60, 256)) for _ in range(420)]
        places = [p for p in sorted(places, key=lambda p: -p[1]) if (p[0] if side else w - p[0]) < 5 + (p[1] - 60) * 0.13]
        out = s.done(0.8, 0.3, wrap=False)
        paint_leaves(img, leaves(s, places, rng, 4, IVY_TONES))
        out.alpha_composite(img.resize((w, h), Image.LANCZOS))
        return Image.fromarray(np.dstack([np.asarray(out)[..., :3], np.full((h, w), 255, np.uint8)]))
    return s.done(0.8, 0.3, wrap=False)


def slates():
    """The roofs."""
    s = Sheet(64, 64)
    x, y = grid(s)
    row = np.floor(y / 8).astype(int) % 8
    across = x / 8 + (row % 2) * 0.5
    tones = np.random.default_rng(111).uniform(0.84, 1.14, 64)
    t = y / 8 % 1
    q = np.abs(across % 1 - 0.5) * 2
    s.color = np.array((86, 92, 96)) * (tones[(np.floor(across).astype(int) % 8 + row * 11) % 64] * (0.6 + 0.4 * np.clip(t * 4, 0, 1)) * (0.75 + 0.25 * np.clip((1 - q) * 7, 0, 1)))[..., None]
    s.high = 2 * t
    return s.done(0.4, 0.2)


# The field

def dirt():
    s = Sheet(128, 128)
    n = s.noise(5, 5, 121) * 0.4 + s.noise(18, 18, 122) * 0.35 + s.noise(56, 56, 123) * 0.25
    s.color = np.array(CLAY) * (0.84 + 0.28 * n)[..., None]
    s.high = 1.6 * n
    return s.done(0.35)


def mosaic():
    """The floor around a base, as in the hall of the clubhouse: pale stone with a rosette laid into it."""
    w = 128
    s = Sheet(w, w, CLAY)
    x, y = grid(s)
    x, y = x - w / 2, y - w / 2
    r, t = np.hypot(x, y), np.arctan2(y, x)
    n = s.noise(26, 26, 131) * 0.6 + s.noise(5, 5, 132) * 0.4
    disc = np.clip((62 - r) * 2, 0, 1)
    pale, dark, tan = np.array((206, 190, 158)), np.array((112, 104, 78)), np.array((168, 128, 90))
    s.put(disc, pale * (0.88 + 0.2 * n)[..., None], 1)

    def ring(a, b, color):
        s.put(np.clip((r - a) * 2, 0, 1) * np.clip((b - r) * 2, 0, 1), color * (0.86 + 0.22 * n)[..., None], 1)
    ring(57, 62, dark)
    ring(52, 53.6, tan)
    petals = np.clip(((26 + 20 * np.abs(np.cos(4 * t))) - r) * 1.5, 0, 1) * np.clip((r - 15) * 2, 0, 1)
    s.put(petals, tan * (0.88 + 0.2 * n)[..., None], 1)
    inner = np.clip(((19 + 18 * np.abs(np.cos(4 * t)) ** 1.6) - r) * 1.5, 0, 1) * np.clip((r - 15) * 2, 0, 1)
    s.put(inner, pale * 0.96 * (0.88 + 0.2 * n)[..., None], 1)
    # The joints of the little stones.
    joints = np.maximum(np.abs((r / 4.2) % 1 - 0.5) > 0.45, np.abs((t * np.round(r / 4.2).clip(1) * 1.5 / math.pi) % 1 - 0.5) > 0.46)
    s.tint(1 - 0.12 * joints * disc)
    s.alpha = disc
    return solid(s.done(0, 0, wrap=False), CLAY)


# The scoreboard

BOARD = (30, 62, 48)
INK = (236, 226, 196)
SLATE_COLOR, TOTAL_COLOR = (20, 40, 34), (20, 40, 34)
WARM_INK = (240, 206, 122)


def enamel(w, h, seed, over):
    """Green paint on steel plates, a little faded toward the top."""
    y = np.mgrid[0:h * over, 0:w * over][0] / over
    small = Sheet(w, h)
    n = np.asarray(Image.fromarray((small.noise(24, 8, seed) * 0.5 + small.noise(60, 20, seed + 1) * 0.5) * 255).convert("L").resize((w * over, h * over))) / 255
    a = np.array(BOARD) * (0.9 + 0.16 * n + 0.08 * (1 - y / h))[..., None]
    return Image.fromarray(a.clip(0, 255).astype(np.uint8)).convert("RGBA")


def painted(img, text, x0, x1, y0, y1, over, color=INK, seed=1, gap=0.09, **more):
    cell, _ = cut_word(img.size, text, x0, x1, y0, y1, over, seed, gap, wobble=0.006, middle=True, **more)
    drop = Image.new("L", img.size)
    drop.paste(cell, (round(0.8 * over), round(1.0 * over)))
    img.paste((14, 30, 24, 255), (0, 0), drop)
    img.paste((*color, 255), (0, 0), cell)


def scoreboard():
    """The board that is turned by hand. All places are those of the Pinthouse's, so that the game writes on both the same way."""
    width, height = SCOREBOARD
    k = 4
    big = enamel(width, height, 141, k)
    pen = ImageDraw.Draw(big)
    for y in (30.0, 92.6):
        pen.rectangle([0, y * k, width * k, (y + 0.8) * k], fill=(*DARK_BRASS, 255))
    for i, (x, label) in enumerate(zip(SLATES, "123456789RHE")):
        painted(big, label, x + 4, x + SLATE[0] - 4, 13, 26, k, seed=i)
    for y, name in zip(SLATE_ROWS, ("GUEST", "HOME")):
        painted(big, name, 22, 136, y + 5, y + 22, k, seed=y, gap=0.16)
        for i, x in enumerate(SLATES):
            # An opening in the steel, with the edge of the frame lit from above.
            pen.rectangle([(x - 0.6) * k, (y - 0.6) * k, (x + SLATE[0] + 0.6) * k, (y + SLATE[1] + 0.6) * k], fill=(14, 28, 24, 255))
            pen.rectangle([x * k, (y + SLATE[1]) * k, (x + SLATE[0]) * k, (y + SLATE[1] + 0.9) * k], fill=(86, 118, 98, 255))
            pen.rectangle([x * k, y * k, (x + SLATE[0]) * k - 1, (y + SLATE[1]) * k - 1], fill=(*(TOTAL_COLOR if i > 8 else SLATE_COLOR), 255))
    for label, (x, _) in LAMPS.items():
        painted(big, label, x - 70, x - 9, LAMP_Y, LAMP_Y + 12, k, seed=x, gap=0.14)
    out = Image.new("RGBA", (width, height + DIGIT_HEIGHT), (*BOARD, 255))
    out.paste(big.resize((width, height), Image.LANCZOS), (0, 0))
    x = 0
    for size in (DIGIT, NARROW_DIGIT):
        for ink, paper in ((INK, SLATE_COLOR), (WARM_INK, TOTAL_COLOR)):
            for digit in "0123456789":
                cell = Image.new("RGBA", (16 * k, DIGIT_HEIGHT * k), (*paper, 255))
                shape_, _ = cut_word(cell.size, digit, 0.6, 15.4, 2, 22, k, int(digit), wobble=0.004, middle=True)
                cell.paste((*ink, 255), (0, 0), shape_)
                out.paste(cell.resize((size, DIGIT_HEIGHT), Image.LANCZOS), (x, height))
                x += size
    for n, color in enumerate(((18, 38, 32), (150, 206, 120), (244, 204, 110), (222, 96, 66))):
        cell = Image.new("RGBA", (LAMP * k, LAMP * k), (*BOARD, 255))
        pen = ImageDraw.Draw(cell)
        pen.ellipse([0.8 * k, 0.8 * k, 11.2 * k, 11.2 * k], fill=(*DARK_BRASS, 255))
        pen.ellipse([2.2 * k, 2.2 * k, 9.8 * k, 9.8 * k], fill=(*color, 255))
        out.paste(cell.resize((LAMP, LAMP), Image.LANCZOS), (x + LAMP * (n % 2), height + LAMP * (n // 2)))
    off = out.crop((x, height, x + LAMP, height + LAMP))
    for left, count in LAMPS.values():
        for n in range(count):
            out.paste(off, (left + (LAMP + 3) * n, LAMP_Y))
    return out


BOARD_HEAD = (512, 96)  # over the innings: GUEST and HOME, each with its runs, and room for the clock between them
HEAD_SCORE = (150, 24, 74, 58)  # from the middle to the nearest edge of the large number, its top, its width and its height


def board_head():
    w, h = BOARD_HEAD
    k = 4
    big = enamel(w, h, 151, k)
    pen = ImageDraw.Draw(big)
    pen.rectangle([0, 0, w * k, 3 * k], fill=(*DARK_BRASS, 255))
    pen.rectangle([0, 3 * k, w * k, 3.8 * k], fill=(*BRASS, 255))
    x, y, wide, tall = HEAD_SCORE
    for s, name in ((-1, "GUEST"), (1, "HOME")):
        x0 = w / 2 + s * x - (wide if s < 0 else 0)
        pen.rectangle([(x0 - 2) * k, (y - 2) * k, (x0 + wide + 2) * k, (y + tall + 2) * k], fill=(*DARK_BRASS, 255))
        pen.rectangle([x0 * k, y * k, (x0 + wide) * k, (y + tall) * k], fill=(*TOTAL_COLOR, 255))
        painted(big, name, w / 2 + s * 62 - 0 if s > 0 else w / 2 - 146, w / 2 + s * 62 if s < 0 else w / 2 + 146, 40, 62, k, seed=4 + s, gap=0.14)
    return big.resize((w, h), Image.LANCZOS)


def clock():
    """Its dots instead of numbers are Wrigley's."""
    w = 128
    s = Sheet(w, w, BRASS)
    x, y = grid(s)
    x, y = x - w / 2, y - w / 2
    r = np.hypot(x, y)
    s.high = 5 * np.sqrt(np.clip(1 - ((r - 57) / 6) ** 2, 0, 1))
    s.tint(0.84 + 0.3 * s.noise(7, 7, 161))
    face = np.clip((51 - r) * 2, 0, 1)
    s.put(face, np.array((236, 226, 198)) * (0.94 + 0.08 * s.noise(4, 4, 162))[..., None], 0)
    for k in range(12):
        t = math.pi / 6 * k
        q = 4.2 if k % 3 == 0 else 2.7
        cx, cy = 64 + 41 * math.sin(t), 64 - 41 * math.cos(t)
        s.put(s.mask(lambda d, m: d.ellipse([(cx - q) * m, (cy - q) * m, (cx + q) * m, (cy + q) * m], fill=255)), DEEP_GREEN, 0)
    # Tea time.
    for turn, long, wide in ((4 / 12, 25, 5.0), (0.0, 37, 3.6)):
        t = 2 * math.pi * turn
        s.put(s.mask(line([(64 - 7 * math.sin(t), 64 + 7 * math.cos(t)), (64 + long * math.sin(t), 64 - long * math.cos(t))], wide)), DEEP_GREEN, 1)
    s.alpha = np.clip((62.5 - r) * 2, 0, 1)
    return solid(s.done(0.6, wrap=False), DARK_BRASS)


MARQUEE = (512, 128)


def marquee():
    """The name over the clubhouse, on an enamel sign like the one at Wrigley's gate."""
    w, h = MARQUEE
    k = 4
    big = Image.new("RGBA", (w * k, h * k), (*DEEP_GREEN, 0))
    pen = ImageDraw.Draw(big)

    def plate(grow, color):
        g = grow
        points = [(14 - g, 40 - g), (120 - g, 40 - g), (150 - g, 10 - g), (362 + g, 10 - g), (392 + g, 40 - g), (498 + g, 40 - g), (498 + g, 118 + g), (14 - g, 118 + g)]
        pen.polygon([(px * k, py * k) for px, py in points], fill=(*color, 255))
    plate(8, DARK_BRASS)
    plate(6, BRASS)
    plate(3.4, (18, 40, 32))
    plate(0, (32, 70, 54))
    comma = (.26, [(.02, .00), (.27, .02), (.20, .34), (.00, .36)], [])
    painted(big, "TOADSWORTH'S", 30, 482, lambda u: 36 - 14 * math.sin(math.pi * min(1, max(0, u))) + 8, 82, k, CREAM, 5, 0.11, swap={10: comma})
    painted(big, "BALLYARD", 150, 362, 91, 112, k, WARM_INK, 9, 0.2)
    for s in (-1, 1):
        x = 256 + s * 175
        pen.rectangle([(x - 58) * k, 101 * k, (x + 58) * k, 102.6 * k], fill=(*BRASS, 255))
    return solid(big.resize((w, h), Image.LANCZOS), DARK_BRASS)


def pennant():
    s = Sheet(64, 32, GREEN)
    x, y = grid(s)
    s.tint(1.15 + 0.18 * np.sin(x / 7))
    s.put(((np.abs(y - 16) < 3.4 * (1 - x / 64))).astype(float), CREAM)
    s.alpha = (np.abs(y - 16) < 15.5 * (1 - x / 62)).astype(float)
    return solid(s.done(0, 0, wrap=False), GREEN)


def dugout():
    """A cloakroom: paneling, a bench and a lamp."""
    s = Sheet(128, 64)
    boards(s, 9, [(82, 44, 32), (74, 38, 28)], 171, vertical=True, wear=0.3)
    s.high *= 0.3
    x, y = grid(s)
    lamp = np.exp(-(((x - 64) / 32) ** 2 + ((y - 16) / 22) ** 2))[..., None]
    s.color = s.color * (0.6 + 1.0 * lamp) + np.array((110, 72, 28)) * lamp * 0.6
    s.put(s.mask(rect(0, 44, 128, 49)), np.array(GREEN) * 1.1, 3)
    s.put(s.mask(lambda d, k: d.pieslice([56 * k, 8 * k, 72 * k, 22 * k], 180, 360, fill=255)), np.array(GREEN) * 1.4, 2)
    s.put(s.mask(rect(58, 15, 70, 17)), (255, 236, 176))
    return s.done(0.6)


def sky():
    """Late afternoon: a clear blue that gets warm toward the houses, with a few small clouds."""
    w, h = 256, 256
    s = Sheet(w, h)
    x, y = grid(s)
    t = (y / h)[..., None]
    top, middle, low = np.array((74, 138, 196)), np.array((150, 196, 218)), np.array((250, 226, 176))
    s.color = np.where(t < 0.55, top + (middle - top) * (t / 0.55), middle + (low - middle) * ((t - 0.55) / 0.45))
    rng = np.random.default_rng(181)
    cloud = np.zeros(s.size)
    for cx, cy, size in ((50, 128, 1.0), (176, 104, 1.25), (222, 172, 0.8), (112, 184, 0.7)):
        for _ in range(11):
            dx, dy, r = rng.uniform(-24, 24) * size, -abs(rng.normal(0, 4.5)) * size, rng.uniform(5, 10) * size
            for ox in (-w, 0, w):
                q = np.hypot((x - cx - dx - ox) / 1.3, y - cy - dy)
                cloud = np.maximum(cloud, np.clip((r - q) / 3.5, 0, 1) * np.clip((cy + 4 * size - y) / 4, 0, 1))
    shade = np.clip(blur(cloud, 5 * OVER), 0, 1)
    low_side = np.roll(shade, -5 * OVER, 0)
    color = np.array((255, 250, 236)) * (1 - 0.3 * low_side[..., None]) + np.array((214, 178, 150)) * 0.3 * low_side[..., None]
    s.put(blur(cloud, 1.0 * OVER) * 0.92, color)
    return s.done(0, 0)


def own_textures():
    return {
        "bricks": bricks(), "limestone": limestone(), "molding": molding(), "ivy": ivy(), "vines": ivy(False), "hedge": hedge(), "elm": elm(),
        "panel": panel(), "seat": seats(), "awning": awning(), "rail": iron_rail(), "wire": wire(), "fan_cage": fan_cage(), "gust": gust(), "club_wall": club_wall(),
        "house0": townhouse(0), "house1": townhouse(1), "house2": townhouse(2), "slates": slates(),
        "dirt": dirt(), "mosaic": mosaic(), "scoreboard": scoreboard(), "board_head": board_head(), "clock": clock(), "marquee": marquee(),
        "pennant": pennant(), "dugout": dugout(), "sky": sky(), "grass_edge": grass_edge(),
        "cream": plain(CREAM, 191), "green": plain(np.array(GREEN) * 1.1, 193), "brass": plain(BRASS, 195, 0.3), "steel": plain((52, 78, 64), 197, 0.2),
    }


if __name__ == "__main__":
    out = Image.new("RGBA", (1540, 1000), (120, 60, 120, 255))
    x = y = tall = 0
    for name, img in own_textures().items():
        if x + img.width > 1540:
            x, y, tall = 0, y + tall + 4, 0
        out.alpha_composite(img, (x, y))
        x, tall = x + img.width + 4, max(tall, img.height)
    out.save("/tmp/textures.png")
