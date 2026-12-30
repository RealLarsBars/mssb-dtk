"""The textures of the Dry Bones Boneyard, drawn in code. Nothing here comes from the game.

A canyon of red sandstone in the last sun of the day, where something very large died a long time ago. Everything that people
made here is sandstone or canvas, and everything else is bone."""

import math

import numpy as np
from PIL import Image, ImageDraw

from hand_letters import cut_word
from mansion_textures import line, shadow, solid
from pinthouse_textures import DIGIT, DIGIT_HEIGHT, LAMP, LAMP_Y, LAMPS, NARROW_DIGIT, SCOREBOARD, SLATE, SLATE_ROWS, SLATES
from toolshed_textures import OVER, Sheet, blur, boards, rect, shape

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
    s.color = np.array(BONE) * (0.86 + 0.2 * n)[..., None]
    s.high = 1.2 * n
    rng = np.random.default_rng(3)
    for _ in range(3):
        px, py = rng.uniform(4, 60), rng.uniform(0, 100)
        points = [(px, py)]
        for _ in range(5):
            px, py = px + rng.normal(0, 2.2), py + rng.uniform(3, 7)
            points.append((px, py))
        s.put(s.mask(line(points, 0.9)), np.array(OLD_BONE) * 0.78, -1.0)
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
    """Bones stacked up dry, like firewood: the round ends look out, with long ones between them."""
    s = Sheet(256, 128, (86, 54, 42))
    x, y = grid(s)
    rng = np.random.default_rng(31)

    def knob(cx, cy, r):
        for ox in (-256, 0, 256):
            q = np.hypot(x - cx - ox, (y - cy) * 1.05) / r
            m = np.clip((1 - q) * r, 0, 1)
            if not m.any():
                continue
            tone = np.array(BONE) * rng.uniform(0.86, 1.02)
            s.put(m, tone * (0.72 + 0.3 * np.sqrt(np.clip(1 - q * q, 0, 1)))[..., None])
            s.high = s.high * (1 - m) + m * 6 * np.sqrt(np.clip(1 - q * q, 0, 1))
            core = np.clip((0.42 - q) * r, 0, 1)
            s.put(core, np.array(OLD_BONE) * 0.7, 2.5)

    def long(x0, x1, cy, r):
        for ox in (-256, 0, 256):
            m = s.mask(rect(x0 + ox, cy - r * 0.62, x1 + ox, cy + r * 0.62, r * 0.3))
            for ex, way in ((x0, 1), (x1, -1)):
                for ey in (-0.5, 0.5):
                    m = np.maximum(m, s.mask(lambda d, k: d.ellipse([(ex + ox - r * 0.75) * k, (cy + ey * r - r * 0.62) * k, (ex + ox + r * 0.75) * k, (cy + ey * r + r * 0.62) * k], fill=255)))
            if not m.any():
                continue
            t = np.clip((y - cy) / (r * 1.15), -1, 1)
            s.put(m, np.array(BONE) * rng.uniform(0.9, 1.03) * (0.96 - 0.16 * t)[..., None] * 1.0)
            s.high = s.high * (1 - m) + m * 6 * np.sqrt(1 - t * t)
    for row in range(5):
        cy = 12.8 + 25.6 * row
        at = 13.0 if row % 2 else 0.0
        while at < 250:
            if rng.random() < 0.42 and at < 186:
                wide = rng.uniform(52, 66)
                long(at + 9, at + wide - 9, cy, 11.5)
                at += wide
            else:
                knob(at + 11, cy + rng.uniform(-1, 1), 11.4)
                at += 23
    return s.done(0.75, 0.55)


def bone_cap():
    """A row of vertebrae, for the edge of a wall or a rail."""
    s = Sheet(64, 32, OLD_BONE)
    x, y = grid(s)
    u = (x / 16) % 1 - 0.5
    s.color = np.array(BONE) * (0.8 + 0.22 * np.sqrt(np.clip(1 - (2 * u) ** 2, 0, 1)) + 0.05 * s.noise(20, 8, 41))[..., None]
    s.high = 5 * np.sqrt(np.clip(1 - (2.1 * u) ** 2, 0, 1)) * np.sqrt(np.clip(1 - ((y - 16) / 17) ** 2, 0, 1))
    return s.done(0.8, 0.5)


def cliff():
    """The canyon: layers of red rock above each other, with cracks from top to bottom. It is lighter toward the top."""
    w, h = 256, 256
    s = Sheet(w, h)
    x, y = grid(s)
    columns = s.noise(18, 2, 51) * 0.6 + s.noise(41, 3, 52) * 0.4
    y2 = y + 9 * (s.noise(5, 4, 53) - 0.5)
    tones = [(214, 134, 84), (190, 104, 66), (222, 152, 100), (176, 90, 60), (204, 120, 76), (164, 82, 58), (196, 112, 72), (150, 76, 56)]
    edges = [0, 30, 62, 84, 124, 150, 196, 220, 257]
    s.color[:] = tones[-1]
    for k, tone in enumerate(tones):
        m = ((y2 >= edges[k]) & (y2 < edges[k + 1])).astype(float)
        steep = k % 2 == 1
        t = np.clip((y2 - edges[k]) / (edges[k + 1] - edges[k]), 0, 1)
        s.put(m, np.array(tone) * ((0.8 + 0.34 * columns if steep else 0.92 + 0.14 * columns) * (1.06 - 0.16 * t))[..., None])
        s.high = np.where(m > 0, (columns * 7 if steep else columns * 3) + (2.5 if steep else 5 - 4 * t), s.high)
    s.tint(0.94 + 0.1 * s.noise(50, 50, 54))
    return s.done(0.45, 0.35)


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


def rail():
    """Long bones on short ones, tied with rope."""
    s = Sheet(64, 32, BONE)
    x, y = grid(s)
    m = np.maximum(s.mask(rect(0, 3, 64, 7.5)), s.mask(rect(0, 17, 64, 21)))
    post = s.mask(rect(29.5, 0, 34.5, 32))
    for ex in (28.5, 35.5):
        post = np.maximum(post, s.mask(lambda d, k: d.ellipse([(ex - 3.4) * k, 0, (ex + 3.4) * k, 6.8 * k], fill=255)))
    s.alpha = np.maximum(m, post)
    s.high = 4 * blur(s.alpha, OVER * 0.8)
    for y0 in (2.6, 16.4):
        s.put(s.mask(rect(28.6, y0, 35.4, y0 + 5.2)), (150, 104, 60), 5)
    return solid(s.done(0.8), OLD_BONE)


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
        "dig": dig(), "bench": bench(), "rail": rail(), "awning": awning(), "canvas": canvas(), "dugout": dugout(), "ember": ember(), "scrub": scrub(), "sky": sky(),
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
