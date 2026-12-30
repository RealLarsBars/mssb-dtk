"""The textures of the Dry Bones Boneyard, drawn in code. Nothing here comes from the game.

A canyon of red sandstone in the last sun of the day, where something very large died a long time ago. Everything that people
made here is sandstone or canvas, and everything else is bone."""

import math

import numpy as np
from PIL import Image, ImageDraw

from hand_letters import cut_word
from mansion_textures import line, shadow, solid
from pinthouse_textures import DIGIT, DIGIT_HEIGHT, LAMP, LAMP_Y, LAMPS, NARROW_DIGIT, SCOREBOARD, SLATE, SLATE_ROWS, SLATES
from toolshed_textures import OVER, Sheet, blur, boards, noise, rect, shape

BONE, OLD_BONE = (232, 220, 190), (204, 184, 146)
STONE, PALE_STONE, DARK_STONE = (196, 126, 82), (216, 156, 106), (142, 82, 58)
SAND = (214, 162, 108)
CLAY = (186, 116, 74)
STRAW = (188, 168, 82)
CANVAS, RUST = (220, 200, 160), (158, 66, 44)
NIGHT = (40, 30, 34)


def grid(s):
    y, x = np.mgrid[0:s.size[0], 0:s.size[1]] / OVER
    return x, y


def bone():
    """Old bone: pale, with fine grain along it, pits and a few cracks. Along the bone is up."""
    s = Sheet(64, 128)
    x, y = grid(s)
    n = s.noise(5, 5, 1) * 0.5 + s.noise(24, 5, 2) * 0.5
    s.color = np.array((240, 220, 192)) * (0.86 + 0.2 * n)[..., None]
    s.high = 1.2 * n
    rng = np.random.default_rng(3)
    for _ in range(2):
        px, py = rng.uniform(4, 60), rng.uniform(0, 100)
        points = [(px, py)]
        for _ in range(5):
            px, py = px + rng.normal(0, 2.2), py + rng.uniform(3, 7)
            points.append((px, py))
        s.put(s.mask(line(points, 0.9)), np.array((206, 176, 140)), -0.5)
    pits = np.clip((s.noise(16, 32, 4) - 0.88) * 8, 0, 1)
    s.put(pits, np.array(OLD_BONE) * 0.95, rise=-0.6)
    return s.done(0.7, 0.3)


def sandstone():
    """Large blocks, cut from the canyon: its layers go on through them."""
    s = Sheet(128, 128, DARK_STONE)
    x, y = grid(s)
    rng = np.random.default_rng(11)
    wave = 3 * s.noise(4, 4, 12)
    layers = 0.5 + 0.5 * np.sin((y + wave) * 2 * math.pi / 16) * s.noise(3, 16, 13)
    rough = s.noise(40, 40, 14)
    for r in range(4):
        cuts = [(0, 44), (44, 128)] if r % 2 else [(-18, 62), (62, 110)]
        for a, b in cuts:
            for ox in (-128, 0, 128):
                m = s.mask(rect(a + ox + 0.8, r * 32 + 0.8, b + ox - 0.8, r * 32 + 31.2, 3))
                if m.any():
                    s.put(m, np.array(STONE) * rng.uniform(0.95, 1.05) * (0.84 + 0.2 * layers + 0.1 * rough)[..., None])
                    s.high += m * 3
    s.high = blur(s.high, OVER * 0.8) + layers * 0.6 + rough * 0.6
    return s.done(0.6, 0.3)


def fossil_wall():
    """The same stone with what is in it: a few shells and a fish, only as relief."""
    s = Sheet(256, 128, STONE)
    x, y = grid(s)
    wave = 5 * s.noise(4, 3, 21)
    layers = 0.5 + 0.5 * np.sin((y + wave) * 2 * math.pi / 21.3) * (0.4 + 0.6 * s.noise(3, 8, 22))
    s.color = s.color * (0.82 + 0.26 * layers + 0.08 * s.noise(60, 40, 23))[..., None]
    s.high = layers * 1.6 + s.noise(50, 30, 24)
    pale = np.array(PALE_STONE) * 1.06

    def spiral(cx, cy, r):
        dx, dy = x - cx, y - cy
        d, t = np.hypot(dx, dy) / r, np.arctan2(dy, dx) / (2 * math.pi)
        inside = np.clip((1 - d) * r, 0, 1)
        coil = np.abs((np.log(np.maximum(d, 0.03)) / 0.55 + t) % 1 - 0.5) * 2
        s.put(inside, pale * (0.72 + 0.34 * np.clip((1 - coil) * 3, 0, 1))[..., None])
        s.high = s.high * (1 - inside) + inside * (3 + 3.5 * np.sqrt(np.clip(1 - coil ** 2, 0, 1)) + 0.8 * np.sin(t * 2 * math.pi * 22) * np.clip(d * 1.3, 0, 1))
    spiral(52, 76, 23)
    spiral(214, 42, 15)
    # The fish: a spine, its ribs, a head and a tail.
    for k in range(13):
        px = 112 + 5 * k
        high = 13 * math.sin(math.pi * (k + 2.2) / 16)
        s.put(s.mask(line([(px, 88), (px + 4, 88 - high)], 1.7)), pale, 5)
        s.put(s.mask(line([(px, 88), (px + 4, 88 + high)], 1.7)), pale, 5)
    s.put(s.mask(line([(104, 88), (180, 88)], 2.8)), pale, 6)
    s.put(s.mask(shape([(110, 77), (110, 99), (98, 96), (87, 89), (98, 80)])), pale, 5)
    s.put(s.mask(lambda d, k: d.ellipse([97 * k, 83 * k, 102 * k, 88 * k], fill=255)), np.array(DARK_STONE), 1)
    s.put(s.mask(shape([(178, 88), (193, 75), (189, 88), (193, 101)])), pale, 5)
    s.high = blur(s.high, OVER * 0.5)
    return s.done(0.75, 0.3)


def bone_wall():
    """A wall like in old catacombs: rows of leg bones with their knobbed ends out, a row of skulls looking over them, and long
    bones laid across so that it holds. The upper and the lower half are the same kind of stack, because the upper one falls down."""
    w, h = 512, 256
    y, x = np.mgrid[0:h * 2, 0:w * 2] / 2.0
    deep = np.full(x.shape, -40.0)  # how far out each point is, in pixels
    tone = np.zeros((*x.shape, 3))
    rng = np.random.default_rng(31)
    dark = np.zeros(x.shape)

    def add(z, color):
        new = z > deep
        deep[new] = z[new]
        tone[new] = np.broadcast_to(color, tone.shape)[new]
        dark[new] = 0

    def ball(cx, cy, cz, rx, ry, rz, color):
        for ox in (-w, 0, w):
            if cx + ox + rx < 0 or cx + ox - rx > w:
                continue
            q = ((x - cx - ox) / rx) ** 2 + ((y - cy) / ry) ** 2
            add(np.where(q < 1, cz + rz * np.sqrt(np.clip(1 - q, 0, 1)), -99), color)

    def some():
        return np.array(BONE) * rng.uniform(0.84, 1.06) * (1, rng.uniform(0.95, 0.99), rng.uniform(0.9, 1.04))

    def knob(cx, cy, r):
        """The end of a leg bone: two rounded lumps with a groove between them."""
        c, t = some(), rng.uniform(0, math.pi)
        z = rng.uniform(-5, 3)
        for k in (-1, 1):
            ball(cx + k * 0.42 * r * math.cos(t), cy + k * 0.36 * r * math.sin(t), z, 0.68 * r, 0.66 * r, 0.8 * r, c)

    def long(x0, x1, cy, r):
        c, z = some(), rng.uniform(4, 7)
        for ox in (-w, 0, w):
            u = np.clip((x - x0 - ox) / (x1 - x0), 0, 1)
            thick = r * (0.62 + 0.5 * np.abs(2 * u - 1) ** 5)
            q = (y - cy - 1.2 * np.sin(u * 5)) / thick
            on = (np.abs(q) < 1) & (x > x0 + ox) & (x < x1 + ox)
            add(np.where(on, z + thick * np.sqrt(np.clip(1 - q * q, 0, 1)), -99), c)
        for end in (x0, x1):
            for k in (-1, 1):
                ball(end, cy + k * 0.55 * r, z + 1, 0.95 * r, 0.75 * r, r, c)

    def hole(cx, cy, rx, ry, turn=0.0):
        for ox in (-w, 0, w):
            a, b_ = x - cx - ox, y - cy
            q = np.hypot((a * math.cos(turn) + b_ * math.sin(turn)) / rx, (b_ * math.cos(turn) - a * math.sin(turn)) / ry)
            m = np.clip((1 - q) * min(rx, ry), 0, 1)
            deep[:] = deep - m * 11 * np.clip(1.6 - q, 0, 1)
            dark[:] = np.maximum(dark, m)

    def skull(cx, cy, r):
        """Rounded, with a broad muzzle: the kind that Koopas have."""
        c, z, lean = some() * 1.05, 6, rng.uniform(-0.1, 0.1)
        ball(cx, cy - 0.16 * r, z, r, 0.92 * r, r, c)
        ball(cx + lean * r, cy + 0.5 * r, z + 0.35 * r, 0.78 * r, 0.44 * r, 0.85 * r, c)
        for k in (-1, 1):
            ball(cx + k * 0.74 * r, cy + 0.26 * r, z, 0.3 * r, 0.3 * r, 0.7 * r, c)
        for k in (-1, 1):
            hole(cx + k * 0.4 * r, cy - 0.12 * r, 0.27 * r, 0.36 * r, k * 0.25)
            hole(cx + (lean + k * 0.13) * r, cy + 0.36 * r, 0.06 * r, 0.09 * r)
        for k in range(-3, 4):
            hole(cx + (lean + k * 0.17) * r, cy + 0.82 * r, 0.03 * r, 0.12 * r)

    def stem(cx, cy, size, turn, r):
        """A leg bone that stands or leans between the skulls."""
        c, z = some() * 0.94, rng.uniform(-9, -5)
        ax, ay = math.sin(turn), math.cos(turn)
        for ox in (-w, 0, w):
            a, b_ = (x - cx - ox) * ax + (y - cy) * ay, (x - cx - ox) * ay - (y - cy) * ax
            thick = r * (0.6 + 0.4 * np.clip(np.abs(a) / size, 0, 1) ** 4)
            q = b_ / thick
            add(np.where((np.abs(q) < 1) & (np.abs(a) < size), z + thick * np.sqrt(np.clip(1 - q * q, 0, 1)), -99), c)
        for end in (-1, 1):
            for k in (-1, 1):
                ball(cx + end * size * ax + k * 0.62 * r * ay, cy + end * size * ay - k * 0.62 * r * ax, z + 1, 0.85 * r, 0.85 * r, r, c)

    for top in (0, 128):
        # From the back to the front: ends that look out, bones that lean, the skulls, and what holds it all.
        for row, cy in enumerate((26, 50, 78, 104)):
            for k in range(15):
                knob(w / 15 * (k + 0.5 * (row % 2)), top + cy, 18)
        count = 8
        for k in range(count):
            at = w / count * k
            stem(at + rng.uniform(-3, 3), top + 62, 33, rng.uniform(-0.28, 0.28), 8.5)
            stem(at + rng.uniform(-2, 2), top + 66, 31, rng.choice((-1, 1)) * rng.uniform(0.5, 0.8), 8)
        for k in range(count):
            skull(w / count * (k + 0.5) + rng.uniform(-2, 2), top + 64 + rng.uniform(-2, 2), 27.5 * rng.uniform(0.95, 1.05))
        for k in range(4):
            at = w / 4 * (k + rng.uniform(-0.04, 0.04))
            long(at + 12, at + w / 4 - 13, top + 116, 9.5)
            long(at + 74, at + w / 4 + 48, top + 10, 8.5)
    # Light from above, dark in the gaps.
    wrap = lambda a, n: blur(np.concatenate([a[:, -60:], a, a[:, :60]], 1), n)[:, 60:-60]
    gx, gy = np.gradient(np.maximum(deep, -14), 0.5, axis=(1, 0))
    n = np.dstack([-gx, -gy, np.ones(gx.shape)])
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    light = 0.62 + 0.52 * np.clip(-0.35 * n[..., 0] - 0.62 * n[..., 1] + 0.7 * n[..., 2], 0, 1)
    d = np.maximum(deep, -22)
    low = np.clip((wrap(d, 7) - d) / 15, 0, 1) * 0.65 + np.clip((wrap(d, 22) - d) / 24, 0, 1) * 0.55
    grain = noise(w * 2, h * 2, 120, 60, 7) - 0.5
    stain = noise(w * 2, h * 2, 14, 7, 8)
    c = tone * (light * (1 + 0.14 * grain))[..., None]
    c = c + (np.array((190, 138, 92)) * light[..., None] - c) * (np.clip(stain - 0.5, 0, 1) * 0.7)[..., None]
    c = c + (np.array((74, 40, 30)) - c) * np.clip(low * 1.15, 0, 0.95)[..., None]
    c = c + (np.array((48, 24, 22)) - c) * (0.9 * dark)[..., None]
    c[deep < -39] = (52, 28, 24)
    img = Image.fromarray(np.dstack([c.clip(0, 255), np.full(x.shape, 255.0)]).astype(np.uint8), "RGBA")
    return img.resize((w, h), Image.LANCZOS)


def bone_cap():
    """A row of vertebrae, for the edge of a wall or a rail."""
    s = Sheet(64, 32, OLD_BONE)
    x, y = grid(s)
    u = (x / 16) % 1 - 0.5
    s.color = np.array(BONE) * (0.8 + 0.22 * np.sqrt(np.clip(1 - (2 * u) ** 2, 0, 1)) + 0.05 * s.noise(20, 8, 41))[..., None]
    s.high = 5 * np.sqrt(np.clip(1 - (2.1 * u) ** 2, 0, 1)) * np.sqrt(np.clip(1 - ((y - 16) / 17) ** 2, 0, 1))
    return s.done(0.8, 0.5)


def cliff():
    """The canyon: many thin layers of red rock, hard ones that stick out and soft ones that the rain has washed away, with
    streaks that run down over them. The layers bend, and the picture goes on at its sides. It is lighter toward the top."""
    w, h = 512, 512
    s = Sheet(w, h)
    x, y = grid(s)
    side = s.noise(4, 3, 53)
    # The rock breaks into blocks, and each has slipped a little.
    bent = x + 14 * (s.noise(3, 14, 60) - 0.5) + 5 * (s.noise(8, 50, 61) - 0.5)
    slip = np.random.default_rng(9).uniform(-1, 1, 64)
    cuts = np.sort(np.random.default_rng(10).uniform(0, w, 26))
    block = np.searchsorted(cuts, bent % w)
    y2 = y + 30 * (side - 0.5) + 8 * slip[block % len(cuts)] + 9 * (s.noise(11, 5, 55) - 0.5) + 7 * (s.noise(44, 22, 56) - 0.5) + 3 * (s.noise(120, 60, 62) - 0.5)
    flutes = s.noise(34, 3, 51) * 0.55 + s.noise(90, 5, 52) * 0.45
    rng = np.random.default_rng(8)
    tones = [(224, 146, 92), (190, 104, 66), (232, 170, 118), (176, 88, 60), (212, 128, 80), (160, 78, 58), (204, 116, 72), (238, 186, 136), (184, 96, 66), (146, 72, 56)]
    s.color[:] = tones[1]
    at, k = -24.0, 0
    while at < h + 24:
        thick = rng.uniform(26, 58) if k % 3 == 0 else rng.uniform(7, 20)
        t = np.clip((y2 - at) / thick, 0, 1)
        m = np.clip((y2 - at) * 1.5, 0, 1) * np.clip((at + thick - y2) * 1.5, 0, 1)
        tone = np.array(tones[k % len(tones)]) * rng.uniform(0.94, 1.05)
        if k % 3 == 0:  # a hard bank that breaks along joints
            high = 9 + 5 * flutes - 3 * t
            s.put(m, tone * (0.86 + 0.26 * flutes)[..., None])
        else:
            high = (3 if k % 3 == 1 else 6) + 3 * flutes - 2 * t
            s.put(m, tone * (0.92 + 0.14 * flutes)[..., None])
        s.high = s.high * (1 - m) + high * m
        at += thick
        k += 1
    # Joints from top to bottom, each through a few of the layers.
    for _ in range(46):
        px, py, left = rng.uniform(0, w), rng.uniform(-20, h), rng.uniform(30, 120)
        points = [(px, py)]
        while left > 0:
            step = rng.uniform(5, 12)
            px, py, left = px + rng.normal(0, 2.4), py + step, left - step
            points.append((px, py))
        for ox in (-w, 0, w):
            m = s.mask(line([(a + ox, b) for a, b in points], rng.uniform(1.0, 2.6)))
            s.put(0.55 * blur(m, 1.2), np.array((104, 50, 42)), rise=-4.0)
    edge = np.zeros(s.size)
    for cut in cuts:
        q = np.abs((bent - cut + w / 2) % w - w / 2)
        edge = np.maximum(edge, np.clip(1.6 - q / 1.6, 0, 1))
    edge *= np.clip(2.4 * s.noise(7, 9, 63) - 0.7, 0, 1)
    s.put(0.6 * edge, np.array((112, 54, 44)), rise=-5.0)
    # Dark streaks of old water, and dust.
    streak = np.clip(s.noise(60, 2, 57) - 0.62, 0, 1) * np.clip(s.noise(9, 4, 58) - 0.35, 0, 1)
    s.color = s.color * (1 - 1.5 * np.clip(streak, 0, 0.3))[..., None]
    s.tint(0.84 + 0.17 * s.noise(110, 110, 54) + 0.17 * s.noise(44, 30, 64))
    s.high = s.high + 3.2 * s.noise(50, 44, 65) + 1.8 * s.noise(120, 90, 59)
    return s.done(0.55, 0.42).resize((512, 256), Image.LANCZOS)


def frill():
    """Old skin between the bones of the frill, worn through in places."""
    s = Sheet(128, 128)
    x, y = grid(s)
    n = s.noise(6, 6, 91) * 0.6 + s.noise(20, 20, 92) * 0.4
    ribs = 0.5 + 0.5 * np.cos(y / 128 * 2 * math.pi * 9 + 2.5 * s.noise(4, 4, 93))
    s.color = np.array((190, 142, 96)) * (0.8 + 0.3 * n + 0.05 * ribs)[..., None]
    s.high = 0.7 * ribs + 2 * n
    rng = np.random.default_rng(6)
    for _ in range(9):
        cx, cy = rng.uniform(12, 116), rng.uniform(20, 104)
        a, b = rng.uniform(4, 9), rng.uniform(6, 15)
        q = np.hypot((x - cx) / a, (y - cy) / b) + 0.5 * (s.noise(14, 14, 94) - 0.5)
        s.put(np.clip((1.35 - q) * 4, 0, 1), np.array((140, 94, 66)))
        s.alpha = np.minimum(s.alpha, np.clip((q - 1) * 6, 0, 1))
    return s.done(0.7, 0.3)


def sand():
    s = Sheet(128, 128)
    x, y = grid(s)
    n = s.noise(4, 4, 61) * 0.5 + s.noise(20, 20, 62) * 0.25 + s.noise(60, 60, 63) * 0.25
    ripple = np.sin((y + 7 * s.noise(4, 4, 64)) * 2 * math.pi / 9.14)
    s.color = np.array(SAND) * (0.88 + 0.18 * n)[..., None]
    s.high = 0.9 * ripple + n
    return s.done(0.3, 0.2)


def dirt():
    s = Sheet(128, 128)
    n = s.noise(5, 5, 71) * 0.4 + s.noise(18, 18, 72) * 0.35 + s.noise(56, 56, 73) * 0.25
    s.color = np.array(CLAY) * (0.84 + 0.28 * n)[..., None]
    s.high = 1.6 * n
    return s.done(0.35)


def dig():
    """The floor around a base: a shallow, round hole in the sand with a brushed edge, as around a find."""
    w = 128
    s = Sheet(w, w, CLAY)
    x, y = grid(s)
    x, y = x - w / 2, y - w / 2
    r, t = np.hypot(x, y), np.arctan2(y, x)
    n = s.noise(26, 26, 81) * 0.6 + s.noise(5, 5, 82) * 0.4
    disc = np.clip((62 - r) * 2, 0, 1)
    s.put(disc, np.array(SAND) * (0.9 + 0.16 * n)[..., None], 1)
    # Vertebrae in a ring, half in the ground.
    seg = (t * 20 / (2 * math.pi)) % 1 - 0.5
    ring = np.clip((5.2 - np.abs(r - 54)) * 1.5, 0, 1) * np.clip((0.40 - np.abs(seg)) * 14, 0, 1)
    s.put(ring, np.array(BONE) * (0.86 + 0.16 * n)[..., None], 5)
    s.high = blur(s.high, OVER * 0.6) + n
    s.alpha = disc
    return solid(s.done(0.6, 0.4, wrap=False), CLAY)


def bench():
    """The front of a row: a sandstone step with a plank on it."""
    s = Sheet(64, 32, DARK_STONE)
    n = s.noise(24, 5, 91)
    s.color = np.array(DARK_STONE) * (0.86 + 0.24 * n)[..., None]
    s.put(s.mask(rect(0, 1, 64, 10)), np.array((156, 108, 70)) * (0.84 + 0.3 * n)[..., None], 3)
    s.high = blur(s.high, OVER * 0.5)
    return s.done(0.6)


def awning():
    """Canvas over the dig: sun-bleached, with rust-red stripes and a torn edge."""
    s = Sheet(64, 64)
    x, y = grid(s)
    stripe = np.abs((x / 32) % 1 - 0.5) < 0.14
    fold = 0.92 + 0.1 * np.cos(2 * math.pi * x / 16)
    s.color = np.where(stripe[..., None], np.array(RUST, float), np.array(CANVAS, float)) * (fold * (0.92 + 0.14 * s.noise(5, 7, 101)))[..., None]
    edge = 56 + 5 * np.abs(((x * 5 / 64) % 1) - 0.5) * 2 + 3 * np.sin(2 * math.pi * x / 64 * 3)
    s.alpha = (y < edge).astype(float)
    return solid(s.done(0, 0, wrap=False), CANVAS)


def canvas():
    s = Sheet(64, 64)
    x, y = grid(s)
    s.color = np.array(CANVAS) * (0.88 + 0.08 * np.cos(2 * math.pi * x / 32) + 0.1 * s.noise(6, 6, 111))[..., None]
    return s.done(0, 0)


def dugout():
    """Timber props and a lamp, like the way into a dig."""
    s = Sheet(128, 64)
    boards(s, 8, [(108, 72, 48), (96, 62, 42)], 121, vertical=True, wear=0.4)
    s.high *= 0.3
    x, y = grid(s)
    lamp = np.exp(-(((x - 64) / 32) ** 2 + ((y - 16) / 22) ** 2))[..., None]
    s.color = s.color * (0.55 + 0.9 * lamp) + np.array((120, 72, 24)) * lamp * 0.6
    s.put(s.mask(rect(0, 44, 128, 49)), (140, 98, 62), 3)
    s.put(s.mask(lambda d, k: d.ellipse([59 * k, 10 * k, 69 * k, 22 * k], fill=255)), (255, 226, 150))
    return s.done(0.6)


def plain(color, seed=1, spread=0.16, size=32):
    s = Sheet(size, size)
    s.color = np.array(color, float) * (1 - spread / 2 + spread * (0.6 * s.noise(4, 4, seed) + 0.4 * s.noise(11, 11, seed + 1)))[..., None]
    return s.done(0, 0)


def ember():
    """The light in its eyes."""
    s = Sheet(64, 64, NIGHT)
    x, y = grid(s)
    r = np.hypot(x - 32, y - 32) / 32
    s.color = np.array((255, 176, 40)) * np.clip(1.15 - r, 0, 1)[..., None] + np.array((255, 250, 190)) * np.clip(1 - r * 2.2, 0, 1)[..., None]
    return s.done(0, 0, wrap=False)


def scrub():
    """A dry bush."""
    w, h, k = 64, 64, 4
    rng = np.random.default_rng(131)
    img = Image.new("RGBA", (w * k, h * k), (122, 104, 62, 0))
    pen = ImageDraw.Draw(img)

    def twig(px, py, turn, long, wide):
        qx, qy = px + long * math.sin(turn), py - long * math.cos(turn)
        tone = rng.uniform(0.8, 1.2)
        pen.line([(px * k, py * k), (qx * k, qy * k)], fill=tuple(int(min(255, v * tone)) for v in (136, 116, 66)) + (255,), width=max(2, round(wide * k)))
        if long > 4:
            for _ in range(3):
                twig(qx, qy, turn + rng.normal(0, 0.55), long * rng.uniform(0.55, 0.8), wide * 0.72)
    for t in np.linspace(-1.0, 1.0, 9):
        twig(32, 63, t, rng.uniform(13, 18), 1.7)
    return solid(img.convert("RGBa").resize((w, h), Image.BOX).convert("RGBA"), (128, 108, 64))


def plants():
    """What grew behind center field before it got too hot: four dry plants, each in a corner of the picture. A tuft of grass, a thorn
    bush, a yucca with the stalk of its last flowers, and a small dead tree."""
    n, k = 128, 4
    rng = np.random.default_rng(77)
    sheet = Image.new("RGBA", (2 * n * k, 2 * n * k))
    d = ImageDraw.Draw(sheet)

    def tone(base, light):
        return tuple(int(max(0, min(255, v * light))) for v in base) + (255,)

    def stroke(points, w0, w1, base, light):
        """A bent line that gets thinner, dark on its right side."""
        for side, more in ((0.22, 0.62), (0.0, 1.0)):
            count = len(points)
            for i, (p, q) in enumerate(zip(points, points[1:])):
                w = w0 + (w1 - w0) * i / count
                o = side * w
                d.line([(p[0] + o) * k, (p[1] + o * 0.4) * k, (q[0] + o) * k, (q[1] + o * 0.4) * k], fill=tone(base, light * more), width=max(1, round(w * k)))
                r = w * k / 2
                d.ellipse([(q[0] + o) * k - r, (q[1] + o * 0.4) * k - r, (q[0] + o) * k + r, (q[1] + o * 0.4) * k + r], fill=tone(base, light * more))

    def blade(x, y, t, long, bend, w, base, light):
        points = []
        for i in range(9):
            u = i / 8
            a = t + bend * u * u
            points.append((x + long * u * math.sin(a), y - long * u * math.cos(a)))
        stroke(points, w, 0.5, base, light)

    # Grass: many thin blades that hang over at their ends.
    for i in range(120):
        light = 0.62 + 0.45 * i / 120 + rng.uniform(-0.08, 0.08)
        t = rng.normal(0, 0.42)
        blade(64 + rng.normal(0, 13), 127, t, rng.uniform(46, 104) * (1 - 0.35 * abs(t)), t * 1.1 + rng.normal(0, 0.3), 2.0, (214, 176, 104) if i % 4 else (178, 128, 72), light)

    def clear_below(cell):
        """Nothing hangs out of a plant's own corner of the picture."""
        x0, y0 = cell[0] * n * k, cell[1] * n * k
        keep = sheet.crop((x0, y0, x0 + n * k, y0 + n * k))
        sheets.append((keep, (x0, y0)))
        sheet.paste((0, 0, 0, 0), (0, 0, *sheet.size))
    sheets = []
    clear_below((0, 0))

    # The bush: twigs that fork again and again.
    def twig(x, y, t, long, w, left, base, light, wild):
        points = [(x, y)]
        for _ in range(4):
            t += rng.normal(0, 0.16 * wild)
            x, y = x + long / 4 * math.sin(t), y - long / 4 * math.cos(t)
            points.append((x, y))
        stroke(points, w, w * 0.62, base, light)
        if left:
            for turn in (-0.62, 0.42) if rng.random() < 0.5 else (-0.35, 0.68):
                twig(x, y, t + turn * wild + rng.normal(0, 0.14), long * rng.uniform(0.66, 0.84), w * 0.62, left - 1, base, light * rng.uniform(0.94, 1.1), wild)
    for i, t in enumerate((-1.05, 1.0, -0.62, 0.6, -0.25, 0.22, 0.0)):
        twig(192 + 5 * t, 127, t, 27, 3.6, 4, (152, 104, 72), 0.72 + 0.06 * i, 1.0)

    clear_below((1, 0))

    # The yucca: a crown of stiff leaves, brown ones below, and a stalk with empty pods.
    stroke([(64, 238), (65, 205), (63, 172), (66, 138)], 3.8, 2.0, (142, 96, 62), 1.0)
    for i in range(34):
        y = rng.uniform(138, 196)
        long = rng.uniform(2, 4.5 + 5.5 * (y - 134) / 60) * rng.choice((-1, 1))
        stroke([(64.5, y + 3), (64.5 + long, y)], 1.3, 0.9, (142, 96, 62), 0.9)
        size = rng.uniform(1.8, 2.9)
        for more, light in ((0.7, 0.6), (0.0, rng.uniform(0.85, 1.1))):
            d.ellipse([(64.5 + long - size + more) * k, (y - 1.3 * size + more) * k, (64.5 + long + size + more) * k, (y + 1.3 * size + more) * k], fill=tone((186, 134, 84), light))
    for i in range(54):
        t = rng.uniform(-1.8, 1.8)
        low = abs(t) > 1.0
        blade(64, 247, t, rng.uniform(38, 57), 0.3 * t if low else 0.05 * t, 4.0, (164, 108, 66) if low else (184, 156, 96), 0.6 + 0.45 * rng.random())
    clear_below((0, 1))

    # The tree: bleached, and leaning from the wind.
    twig(190, 255, -0.12, 38, 9, 5, (186, 152, 122), 0.95, 1.05)
    clear_below((1, 1))
    for img, at in sheets:
        sheet.paste(img, at)
    a = np.asarray(sheet.resize((2 * n, 2 * n), Image.LANCZOS)).astype(float)
    solid_ = a[..., 3:] / 255
    for size in (2, 8):  # the color around them, for the edges
        near = np.stack([blur(a[..., c] * solid_[..., 0], size) for c in range(3)], -1) / np.maximum(blur(solid_[..., 0], size), 1e-3)[..., None]
        if size == 2:
            first, weight = near, blur(solid_[..., 0], size)
    around = np.where((weight > 0.02)[..., None], first, near)
    a[..., :3] = a[..., :3] * solid_ + around * (1 - solid_)
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def tumbleweed():
    """A ball of dry twigs, for the rounded model: long bent ones in front of dark ones."""
    n, k = 128, 3
    rng = np.random.default_rng(88)
    img = Image.new("RGBA", (n * k, n * k))
    d = ImageDraw.Draw(img)
    for layer, (count, base, wide) in enumerate(((46, (88, 58, 40), 2.6), (52, (150, 106, 64), 1.9), (44, (206, 160, 98), 1.5))):
        for _ in range(count):
            x, y, t, bend = rng.uniform(0, n), rng.uniform(0, n), rng.uniform(0, 6.28), rng.choice((-1, 1)) * rng.uniform(0.05, 0.2)
            points = [(x, y)]
            for _ in range(rng.integers(8, 16)):
                t += bend + rng.normal(0, 0.12)
                x, y = x + 6 * math.cos(t), y + 6 * math.sin(t)
                points.append((x, y))
            color = tuple(int(v * rng.uniform(0.85, 1.12)) for v in base) + (255,)
            for ox in (-n, 0, n):
                for oy in (-n, 0, n):
                    d.line([((a + ox) * k, (b_ + oy) * k) for a, b_ in points], fill=color, width=round(wide * k), joint="curve")
    a = np.asarray(img.resize((n, n), Image.LANCZOS)).copy()
    a[a[..., 3] < 40, :3] = (88, 58, 40)
    return Image.fromarray(a, "RGBA")


def sky():
    """The sun has just gone behind the canyon: violet above, gold at the foot, with long thin clouds lit from below."""
    w, h = 256, 256
    s = Sheet(w, h)
    x, y = grid(s)
    t = y / h
    stops = [(0.0, (62, 62, 118)), (0.3, (112, 86, 140)), (0.55, (206, 118, 122)), (0.75, (246, 164, 98)), (1.0, (255, 214, 132))]
    s.color = np.stack([np.interp(t, [p for p, _ in stops], [c[i] for _, c in stops]) for i in range(3)], -1)
    band = blur(s.noise(4, 26, 141) * 0.6 + s.noise(9, 40, 142) * 0.4, OVER)
    cloud = np.clip((band - 0.56) * 5, 0, 1) * np.clip((t - 0.12) * 5, 0, 1) * np.clip((0.92 - t) * 6, 0, 1)
    under = np.roll(cloud, 3 * OVER, 0)
    s.put(cloud * 0.75, np.array((255, 190, 130)) * under[..., None] + np.array((176, 104, 128)) * (1 - under[..., None]))
    return s.done(0, 0)


# The scoreboard

BOARD, CELL = (74, 48, 42), (38, 27, 28)
INK, WARM_INK = (240, 226, 188), (255, 186, 84)


def chalked(img, text, x0, x1, y0, y1, over, color=INK, seed=1, gap=0.09, **more):
    cell, _ = cut_word(img.size, text, x0, x1, y0, y1, over, seed, gap, wobble=0.02, middle=True, **more)
    drop = Image.new("L", img.size)
    drop.paste(cell, (round(0.8 * over), round(1.0 * over)))
    img.paste((26, 17, 18, 255), (0, 0), drop)
    img.paste((*color, 255), (0, 0), cell)


def scoreboard():
    """A slab of dark slate with the innings scratched into it. Its places are those of the Pinthouse's, so that the game writes on both the same way."""
    width, height = SCOREBOARD
    k = 4
    small = Sheet(width // 2, height // 2)
    n = small.noise(24, 8, 151) * 0.5 + small.noise(60, 20, 152) * 0.5
    n = np.asarray(Image.fromarray((n * 255).astype(np.uint8)).resize((width * k, height * k))) / 255
    big = Image.fromarray((np.array(BOARD) * (0.86 + 0.28 * n)[..., None]).clip(0, 255).astype(np.uint8)).convert("RGBA")
    pen = ImageDraw.Draw(big)
    for i, (x, label) in enumerate(zip(SLATES, "123456789RHE")):
        chalked(big, label, x + 4, x + SLATE[0] - 4, 13, 26, k, seed=i)
    for y, name in zip(SLATE_ROWS, ("GUEST", "HOME")):
        chalked(big, name, 22, 136, y + 4, y + 23, k, seed=y, gap=0.14)
        for x in SLATES:
            pen.rectangle([(x - 1) * k, (y - 1) * k, (x + SLATE[0] + 1) * k, (y + SLATE[1] + 1) * k], fill=(28, 19, 20, 255))
            pen.rectangle([x * k, (y + SLATE[1]) * k, (x + SLATE[0]) * k, (y + SLATE[1] + 1) * k], fill=(128, 88, 70, 255))
            pen.rectangle([x * k, y * k, (x + SLATE[0]) * k - 1, (y + SLATE[1]) * k - 1], fill=(*CELL, 255))
    for label, (x, _) in LAMPS.items():
        chalked(big, label, x - 70, x - 9, LAMP_Y, LAMP_Y + 12, k, seed=x, gap=0.14)
    out = Image.new("RGBA", (width, height + DIGIT_HEIGHT), (*BOARD, 255))
    out.paste(big.resize((width, height), Image.LANCZOS), (0, 0))
    x = 0
    for size in (DIGIT, NARROW_DIGIT):
        for ink in (INK, WARM_INK):
            for digit in "0123456789":
                cell = Image.new("RGBA", (16 * k, DIGIT_HEIGHT * k), (*CELL, 255))
                cut, _ = cut_word(cell.size, digit, 0.6, 15.4, 2, 22, k, int(digit), wobble=0.015, middle=True)
                cell.paste((*ink, 255), (0, 0), cut)
                out.paste(cell.resize((size, DIGIT_HEIGHT), Image.LANCZOS), (x, height))
                x += size
    for n, color in enumerate(((36, 26, 27), (164, 206, 104), (255, 196, 84), (232, 84, 52))):
        cell = Image.new("RGBA", (LAMP * k, LAMP * k), (*BOARD, 255))
        pen = ImageDraw.Draw(cell)
        pen.ellipse([0.8 * k, 0.8 * k, 11.2 * k, 11.2 * k], fill=(*OLD_BONE, 255))
        pen.ellipse([2.2 * k, 2.2 * k, 9.8 * k, 9.8 * k], fill=(*color, 255))
        out.paste(cell.resize((LAMP, LAMP), Image.LANCZOS), (x + LAMP * (n % 2), height + LAMP * (n // 2)))
    off = out.crop((x, height, x + LAMP, height + LAMP))
    for left, count in LAMPS.values():
        for n in range(count):
            out.paste(off, (left + (LAMP + 3) * n, LAMP_Y))
    return out


def own_textures():
    return {
        "bone": bone(), "sandstone": sandstone(), "fossil_wall": fossil_wall(), "bone_wall": bone_wall(), "bone_cap": bone_cap(), "cliff": cliff(), "sand": sand(), "dirt": dirt(),
        "dig": dig(), "bench": bench(), "frill": frill(), "awning": awning(), "canvas": canvas(), "dugout": dugout(), "ember": ember(), "scrub": scrub(), "plants": plants(), "tumbleweed": tumbleweed().resize((96, 96), Image.LANCZOS), "sky": sky(),
        "scoreboard": scoreboard(), "dark": plain(NIGHT, 161), "timber": plain((128, 88, 58), 163, 0.3),
    }


if __name__ == "__main__":
    out = Image.new("RGBA", (1100, 860), (60, 120, 120, 255))
    x = y = tall = 0
    for name, img in own_textures().items():
        if x + img.width > 1100:
            x, y, tall = 0, y + tall + 4, 0
        out.alpha_composite(img, (x, y))
        x, tall = x + img.width + 4, max(tall, img.height)
    out.save("/tmp/textures.png")
