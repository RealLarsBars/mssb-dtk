"""The Pianta Pinthouse's own textures, drawn in code. Nothing here comes from the game."""

import math
import os
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

FONT = Path(__file__).parent / "fonts/TitanOne-Regular.ttf"  # Titan One, under the SIL Open Font License
SCALE = 4  # textures are drawn this many times larger, then shrunk

INK = (44, 22, 16, 255)
CREAM = (255, 246, 214, 255)
RED, YELLOW, GREEN, BLUE = (232, 40, 36, 255), (255, 204, 24, 255), (38, 176, 62, 255), (34, 112, 226, 255)


def font(size):
    return ImageFont.truetype(str(FONT), int(size * SCALE))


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


def planks(w, h, count, colors, seed, vertical=True, gap=(74, 34, 14)):
    """Thick boards with round edges, each one lit like half a log."""
    size = w if vertical else h
    t = (np.arange(size) + 0.5) * count / size
    board, across = t.astype(int), t % 1
    rng = np.random.default_rng(seed)
    base = np.array([np.array(colors[i % len(colors)]) * (0.94 + rng.random() * 0.12) for i in range(count)])
    light = 0.74 + 0.4 * np.sin(math.pi * np.clip(across * 1.08, 0, 1)) + 0.16 * np.exp(-(((across - 0.3) / 0.12) ** 2))
    line = base[board] * light[:, None]
    seam = np.minimum(across, 1 - across) * size / count < 1.3
    line[seam] = gap
    a = np.repeat(line[None], h, 0) if vertical else np.repeat(line[:, None], w, 1)
    img = Image.fromarray(np.dstack([np.clip(a, 0, 255), np.full((h, w), 255)]).astype(np.uint8))
    return shade(img, grain(w, h, seed, vertical, 0.12))


def ellipse(d, x, y, rx, ry, fill, line=0, ink=INK):
    s = SCALE
    if line:
        d.ellipse(((x - rx - line) * s, (y - ry - line) * s, (x + rx + line) * s, (y + ry + line) * s), fill=ink)
    d.ellipse(((x - rx) * s, (y - ry) * s, (x + rx) * s, (y + ry) * s), fill=fill)


def eyes(d, x, y, size):
    """The tall eyes that hills and clouds have in the Mario games."""
    for side in (-1, 1):
        ellipse(d, x + side * size * 0.42, y, size * 0.2, size * 0.5, (20, 14, 20, 255))
        ellipse(d, x + side * size * 0.42 + size * 0.05, y - size * 0.24, size * 0.08, size * 0.14, (255, 255, 255, 255))


def lettering(img, x, y, text, size, colors=(RED, BLUE, YELLOW, GREEN), tilt=5, hop=0.05, line=2.6, rim=0.0, spacing=-0.01):
    """Fat letters that each have their own color and lean, with a dark outline and a highlight. x, y: the middle."""
    s = SCALE
    face = font(size)
    widths = [face.getlength(c) / s + size * spacing if c != " " else size * 0.32 for c in text]
    left = x - sum(widths) / 2
    layers = {"rim": Image.new("L", img.size), "ink": Image.new("L", img.size)}
    letters = []
    for i, (c, width) in enumerate(zip(text, widths)):
        if c != " ":
            side = int(size * 2.2 * s)
            cell = [Image.new("L", (side, side)) for _ in range(3)]
            for layer, stroke in zip(cell, (0, line, line + rim)):
                ImageDraw.Draw(layer).text((side // 2, side // 2), c, font=face, fill=255, anchor="mm", stroke_width=int(stroke * s))
            lean = tilt * (1 if i % 2 else -1)
            cell = [layer.rotate(lean, resample=Image.BICUBIC) for layer in cell]
            at = (int((left + width / 2) * s) - side // 2, int((y + size * hop * (1 if i % 2 else -1)) * s) - side // 2)
            letters.append((cell[0], at, colors[len(letters) % len(colors)]))
            for name, layer in (("ink", cell[1]), ("rim", cell[2])):
                full = Image.new("L", img.size)
                full.paste(layer, at)
                layers[name] = ImageChops.lighter(layers[name], full)
        left += width
    if rim:
        img.paste((255, 255, 255, 255), (0, 0), layers["rim"])
    drop = ImageChops.offset(layers["ink"], int(size * 0.03 * s), int(size * 0.06 * s))
    img.paste(INK, (0, 0), drop)
    img.paste(INK, (0, 0), layers["ink"])
    for mask, at, color in letters:
        side = mask.width
        v = np.clip((np.arange(side) / side - 0.28) / 0.44, 0, 1)[:, None, None]
        c = np.array(color[:3], float)
        fill = np.clip((c + (255 - c) * 0.4) * (1 - v) + c * 0.86 * v, 0, 255).repeat(side, 1)
        img.paste(Image.fromarray(fill.astype(np.uint8)), at, mask)


def barrel_wall():
    """Fat barrel staves with two hoops and their big rivets."""
    img = planks(256, 128, 8, [(236, 146, 62), (220, 126, 46), (244, 160, 76)], 5)
    d = ImageDraw.Draw(img)
    for y in (16, 90):
        d.rectangle((0, y - 2, 255, y + 21), fill=(74, 34, 14, 255))
        for k in range(18):
            v = 0.62 + 0.5 * math.sin(math.pi * (k + 2) / 19) + (0.18 if k in (4, 5, 6) else 0)
            d.line((0, y + k, 255, y + k), fill=tuple(int(min(255, c * v)) for c in (246, 190, 62)) + (255,))
        for x in range(16, 256, 64):
            d.ellipse((x - 7, y + 2, x + 7, y + 16), fill=(120, 72, 16, 255))
            d.ellipse((x - 6, y + 2, x + 5, y + 13), fill=(255, 220, 110, 255))
            d.ellipse((x - 4, y + 4, x, y + 8), fill=(255, 250, 214, 255))
    fall = np.linspace(1.06, 0.84, 128, dtype=np.float32)[:, None].repeat(256, 1)
    return shade(img, fall)


def foam():
    w, h = 128, 64
    n = noise(w, h, 8, 4, 3) * 0.6 + noise(w, h, 20, 10, 4) * 0.4
    img = shade(Image.new("RGBA", (w, h), (255, 250, 234, 255)), 0.93 + n * 0.09)
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(8)
    for _ in range(12):
        x, y, r = rng.integers(6, w - 6), rng.integers(6, h - 6), rng.integers(2, 5)
        d.ellipse((x - r, y - r, x + r, y + r), fill=(255, 255, 250, 255), outline=(240, 222, 184, 255))
    return img


def foam_drip():
    """Foam that runs down over a wall's top edge in fat drops; the lower part is see-through."""
    w, h = 256, 64
    img, d = canvas(w, h)
    s = SCALE
    drops = ((0, 34, 34), (34, 30, 56), (64, 38, 28), (102, 28, 48), (130, 36, 36), (166, 32, 60), (198, 30, 30), (228, 28, 46))
    for inset, color in ((0, (150, 88, 40, 255)), (2, (240, 214, 168, 255)), (4, CREAM)):
        d.rectangle((0, 0, w * s, (17 - inset) * s), fill=color)
        for x, width, length in drops:
            box = ((x + inset * 0.8) * s, -20 * s, (x + width - inset * 1.1) * s, (length - inset * 1.3) * s)
            d.rounded_rectangle(box, (width / 2 - inset) * s, fill=color)
    for x, width, length in drops:
        ellipse(d, x + width * 0.36, length - 14, 3, 5, (255, 255, 255, 255))
    a = np.asarray(shrink(img)).copy()
    a[a[..., 3] < 8, :3] = (190, 140, 90)
    return Image.fromarray(a)


def monster():
    """Big shiny panels in the green of a warp pipe, with yellow bolts."""
    img, d = canvas(256, 256, (8, 84, 34, 255))
    s = SCALE
    for px in range(2):
        for py in range(2):
            x, y = px * 128, py * 128
            for inset, r, color in ((2, 16, (10, 108, 44, 255)), (5, 14, (92, 214, 92, 255)), (9, 12, (28, 156, 66, 255))):
                d.rounded_rectangle(((x + inset) * s, (y + inset) * s, (x + 128 - max(2, inset - 2)) * s, (y + 128 - max(2, inset - 2)) * s), r * s, fill=color)
            for cx, cy in ((22, 22), (106, 22), (22, 106), (106, 106)):
                ellipse(d, x + cx, y + cy, 6.5, 6.5, (238, 172, 20, 255), 1.6, (8, 84, 34, 255))
                ellipse(d, x + cx - 1.5, y + cy - 2, 3, 2.6, (255, 240, 150, 255))
    img = shrink(img)
    ramp = 1.1 - 0.2 * (np.arange(256) % 128 / 128)[:, None].repeat(256, 1)
    return shade(img, (ramp + noise(256, 256, 6, 6, 21) * 0.08 - 0.04).astype(np.float32))


def board(w, h, color, t):
    """A slab with a fat wooden frame and a bolt in each corner."""
    img, d = canvas(w, h, INK)
    s = SCALE
    for inset, r, fill in ((2, 14, (168, 92, 34, 255)), (3, 13, (246, 168, 74, 255)), (6, 11, (214, 126, 48, 255)), (t - 3, 9, INK), (t, 7, color)):
        d.rounded_rectangle((inset * s, inset * s, (w - inset) * s, (h - inset) * s), r * s, fill=fill)
    for x in (t * 0.62, w - t * 0.62):
        for y in (t * 0.62, h - t * 0.62):
            ellipse(d, x, y, t * 0.36, t * 0.36, YELLOW, 1.2)
            ellipse(d, x - 1, y - 1.2, t * 0.15, t * 0.13, (255, 250, 214, 255))
    return img, d


# The game writes on the scoreboard while it runs, with the digits and lamps under the picture. src/game/mods/pinthouse.c
# has the same numbers.
SCOREBOARD = (512, 128)
SLATES = [148 + 27 * i + (9 if i > 8 else 0) for i in range(12)]  # the left edges
SLATE_ROWS, SLATE = (32, 63), (23, 27)
DIGIT, NARROW_DIGIT, DIGIT_HEIGHT = 14, 10, 24
LAMP, LAMP_Y = 12, 98
LAMPS = {"BALL": (150, 3), "STRIKE": (280, 2), "OUT": (400, 2)}  # where the first is, and how many
SLATE_COLOR, TOTAL_COLOR, BOARD_COLOR = (255, 248, 226, 255), (255, 226, 120, 255), (16, 104, 74, 255)


def scoreboard():
    """The hand-run scoreboard, with a slate for every inning, and what the game writes on it."""
    width, height = SCOREBOARD
    img, d = board(width, height, BOARD_COLOR, 11)
    s = SCALE
    for i, (x, label) in enumerate(zip(SLATES, "123456789RHE")):
        lettering(img, x + SLATE[0] / 2, 22, label, 16, ((255, 220, 60, 255) if i < 9 else (255, 150, 60, 255),), 0, 0, 1.6)
    for y, name, color in zip(SLATE_ROWS, ("GUEST", "HOME"), ((110, 206, 255, 255), (255, 130, 176, 255))):
        lettering(img, 82, y + SLATE[1] / 2, name, 27, (color,), 3, 0.03, 2.2)
        for i, x in enumerate(SLATES):
            d.rounded_rectangle([v * s for v in (x, y, x + SLATE[0], y + SLATE[1])], 4 * s, fill=INK)
            d.rounded_rectangle([v * s for v in (x + 1.2, y + 1.2, x + SLATE[0] - 1.2, y + SLATE[1] - 1.2)], 3 * s,
                                fill=TOTAL_COLOR if i > 8 else SLATE_COLOR)
    for label, (x, _) in LAMPS.items():
        lettering(img, x - {"BALL": 32, "STRIKE": 40, "OUT": 28}[label], LAMP_Y + LAMP / 2, label, 15, (CREAM,), 0, 0, 1.4)

    out = Image.new("RGBA", (width, height + DIGIT_HEIGHT), BOARD_COLOR)
    out.paste(shrink(img), (0, 0))
    x = 0
    for size in (DIGIT, NARROW_DIGIT):
        for ink, paper in (((40, 48, 96, 255), SLATE_COLOR), ((206, 40, 30, 255), TOTAL_COLOR)):
            for digit in "0123456789":
                cell, pen = canvas(20, DIGIT_HEIGHT, paper)
                pen.text((10 * s, DIGIT_HEIGHT / 2 * s), digit, font=font(23), fill=ink, anchor="mm")
                left = 10 - 7.5
                cell = cell.crop((int(left * s), 0, int((left + 15) * s), DIGIT_HEIGHT * s))
                out.paste(cell.resize((size, DIGIT_HEIGHT), Image.LANCZOS), (x, height))
                x += size
    for k, color in enumerate(((10, 58, 44, 255), (90, 232, 90, 255), (255, 214, 40, 255), (255, 70, 50, 255))):
        cell, pen = canvas(LAMP, LAMP, BOARD_COLOR)
        ellipse(pen, LAMP / 2, LAMP / 2, 4.6, 4.6, color, 1.3)
        if k:
            ellipse(pen, LAMP / 2 - 1.4, LAMP / 2 - 1.6, 1.3, 1.1, (255, 255, 255, 255))
        out.paste(shrink(cell), (x + LAMP * (k % 2), height + LAMP * (k // 2)))
    # As it looks before the first pitch.
    off = out.crop((x, height, x + LAMP, height + LAMP))
    for left, count in LAMPS.values():
        for k in range(count):
            out.paste(off, (left + (LAMP + 3) * k, LAMP_Y))
    return out


def mug(d, x, y, size, beer_color=(255, 176, 28, 255)):
    """A fat mug with a head of foam, size pixels tall, with its middle at x, y."""
    s = SCALE
    w, h = size * 0.66, size * 0.62
    left, top, line = x - w * 0.6, y - size * 0.12, size * 0.04
    ring = lambda grow: [v * s for v in (left + w * 0.7 - grow, top + h * 0.14 - grow, left + w * 1.36 + grow, top + h * 0.84 + grow)]
    d.ellipse(ring(line), fill=INK)
    d.ellipse(ring(0), fill=(255, 222, 130, 255))
    d.ellipse(ring(-size * 0.1), fill=INK)
    d.ellipse(ring(-size * 0.1 - line), fill=(250, 236, 200, 255))

    def body(grow, fill):
        d.rounded_rectangle([v * s for v in (left - grow, top - grow, left + w + grow, top + h + grow)], size * 0.09 * s, fill=fill)
    body(line, INK)
    body(0, beer_color)
    light = tuple(int(c + (255 - c) * 0.5) for c in beer_color[:3]) + (255,)
    d.rounded_rectangle([v * s for v in (left + w * 0.08, top + h * 0.2, left + w * 0.2, top + h * 0.86)], size * 0.05 * s, fill=light)
    puffs = ((0.02, 0.0, 0.15), (0.27, -0.09, 0.19), (0.58, -0.1, 0.2), (0.9, -0.01, 0.17), (0.4, 0.06, 0.14), (0.7, 0.07, 0.13), (0.16, 0.08, 0.11))
    for grow, color in ((line, INK), (0, CREAM)):
        for px, py, r in puffs:
            ellipse(d, left + w * px, top + size * py, size * r + grow, size * r * 0.92 + grow, color)
    ellipse(d, left + w * 0.3, top - size * 0.14, size * 0.08, size * 0.05, (255, 255, 255, 255))


def mushroom(d, x, y, size, color=RED):
    ellipse(d, x, y + size * 0.24, size * 0.27, size * 0.24, (255, 232, 196, 255), size * 0.05)
    ellipse(d, x, y - size * 0.08, size * 0.48, size * 0.36, color, size * 0.05)
    ellipse(d, x, y - size * 0.2, size * 0.17, size * 0.16, (255, 255, 255, 255))
    for side in (-1, 1):
        ellipse(d, x + side * size * 0.36, y, size * 0.09, size * 0.13, (255, 255, 255, 255))
    ellipse(d, x, y + size * 0.27, size * 0.27, size * 0.2, (255, 232, 196, 255))
    eyes(d, x, y + size * 0.27, size * 0.22)


def star_points(x, y, r, inner=0.52, turn=0.0):
    s = SCALE
    return [((x + r * (1 if k % 2 == 0 else inner) * math.sin(math.pi * k / 5 + turn)) * s,
             (y - r * (1 if k % 2 == 0 else inner) * math.cos(math.pi * k / 5 + turn)) * s) for k in range(10)]


def star(d, x, y, size, face=True):
    s = SCALE
    points = star_points(x, y, size * 0.46)
    d.line(points + points[:2], fill=INK, width=int(size * 0.2 * s), joint="curve")
    d.line(points + points[:2], fill=YELLOW, width=int(size * 0.1 * s), joint="curve")
    d.polygon(points, fill=YELLOW)
    if face:
        eyes(d, x, y + size * 0.04, size * 0.26)


def banana(d, x, y, size):
    s = SCALE
    for width, color in ((0.36, INK), (0.26, YELLOW)):
        box = [v * s for v in (x - size * 0.5, y - size * 0.75, x + size * 0.5, y + size * 0.35)]
        d.arc(box, 25, 155, fill=color, width=int(size * width * s))
    ellipse(d, x - size * 0.44, y - size * 0.06, size * 0.07, size * 0.07, (120, 70, 20, 255))


def shell(d, x, y, size):
    ellipse(d, x, y + size * 0.22, size * 0.46, size * 0.16, CREAM, size * 0.05)
    s = SCALE
    d.pieslice([v * s for v in (x - size * 0.49, y - size * 0.45, x + size * 0.49, y + size * 0.6)], 180, 360, fill=INK)
    d.pieslice([v * s for v in (x - size * 0.43, y - size * 0.39, x + size * 0.43, y + size * 0.52)], 180, 360, fill=GREEN)
    ellipse(d, x, y - size * 0.12, size * 0.14, size * 0.15, (130, 226, 110, 255), size * 0.03)


def flower(d, x, y, size):
    for grow, color in ((size * 0.05, INK), (0, (255, 120, 40, 255))):
        for k in range(6):
            t = math.pi * k / 3
            ellipse(d, x + size * 0.27 * math.cos(t), y + size * 0.27 * math.sin(t), size * 0.19 + grow, size * 0.19 + grow, color)
    ellipse(d, x, y, size * 0.24, size * 0.24, (255, 240, 130, 255))
    eyes(d, x, y, size * 0.22)


def cut_out(img, width):
    """Puts a white paper edge and a soft shadow around what is in a picture, like the things in Paper Mario."""
    s = SCALE
    shape = img.getchannel("A")
    edge = shape.filter(ImageFilter.GaussianBlur(width * s / 2)).point(lambda v: 255 if v > 24 else 0)
    out = Image.new("RGBA", img.size)
    out.paste((60, 30, 10, 110), (int(1.5 * s), 2 * s), edge)
    out.paste((255, 255, 255, 255), (0, 0), edge)
    out.alpha_composite(img)
    return out


def brew(name, color, icons):
    """The picture of one of the drinks: from the folder with the icons of the Paper Mario games, or else a plain mug."""
    path = os.path.join(icons or "", f"{name}.png")
    if icons and os.path.exists(path):
        return Image.open(path).convert("RGBA")
    img, d = canvas(80, 80)
    mug(d, 40, 45, 30, color)
    return cut_out(img, 2.6)


def beer_menu(icons):
    """What is on tap: food and drinks from the Paper Mario games."""
    img, d = board(256, 256, (250, 226, 170, 255), 14)
    s = SCALE
    for y in range(24, 240, 9):
        d.line((22 * s, y * s, 234 * s, y * s), fill=(242, 212, 148, 255), width=2 * s)
    ribbon = Image.new("RGBA", img.size)
    r = ImageDraw.Draw(ribbon)
    for side in (-1, 1):
        r.polygon([((128 + side * px) * s, py * s) for px, py in ((80, 24), (108, 24), (98, 39), (108, 54), (80, 54))], fill=(170, 22, 26, 255))
    r.rounded_rectangle([v * s for v in (36, 17, 220, 50)], 5 * s, fill=RED)
    img.alpha_composite(cut_out(ribbon, 2.6))
    lettering(img, 128, 34, "ON TAP", 35, tilt=5, hop=0.04, line=2.6, rim=1.6)
    rows = (("Koopa Tea", (96, 160, 110, 255), (24, 112, 60)), ("Fire Pop", (255, 104, 30, 255), (200, 40, 24)),
            ("Honey Syrup", (240, 190, 30, 255), (190, 110, 6)), ("Tasty Tonic", (74, 150, 226, 255), (24, 92, 180)),
            ("Whacka Bump", (250, 200, 90, 255), (150, 84, 20)))
    for i, (name, color, ink) in enumerate(rows):
        y, width = 76 + i * 37, 35
        drink = brew(name, color, icons).resize((width * s,) * 2, Image.BICUBIC)
        img.alpha_composite(drink, (22 * s, int((y - width / 2) * s)))
        size = 21
        length = sum(font(size).getlength(c) / s - size * 0.01 if c != " " else size * 0.32 for c in name.upper())
        lettering(img, 64 + length / 2, y + 2, name.upper(), size, ((*ink, 255),), 3, 0.03, 0, 2.2)
    return shrink(img)


def bottle_cap():
    """The pitcher's mound."""
    img, d = canvas(128, 128, (150, 20, 22, 255))
    s, c = SCALE, 64 * SCALE
    for k in range(24):
        d.pieslice((0, 0, 2 * c, 2 * c), k * 15, k * 15 + 7.5, fill=(255, 88, 70, 255))
    ellipse(d, 64, 64, 53, 53, RED, 2)
    ellipse(d, 64, 64, 47, 47, CREAM)
    ellipse(d, 64, 64, 43, 43, RED)
    star(d, 64, 65, 60)
    return shrink(img)


def floor():
    """The boards of a beer hall's floor, each row with its ends somewhere else."""
    w, h, rows = 256, 128, 6
    img, d = canvas(w, h)
    s = SCALE
    rng = np.random.default_rng(141)
    ends = [(20, 150), (84, 214), (40, 176), (110, 240), (4, 132), (66, 196)]
    for r in range(rows):
        y0, y1 = round(h * r / rows), round(h * (r + 1) / rows)
        for a, b in (ends[r], (ends[r][1], ends[r][0] + w)):
            color = tuple(int(v * (0.92 + rng.random() * 0.14)) for v in ((232, 164, 92), (218, 146, 76))[rng.integers(2)]) + (255,)
            for ox in (0, -w):
                box = ((a + ox) * s, y0 * s, (b + ox) * s, y1 * s)
                d.rectangle(box, fill=color, outline=(120, 66, 28, 255), width=int(0.9 * s))
                d.line((box[0] + 2 * s, box[1] + 2 * s, box[2] - 2 * s, box[1] + 2 * s), fill=(255, 206, 140, 255), width=int(1.2 * s))
                for x in (a + 5, b - 5):
                    for y in (y0 + 6, y1 - 6):
                        ellipse(d, x + ox, y, 1.2, 1.2, (120, 66, 28, 255))
    return shade(shrink(img), grain(w, h, 142, False, 0.16))


def lid():
    """The lid of a barrel, around home plate and the bases."""
    size = 128
    img, d = canvas(size, size, (120, 66, 28, 255))
    s, half = SCALE, size / 2
    boards = planks(size, size, 6, [(196, 118, 56), (180, 102, 44)], 151).resize(img.size, Image.BICUBIC)
    ellipse(d, half, half, half - 1, half - 1, INK)
    ellipse(d, half, half, half - 2, half - 2, (250, 200, 74, 255))
    ellipse(d, half, half, half - 4, half - 4, (214, 146, 40, 255))
    ellipse(d, half, half, half - 9, half - 9, INK)
    mask = Image.new("L", img.size)
    r = half - 10
    ImageDraw.Draw(mask).ellipse(((half - r) * s, (half - r) * s, (half + r) * s, (half + r) * s), fill=255)
    img.paste(boards, (0, 0), mask)
    for k in range(12):
        t = math.pi * (k + 0.5) / 6
        ellipse(d, half + math.sin(t) * (half - 6.5), half + math.cos(t) * (half - 6.5), 1.6, 1.6, (255, 240, 170, 255), 0.6)
    return shrink(img)


def coaster():
    """The turning lids in the outfield: a barrel's lid with wedges of wood that show the turning, and arrows that show
    which way, around a bottle cap with a mug."""
    img, d = canvas(256, 256, (120, 62, 24, 255))
    s, c = SCALE, 128 * SCALE

    def pie(r, a0, a1, color):
        d.pieslice((c - r * s, c - r * s, c + r * s, c + r * s), a0, a1, fill=color)
    ellipse(d, 128, 128, 127, 127, INK)
    ellipse(d, 128, 128, 125, 125, (252, 204, 80, 255))
    ellipse(d, 128, 128, 120, 120, (214, 146, 40, 255))
    ellipse(d, 128, 128, 112, 112, INK)
    for k in range(24):
        t = math.pi * k / 12
        ellipse(d, 128 + math.sin(t) * 116, 128 + math.cos(t) * 116, 2.4, 2.4, (255, 240, 170, 255), 0.8)
    for k in range(12):
        pie(109, k * 30, k * 30 + 30, (236, 164, 86, 255) if k % 2 else (176, 96, 42, 255))
        for a in (10, 20):
            t = math.radians(k * 30 + a)
            d.line((c, c, c + math.cos(t) * 109 * s, c + math.sin(t) * 109 * s), fill=(132, 68, 28, 255), width=int(1.2 * s))
    # The arrows run clockwise.
    for k in range(4):
        start = k * 90 + 8
        for grow, color in ((3.0, INK), (0, CREAM)):
            box = [c - (92 + grow) * s, c - (92 + grow) * s, c + (92 + grow) * s, c + (92 + grow) * s]
            d.arc(box, start - grow * 0.6, start + 48, fill=color, width=int((14 + 2 * grow) * s))
            tip = [(start + 46 - grow * 0.5, 72 - 1.7 * grow), (start + 46 - grow * 0.5, 98 + 1.7 * grow), (start + 68 + grow, 85)]
            d.polygon([(c + math.cos(math.radians(a)) * r * s, c + math.sin(math.radians(a)) * r * s) for a, r in tip], fill=color)
    for k in range(20):
        pie(60, k * 18, k * 18 + 9, (255, 96, 76, 255))
        pie(60, k * 18 + 9, k * 18 + 18, (170, 22, 24, 255))
    ellipse(d, 128, 128, 53, 53, RED, 3)
    ellipse(d, 128, 128, 45, 45, CREAM)
    mug(d, 126, 132, 66)
    return shrink(img)


def sign():
    """The park's name, cut out like a logo, on a slab of wood with a mug."""
    img, d = canvas(512, 256)
    s = SCALE
    for inset, r, fill in ((0, 44, INK), (4, 40, (255, 196, 40, 255)), (12, 34, INK), (15, 32, (196, 92, 34, 255))):
        d.rounded_rectangle(((22 + inset) * s, (34 + inset) * s, (490 - inset) * s, (246 - inset) * s), r * s, fill=fill)
    for y in (96, 146, 196):
        d.line((40 * s, y * s, 472 * s, y * s), fill=(140, 60, 20, 255), width=3 * s)
    mug(d, 418, 74, 124)
    lettering(img, 196, 84, "PIANTA", 92, line=5, rim=4)
    lettering(img, 256, 184, "PINTHOUSE", 78, (YELLOW, YELLOW), 4, 0.03, line=5, rim=4)
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = INK[:3]
    return Image.fromarray(out)


def timber():
    """A beer hall front: cream plaster between fat round beams, with a big window full of light."""
    img, d = canvas(256, 256, (255, 236, 186, 255))
    s = SCALE

    def bar(x0, y0, x1, y1, w=20):
        for grow, color in ((0, INK), (3, (150, 72, 28, 255)), (8, (196, 104, 44, 255))):
            d.line((x0 * s, y0 * s, x1 * s, y1 * s), fill=color, width=max(1, w - grow * 1) * s if grow < 8 else int(w * 0.35) * s)
    bar(8, 122, 122, 8, 18), bar(134, 8, 248, 122, 18)
    for y in (0, 128, 256):
        bar(0, y, 256, y, 24)
    for x in (0, 128, 256):
        bar(x, 0, x, 128, 20)
    for x in (0, 256):
        bar(x, 128, x, 256, 20)
    for grow, color in ((12, INK), (9, (232, 60, 44, 255)), (2, INK), (0, (255, 214, 92, 255))):
        d.rounded_rectangle(((62 - grow) * s, (150 - grow) * s, (194 + grow) * s, (252 + grow) * s), 40 * s, fill=color)
    ellipse(d, 128, 214, 52, 36, (255, 240, 160, 255))
    d.rectangle((125 * s, 150 * s, 131 * s, 252 * s), fill=INK)
    d.rectangle((62 * s, 198 * s, 194 * s, 204 * s), fill=INK)
    bar(0, 256, 256, 256, 20)
    img = shrink(img)
    return shade(img, 0.95 + noise(256, 256, 10, 10, 71) * 0.08)


def thatch():
    """Straw in thick round tufts, one row over the other."""
    w, s = 128, SCALE
    img, d = canvas(w, w, (150, 92, 30, 255))
    rng = np.random.default_rng(81)
    for row in range(5, -1, -1):
        y = row * 32 - 32
        for k in range(-1, 5):
            x = k * 32 + 16 * (row % 2)
            tone = 0.94 + 0.12 * np.random.default_rng((row % 4) * 8 + k % 4).random()
            for inset, base in ((0, (128, 74, 24)), (2, (236, 176, 70)), (5, (250, 200, 96))):
                c = tuple(int(min(255, v * tone)) for v in base) + (255,)
                d.rounded_rectangle(((x + inset * 0.7) * s, (y - 20) * s, (x + 32 - inset * 0.9) * s, (y + 40 - inset * 1.4) * s), 13 * s, fill=c)
            for _ in range(5):
                sx = x + 6 + rng.random() * 20
                d.line((sx * s, (y + 8) * s, (sx + rng.random() * 3 - 1.5) * s, (y + 24 + rng.random() * 9) * s), fill=(206, 140, 48, 255), width=int(1.3 * s))
    return shrink(img)


def beer():
    """Beer with bubbles and bright streaks."""
    w, h = 128, 128
    y = 0.4 - 0.2 * np.cos(np.linspace(0, 2 * math.pi, h, dtype=np.float32))[:, None]  # ends as it starts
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
    s = SCALE
    wood = planks(128, 128, 5, [(240, 164, 80), (226, 146, 62)], 101)
    ellipse(d, 64, 64, 63, 63, INK)
    ellipse(d, 64, 64, 60, 60, (246, 190, 62, 255))
    ellipse(d, 64, 64, 52, 52, INK)
    mask = Image.new("L", img.size)
    ImageDraw.Draw(mask).ellipse((14 * s, 14 * s, 114 * s, 114 * s), fill=255)
    img.paste(wood.resize(img.size, Image.BICUBIC), (0, 0), mask)
    mug(ImageDraw.Draw(img), 62, 68, 72)
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = INK[:3]
    return Image.fromarray(out)


def bunting():
    """A string of round flags, see-through below."""
    img, d = canvas(256, 64)
    s = SCALE
    for i, (color, icon) in enumerate(((RED, None), (YELLOW, "star"), (GREEN, None), (BLUE, "star"))):
        x = i * 64
        for inset, fill in ((1, INK), (4, color)):
            d.rounded_rectangle(((x + inset) * s, -30 * s, (x + 64 - inset) * s, (61 - inset) * s), 30 * s, fill=fill)
        if icon:
            d.polygon(star_points(x + 32, 30, 15), fill=(255, 255, 255, 255) if color == BLUE else RED)
        else:
            for px, py, r in ((32, 28, 9), (14, 20, 5), (50, 20, 5), (32, 50, 4)):
                ellipse(d, x + px, py, r, r, (255, 255, 255, 255))
    d.rectangle((0, 0, 256 * s, 7 * s), fill=INK)
    d.rectangle((0, 0, 256 * s, 5 * s), fill=CREAM)
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = INK[:3]
    return Image.fromarray(out)


def awning():
    """Wide stripes that end in round flaps."""
    img, d = canvas(128, 64)
    s = SCALE
    for i, color in enumerate((RED, CREAM, RED, CREAM)):
        x = i * 32
        dark = tuple(int(v * 0.8) for v in color[:3]) + (255,)
        d.rounded_rectangle((x * s, -30 * s, (x + 32) * s, 63 * s), 16 * s, fill=INK)
        d.rounded_rectangle(((x + 1) * s, -30 * s, (x + 31) * s, 60 * s), 15 * s, fill=dark)
        d.rounded_rectangle(((x + 1) * s, -30 * s, (x + 31) * s, 55 * s), 15 * s, fill=color)
        d.rectangle((x * s, 0, (x + 32) * s, 36 * s), fill=color)
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = INK[:3]
    return Image.fromarray(out)


def foam_line():
    """The lines on the field: foam poured in a long strip, with bubbles and a thin edge of beer."""
    img, d = canvas(128, 32)
    rng = np.random.default_rng(17)
    puffs = [(x, 16 + side * 5.5 + rng.uniform(-1, 1), rng.uniform(5.2, 7.6)) for x in range(0, 128, 8) for side in (-1, 1)]
    for grow, color in ((1.6, (214, 132, 30, 255)), (0, (255, 252, 240, 255))):
        d.rectangle((0, (8 - grow) * SCALE, 128 * SCALE, (24 + grow) * SCALE), fill=color)
        for x, y, r in puffs:
            for turn in (-128, 0, 128):
                ellipse(d, x + turn, y, r + grow, r + grow, color)
    for x, y, r in puffs[::3]:
        ellipse(d, x, 16 + (y - 16) * 0.7, r * 0.34, r * 0.3, (250, 226, 170, 255))
        ellipse(d, x - 0.6, 15.4 + (y - 16) * 0.7, r * 0.2, r * 0.17, (255, 255, 255, 255))
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = (214, 132, 30)
    return Image.fromarray(out)


def stalls():
    """The food stands on the walkway behind the lower rows, open and lit."""
    img, d = canvas(256, 128, (96, 48, 26, 255))
    s = SCALE

    def rect(x0, y0, x1, y1, color, r=0):
        d.rounded_rectangle([v * s for v in (x0, y0, x1, y1)], r * s, fill=color)
    signs = (("BEER", RED), ("PRETZELS", BLUE), ("HOT DOGS", GREEN))
    for i, (name, color) in enumerate(signs):
        x = i * 256 / 3
        rect(x + 3, 22, x + 82, 128, INK, 3)
        rect(x + 6, 58, x + 79, 126, (255, 206, 104, 255), 2)
        ellipse(d, x + 42, 82, 26, 14, (255, 240, 176, 255))
        for k in range(3):  # shelves
            rect(x + 8, 84 + k * 14, x + 77, 87 + k * 14, (150, 78, 34, 255))
            for n in range(6):
                hue = (RED, YELLOW, (255, 250, 230, 255), GREEN, BLUE, (240, 140, 40, 255))[(n + k + i) % 6]
                rect(x + 11 + n * 11, 76 + k * 14, x + 18 + n * 11, 84 + k * 14, hue, 2)
        for n in range(6):  # the awning
            stripe = color if n % 2 == 0 else CREAM
            d.polygon([(v * s, w * s) for v, w in ((x + 8 + n * 11.5, 26), (x + 19.5 + n * 11.5, 26), (x + 16.5 + n * 13, 38), (x + 3.5 + n * 13, 38))], fill=stripe)
            ellipse(d, x + 10 + n * 13, 38, 6.5, 6, stripe)
        rect(x + 4, 42, x + 81, 68, INK, 5)
        rect(x + 6, 44, x + 79, 66, color, 4)
        lettering(img, x + 42.5, 55, name, 26 if len(name) < 5 else 13, (CREAM,), 0, 0, 1.6)
    return shrink(img)


def suites():
    """The windows of the press box."""
    img, d = canvas(128, 64, (150, 72, 28, 255))
    s = SCALE
    for x in (0, 64):
        d.rounded_rectangle([v * s for v in (x + 4, 7, x + 60, 57)], 5 * s, fill=INK)
        d.rounded_rectangle([v * s for v in (x + 6, 9, x + 58, 55)], 4 * s, fill=(255, 216, 128, 255))
        d.polygon([(v * s, w * s) for v, w in ((x + 8, 9), (x + 26, 9), (x + 10, 55), (x + 6, 55), (x + 6, 14))], fill=(255, 244, 200, 255))
        for k in (18, 44) if x == 0 else (30,):  # who talks about the game in there
            shade = (150, 92, 44, 255)
            ellipse(d, x + k, 42, 7, 9, shade)
            d.polygon([(v * s, w * s) for v, w in ((x + k - 6, 43), (x + k + 6, 43), (x + k + 10, 55), (x + k - 10, 55))], fill=shade)
            for side in (-1, 1):
                ellipse(d, x + k + side * 5, 30, 5, 2.6, shade)
    return shrink(img)


def dugout():
    """A bench in the shade, with bats, helmets and a keg to drink from."""
    img, d = canvas(256, 64, (70, 40, 26, 255))
    s = SCALE

    def rect(x0, y0, x1, y1, color, r=0):
        d.rounded_rectangle([v * s for v in (x0, y0, x1, y1)], r * s, fill=color)
    for x in range(0, 256, 16):
        rect(x, 0, x + 15, 64, (88, 50, 30, 255) if x % 32 else (78, 44, 27, 255))
    rect(0, 0, 256, 9, (40, 22, 16, 255))
    rect(0, 58, 256, 64, (120, 76, 44, 255))
    rect(20, 41, 176, 46, (224, 146, 62, 255), 1)
    rect(20, 46, 176, 48, INK)
    for x in (30, 98, 166):
        rect(x, 46, x + 5, 59, (150, 84, 36, 255))
    rect(24, 15, 150, 18, (190, 116, 50, 255))
    for i, x in enumerate(range(34, 148, 17)):  # helmets on hooks
        hue = (RED, BLUE, YELLOW, GREEN)[i % 4]
        ellipse(d, x, 24, 6, 5.4, hue, 1)
        rect(x, 25, x + 9, 27.5, hue, 1)
    for i in range(6):  # bats in a rack
        x = 186 + i * 5
        d.polygon([(v * s, w * s) for v, w in ((x - 1, 56), (x + 1, 56), (x + 2.2, 24), (x - 2.2, 24))], fill=(238, 180, 96, 255))
        ellipse(d, x, 24, 2.2, 2.4, (238, 180, 96, 255))
    rect(182, 44, 216, 47, (190, 116, 50, 255))
    rect(224, 28, 250, 58, INK, 5)
    rect(226, 30, 248, 57, (226, 140, 60, 255), 4)
    for y in (35, 50):
        rect(225, y, 249, y + 3, YELLOW)
    mug(d, 237, 45, 12)
    return shrink(img)


def ads():
    """The signs along the foul lines."""
    img, d = canvas(512, 64)
    s = SCALE
    boards = (("KOOPA TEA", (30, 140, 62), shell), ("WHACKA ALE", (44, 74, 190), None), ("LAKITU TOURS", (70, 166, 226), None), ("FIRE POP", (222, 62, 30), flower))
    for i, (name, color, picture) in enumerate(boards):
        x = i * 128
        d.rectangle([v * s for v in (x, 0, x + 128, 64)], fill=INK)
        d.rounded_rectangle([v * s for v in (x + 2, 6, x + 126, 60)], 5 * s, fill=(*color, 255))
        for k in range(-1, 5):
            light = tuple(min(255, int(v * 1.12) + 8) for v in color)
            d.polygon([(min(max(v, x + 3), x + 125) * s, w * s) for v, w in ((x + k * 32, 59), (x + k * 32 + 16, 59), (x + k * 32 + 40, 7), (x + k * 32 + 24, 7))], fill=(*light, 255))
        first, _, second = name.partition(" ")
        lettering(img, x + 78, 21, first, 24 if len(first) < 6 else 20, (CREAM,), 3, 0.03, 2)
        lettering(img, x + 78, 45, second, 24 if len(second) < 5 else 19, (YELLOW,), 3, 0.03, 2)
        if picture:
            picture(d, x + 25, 33, 32)
        elif i == 1:
            mug(d, x + 26, 36, 38, (90, 140, 236, 255))
        else:  # a cloud
            for px, py, r in ((-10, 4, 9), (0, -2, 12), (11, 4, 9), (0, 8, 9)):
                ellipse(d, x + 25 + px, 32 + py, r + 1.5, r + 1.5, INK)
            for px, py, r in ((-10, 4, 9), (0, -2, 12), (11, 4, 9), (0, 8, 9)):
                ellipse(d, x + 25 + px, 32 + py, r, r, (255, 255, 255, 255))
        d.rectangle([v * s for v in (x, 0, x + 128, 4)], fill=(246, 190, 62, 255))
    return shrink(img)


def flag():
    """A pennant with a mug."""
    img, d = canvas(64, 32, (*RED[:3], 255))
    s = SCALE
    d.rectangle([v * s for v in (0, 0, 64, 5)], fill=YELLOW)
    d.rectangle([v * s for v in (0, 27, 64, 32)], fill=YELLOW)
    mug(d, 31, 18, 21)
    return shrink(img)


def lamps():
    img, d = canvas(32, 32, (70, 76, 90, 255))
    for x in (8, 24):
        for y in (8, 24):
            ellipse(d, x, y, 6.2, 6.2, (255, 238, 170, 255), 1.4)
            ellipse(d, x, y, 4, 4, (255, 255, 246, 255))
    return shrink(img)


def spots(color):
    """The cap of a mushroom, from its edge up to its middle."""
    img, d = canvas(128, 64, color)
    for x in (32, 96):
        ellipse(d, x, 40, 13, 13, (255, 255, 255, 255))
    ellipse(d, 64, 14, 11, 9, (255, 255, 255, 255))
    ellipse(d, 0, 14, 11, 9, (255, 255, 255, 255))
    ellipse(d, 128, 14, 11, 9, (255, 255, 255, 255))
    return shrink(img)


def hills():
    """Round islands with stripes, two of them awake. A little pale, since they are far away."""
    img, d = canvas(256, 64)
    s = SCALE
    line = (30, 92, 92, 255)
    for x, w, h, light, dark, eyes in ((62, 74, 40, (112, 204, 140), (82, 178, 122), False), (206, 78, 34, (112, 204, 140), (82, 178, 122), False),
                                       (134, 96, 57, (134, 218, 122), (98, 192, 104), True), (30, 58, 25, (150, 226, 118), (112, 202, 100), False),
                                       (184, 60, 27, (150, 226, 118), (112, 202, 100), True), (228, 48, 18, (134, 218, 122), (98, 192, 104), False),
                                       (88, 52, 20, (134, 218, 122), (98, 192, 104), False)):
        shape = Image.new("L", img.size)
        ImageDraw.Draw(shape).ellipse([(x - w / 2) * s, (64 - h) * s, (x + w / 2) * s, (64 + h) * s], fill=255)
        ellipse(d, x, 64, w / 2 + 1.2, h + 1.2, line)
        bumps = Image.new("RGBA", img.size, (*light, 255))
        stripes = ImageDraw.Draw(bumps)
        for k in (-0.8, -0.27, 0.27, 0.8):
            stripes.ellipse([(x + k * w / 2 - w * 0.075) * s, (64 - h * (1.02 - k * k * 0.5)) * s, (x + k * w / 2 + w * 0.075) * s, 80 * s], fill=(*dark, 255))
        img.paste(bumps, (0, 0), shape)
        if eyes:
            for side in (-1, 1):
                ellipse(d, x + side * w * 0.075, 64 - h * 0.6, w * 0.035, h * 0.13, (24, 44, 56, 255))
                ellipse(d, x + side * w * 0.075, 64 - h * 0.65, w * 0.013, h * 0.04, (255, 255, 255, 255))
    out = np.asarray(shrink(img)).copy()
    out[out[..., 3] < 8, :3] = line[:3]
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


def own_textures(icons=None):
    return {
        "barrel_wall": barrel_wall(), "foam": foam(), "foam_drip": foam_drip(), "monster": monster(),
        "scoreboard": scoreboard(), "beer_menu": beer_menu(icons), "coaster": coaster(), "bottle_cap": bottle_cap(), "floor": floor(), "lid": lid(), "sign": sign(),
        "timber": timber(), "thatch": thatch(), "beer": beer(), "glass": glass(), "keg_head": keg_head(),
        "bunting": bunting(), "brass": metal((226, 172, 62)), "steel": metal((176, 180, 190)),
        "red": paint((232, 40, 36)), "green": paint((38, 176, 62)), "blue": paint((34, 112, 226)), "yellow": paint((255, 204, 24)),
        "hills": hills(),
        "stalls": stalls(), "suites": suites(), "dugout": dugout(), "ads": ads(), "flag": flag(), "lamps": lamps(), "foam_line": foam_line(),
        "awning": awning(), "cap_red": spots(RED), "cap_green": spots(GREEN), "cap_blue": spots(BLUE), "cap_yellow": spots(YELLOW),
        "pipe": metal((52, 196, 70)), "bulb": bulb(), "grass_edge": grass_edge(),
        "sail_yellow": sail((248, 196, 56, 255)), "sail_orange": sail((240, 128, 44, 255)),
        "bench": planks(128, 128, 4, [(236, 160, 78), (222, 138, 58)], 121, vertical=False),
        "dark_wood": planks(128, 128, 4, [(166, 86, 38), (150, 74, 30)], 131),
    }
