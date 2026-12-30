"""The textures of Luigi's Mansion, drawn in code. Nothing here comes from the game.

The park is a haunted house at night: teal boards, carved wood as pale as bone, and navy sky. Only what is alive is warm or
bright: lit windows, the ghost fire of the torches, and the green pixels of the scoreboard."""

import math

import numpy as np
from PIL import Image, ImageDraw

from pinthouse_textures import DIGIT, DIGIT_HEIGHT, LAMP, LAMP_Y, LAMPS, NARROW_DIGIT, SCOREBOARD, SLATE, SLATE_ROWS, SLATES, grass_edge
from toolshed_textures import OVER, Sheet, blur, boards, flame, rect, shape

TEAL, DEEP_TEAL = (62, 104, 112), (40, 72, 84)
BONE, PALE_BONE, DARK_BONE = (142, 168, 140), (188, 206, 170), (70, 96, 86)
STONE, MOSS = (116, 128, 126), (72, 104, 72)
GLOW, PALE_GLOW = (255, 168, 66), (255, 226, 140)
GHOST_FIRE, PALE_FIRE = (60, 206, 236), (206, 252, 255)
LCD, LCD_DARK, LCD_LIGHT = (13, 24, 34), (112, 236, 142), (22, 46, 50)  # the screen of the scoreboard, its light and its slates
ROOT = (226, 216, 182)
AMBER, EMBER = (255, 196, 84), (255, 104, 52)


def carved(s, mask, seed, color=BONE, high=5.0, edge=2.0):
    """Old carved wood: worn pale on its edges and green in its hollows."""
    n = s.noise(max(4, s.w // 16), max(4, s.h // 16), seed) * 0.6 + s.noise(max(6, s.w // 5), max(6, s.h // 5), seed + 1) * 0.4
    round_edge = np.clip(blur(mask, edge * OVER) * 2 - 0.9, 0, 1) * mask
    tone = np.array(color, float) * (0.62 + 0.3 * n + 0.34 * round_edge)[..., None]
    s.put(mask, tone)
    s.high = s.high * (1 - mask) + (high * round_edge + 1.4 * n) * mask


def shadow(s, mask, drop=3, amount=0.45, soft=3.0):
    """What the mask throws on what is behind it."""
    d = round(drop * OVER)
    s.tint(1 - amount * np.roll(blur(mask, soft * OVER), (d, d // 2), (0, 1)) * (1 - mask))


def line(points, width, closed=False):
    def draw(d, k):
        p = [(x * k, y * k) for x, y in points]
        d.line(p + p[:1] if closed else p, fill=255, width=max(1, round(width * k)), joint="curve")
        for x, y in p:
            r = width * k / 2
            d.ellipse([x - r, y - r, x + r, y + r], fill=255)
    return draw


def spiral(x, y, r, turns=1.6, start=0.0, way=1):
    """From the outside to the middle."""
    n = 40
    return [(x + r * (1 - 0.86 * i / n) * math.cos(start + way * 2 * math.pi * turns * i / n), y + r * (1 - 0.86 * i / n) * math.sin(start + way * 2 * math.pi * turns * i / n)) for i in range(n + 1)]


def siding():
    """Wide boards that lie over each other, none of them quite straight."""
    w, h = 128, 128
    s = Sheet(w, h)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    wave = 1.3 * np.sin(2 * math.pi * x / w) + 0.8 * np.sin(6 * math.pi * x / w + 1)
    row = (y + wave) / 16 % 8
    t = row % 1
    grain = s.noise(4, 60, 1) * 0.6 + s.noise(10, 90, 2) * 0.4
    stain = s.noise(5, 5, 3)
    level = np.array([0.95, 1.06, 0.9, 1.0, 1.08, 0.93, 1.03, 0.97])[row.astype(int) % 8]
    s.color = (np.array(TEAL) * (1 - 0.35 * stain[..., None]) + np.array(DEEP_TEAL) * 0.35 * stain[..., None]) * (level * (0.78 + 0.34 * grain) * (0.5 + 0.5 * np.clip(t * 5, 0, 1)))[..., None]
    s.high = 5 * t + grain
    return s.done(0.5, 0.2)


def shingles():
    """The roof: rows of old shingles."""
    w, h = 128, 128
    s = Sheet(w, h)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    row = np.floor(y / 16).astype(int) % 8
    across = x / 16 + (row % 2) * 0.5
    number = (np.floor(across).astype(int) % 8 + row * 11) % 64
    tones = np.random.default_rng(5).uniform(0.82, 1.14, 64)
    t, q = y / 16 % 1, np.abs(across % 1 - 0.5) * 2
    n = s.noise(24, 24, 6)
    s.color = np.array((74, 112, 104)) * (tones[number] * (0.74 + 0.3 * n) * (0.6 + 0.4 * np.clip(t * 4, 0, 1)) * (0.72 + 0.28 * np.clip((1 - q) * 8, 0, 1)))[..., None]
    s.high = 4 * t + np.clip((1 - q) * 8, 0, 1) + n
    return s.done(0.5, 0.3)


def trim():
    """The carved band between the floors: scrolls that roll toward each other."""
    w, h = 256, 64
    s = Sheet(w, h, (34, 58, 62))
    m = np.maximum(s.mask(rect(0, 0, w, 9)), s.mask(rect(0, 55, w, 64)))
    for x, way in ((40, 1), (216, -1)):
        m = np.maximum(m, s.mask(line(spiral(x, 32, 20, 1.7, math.pi / 2 if way > 0 else math.pi / 2, way), 6.5)))
        m = np.maximum(m, s.mask(line([(x + way * 2, 51), (x + way * 26, 50), (x + way * 46, 40), (x + way * 62, 26), (x + way * 80, 18), (x + way * 88, 20)], 8)))
        m = np.maximum(m, s.mask(line([(x + way * 22, 16), (x + way * 40, 13), (x + way * 56, 14)], 6)))
        m = np.maximum(m, s.mask(line([(x - way * 40, 32 + 14 * way), (x - way * 28, 40)], 7)))
    m = np.maximum(m, s.mask(lambda d, k: d.ellipse([(128 - 13) * k, 20 * k, (128 + 13) * k, 46 * k], fill=255)))
    shadow(s, m, 2.5)
    carved(s, m, 11, BONE, 6)
    return s.done(0.9)


CROOKED = [(-29, 50), (-26, 6), (-31, -26), (-20, -44), (0, -53), (20, -44), (31, -26), (26, 6), (29, 50)]


def window(lit, size=(96, 128), evil=False):
    """A crooked window, dark or lit. evil: one of the two over the door, which look like eyes."""
    w, h = size
    s = Sheet(w, h, TEAL)
    lean = -9 if evil else -6

    def outline(grow):
        out = []
        for x, y in CROOKED:
            y2 = y + (0.32 * x if evil and y < 0 else 0)
            out.append((w / 2 + (x * (1 + grow / 30)) * 1.12 - lean * y2 / 50, h / 2 + 5 + y2 * (1 + grow / 52)))
        return out
    outer, inner = s.mask(shape(outline(9))), s.mask(shape(outline(0)))
    hood = s.mask(line([(outline(9)[k][0], outline(9)[k][1]) for k in (2, 3, 4, 5, 6)], 8))
    hood = np.maximum(hood, s.mask(line([(outline(11)[0][0] - 4, outline(9)[0][1]), (outline(11)[8][0] + 4, outline(9)[8][1])], 9)))
    frame = np.maximum(outer * (1 - inner), hood)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    if lit:
        fire = np.exp(-(((x - w / 2) / 40) ** 2 + ((y - h * 0.62) / 50) ** 2))[..., None]
        s.put(inner, np.array(GLOW) * (1 - fire) + np.array(PALE_GLOW) * fire * 1.05, 0)
    else:
        shine = np.clip(1 - np.abs((x - w / 2) + (y - h / 2) * 0.7 + 12) / 9, 0, 1)
        s.put(inner, np.array((22, 34, 48))[None, None] * (1 + 1.1 * shine[..., None]), 0)
    c = outline(0)
    bars = s.mask(line([c[4], ((c[0][0] + c[8][0]) / 2, c[0][1])], 5))
    for t in (0.3, 0.68):
        bars = np.maximum(bars, s.mask(line([(c[2][0] * (1 - t) + c[0][0] * t - 3, c[2][1] * (1 - t) + c[0][1] * t - 4), (c[6][0] * (1 - t) + c[8][0] * t + 3, c[6][1] * (1 - t) + c[8][1] * t + 4)], 4.5)))
    frame = np.maximum(frame, bars * inner)
    shadow(s, frame, 2, 0.3)
    carved(s, frame, 21, PALE_BONE, 5, 1.2)
    s.alpha = np.maximum(outer, hood)
    return solid(s.done(0.8, wrap=False), DARK_BONE)


def solid(img, color):
    """The game shows a pixel or it doesn't."""
    a = np.asarray(img).copy()
    a[..., 3] = np.where(a[..., 3] > 120, 255, 0)
    a[a[..., 3] == 0, :3] = color
    return Image.fromarray(a)


def dormer():
    """The window under a wave of the roof, with a grille like the veins of a leaf."""
    w, h = 128, 128
    s = Sheet(w, h, DEEP_TEAL)
    pane = [(64 + 34 * math.sin(t) * (1 if math.cos(t) > -0.4 else 0.8), 56 - 46 * math.cos(t)) for t in np.linspace(0, 2 * math.pi, 40)]
    inner = s.mask(shape(pane))
    s.put(inner, (16, 26, 38), 0)
    m = s.mask(line(pane, 9, True))
    m = np.maximum(m, s.mask(line([(64, 12), (64, 100)], 7)))
    for y, r in ((30, 24), (48, 31), (66, 32), (84, 25)):
        for way in (-1, 1):
            m = np.maximum(m, s.mask(line([(64, y + 10), (64 + way * r * 0.5, y + 3), (64 + way * r, y - 8)], 5)))
    # The carved leaves that hold it.
    for way in (-1, 1):
        for a, r in ((0.0, 52), (0.32, 50), (0.62, 42), (0.95, 32)):
            m = np.maximum(m, s.mask(line([(64 + way * 6, 98), (64 + way * r * 0.6, 100 + 14 * a), (64 + way * r, 98 + 24 * a)], 8)))
    shadow(s, m, 3)
    carved(s, m, 31, BONE, 6)
    return s.done(0.9, wrap=False)


def door():
    """The front door: two leaves with iron scrolls and a lit window over them."""
    w, h = 128, 128
    s = wood_sheet(w, h, 8, [(66, 60, 52), (58, 52, 48)], 41)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    top = s.mask(shape([(4, 40)] + [(64 - 60 * math.cos(t), 40 - 36 * math.sin(t)) for t in np.linspace(0, math.pi, 24)] + [(124, 40)]))
    glow = np.exp(-(((x - 64) / 50) ** 2 + ((y - 38) / 26) ** 2))[..., None]
    s.put(top, np.array(GLOW) * (1 - glow) + np.array(PALE_GLOW) * glow)
    iron = s.mask(rect(0, 38, w, 44))
    for t in np.linspace(0.3, math.pi - 0.3, 6):
        iron = np.maximum(iron, s.mask(line([(64, 42), (64 - 62 * math.cos(t), 42 - 38 * math.sin(t))], 3.4)))
    iron = np.maximum(iron, s.mask(line([(64, 40), (64, 128)], 5)))
    for way in (-1, 1):
        iron = np.maximum(iron, s.mask(line(spiral(64 + way * 30, 78, 19, 1.5, math.pi / 2, way), 4)))
        iron = np.maximum(iron, s.mask(line(spiral(64 + way * 34, 108, 12, 1.3, -math.pi / 2, -way), 3.6)))
        iron = np.maximum(iron, s.mask(line([(64 + way * 56, 48), (64 + way * 56, 126)], 4)))
        iron = np.maximum(iron, s.mask(line([(64 + way * 10, 50), (64 + way * 14, 76), (64 + way * 8, 124)], 3.4)))
    shadow(s, iron, 2)
    carved(s, iron, 42, (120, 138, 112), 5, 1.0)
    s.put(s.mask(lambda d, k: d.ellipse([54 * k, 86 * k, 60 * k, 92 * k], fill=255)), (226, 178, 84), 6)
    return s.done(0.8, wrap=False)


def wood_sheet(w, h, count, tones, seed, vertical=True, **more):
    s = Sheet(w, h)
    boards(s, count, tones, seed, vertical, **more)
    return s


def pillar():
    """A trunk that somebody carved: ridges that wind around it."""
    w, h = 64, 128
    s = Sheet(w, h)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    n = s.noise(3, 5, 51)
    ridge = 0.5 + 0.5 * np.sin(2 * math.pi * (2 * x / w + y / h + 0.7 * n))
    fine = s.noise(16, 30, 52)
    s.color = (np.array(DARK_BONE) * (1 - ridge[..., None]) + np.array(PALE_BONE) * ridge[..., None]) * (0.72 + 0.4 * fine)[..., None]
    s.high = 5 * ridge + fine
    return s.done(0.8, 0.3)


def bone_wood():
    s = wood_sheet(64, 64, 4, [BONE, (132, 158, 134), (150, 174, 146)], 61, False)
    s.color = s.color * 1.0
    return s.done(0.6)


def seat():
    """Benches of dark plum wood."""
    return wood_sheet(64, 64, 4, [(78, 66, 96), (70, 60, 88), (84, 72, 102)], 71, False).done(0.6)


def purple():
    """The row that is a mile up."""
    return wood_sheet(64, 64, 4, [(142, 74, 190), (130, 66, 178), (150, 82, 198)], 72, False).done(0.5)


def stones():
    """The garden wall: uneven stones with moss in the joints."""
    w, h = 128, 64
    s = Sheet(w, h, (46, 58, 54))
    rng = np.random.default_rng(81)
    n = s.noise(26, 13, 82)
    for row in range(4):
        x, y0 = rng.uniform(-16, 0), row * 16
        first = x
        while x < first + w - 6:
            wide = min(rng.uniform(16, 30), first + w - x)
            if first + w - x - wide < 9:
                wide = first + w - x
            m = np.zeros(s.size)
            for shift in (0, w):
                m = np.maximum(m, s.mask(rect(x + 0.9 + shift, y0 + 0.9, x + wide - 0.9 + shift, y0 + 15.1, 3.4)))
            tone = np.array(STONE) * rng.uniform(0.84, 1.1) * (1, 1, rng.uniform(0.96, 1.08))
            s.put(m, tone * (0.72 + 0.4 * n)[..., None])
            s.high = s.high * (1 - m) + (4 * np.clip(blur(m, 1.6 * OVER) * 2 - 0.9, 0, 1) + 1.6 * n) * m
            x += wide
    moss = np.clip(s.noise(8, 4, 83) * 2.6 - 1.5, 0, 1) * 0.6
    s.put(moss, np.array(MOSS) * (0.7 + 0.5 * n)[..., None])
    return s.done(0.8)


def tomb():
    """The front of a gravestone, as pale as those at the mansion."""
    w, h = 64, 64
    s = Sheet(w, h, (118, 134, 116))
    n = s.noise(9, 9, 91)
    s.color = np.array((134, 150, 128)) * (0.72 + 0.4 * n)[..., None]
    s.high = 2 * n
    arch = np.maximum(s.mask(rect(12, 28, 52, 60)), s.mask(lambda d, k: d.ellipse([12 * k, 10 * k, 52 * k, 46 * k], fill=255)))
    inner = np.maximum(s.mask(rect(17, 30, 47, 56)), s.mask(lambda d, k: d.ellipse([17 * k, 15 * k, 47 * k, 43 * k], fill=255)))
    carved(s, arch * (1 - inner), 92, (150, 166, 140), 5, 1)
    s.put(inner, np.array((86, 102, 92)) * (0.75 + 0.35 * n)[..., None], -1)
    for y, half in ((34, 9), (41, 11), (48, 7)):
        s.put(s.mask(line([(32 - half, y), (32 + half, y)], 2.4)), (56, 70, 64), -3)
    return s.done(0.8, wrap=False)


def bark():
    s = Sheet(64, 64)
    y, x = np.mgrid[0:128, 0:128] / OVER
    n = s.noise(4, 3, 101)
    ridge = 0.5 + 0.5 * np.sin(2 * math.pi * (3 * x / 64 + 1.2 * n))
    fine = s.noise(20, 8, 102)
    s.color = np.array((86, 88, 66)) * (0.45 + 0.5 * ridge + 0.3 * fine)[..., None]
    s.high = 4 * ridge + fine
    return s.done(0.8)


def fence():
    """Iron spikes on the garden wall."""
    w, h = 64, 64
    s = Sheet(w, h, (44, 54, 58))
    m = np.maximum(s.mask(rect(0, 26, w, 30)), s.mask(rect(0, 54, w, 58)))
    for x in (8, 24, 40, 56):
        m = np.maximum(m, s.mask(rect(x - 1.8, 12, x + 1.8, 64)))
        m = np.maximum(m, s.mask(shape([(x, 1), (x + 4.6, 13), (x, 18), (x - 4.6, 13)])))
    s.high = 4 * blur(m, OVER)
    s.color[:] = (74, 90, 92)
    s.alpha = m
    return solid(s.done(1.0, 0, wrap=False), (52, 64, 66))


def forest():
    """The wood around the garden: black trees with crooked arms, close together. Something looks out between them."""
    w, h = 512, 256
    s = Sheet(w, h, (24, 28, 50))
    y = np.mgrid[0:s.size[0], 0:s.size[1]][0] / OVER
    rng = np.random.default_rng(111)
    total = np.zeros(s.size)

    def around(points, width):
        m = np.zeros(s.size)
        for shift in (-w, 0, w):
            m = np.maximum(m, s.mask(line([(x + shift, v) for x, v in points], width)))
        return m

    def arm(x, y0, angle, length, width, deep, out):
        """A branch that bends upward and splits, with fingers at its end."""
        points = [(x, y0)]
        for _ in range(5):
            angle += rng.uniform(-0.55, 0.55) - 0.1 * math.cos(angle)
            x, y0 = x + math.cos(angle) * length / 5, y0 + math.sin(angle) * length / 5
            points.append((x, y0))
        out.append((points, width))
        if deep:
            for k in (2, 3, 5):
                arm(*points[k], angle + rng.choice((-1, 1)) * rng.uniform(0.5, 1.1), length * rng.uniform(0.4, 0.62), max(1.2, width * 0.55), deep - 1, out)

    def tree(x, top, width, color):
        nonlocal total
        parts = []
        lean = rng.uniform(-16, 16)
        trunk = [(x + lean * t * t + 5 * math.sin(5 * t + x), h - (h - top) * t) for t in np.linspace(0, 1, 7)]
        m = np.zeros(s.size)
        for k, (p, q) in enumerate(zip(trunk, trunk[1:])):
            m = np.maximum(m, around([p, q], width * (1.25 - 0.13 * k)))
        for k in range(2, 7):
            for way in (-1, 1):
                if rng.random() < 0.85:
                    arm(*trunk[k], -math.pi / 2 + way * rng.uniform(0.6, 1.35), rng.uniform(42, 74) * (1.15 - 0.08 * k), width * 0.36, 1, parts)
        for way in (-1, 1):
            parts.append(([(x, h - 26), (x + way * width * 0.9, h - 9), (x + way * width * 1.9, h)], width * 0.5))
        for points, wide in parts:
            m = np.maximum(m, around(points, wide))
        s.put(m, color)
        total = np.maximum(total, m)
        return trunk

    # Far trees, then a wall of brush, then the near ones.
    for k in range(13):
        tree((k + rng.uniform(0.2, 0.8)) * w / 13, rng.uniform(58, 104), 7, (54, 64, 112))
    brush = np.zeros(s.size)
    x = np.mgrid[0:s.size[0], 0:s.size[1]][1] / OVER
    edge = 172 + 12 * np.sin(2 * math.pi * x * 3 / w) + 7 * np.sin(2 * math.pi * x * 11 / w + 1) + 5 * np.sin(2 * math.pi * x * 29 / w)
    brush = np.clip((y - edge) * 2, 0, 1)
    s.put(brush, (32, 40, 70))
    total = np.maximum(total, brush)
    near = [tree((k + rng.uniform(0.35, 0.65)) * w / 7, rng.uniform(20, 58), 19, (26, 29, 52)) for k in range(7)]

    def dot(points, color):
        for shift in (-w, 0, w):
            s.put(s.mask(shape([(px + shift, py) for px, py in points])), color)
    # Eyes in the dark between them.
    for k in range(9):
        cx, cy = (k + rng.uniform(0.1, 0.9)) * w / 9, rng.uniform(190, 236)
        color, r = ((240, 214, 90), (226, 70, 50), (170, 226, 255))[k % 3], rng.uniform(1.5, 2.5)
        if min(abs((cx - t[1][0] + w / 2) % w - w / 2) for t in near) < 15:
            continue
        for way in (-1, 1):
            dot([(cx + way * 1.6 * r + r * math.cos(t), cy + 1.25 * r * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 12)], color)
    s.alpha = total
    return solid(s.done(0, 0), (30, 35, 60))


def root_bark():
    """Old roots that never saw the sun: pale, with long wrinkles."""
    s = Sheet(64, 64)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    n = s.noise(4, 3, 121)
    ridge = 0.5 + 0.5 * np.sin(2 * math.pi * (4 * x / 64 + 0.9 * n))
    fine = s.noise(18, 6, 122)
    s.color = np.array(ROOT) * (0.62 + 0.3 * ridge + 0.16 * fine)[..., None]
    s.high = 4 * ridge + fine
    return s.done(0.7)


def root_line():
    """A foul line of roots, from left to right: two of them wind around each other, and thin ones reach out."""
    w, h = 256, 64
    s = Sheet(w, h, ROOT)
    total = np.zeros(s.size)
    rng = np.random.default_rng(131)

    def root(points, widths, tone):
        nonlocal total
        m = np.zeros(s.size)
        for shift in (-w, 0, w):
            for (p, q), wide in zip(zip(points, points[1:]), widths):
                m = np.maximum(m, s.mask(line([(p[0] + shift, p[1]), (q[0] + shift, q[1])], wide)))
        dark = np.clip(blur(m, 1.2 * OVER) * 1.6, 0, 1) * total  # its shadow on the roots under it
        s.tint(1 - 0.5 * dark * (1 - m))
        round_edge = np.clip(blur(m, 2.0 * OVER) * 2 - 0.9, 0, 1) * m
        s.put(m, np.array(ROOT) * tone * (0.6 + 0.46 * round_edge)[..., None])
        s.high = s.high * (1 - m) + 5 * round_edge
        total = np.maximum(total, m)
    for k in range(9):  # the thin ones
        x, way, ahead = k * w / 9 + rng.uniform(-6, 6), (-1) ** k, rng.choice((-1, 1))
        reach, long = rng.uniform(17, 25), rng.uniform(16, 34)
        steps = [(x + ahead * long * t, 32 + way * reach * math.sin(t * 1.7) + 1.6 * math.sin(9 * t + k)) for t in np.linspace(0, 1, 9)]
        root(steps, np.linspace(6.0, 1.6, 8), 0.86)
    xs = np.linspace(0, w, 65)
    for turn, tone in ((0.0, 0.97), (math.pi, 1.06)):
        root([(x, 32 + 5.2 * math.sin(2 * math.pi * 3 * x / w + turn) + 1.2 * math.sin(2 * math.pi * 5 * x / w + 2 * turn)) for x in xs], [12.0 + 1.6 * math.sin(2 * math.pi * 2 * x / w + turn) for x in xs[1:]], tone)
    s.alpha = total
    return solid(s.done(0.6, 0), tuple(int(0.6 * c) for c in ROOT))


def hole():
    """What a home run leaves in the boards: splinters around the dark."""
    s = Sheet(64, 64)
    rng = np.random.default_rng(151)
    ring = [(2 * math.pi * k / 22, (15.0 if k % 2 else 24.0) + rng.uniform(-3, 5)) for k in range(22)]
    boards = s.mask(shape([(32 + r * math.cos(t), 32 + 0.86 * r * math.sin(t)) for t, r in ring]))
    dark = s.mask(shape([(32 + (0.62 * r + 1) * math.cos(t + 0.08), 32 + 0.55 * r * math.sin(t + 0.08)) for t, r in ring]))
    n = s.noise(6, 24, 152)
    s.color = np.array((150, 122, 92)) * (0.6 + 0.6 * n)[..., None]
    s.high = 3 * boards
    s.put(dark, (14, 16, 34), -2)
    s.alpha = boards
    return solid(s.done(0.8, 0, wrap=False), (84, 68, 58))


def slab():
    """The stone of the great grave under the scoreboard: worn gray with stains."""
    w, h = 128, 128
    s = Sheet(w, h)
    n = s.noise(5, 5, 141) * 0.3 + s.noise(20, 20, 142) * 0.3 + s.noise(48, 48, 145) * 0.4
    s.color = np.array((134, 130, 140)) * (0.8 + 0.34 * n)[..., None]
    s.high = 2.6 * n
    stain = np.clip(s.noise(4, 4, 144) * 2.4 - 1.5, 0, 1) * 0.35
    s.put(stain, np.array((104, 108, 112)) * (0.8 + 0.4 * n)[..., None])
    return s.done(0.8, 0.2)


def night():
    """The sky: navy, with torn clouds that the moon lights."""
    w, h = 256, 256
    s = Sheet(w, h)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / s.size[0]
    a = s.noise(3, 5, 121) * 0.5 + s.noise(7, 11, 122) * 0.3 + s.noise(16, 22, 123) * 0.2
    cloud = np.clip((a - 0.42) * 3.4, 0, 1)[..., None]
    up = (1 - y)[..., None]
    behind = np.array((40, 54, 112)) * (1 - up) + np.array((18, 24, 70)) * up
    s.color = behind * (1 - 0.72 * cloud) + np.array((54, 62, 108)) * 0.72 * cloud
    rng = np.random.default_rng(124)
    for _ in range(26):
        cx, cy, r = rng.uniform(0, w), rng.uniform(0, h * 0.8), rng.uniform(0.6, 1.3)
        if cloud[int(cy * OVER), int(cx * OVER), 0] < 0.2:
            s.put(s.mask(lambda d, k: d.ellipse([(cx - 0.6 * r) * k, (cy - r) * k, (cx + 0.6 * r) * k, (cy + r) * k], fill=255)), (196, 206, 236))
    return s.done(0, 0)


def moon():
    w = 128
    s = Sheet(w, w, (226, 222, 188))
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER - w / 2
    n = s.noise(6, 6, 131) * 0.6 + s.noise(14, 14, 132) * 0.4
    s.color = np.array((240, 234, 196)) * (0.8 + 0.24 * n)[..., None]
    for cx, cy, r in ((-18, -14, 13), (16, 6, 17), (-8, 24, 10), (24, -24, 7), (-34, 10, 6)):
        s.put(0.5 * np.clip((r - np.hypot(x - cx, y - cy)) * 0.6, 0, 1), (184, 178, 146))
    s.alpha = np.clip((w / 2 - 3 - np.hypot(x, y)) * 2, 0, 1)
    return solid(s.done(0, 0, wrap=False), (226, 220, 184))


def ghost_flame():
    """The torches burn cyan."""
    a = np.asarray(flame()).astype(float)
    t = np.clip((a[..., 1:2] - 70) / 170, 0, 1)
    rgb = np.array((34, 142, 224)) * (1 - t) + np.array(PALE_FIRE) * t
    return Image.fromarray(np.dstack([rgb, a[..., 3]]).astype(np.uint8))


def water():
    """The fountains, lit from below."""
    s = Sheet(64, 64)
    y, x = np.mgrid[0:128, 0:128] / 128
    n = s.noise(5, 5, 141)
    m = s.noise(9, 9, 142)
    line_ = np.clip(1 - np.abs(np.sin(2 * math.pi * (n * 1.4 + m * 0.6))) * 3, 0, 1)[..., None]
    s.color = np.array((36, 132, 164)) * (0.8 + 0.4 * m)[..., None] * (1 - line_) + np.array((170, 242, 246)) * line_
    return s.done(0, 0)


def falls():
    """Water that runs down."""
    s = Sheet(64, 64)
    n = s.noise(14, 3, 143) * 0.7 + s.noise(28, 6, 144) * 0.3
    s.color = np.array((44, 140, 174)) * (1 - n[..., None]) + np.array((226, 252, 255)) * n[..., None]
    return s.done(0, 0)


def dirt():
    s = Sheet(128, 128)
    n = s.noise(5, 5, 151) * 0.4 + s.noise(18, 18, 152) * 0.35 + s.noise(56, 56, 153) * 0.25
    s.color = np.array((150, 132, 112)) * (0.8 + 0.36 * n)[..., None]
    s.high = 2 * n
    return s.done(0.4)


def base_stone():
    """The slab around a base: a ring of carved stone with a scroll on each side."""
    w = 128
    s = Sheet(w, w, (150, 132, 112))
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER - w / 2
    r = np.hypot(x, y)
    n = s.noise(16, 16, 161)
    disc = np.clip((61 - r) * 2, 0, 1)
    s.put(disc, np.array((122, 132, 130)) * (0.78 + 0.34 * n)[..., None], 2)
    ring = np.clip((r - 50) * 2, 0, 1) * disc
    carved(s, ring, 162, (152, 164, 150), 4, 1.4)
    m = np.zeros(s.size)
    for k in range(4):
        t = math.pi / 2 * k + math.pi / 4
        for way in (-1, 1):
            m = np.maximum(m, s.mask(line(spiral(64 + 38 * math.cos(t + 0.27 * way), 64 + 38 * math.sin(t + 0.27 * way), 8.5, 1.3, t, way), 3)))
    shadow(s, m, 1, 0.3)
    carved(s, m, 163, (158, 168, 154), 3, 1)
    s.alpha = disc
    return solid(s.done(0.6, wrap=False), (122, 128, 122))


def plain(color, seed=1, spread=0.22):
    s = Sheet(32, 32)
    s.color[:] = np.array(color, float) * (1 - spread / 2 + spread * s.noise(7, 7, seed))[..., None]
    return s.done(0)


# The letters of the scoreboard, one row of five pixels after the other.
PIXELS = {
    "0": "0E11131519110E", "1": "040C040404040E", "2": "0E11010204081F", "3": "1F02040201110E", "4": "02060A121F0202", "5": "1F101E0101110E",
    "6": "0608101E11110E", "7": "1F010204080808", "8": "0E11110E11110E", "9": "0E11110F01020C",
    "A": "0E11111F111111", "B": "1E11111E11111E", "E": "1F10101E10101F", "G": "0E11101711110F", "H": "1111111F111111", "I": "0E04040404040E",
    "K": "11121418141211", "L": "1010101010101F", "M": "111B1515111111", "O": "0E11111111110E", "R": "1E11111E141211", "S": "0F10100E01011E",
    "T": "1F040404040404", "U": "1111111111110E",
}


def pixel_text(pen, text, x, y, size, color, spacing=6, wide=None):
    """Writes with x, y in the middle. size: of one pixel."""
    wide = wide or size
    left = x - (len(text) * spacing - (spacing - 5)) * wide / 2
    for i, c in enumerate(text):
        rows = bytes.fromhex(PIXELS[c])
        for row, bits in enumerate(rows):
            for column in range(5):
                if bits >> (4 - column) & 1:
                    px, py = left + (i * spacing + column) * wide, y + (row - 3.5) * size
                    pen.rectangle([px, py, px + wide - 0.01, py + size - 0.01], fill=color)


def scoreboard():
    """The screen of the scoreboard in 8 bits, with the digits and lamps for the game under it. All places are those of the Pinthouse's,
    so that the game writes on both the same way."""
    width, height = SCOREBOARD
    k = 4
    big = Image.new("RGBA", (width * k, height * k), (*LCD, 255))
    a = np.asarray(big).copy()
    yy, xx = np.mgrid[0:height * k, 0:width * k]
    a[..., :3] = (np.array(LCD) * (1.08 - 0.2 * yy / (height * k))[..., None] * np.where((xx % 8 == 0) | (yy % 8 == 0), 0.95, 1.0)[..., None]).astype(np.uint8)
    big = Image.fromarray(a)
    pen = ImageDraw.Draw(big)

    def text(s, x, y, size, color=LCD_DARK, wide=None):
        pixel_text(pen, s, x * k, y * k, size * k, (*color, 255), wide=wide and wide * k)
    pen.rectangle([4 * k, 4 * k, (width - 4) * k, (height - 4) * k], outline=(*LCD_DARK, 255), width=2 * k)
    for x, label in zip(SLATES, "123456789RHE"):
        text(label, x + SLATE[0] / 2, 21, 2)
    for y, name in zip(SLATE_ROWS, ("GUEST", "HOME")):
        text(name, 78, y + SLATE[1] / 2, 3)
        for x in SLATES:
            pen.rectangle([x * k, y * k, (x + SLATE[0]) * k - 1, (y + SLATE[1]) * k - 1], fill=(*LCD_DARK, 255))
            pen.rectangle([(x + 1.25) * k, (y + 1.25) * k, (x + SLATE[0] - 1.25) * k - 1, (y + SLATE[1] - 1.25) * k - 1], fill=(*LCD_LIGHT, 255))
    for label, (x, _) in LAMPS.items():
        text(label, x - {"BALL": 32, "STRIKE": 42, "OUT": 28}[label], LAMP_Y + LAMP / 2, 1.75)
    out = Image.new("RGBA", (width, height + DIGIT_HEIGHT), (*LCD, 255))
    out.paste(big.resize((width, height), Image.LANCZOS), (0, 0))
    x = 0
    for size in (DIGIT, NARROW_DIGIT):
        for ink, paper in ((LCD_DARK, LCD_LIGHT), (AMBER, LCD_LIGHT)):
            for digit in "0123456789":
                cell = Image.new("RGBA", (size * k, DIGIT_HEIGHT * k), (*paper, 255))
                pixel_text(ImageDraw.Draw(cell), digit, size * k / 2, DIGIT_HEIGHT * k / 2, 2.6 * k, (*ink, 255), wide=(2.2 if size == DIGIT else 1.6) * k)
                out.paste(cell.resize((size, DIGIT_HEIGHT), Image.LANCZOS), (x, height))
                x += size
    for n, color in enumerate((LCD_LIGHT, LCD_DARK, AMBER, EMBER)):
        cell = Image.new("RGBA", (LAMP * k, LAMP * k), (*LCD, 255))
        pen = ImageDraw.Draw(cell)
        pen.rectangle([1 * k, 1 * k, 11 * k - 1, 11 * k - 1], fill=(*LCD_DARK, 255))
        pen.rectangle([2.5 * k, 2.5 * k, 9.5 * k - 1, 9.5 * k - 1], fill=(*color, 255))
        out.paste(cell.resize((LAMP, LAMP), Image.LANCZOS), (x + LAMP * (n % 2), height + LAMP * (n // 2)))
    off = out.crop((x, height, x + LAMP, height + LAMP))
    for left, count in LAMPS.values():
        for n in range(count):
            out.paste(off, (left + (LAMP + 3) * n, LAMP_Y))
    return out


def dugout():
    """A cellar: barrels of dark and one lamp."""
    w, h = 128, 64
    s = wood_sheet(w, h, 10, [(48, 46, 58), (42, 40, 52)], 171)
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    lamp = np.exp(-(((x - 64) / 26) ** 2 + ((y - 22) / 18) ** 2))[..., None]
    s.color = s.color * (1 + 1.6 * lamp) + np.array((120, 70, 24)) * lamp * 0.7
    s.put(s.mask(lambda d, k: d.ellipse([60 * k, 14 * k, 68 * k, 24 * k], fill=255)), (255, 224, 150))
    return s.done(0.6)


def own_textures():
    return {
        "siding": siding(), "shingles": shingles(), "trim": trim(), "window": window(False), "window_lit": window(True), "eye": window(True, evil=True),
        "dormer": dormer(), "door": door(), "pillar": pillar(), "bone": bone_wood(), "seat": seat(), "purple": purple(), "stones": stones(), "tomb": tomb(),
        "bark": bark(), "fence": fence(), "forest": forest(), "night": night(), "root": root_bark(), "root_line": root_line(), "slab": slab(), "hole": hole(), "moon": moon(), "ghost_flame": ghost_flame(), "water": water(), "falls": falls(),
        "dirt": dirt(), "base_stone": base_stone(), "scoreboard": scoreboard(), "dugout": dugout(), "grass_edge": grass_edge(),
        "tombstone": plain((128, 142, 124), 3), "iron": plain((66, 78, 84), 4), "white": Image.new("RGBA", (8, 8), (255, 255, 255, 255)),
    }


if __name__ == "__main__":
    sheet = Image.new("RGBA", (1540, 1000), (120, 60, 120, 255))
    x = y = tall = 0
    for name, picture in own_textures().items():
        if x + picture.width > 1540:
            x, y, tall = 0, y + tall + 4, 0
        sheet.alpha_composite(picture, (x, y))
        x, tall = x + picture.width + 4, max(tall, picture.height)
    sheet.save("/tmp/textures.png")
