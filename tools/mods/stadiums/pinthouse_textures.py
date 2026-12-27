"""The Pianta Pinthouse's own textures, drawn in code. Nothing here comes from the game."""

import math

import numpy as np
from PIL import Image, ImageDraw, ImageFont

SERIF = "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf"
SCALE = 4  # textures are drawn this many times larger, then shrunk


def font(size, path=SERIF):
    return ImageFont.truetype(path, size * SCALE)


def noise(w, h, cells_x, cells_y, seed):
    """Smooth noise from 0 to 1 that repeats at the edges."""
    grid = np.random.default_rng(seed).random((cells_y, cells_x)).astype(np.float32)
    x = np.arange(w) * cells_x / w
    y = np.arange(h) * cells_y / h
    x0, y0 = x.astype(int), y.astype(int)
    fx, fy = x - x0, y - y0
    fx, fy = fx * fx * (3 - 2 * fx), (fy * fy * (3 - 2 * fy))[:, None]
    x1, y1 = (x0 + 1) % cells_x, (y0 + 1) % cells_y
    top = grid[y0][:, x0] * (1 - fx) + grid[y0][:, x1] * fx
    bottom = grid[y1][:, x0] * (1 - fx) + grid[y1][:, x1] * fx
    return top * (1 - fy) + bottom * fy


def canvas(w, h, color=(0, 0, 0, 0)):
    img = Image.new("RGBA", (w * SCALE, h * SCALE), color)
    return img, ImageDraw.Draw(img)


def shrink(img):
    return img.resize((img.width // SCALE, img.height // SCALE), Image.LANCZOS)


def shade(img, amount):
    """Multiplies the color by an array of brightnesses."""
    a = np.asarray(img).astype(np.float32)
    a[..., :3] = np.clip(a[..., :3] * amount[..., None], 0, 255)
    return Image.fromarray(a.astype(np.uint8))


def grain(w, h, seed, vertical=True, strength=0.3):
    if vertical:
        n = noise(w, h, w // 3, max(2, h // 48), seed) * 0.6 + noise(w, h, w // 8, 2, seed + 1) * 0.4
    else:
        n = noise(w, h, max(2, w // 48), h // 3, seed) * 0.6 + noise(w, h, 2, h // 8, seed + 1) * 0.4
    return 1 - strength / 2 + n * strength


def planks(w, h, count, colors, seed, vertical=True, gap=(40, 22, 12)):
    img, d = canvas(w, h)
    size = (w if vertical else h) * SCALE / count
    rng = np.random.default_rng(seed)
    for i in range(count):
        c = np.array(colors[i % len(colors)]) * (0.88 + rng.random() * 0.24)
        c = tuple(int(min(255, v)) for v in c)
        a, b = int(i * size), int((i + 1) * size)
        dark, light = tuple(int(v * 0.72) for v in c), tuple(min(255, int(v * 1.18)) for v in c)
        for k, (color, inset) in enumerate(((gap, 0), (dark, SCALE), (light, SCALE * 2), (c, SCALE * 3))):
            lo, hi = a + inset, b - (inset if k != 2 else SCALE * 2) - 1
            box = (lo, 0, hi, h * SCALE) if vertical else (0, lo, w * SCALE, hi)
            d.rectangle(box, fill=color)
    img = shrink(img)
    return shade(img, grain(w, h, seed, vertical))


def barrel_wall():
    """Barrel staves with two iron hoops."""
    img = planks(256, 128, 12, [(196, 120, 56), (180, 104, 44), (208, 134, 66)], 5)
    d = ImageDraw.Draw(img)
    for y in (20, 92):
        for k in range(15):
            v = int(62 + 60 * math.sin(math.pi * (k + 1) / 16))
            d.line((0, y + k, 255, y + k), fill=(v, v, v + 8, 255))
        d.line((0, y + 15, 255, y + 15), fill=(70, 36, 16, 255))
        d.line((0, y + 16, 255, y + 16), fill=(110, 62, 28, 255))
        for x in range(16, 256, 64):
            d.ellipse((x - 3, y + 4, x + 3, y + 10), fill=(170, 170, 176, 255), outline=(50, 50, 54, 255))
    fall = np.linspace(1.06, 0.8, 128, dtype=np.float32)[:, None].repeat(256, 1)
    return shade(img, fall)


def foam():
    w, h = 128, 64
    n = noise(w, h, 16, 8, 3) * 0.5 + noise(w, h, 40, 20, 4) * 0.5
    img = Image.new("RGBA", (w, h), (255, 248, 228, 255))
    img = shade(img, 0.9 + n * 0.13)
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(8)
    for _ in range(46):
        x, y, r = rng.integers(0, w), rng.integers(0, h), rng.integers(1, 4)
        d.ellipse((x - r, y - r, x + r, y + r), fill=(255, 253, 244, 255), outline=(232, 214, 178, 255))
    return img


def foam_drip():
    """Foam that runs down over a wall's top edge; the lower part is see-through."""
    w, h = 256, 64
    img, d = canvas(w, h)
    rng = np.random.default_rng(12)
    d.rectangle((0, 0, w * SCALE, 14 * SCALE), fill=(255, 248, 226, 255))
    x = 0
    while x < w:
        dw = int(rng.integers(12, 26))
        dw = min(dw, w - x) if w - x - dw > 8 else w - x
        length = int(rng.integers(20, 60))
        box = [v * SCALE for v in (x, 0, x + dw, length)]
        d.rounded_rectangle(box, dw * SCALE // 2, fill=(236, 218, 180, 255))
        box = [v * SCALE for v in (x + 1.5, 0, x + dw - 2.5, length - 3)]
        d.rounded_rectangle([int(v) for v in box], int(dw * SCALE // 2 - 2 * SCALE), fill=(255, 249, 230, 255))
        x += dw
    img = shrink(img)
    # Clear pixels keep the foam color, so no dark edge shows where the texture is filtered.
    a = np.asarray(img).copy()
    a[a[..., 3] < 8, :3] = (244, 230, 198)
    return Image.fromarray(a)


def monster():
    """Green tin panels with rivets."""
    img, d = canvas(256, 256, (28, 98, 62, 255))
    s = SCALE
    for px in range(2):
        for py in range(2):
            x, y = px * 128, py * 128
            d.rectangle((x * s, y * s, (x + 128) * s, (y + 128) * s), fill=(18, 66, 42, 255))
            d.rectangle(((x + 1) * s, (y + 1) * s, (x + 126) * s, (y + 126) * s), fill=(58, 142, 94, 255))
            d.rectangle(((x + 3) * s, (y + 3) * s, (x + 126) * s, (y + 126) * s), fill=(32, 106, 68, 255))
            for k in range(8, 128, 16):
                for rx, ry in ((x + k, y + 7), (x + k, y + 121), (x + 7, y + k), (x + 121, y + k)):
                    d.ellipse(((rx - 2) * s, (ry - 2) * s, (rx + 2) * s, (ry + 2) * s), fill=(20, 72, 46, 255))
                    d.ellipse(((rx - 2) * s, (ry - 2) * s, (rx + 1) * s, (ry + 1) * s), fill=(76, 160, 110, 255))
    img = shrink(img)
    n = noise(256, 256, 6, 6, 21) * 0.5 + noise(256, 256, 24, 24, 22) * 0.3 + noise(256, 256, 64, 6, 23) * 0.2
    return shade(img, 0.84 + n * 0.32)


def chalk(img, seed):
    """Smudges the board and roughens the chalk."""
    w, h = img.size
    n = noise(w, h, 5, 3, seed) * 0.5 + noise(w, h, 60, 30, seed + 1) * 0.5
    return shade(img, 0.8 + n * 0.36)


def wood_frame(d, w, h, t):
    s = SCALE
    for k in range(t):
        c = (int(150 - 60 * abs(k / t - 0.4)), int(92 - 40 * abs(k / t - 0.4)), 42, 255)
        d.rectangle((k * s, k * s, (w - k) * s - 1, (h - k) * s - 1), outline=c, width=s)


def scoreboard():
    """The hand-run scoreboard: chalk names, a slate for every inning."""
    img, d = canvas(512, 128, (24, 62, 46, 255))
    s = SCALE
    wood_frame(d, 512, 128, 6)
    small, big = font(17), font(27)
    white = (240, 238, 224, 255)
    columns = [str(i) for i in range(1, 10)] + ["R", "H", "E"]
    xs = [156 + 26 * i + (12 if i > 8 else 0) for i in range(12)]
    for x, label in zip(xs, columns):
        d.text((x * s, 20 * s), label, font=small, fill=(255, 214, 96, 255), anchor="mm")
    for row, (name, runs) in enumerate((("GUEST", "021004"), ("PIANTA", "00301"))):
        y = 54 + row * 42
        d.text((18 * s, y * s), name, font=big if len(name) < 6 else font(24), fill=white, anchor="lm")
        for i, x in enumerate(xs):
            d.rectangle(((x - 11) * s, (y - 16) * s, (x + 11) * s, (y + 16) * s), fill=(12, 26, 20, 255),
                        outline=(116, 150, 126, 255), width=s)
            value = runs[i] if i < len(runs) else {9: str(sum(map(int, runs))), 10: "7", 11: "0"}.get(i, "")
            d.text((x * s, y * s), value, font=font(24), fill=(255, 226, 120, 255) if i > 8 else white, anchor="mm")
    return chalk(shrink(img), 31)


def mug(d, x, y, size, chalk_lines=False):
    """A foamy mug, size pixels tall, with its middle at x, y (already scaled)."""
    w, h = size * 0.56, size * 0.72
    left, top = x - w / 2 - size * 0.08, y - h / 2 + size * 0.1
    line = max(1, int(size * 0.035))
    ink = (244, 240, 226, 255) if chalk_lines else (66, 34, 14, 255)
    d.arc((left + w - size * 0.06, top + h * 0.16, left + w + size * 0.24, top + h * 0.8), -110, 110, fill=ink, width=line * 3)
    if chalk_lines:
        d.rectangle((left, top, left + w, top + h), outline=ink, width=line)
        for k in (0.3, 0.5, 0.7):
            d.line((left + w * k, top + h * 0.3, left + w * k, top + h * 0.85), fill=ink, width=line)
    else:
        d.rounded_rectangle((left, top, left + w, top + h), size * 0.06, fill=(240, 160, 28, 255), outline=ink, width=line)
        for k in (0.2, 0.45, 0.7):
            d.rounded_rectangle((left + w * k, top + h * 0.3, left + w * (k + 0.12), top + h * 0.88), size * 0.03, fill=(255, 206, 92, 255))
    for k, r in ((0.0, 0.15), (0.28, 0.2), (0.58, 0.19), (0.92, 0.15)):
        cx, r = left + w * k, r * size
        d.ellipse((cx - r, top - r * 0.8, cx + r, top + r * 1.0), fill=ink)
    for k, r in ((0.0, 0.15), (0.28, 0.2), (0.58, 0.19), (0.92, 0.15)):
        cx, r = left + w * k, r * size - line
        d.ellipse((cx - r, top - (r + line) * 0.8 + line, cx + r, top + r), fill=(32, 36, 38, 255) if chalk_lines else (255, 250, 234, 255))


def beer_menu():
    img, d = canvas(256, 256, (32, 36, 38, 255))
    s = SCALE
    wood_frame(d, 256, 256, 8)
    d.text((128 * s, 30 * s), "ON TAP", font=font(30), fill=(255, 214, 96, 255), anchor="mm")
    d.line((40 * s, 50 * s, 216 * s, 50 * s), fill=(240, 236, 222, 255), width=s)
    colors = [(244, 240, 226, 255), (250, 176, 196, 255), (150, 214, 250, 255), (178, 234, 160, 255), (255, 206, 130, 255)]
    for i, (name, price) in enumerate((("Delfino Lager", 5), ("Shroom Stout", 6), ("Banana Wheat", 5), ("Goomba Ale", 4), ("Pokey IPA", 7))):
        y = 70 + i * 24
        d.text((22 * s, y * s), name, font=font(17), fill=colors[i], anchor="lm")
        d.text((234 * s, y * s), str(price), font=font(19), fill=colors[i], anchor="rm")
    for x in (64, 128, 192):
        mug(d, x * s, 214 * s, 50 * s, chalk_lines=True)
    return chalk(shrink(img), 41)


def coaster():
    img, d = canvas(256, 256, (232, 214, 172, 255))
    s, c = SCALE, 128 * SCALE
    for r, color in ((127, (120, 84, 46, 255)), (123, (240, 224, 184, 255)), (114, (186, 52, 38, 255)), (107, (240, 224, 184, 255)),
                     (82, (186, 52, 38, 255)), (79, (248, 236, 204, 255))):
        d.ellipse((c - r * s, c - r * s, c + r * s, c + r * s), fill=color)
    text = "PIANTA PINTHOUSE  \u2022  PIANTA PINTHOUSE  \u2022  "
    face = font(17)
    for i, ch in enumerate(text):
        angle = 360 * i / len(text)
        layer = Image.new("RGBA", img.size)
        ImageDraw.Draw(layer).text((c, 33 * s), ch, font=face, fill=(120, 60, 30, 255), anchor="mm")
        img.alpha_composite(layer.rotate(-angle, resample=Image.BICUBIC))
    mug(ImageDraw.Draw(img), c, c, 118 * s)
    img = shrink(img)
    return shade(img, 0.9 + noise(256, 256, 40, 40, 51) * 0.14)


def sign():
    img, d = canvas(512, 128, (70, 36, 18, 255))
    s = SCALE
    d.rounded_rectangle((2 * s, 2 * s, 510 * s, 126 * s), 14 * s, fill=(232, 176, 62, 255))
    d.rounded_rectangle((9 * s, 9 * s, 503 * s, 119 * s), 10 * s, fill=(92, 46, 22, 255))
    d.rounded_rectangle((13 * s, 13 * s, 499 * s, 115 * s), 8 * s, fill=(74, 36, 18, 255))
    face = font(58)
    for dx, dy, color in ((3, 4, (30, 14, 6, 255)), (0, 0, (255, 206, 72, 255))):
        d.text(((256 + dx) * s, (64 + dy) * s), "PINTHOUSE", font=face, fill=color, anchor="mm")
    img = shrink(img)
    return shade(img, grain(512, 128, 61, vertical=False, strength=0.2))


def timber():
    """A beer hall front: cream plaster between dark beams, with a window."""
    img, d = canvas(256, 256, (244, 228, 190, 255))
    s = SCALE
    beam, edge = (92, 52, 26, 255), (60, 32, 14, 255)

    def bar(x0, y0, x1, y1, w=14):
        d.line((x0 * s, y0 * s, x1 * s, y1 * s), fill=edge, width=w * s)
        d.line((x0 * s, y0 * s, x1 * s, y1 * s), fill=beam, width=(w - 4) * s)
    bar(10, 120, 118, 10), bar(138, 10, 246, 120)
    bar(10, 140, 60, 250), bar(246, 140, 196, 250)
    for y in (4, 128, 252):
        bar(0, y, 256, y, 16)
    for x in (0, 128, 256):
        bar(x, 0, x, 128, 16)
    for x in (0, 64, 192, 256):
        bar(x, 128, x, 256, 16)
    d.rectangle((72 * s, 136 * s, 184 * s, 244 * s), fill=edge)
    pane = Image.new("RGBA", (100 * s, 96 * s), (255, 208, 108, 255))
    lead = ImageDraw.Draw(pane)
    for k in range(-100, 200, 20):
        lead.line((k * s, 0, (k + 96) * s, 96 * s), fill=(170, 110, 44, 255), width=2 * s)
        lead.line((k * s, 0, (k - 96) * s, 96 * s), fill=(170, 110, 44, 255), width=2 * s)
    img.paste(pane, (78 * s, 142 * s))
    d.rectangle((64 * s, 236 * s, 192 * s, 256 * s), fill=beam)
    d.rectangle((64 * s, 128 * s, 72 * s, 244 * s), fill=beam)
    d.rectangle((184 * s, 128 * s, 192 * s, 244 * s), fill=beam)
    img = shrink(img)
    return shade(img, 0.88 + noise(256, 256, 24, 24, 71) * 0.1 + noise(256, 256, 80, 80, 72) * 0.1)


def thatch():
    w = 128
    img = Image.new("RGBA", (w, w), (206, 164, 84, 255))
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(81)
    for row in range(5):
        y = row * 32 - 32
        for _ in range(320):
            x, length = int(rng.integers(0, w)), int(rng.integers(18, 40))
            v = 0.6 + rng.random() * 0.55 - 0.16 * (row % 2)
            c = tuple(min(255, int(k * v)) for k in (222, 178, 94)) + (255,)
            for ox in (-w, 0, w):
                d.line((x + ox, y, x + ox + int(rng.integers(-3, 4)), y + length), fill=c)
        d.line((0, y + 34, w, y + 34), fill=(110, 76, 34, 255))
    return img


def beer():
    """Beer in a glass: darker at the bottom, with bubbles and a bright streak."""
    w, h = 128, 128
    y = np.linspace(0, 1, h, dtype=np.float32)[:, None]
    x = np.linspace(0, 1, w, dtype=np.float32)[None]
    base = np.array([255, 186, 44]) * (1 - y[..., None]) + np.array([222, 124, 16]) * y[..., None]
    a = np.repeat(base, w, 1).astype(np.float32)
    streak = np.exp(-(((x - 0.22) / 0.05) ** 2)) * 0.45 + np.exp(-(((x - 0.72) / 0.03) ** 2)) * 0.25
    a = a * (1 - streak[..., None]) + 255 * np.repeat(streak, h, 0)[..., None]
    img = Image.fromarray(np.dstack([np.clip(a, 0, 255), np.full((h, w), 255)]).astype(np.uint8))
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(91)
    for _ in range(90):
        bx, by, r = rng.integers(0, w), rng.integers(0, h), rng.integers(1, 3)
        d.ellipse((bx - r, by - r, bx + r, by + r), outline=(255, 232, 150, 255))
    return img


def glass():
    """The empty top of a glass, mostly see-through."""
    w, h = 64, 32
    x = np.linspace(0, 1, w)[None].repeat(h, 0)
    alpha = 56 + 150 * np.exp(-(((x - 0.22) / 0.06) ** 2)) + 90 * np.exp(-(((x - 0.72) / 0.04) ** 2))
    a = np.dstack([np.full((h, w), 226), np.full((h, w), 242), np.full((h, w), 250), np.clip(alpha, 0, 255)])
    return Image.fromarray(a.astype(np.uint8))


def keg_head():
    img, d = canvas(128, 128)
    s, c = SCALE, 64 * SCALE
    wood = planks(128, 128, 7, [(206, 140, 74), (190, 124, 60)], 101)
    mask = Image.new("L", img.size)
    ImageDraw.Draw(mask).ellipse((s, s, 127 * s, 127 * s), fill=255)
    img.paste(wood.resize(img.size, Image.BICUBIC), (0, 0), mask)
    d = ImageDraw.Draw(img)
    for r, w, color in ((63, 8, (70, 70, 78, 255)), (62, 3, (168, 168, 178, 255)), (54, 2, (96, 54, 24, 255))):
        d.ellipse((c - r * s, c - r * s, c + r * s, c + r * s), outline=color, width=w * s)
    mug(d, c, c, 66 * s)
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = (70, 70, 78)
    return Image.fromarray(out)


def bunting():
    """A string of small flags, see-through below."""
    img, d = canvas(256, 64)
    s = SCALE
    for i, color in enumerate(((244, 178, 40), (255, 246, 222), (60, 150, 90), (224, 74, 52)) * 2):
        x = i * 32
        dark = tuple(int(v * 0.74) for v in color)
        d.polygon([(x * s, 4 * s), ((x + 32) * s, 4 * s), ((x + 16) * s, 60 * s)], fill=dark + (255,))
        d.polygon([((x + 2) * s, 5 * s), ((x + 24) * s, 5 * s), ((x + 15) * s, 52 * s)], fill=color + (255,))
    d.rectangle((0, 0, 256 * s, 6 * s), fill=(250, 244, 226, 255))
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = (220, 200, 150)
    return Image.fromarray(out)


def metal(color):
    """A shiny pipe, lit from its left."""
    x = np.linspace(0, 1, 64, dtype=np.float32)
    v = 0.5 + 0.4 * np.sin(math.pi * x) + 0.7 * np.exp(-(((x - 0.3) / 0.09) ** 2)) - 0.2 * np.exp(-(((x - 0.62) / 0.1) ** 2))
    a = np.clip(np.array(color)[None] * v[:, None] + 90 * np.clip(v - 1.1, 0, 1)[:, None], 0, 255)
    a = np.repeat(a[None], 32, 0)
    return Image.fromarray(np.dstack([a, np.full((32, 64), 255)]).astype(np.uint8))


def paint(color, seed=7):
    img = Image.new("RGBA", (64, 64), tuple(color) + (255,))
    return shade(img, 0.92 + noise(64, 64, 8, 8, seed) * 0.12)


def bulb():
    w = 32
    y, x = np.mgrid[0:w, 0:w] - (w - 1) / 2
    r = np.hypot(x, y) / (w / 2)
    alpha = np.where(r < 0.42, 255, np.clip(1 - r, 0, 1) ** 1.6 * 330)
    core = np.clip(1.25 - r * 2, 0, 1)[..., None]
    rgb = np.array([255, 190, 70]) * (1 - core) + np.array([255, 250, 220]) * core
    return Image.fromarray(np.dstack([rgb, np.clip(alpha, 0, 255)]).astype(np.uint8))


def grass_edge():
    """Blades of grass that lap over the dirt."""
    img, d = canvas(128, 32)
    s = SCALE
    rng = np.random.default_rng(111)
    for _ in range(520):
        x, length = rng.random() * 128, 6 + rng.random() * 18
        lean = rng.random() * 8 - 4
        c = tuple(int(v * (0.72 + rng.random() * 0.5)) for v in (92, 164, 40)) + (255,)
        for ox in (-128, 0, 128):
            d.polygon([((x + ox - 1.6) * s, 0), ((x + ox + 1.6) * s, 0), ((x + ox + lean) * s, length * s)], fill=c)
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = (84, 150, 36)
    return Image.fromarray(out)


def sail(color):
    img, d = canvas(64, 64)
    s = SCALE
    d.polygon([(34 * s, 2 * s), (34 * s, 48 * s), (62 * s, 48 * s)], fill=(250, 248, 240, 255))
    d.polygon([(30 * s, 8 * s), (30 * s, 48 * s), (6 * s, 48 * s)], fill=color)
    d.rectangle((31 * s, 1 * s, 33 * s, 54 * s), fill=(96, 58, 28, 255))
    d.polygon([(4 * s, 52 * s), (60 * s, 52 * s), (50 * s, 63 * s), (14 * s, 63 * s)], fill=(150, 48, 34, 255))
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = (200, 190, 170)
    return Image.fromarray(out)


def own_textures():
    return {
        "barrel_wall": barrel_wall(), "foam": foam(), "foam_drip": foam_drip(), "monster": monster(),
        "scoreboard": scoreboard(), "beer_menu": beer_menu(), "coaster": coaster(), "sign": sign(),
        "timber": timber(), "thatch": thatch(), "beer": beer(), "glass": glass(), "keg_head": keg_head(),
        "bunting": bunting(), "brass": metal((226, 172, 62)), "steel": metal((176, 180, 190)),
        "red": paint((206, 48, 38)), "green": paint((44, 132, 76)), "blue": paint((52, 104, 204)),
        "bulb": bulb(), "grass_edge": grass_edge(),
        "sail_yellow": sail((248, 196, 56, 255)), "sail_orange": sail((240, 128, 44, 255)),
        "bench": planks(128, 128, 5, [(192, 124, 62), (172, 104, 48)], 121, vertical=False),
        "dark_wood": planks(128, 128, 4, [(112, 66, 34), (98, 56, 28)], 131),
    }
