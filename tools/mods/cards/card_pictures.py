#!/usr/bin/env python3
"""Makes the file with the pictures of the card packs.

    python tools/mods/cards/card_pictures.py ART_DIR OUTPUT [--preview DIR]

ART_DIR has one picture for every card, named as in CARDS. main/mods/card_box.c has the cards in the same order, and
main/mods/card_pictures.c has the sizes of the pictures and their order in the file. The art belongs to Nintendo:
never commit it or the result.

Needs numpy, scipy and Pillow.
"""

import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "stadiums"))

from stadium_file import encode_ci8, encode_cmpr  # noqa: E402

# What is behind a character that was cut out: the light in the middle and the color at the edges.
BACKGROUNDS = {
    "bowser": ("ffe2b0", "c8541c"), "petey": ("e8f7c0", "2f8a3c"), "birdo": ("ffe0ec", "d85a92"), "yoshi": ("d9f7ff", "3aa0c8"),
    "kingboo": ("cfd0ff", "2a2468"), "boo": ("e6edff", "4a62b4"), "hammer": ("e4f3c4", "4c7f34"),
    "fire": ("ffe9b0", "c8401c"), "boomerang": ("d8ecff", "2c6cb8"), "magiblue": ("d4e2ff", "2a3f9a"),
    "magired": ("ffd9cc", "a82424"), "magiyellow": ("fff5c4", "c8901c"), "magigreen": ("d6f8dc", "1f8048"),
    "mario": ("ffe3d2", "c83a2c"), "luigi": ("dff7d2", "35904a"), "waluigi": ("d9c8f4", "5a3a9a"),
    "wario": ("fff0b4", "c89a20"), "toadsworth": ("f2e2c8", "9a6a3c"), "rpianta": ("ffdcf0", "c0589c"),
    "gbones": ("e2efd0", "6f8f4c"), "noki": ("d6f6e2", "2d9a78"), "gpara": ("e8ffd0", "5ca83c"),
    "toadette": ("ffe0ee", "e0508c"), "daisy": ("fff0c0", "ef9a3c"), "jr": ("fff0c8", "d8782c"),
    "diddy": ("ffe4c8", "b05a28"), "dixie": ("ffe2f2", "cc6aa8"), "bpianta": ("d4f0ff", "3c8cc8"),
    "bnoki": ("d4e6ff", "3c6cc0"), "bbones": ("d4f8f8", "28889c"), "rbones": ("ffdcdc", "b84848"),
    "ypianta": ("fff6c0", "c8a024"), "monty": ("f2e2c8", "8a5a34"), "babyluigi": ("dcf8dc", "4ca45c"),
    "babymario": ("ffe0dc", "d85048"), "goomba": ("f2e2c8", "a87848"), "paragoomba": ("d8ecff", "5a94cc"),
    "rtoad": ("e0ecff", "6a88d0"), "gkoopa": ("fff2b8", "7cb850"), "rpara": ("ffe4d0", "c85038"),
    "peach": ("ffe6f0", "e88ab4"), "bshyguy": ("e8e8f0", "5c5c78"),
}  # fmt: skip

# Paintings that fill the card, and where their middle is: (x, y) from 0 to 1.
PAINTINGS = {
    "bowser1": (0.55, 0.0), "dk1": (0.45, 0.45), "dk2": (0.4, 0.75), "boo3": (0.5, 0.5), "kingboo1": (0.75, 0.3),
    "kingboo2": (0.5, 0.35), "kingboo4": (0.5, 0.2), "luigi1": (0.7, 0.4), "mario1": (0.45, 0.35),
}  # fmt: skip
PAINTING_BORDER = {"boo3": 0.09, "kingboo1": 0.0}  # how much of each side to leave out

# The tiers, their characters and how many cards of each
CARDS = [
    [("bowser", 2), ("dk", 2), ("petey", 2), ("birdo", 3), ("yoshi", 3), ("kingboo", 4), ("boo", 4), ("hammer", 3),
     ("fire", 3), ("boomerang", 3), ("magiblue", 3), ("magired", 3), ("magiyellow", 3), ("magigreen", 3)],
    [("mario", 3), ("luigi", 3), ("waluigi", 3), ("wario", 3), ("toadsworth", 3), ("rpianta", 3), ("gbones", 4),
     ("noki", 4), ("gpara", 4)],
    [("toadette", 1), ("daisy", 2), ("jr", 2), ("diddy", 2), ("dixie", 2), ("bpianta", 1), ("bnoki", 1),
     ("bbones", 1), ("rbones", 1), ("ypianta", 1)],
    [("monty", 3), ("babyluigi", 1), ("babymario", 1), ("goomba", 1), ("paragoomba", 1), ("rtoad", 1),
     ("gkoopa", 1), ("rpara", 1), ("peach", 2), ("bshyguy", 1)],
]  # fmt: skip

# The cards under the characters, in the order of card_pictures.h: wood, bronze, silver and gold for the rarities, then one for each
# of the better kinds. Each has the corners of its outline, the colors of its frame, of what is behind the character and of the panel.
PLAIN = [(24, 4), (276, 4), (296, 24), (296, 366), (270, 388), (150, 416), (30, 388), (4, 366), (4, 24)]
ANGULAR = [(4, 22), (92, 22), (108, 4), (192, 4), (208, 22), (296, 22), (296, 360), (262, 392), (150, 417), (38, 392), (4, 360)]
STARRED = [(4, 36), (62, 19), (122, 19), (150, 2), (178, 19), (238, 19), (296, 36), (296, 350), (276, 386), (196, 398), (150, 418), (104, 398), (24, 386), (4, 350)]
CROWNED = [(4, 44), (28, 38), (38, 13), (110, 17), (150, 2), (190, 17), (262, 13), (272, 38), (296, 44), (296, 354), (272, 366), (262, 394), (190, 401), (150, 418), (110, 401), (38, 394), (28, 366), (4, 354)]
BASES = [
    ("wood", PLAIN, ("c08a50", "54300f"), ("dcae74", "8e5c30"), ("4a3018", "1e1208")),
    ("bronze", PLAIN, ("ffbe88", "8a3208"), ("f08c48", "7a2c08"), ("6a280a", "260b02")),
    ("silver", PLAIN, ("ffffff", "76808e"), ("f2f6fa", "8892a0"), ("4c5562", "181c24")),
    ("rays", PLAIN, ("fff6b0", "c88a08"), ("ffe45c", "c07c04"), ("6e4a04", "2a1a02")),
    ("foil", PLAIN, ("ffffff", "8c96d8"), ("ffffff", "8090ff"), ("2a1c5c", "0c0826")),
    ("shards", ANGULAR, ("ffec90", "c08808"), ("3a3020", "050506"), ("1a160e", "040405")),
    ("stars", STARRED, ("ffffff", "a8b8d8"), ("2c6cff", "081c70"), ("0e2a94", "050f3c")),
    ("pearl", CROWNED, ("fffbe0", "d09c30"), ("ffffff", "d8c4f0"), ("40205c", "180a28")),
]  # fmt: skip

# Characters whose picture ends in a straight cut on the left and right. There they fade into the background.
CUT_SIDES = {"yoshi3"}

# The wrappers: the art on them and their colors
WRAPPERS = [
    ("mario2", "ff8a3c", "b8200c"), ("waluigi3", "9a6ae0", "35157a"), ("petey2", "6cc850", "0f5c2c"),
    ("birdo1", "ff9ac4", "b02468"), ("kingboo3", "5a78e8", "141a5c"), ("yoshi1", "4cd0e0", "0c5c84"),
]  # fmt: skip

# Those of the season: also the color of their lines
SEASON_WRAPPERS = [("yoshi1", "f6f3e8", "d9d2bc", "1d7a48"), ("daisy1", "f6f3e8", "d9d2bc", "a8242c"), ("diddy1", "f6f3e8", "d9d2bc", "23408c")]

# The sizes in the file. A card is 300x420 and a wrapper 300x460 when they are drawn, so their pixels aren't square.
CARD_SIZE = (184, 256)
FIGURE_SIZE = (184, 192)
FIGURE_BOX = (10, 6, 290, 270)  # where the character is on the card
PANEL_TOP = 264  # of the name and the numbers
WRAPPER_SIZE = (176, 256)
POSTER_SIZE = (640, 448)
GLOW_SIZE = 64
BALL_SIZE = 64
CARD = (300, 420)
WRAPPER = (300, 460)
FINER = 3  # everything is drawn this much larger first


def color(text, alpha=255):
    return tuple(int(text[i : i + 2], 16) for i in (0, 2, 4)) + (alpha,)


def mix(first, second, amount):
    """Two colors blended by a map of numbers from 0 to 1."""
    amount = np.clip(amount, 0, 1)[..., None]
    pixels = np.array(first, np.float32) * (1 - amount) + np.array(second, np.float32) * amount
    return Image.fromarray(np.uint8(np.round(pixels)), "RGBA")


def grid(size):
    y, x = np.mgrid[0 : size[1], 0 : size[0]].astype(np.float32)
    return x / size[0], y / size[1]


def rounded(size, box, radius):
    mask = Image.new("L", size, 0)
    ImageDraw.Draw(mask).rounded_rectangle(box, radius, fill=255)
    return mask


def cut_out(image):
    """Takes away a white background: the white that touches the edges of the picture."""
    image = image.convert("RGBA")
    pixels = np.array(image)
    if pixels[..., 3].min() < 128:
        return image
    white = pixels[..., :3].min(-1) > 238
    parts, _ = ndimage.label(white)
    edges = np.concatenate([parts[0], parts[-1], parts[:, 0], parts[:, -1]])
    outside = np.isin(parts, np.unique(edges[edges != 0]))
    outside = ndimage.binary_dilation(outside, iterations=max(1, image.width // 400))
    pixels[..., 3] = np.uint8(255 * ndimage.gaussian_filter((~outside).astype(np.float32), 0.7))
    return Image.fromarray(pixels, "RGBA")


def load(art, name):
    image = Image.open(art / f"{name}.img")
    image.seek(0)
    if name in PAINTINGS:
        image = image.convert("RGB").convert("RGBA")
        border = PAINTING_BORDER.get(name, 0.0)
        w, h = image.size
        return image.crop((int(w * border), int(h * border), int(w * (1 - border)), int(h * (1 - border))))
    image = cut_out(image)
    image = image.crop(image.getchannel("A").point(lambda a: 255 * (a > 24)).getbbox())
    if name in CUT_SIDES:
        x = grid(image.size)[0]
        fade = np.clip(np.minimum(x, 1 - x) / 0.14, 0, 1)
        image.putalpha(Image.fromarray(np.uint8(np.array(image.getchannel("A")) * fade)))
    return image


def scale(image, factor):
    """Pixel art keeps its square pixels."""
    size = (max(1, round(image.width * factor)), max(1, round(image.height * factor)))
    if factor > 3 and max(image.size) < 100:
        whole = int(factor) + 1
        image = image.resize((image.width * whole, image.height * whole), Image.NEAREST)
    return image.resize(size, Image.LANCZOS)


def group(name):
    return name if name in BACKGROUNDS else name.rstrip("0123456789")


def draw_art(name, image, size, center, room):
    """The art in a picture of `size`: a painting fills it, and a character stands in `room` around `center`."""
    if name in PAINTINGS:
        factor = max(size[0] / image.width, size[1] / image.height)
        image = scale(image, factor)
        x, y = PAINTINGS[name]
        left, top = round((image.width - size[0]) * x), round((image.height - size[1]) * y)
        return image.crop((left, top, left + size[0], top + size[1]))
    light, dark = (color(c) for c in BACKGROUNDS[group(name)])
    x, y = grid(size)
    distance = np.hypot((x - center[0]) * size[0], (y - center[1]) * size[1]) / (0.72 * max(size))
    canvas = mix(light, dark, distance)
    rings = Image.new("RGBA", size)
    draw = ImageDraw.Draw(rings)
    middle = (center[0] * size[0], center[1] * size[1])
    for radius in (0.3, 0.42, 0.55):
        r = radius * max(size)
        draw.ellipse((middle[0] - r, middle[1] - r, middle[0] + r, middle[1] + r), outline=(255, 255, 255, 40), width=max(2, size[1] // 140))
    canvas.alpha_composite(rings)
    figure = scale(image, min(room[0] * size[0] / image.width, room[1] * size[1] / image.height))
    corner = (round(middle[0] - figure.width / 2), round(middle[1] - figure.height / 2))
    shadow = Image.new("RGBA", size)
    shadow.paste((10, 12, 30, 110), (corner[0] + size[1] // 60, corner[1] + size[1] // 40), figure.getchannel("A"))
    canvas.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(size[1] / 70)))
    layer = Image.new("RGBA", size)
    layer.paste(figure, corner)
    canvas.alpha_composite(layer)
    return canvas


def finish(image, size):
    return image.resize(size, Image.LANCZOS)


def get_inside(outline):
    """How far each pixel of a card is from its outline, in units. Below 0 is outside."""
    f = FINER
    shape = Image.new("L", (CARD[0] * f, CARD[1] * f), 0)
    ImageDraw.Draw(shape).polygon([(x * f, y * f) for x, y in outline], fill=255)
    shape = np.array(shape.filter(ImageFilter.GaussianBlur(3 * f))) > 127  # takes the corners off
    return np.where(shape, ndimage.distance_transform_edt(shape), -1) / f


def shade(image, points, fill):
    layer = Image.new("RGBA", image.size)
    ImageDraw.Draw(layer).polygon([(x * FINER, y * FINER) for x, y in points], fill=fill)
    image.alpha_composite(layer)


def draw_pattern(kind, image, random):
    """What is behind the character."""
    f = FINER
    size = image.size
    x, y = grid(size)
    across, down = x * CARD[0] - 168, y * CARD[1] - 140
    reach, angle = np.hypot(across, down), np.arctan2(down, across)
    if kind == "wood":
        plank = np.floor(x * CARD[0] / 60)
        shift = random.uniform(0, 400, 5)[plank.astype(int).clip(0, 4)]
        knot_x, knot_y = plank * 60 + 14 + shift % 32, 40 + shift % 190
        bend = 20 * np.exp(-(((y * CARD[1] - knot_y) / 26) ** 2)) * np.sign(x * CARD[0] - knot_x)
        lines = x * CARD[0] + bend + 5 * np.sin(y * 9 + shift) + 2 * np.sin(y * 31 + shift)
        grain = np.clip(0.5 + 0.5 * np.sin(lines * 1.15 + shift), 0, 1) ** 3
        image.alpha_composite(mix((62, 30, 8, 0), (62, 30, 8, 120), grain))
        tone = random.uniform(0, 1, 5)[plank.astype(int).clip(0, 4)]
        image.alpha_composite(mix((40, 18, 4, 0), (40, 18, 4, 90), tone))
        knot = np.hypot((x * CARD[0] - knot_x) / 7, (y * CARD[1] - knot_y) / 12)
        image.alpha_composite(mix((44, 20, 6, 190), (44, 20, 6, 0), (knot - 0.5) * 2))
        seam = x * CARD[0] % 60
        image.alpha_composite(mix((24, 10, 2, 230), (24, 10, 2, 0), seam / 2.2))
        image.alpha_composite(mix((255, 220, 170, 90), (255, 220, 170, 0), np.abs(seam - 3.4) / 1.4))
    elif kind in ("bronze", "silver"):
        # Brushed metal: fine lines, and light that is bright in some directions
        lines = ndimage.gaussian_filter1d(random.uniform(-1, 1, (size[1], size[0])), 40 * f, axis=1)
        lines = np.clip(lines / lines.std() * 0.25 + 0.5, 0, 1)
        image.alpha_composite(mix((0, 0, 0, 60), (255, 255, 255, 60), lines))
        for at, width, light in ((40, 46, 120), (118, 14, 90), (236, 70, 130), (352, 24, 90)):
            shine = 1 - np.abs(x * CARD[0] + 0.55 * y * CARD[1] - at) / width
            image.alpha_composite(mix((255, 255, 255, 0), (255, 255, 255, light), shine))
        for at, width in ((82, 36), (165, 30), (310, 30)):
            shadow = 1 - np.abs(x * CARD[0] + 0.55 * y * CARD[1] - at) / width
            image.alpha_composite(mix((20, 10, 10, 0), (20, 10, 10, 90), shadow))
    elif kind == "foil":
        # A hologram: every small triangle has the color of its own direction
        for row in range(11):
            for column in range(-1, 9):
                left, top = 40 * column + 20 * (row % 2), 40 * row - 16
                for points, side in (([(left, top), (left + 40, top), (left + 20, top + 40)], 0), ([(left + 40, top), (left + 60, top + 40), (left + 20, top + 40)], 1)):
                    hue = 0.0022 * (left + 1.2 * top) + 0.09 * side + random.uniform(-0.07, 0.07)
                    fill = [int(150 + 105 * np.cos(2 * np.pi * (hue + part))) for part in (0, 0.33, 0.67)]
                    shade(image, points, (*fill, int(random.integers(190, 256))))
        image.alpha_composite(mix((255, 255, 255, 130), (255, 255, 255, 0), reach / 150))
    elif kind == "rays":
        light = np.clip(4 * np.sin(14 * angle), 0, 1) * np.clip(1.1 - reach / 330, 0, 1)
        image.alpha_composite(mix((255, 250, 200, 0), (255, 250, 200, 130), light))
        dots = np.hypot(across % 12 - 6, down % 12 - 6) < 5 * np.clip((reach - 90) / 200, 0, 1)
        image.alpha_composite(mix((90, 30, 0, 0), (90, 30, 0, 80), dots.astype(np.float32)))
    elif kind == "shards":
        image.alpha_composite(mix((255, 178, 30, 235), (255, 120, 0, 0), reach / 170))
        for i in range(34):
            turn = 2 * np.pi * (i + random.uniform(-0.3, 0.3)) / 34
            near, far, width = random.uniform(66, 130), random.uniform(190, 330), random.uniform(0.02, 0.075)
            points = [(168 + r * np.cos(a), 140 + r * np.sin(a)) for r, a in ((near, turn), (far, turn - width), (far * 1.1, turn + width))]
            shade(image, points, [(255, 214, 84, 235), (255, 160, 20, 200), (22, 18, 10, 255), (120, 84, 16, 230)][i % 4])
    elif kind == "stars":
        for side in (-1, 1):
            for i, (fill, inner) in enumerate((((236, 34, 52, 255), 96), ((255, 255, 255, 255), 118), ((236, 34, 52, 255), 130))):
                outer = (118, 128, 146)[i]
                points = [(150 + side * inner, 0), (150 + side * outer, 0), (150 + side * (outer + 40), 420), (150 + side * (inner + 40), 420)]
                shade(image, points, fill)
        image.alpha_composite(mix((150, 200, 255, 210), (90, 150, 255, 0), reach / 150))
        for radius, alpha in ((150, 60), (112, 90), (76, 120)):
            shade(image, star((168, 146), radius, 0.45, 5), (255, 255, 255, alpha))
        for _ in range(36):
            at = random.uniform(20, 280), random.uniform(10, 262)
            shade(image, star(at, random.uniform(3, 8), 0.4, 5), (255, 255, 255, 220))
    elif kind == "pearl":
        hue = angle / (2 * np.pi) + reach / 260
        light = np.dstack([232 + 23 * np.cos(2 * np.pi * (2 * hue + part)) for part in (0, 0.33, 0.67)])
        pearl = np.dstack([light - 26 * np.clip(np.sin(3 * angle + reach / 30), 0, 1)[..., None] * (0.2, 0.9, 0.1), np.full_like(x, 255)])
        image.paste(Image.fromarray(np.uint8(np.clip(pearl, 0, 255)), "RGBA"))
        light = np.clip(5 * np.sin(12 * angle) - 2.6, 0, 1) * np.clip(1.2 - reach / 300, 0, 1)
        image.alpha_composite(mix((244, 196, 72, 0), (244, 196, 72, 215), light))
        for radius in (86, 124, 129, 168):
            ring = np.clip(1.6 - np.abs(reach - radius), 0, 1)
            image.alpha_composite(mix((206, 150, 40, 0), (206, 150, 40, 235), ring))
        image.alpha_composite(mix((255, 255, 255, 240), (255, 255, 255, 0), reach / 105))


def draw_base(number):
    """A card without its character and its numbers."""
    kind, outline, frame, behind, panel = BASES[number]
    f = FINER
    size = (CARD[0] * f, CARD[1] * f)
    inside = get_inside(outline)
    x, y = grid(size)
    random = np.random.default_rng(7 + number)  # the same shapes every time

    art = mix(color(behind[0]), color(behind[1]), np.hypot((x - 0.56) * 1.1, y - 0.3) * 1.5)
    draw_pattern(kind, art, random)
    art.alpha_composite(mix((0, 0, 0, 0), (0, 0, 0, 120), (0.24 - x) / 0.2 * np.clip((0.5 - y) / 0.2, 0, 1)))  # behind the big number
    lower = mix(color(panel[0]), color(panel[1]), (y * CARD[1] - PANEL_TOP) / 130)
    shine = np.clip(1 - np.abs(x - 0.35 + 0.5 * (y - 0.8)) / 0.16, 0, 1)
    lower.alpha_composite(mix((255, 255, 255, 0), (255, 255, 255, 34), shine))
    metal = mix(color(frame[0]), color(frame[1]), 0.5 + 0.5 * np.sin(5.4 * (x + 1.4 * y) - 1.2))
    if kind == "foil":
        light = [195 + 60 * np.cos(2 * np.pi * (1.3 * (x + 1.4 * y) + part)) for part in (0, 0.33, 0.67)]
        metal = Image.fromarray(np.uint8(np.dstack([*light, np.full_like(x, 255)])), "RGBA")

    card = Image.new("RGBA", size)

    def fill(image, mask):
        card.paste(image, (0, 0), Image.fromarray(np.uint8(255 * np.clip(mask, 0, 1))))

    height = y * CARD[1]
    fill(color("05060a"), (inside + 0.3) * f)
    fill(metal, (inside - 2.5) * f)
    fill(color("05060a"), (inside - 9.5) * f)
    fill(metal, (inside - 11.5) * f)
    window = np.clip((inside - 13.5) * f, 0, 1)
    fill(art, window * (height < PANEL_TOP))
    fill(lower, window * (height >= PANEL_TOP))
    fill(metal, window * (np.abs(height - PANEL_TOP) < 1.6))
    line = np.clip(1 - np.abs(x - 0.5) / 0.38, 0, 1) * (np.abs(height - 298) < 0.8)
    fill(metal, window * line)
    fill(metal, window * 0.7 * (np.abs(x * CARD[0] - 150) < 0.8) * (height > 306) * (height < 374))
    return finish(card, CARD_SIZE)


def draw_figure(name, image):
    """The character of a card, to go on any of the bases."""
    f = FINER
    left, top, right, bottom = FIGURE_BOX
    size = ((right - left) * f, (bottom - top) * f)
    layer = Image.new("RGBA", size)
    if name in PAINTINGS:
        window = np.min([get_inside(outline) for outline in (PLAIN, ANGULAR, STARRED, CROWNED)], axis=0)
        window = np.clip((window[top * f : bottom * f, left * f : right * f] - 13.5) * f, 0, 1)
        window *= np.mgrid[0 : size[1], 0 : size[0]][0] < (PANEL_TOP - 1.6 - top) * f
        factor = max(size[0] / image.width, size[1] / image.height)
        image = scale(image, factor)
        x, y = PAINTINGS[name]
        corner = round((image.width - size[0]) * x), round((image.height - size[1]) * y)
        art = image.crop((*corner, corner[0] + size[0], corner[1] + size[1]))
        across, down = grid(size)
        art.alpha_composite(mix((0, 0, 0, 0), (0, 0, 0, 190), (0.3 - across) / 0.2 * np.clip((0.62 - down) / 0.12, 0, 1)))
        layer.paste(art, (0, 0), Image.fromarray(np.uint8(255 * window)))
        return finish(layer, FIGURE_SIZE)
    room = (222 * f, 240 * f)
    figure = scale(image, min(room[0] / image.width, room[1] / image.height))
    middle = 176 if figure.width < 190 * f else 164
    corner = (round((middle - left) * f - figure.width / 2), round((258 - top) * f - figure.height - (room[1] - figure.height) * 0.4))
    shadow = Image.new("RGBA", size)
    shadow.paste((6, 8, 20, 150), (corner[0] + 5 * f, corner[1] + 4 * f), figure.getchannel("A"))
    layer.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(4 * f)))
    character = Image.new("RGBA", size)
    character.paste(figure, corner)
    layer.alpha_composite(character)
    return finish(layer, FIGURE_SIZE)


def draw_ball(radius):
    """The baseball that is on the wrappers and the back of the cards."""
    size = 2 * radius
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) / radius - 1
    ball = mix((255, 255, 255, 255), (199, 204, 216, 255), np.hypot(x + 0.3, y + 0.4) / 1.35)
    draw = ImageDraw.Draw(ball)
    for side in (-1, 1):
        middle = radius * (1 + side * 1.42)
        reach = 0.98 * radius
        draw.ellipse((middle - reach, radius - reach, middle + reach, radius + reach), outline=(210, 48, 44, 255), width=max(2, radius // 28))
        for i in range(-6, 7):
            angle = (np.pi if side > 0 else 0) + 0.125 * i
            across, down = np.cos(angle), np.sin(angle)
            points = [
                (middle + across * reach * k, radius + down * reach * k - lift * radius)
                for k, lift in ((0.91, 0.05), (1.0, 0.0), (1.09, 0.05))
            ]
            draw.line(points, fill=(210, 48, 44, 255), width=max(2, radius // 22))
    draw.ellipse((0, 0, size - 1, size - 1), outline=(20, 22, 30, 255), width=max(2, radius // 22))
    mask = Image.new("L", ball.size, 0)
    ImageDraw.Draw(mask).ellipse((0, 0, size - 1, size - 1), fill=255)
    ball.putalpha(mask)
    return ball


def star(middle, radius, depth, points):
    """The corners of a star. `depth` is how far its inner corners are out, from 0 to 1."""
    angles = np.pi * np.arange(2 * points) / points - np.pi / 2
    reach = np.where(np.arange(2 * points) % 2 == 0, radius, radius * depth)
    return [(middle[0] + a * np.cos(b), middle[1] + a * np.sin(b)) for a, b in zip(reach, angles)]


def add_lit(image, layer, radius, times):
    """Puts a layer on a picture with a glow around it."""
    glow = layer.convert("RGBa").filter(ImageFilter.GaussianBlur(radius)).convert("RGBA")
    for _ in range(times):
        image.alpha_composite(glow)
    image.alpha_composite(layer)


def draw_night_sky(size):
    """A sunset that fades into the night, with streaks of light that turn around the middle."""
    f = FINER
    x, y = grid(size)
    across, down = (x - 0.5) * size[0], (y - 0.5) * size[1]
    reach, angle = np.hypot(across, down), np.arctan2(down, across)
    height = np.abs(2 * y - 1)
    sky = np.dstack([np.interp(height, (0, 0.35, 0.85), stops) for stops in ((255, 92, 10), (96, 34, 10), (150, 150, 46))])
    streaks = np.clip(1.6 * np.sin(5 * angle + reach / (26 * f)) - 0.2, 0, 1) * np.clip(1.15 - reach / (215 * f), 0, 1)
    hue = angle / (2 * np.pi) + reach / (420 * f)
    light = np.dstack([0.5 + 0.5 * np.cos(2 * np.pi * (hue + part)) for part in (0, 0.33, 0.67)])
    sky = np.clip(sky + 150 * streaks[..., None] * light, 0, 255)
    return Image.fromarray(np.uint8(np.dstack([sky, np.full_like(x, 255)])), "RGBA")


def draw_back():
    """A baseball in front of a neon star in the night sky."""
    f = FINER
    size = (CARD[0] * f, CARD[1] * f)
    middle = (size[0] / 2, size[1] / 2)
    sky = draw_night_sky(size)

    stars = Image.new("RGBA", size)
    draw = ImageDraw.Draw(stars)
    random = np.random.default_rng(4)  # the same stars every time
    for _ in range(130):
        x, y = random.uniform(0, size[0]), random.uniform(0, size[1])
        radius = random.choice([0.7, 1, 1.6]) * f
        if abs(y - middle[1]) >= 110 * f:
            draw.ellipse((x - radius, y - radius, x + radius, y + radius), fill=(255, 255, 255, 235))
    for x, y, radius in ((60, 62, 16), (232, 96, 11), (240, 358, 16), (68, 324, 11)):
        draw.polygon(star((x * f, y * f), radius * f, 0.18, 4), fill="white")
    add_lit(sky, stars, 3 * f, 2)
    for radius, width, tube in ((132, 5, "ffe86e"), (116, 3, "6ef0ff")):
        neon = Image.new("RGBA", size)
        corners = star(middle, radius * f, 0.5, 5)
        ImageDraw.Draw(neon).line(corners + corners[:2], fill=color(tube), width=width * f, joint="curve")
        add_lit(sky, neon, 7 * f, 2)
    halo = Image.new("RGBA", size)
    ball = draw_ball(60 * f)
    ImageDraw.Draw(halo).ellipse([at + side * 66 * f for side in (-1, 1) for at in middle], fill="white")
    add_lit(sky, halo, 9 * f, 1)
    sky.alpha_composite(ball, ((size[0] - ball.width) // 2, (size[1] - ball.height) // 2))

    card = Image.new("RGBA", size)
    gold = mix(color("ffe9a0"), color("b8691a"), 0.5 + 0.5 * np.sin(5.2 * (grid(size)[0] + grid(size)[1] * size[1] / size[0])))
    layers = ((1, 16, color("a88a6c")), (4, 14, color("06070c")), (9, 10, gold), (12, 8, color("06070c")), (14, 7, sky))
    for inset, radius, fill in layers:
        card.paste(fill, (0, 0), rounded(size, (inset * f, inset * f, size[0] - inset * f, size[1] - inset * f), radius * f))
    return finish(card, CARD_SIZE)


def draw_grass(size):
    """The mowed field of the season's cards, with its diamond."""
    f = FINER
    x, y = grid(size)
    stripes = np.where(np.floor((x * CARD[0] + y * CARD[1]) / 34) % 2 == 0, 1.0, 0.0)
    field = mix(color("0d5a34"), color("17794a"), stripes)
    field.alpha_composite(mix((0, 0, 0, 0), (0, 0, 0, 150), np.clip(np.hypot(x - 0.5, y - 0.5) * 1.5 - 0.25, 0, 1)))
    lines = Image.new("RGBA", size)
    draw = ImageDraw.Draw(lines)
    middle = (size[0] / 2, size[1] / 2)
    for reach, width, line in ((118, 26, "b9713c"), (118, 3, "ffffff")):
        corners = [(middle[0] + a * reach * f, middle[1] + b * reach * f) for a, b in ((0, 1), (1, 0), (0, -1), (-1, 0))]
        draw.line(corners + corners[:2], fill=color(line), width=width * f, joint="curve")
    for a, b in ((0, 1), (1, 0), (0, -1), (-1, 0)):
        draw.polygon(star((middle[0] + a * 118 * f, middle[1] + b * 118 * f), 15 * f, 0.7071, 4), fill="white")
    field.alpha_composite(lines)
    return field


def draw_season_back():
    """The same ball as on the other back, but in the middle of a field."""
    f = FINER
    size = (CARD[0] * f, CARD[1] * f)
    field = draw_grass(size)
    ball = draw_ball(64 * f)
    field.alpha_composite(ball, ((size[0] - ball.width) // 2, (size[1] - ball.height) // 2))
    card = Image.new("RGBA", size)
    layers = ((1, 16, color("a88a6c")), (4, 14, color("06070c")), (9, 10, color("f4f0e2")), (13, 8, color("a8242c")), (17, 6, field))
    for inset, radius, fill in layers:
        card.paste(fill, (0, 0), rounded(size, (inset * f, inset * f, size[0] - inset * f, size[1] - inset * f), radius * f))
    return finish(card, CARD_SIZE)


def draw_season_foil(foil, color_of_lines):
    """Pinstripes and a base behind the character, instead of the rays and the ball."""
    f = FINER
    lines = Image.new("RGBA", foil.size)
    draw = ImageDraw.Draw(lines)
    for x in range(10, 300, 20):
        draw.rectangle((x * f, 0, (x + 2) * f, foil.size[1]), fill=color(color_of_lines, 120))
    middle = (150 * f, 215 * f)
    for radius, fill in ((136, color_of_lines), (128, "ffffff"), (116, "17794a")):
        draw.polygon(star(middle, radius * f, 0.7071, 4), fill=color(fill))
    foil.alpha_composite(lines)


def draw_wrapper(image, light, dark, season_lines=None):
    f = FINER
    size = (WRAPPER[0] * f, WRAPPER[1] * f)
    outline = [(4, 6)]
    for x in range(4, 296, 8):
        outline += [(x + 4, 0), (x + 8, 6)]
    outline += [(292, 40), (296, 70), (296, 390), (292, 420), (296, 454)]
    for x in range(296, 4, -8):
        outline += [(x - 4, 460), (x - 8, 454)]
    outline += [(8, 420), (4, 390), (4, 70), (8, 40)]
    shape = Image.new("L", size, 0)
    ImageDraw.Draw(shape).polygon([(x * f, y * f) for x, y in outline], fill=255)

    x, y = grid(size)
    foil = mix(color(light), color(dark), y)
    if season_lines is not None:
        draw_season_foil(foil, season_lines)
    else:
        rays = Image.new("RGBA", size)
        draw = ImageDraw.Draw(rays)
        middle = np.array([150, 215]) * f
        for i in range(24):
            angle = i * np.pi / 12
            ends = [middle + 420 * f * np.array([np.sin(a), -np.cos(a)]) for a in (angle - 0.052, angle + 0.052)]
            draw.polygon([tuple(middle), *(tuple(end) for end in ends)], fill=(255, 255, 255, 22))
        foil.alpha_composite(rays)
        ball = draw_ball(112 * f)
        foil.alpha_composite(ball, (38 * f, 110 * f))
    figure = scale(image, min(268 * f / image.width, 236 * f / image.height))
    foil.alpha_composite(figure, (150 * f - figure.width // 2, 222 * f - figure.height // 2))
    top = Image.new("RGBA", size)
    draw = ImageDraw.Draw(top)
    draw.rectangle((0, 346 * f, size[0], 404 * f), fill=(4, 6, 12, 224))  # for the lettering
    for at in (344, 404):
        draw.rectangle((0, at * f, size[0], at * f + int(2.5 * f)), fill=color("f0c070"))
    for first, last in ((0, 44), (418, 460)):  # the crimped ends
        draw.rectangle((0, first * f, size[0], last * f), fill=(255, 255, 255, 46))
        for at in range(first + 3, last, 6):
            draw.rectangle((0, at * f, size[0], (at + 2) * f), fill=(0, 0, 0, 56))
            draw.rectangle((0, (at + 2) * f, size[0], (at + 3) * f), fill=(255, 255, 255, 70))
    foil.alpha_composite(top)
    along = (x + 0.4 * y) / 1.4
    shine = np.maximum(80 * np.clip(1 - np.abs(along - 0.25) / 0.08, 0, 1), 40 * np.clip(1 - np.abs(along - 0.8) / 0.06, 0, 1))
    foil.alpha_composite(mix((255, 255, 255, 0), (255, 255, 255, 255), shine / 255))
    edge = np.maximum(np.clip(1 - x / 0.08, 0, 1) * 0.33, np.clip((x - 0.92) / 0.08, 0, 1) * 0.4)
    foil.alpha_composite(mix((0, 0, 0, 0), (0, 0, 0, 255), edge))
    foil.putalpha(shape)
    return finish(foil, WRAPPER_SIZE)


def encode_glow():
    """A soft round light: white, and clear at the edges. In IA8."""
    y, x = (np.mgrid[0:GLOW_SIZE, 0:GLOW_SIZE] + 0.5) / (GLOW_SIZE / 2) - 1
    light = np.clip(1 - np.hypot(x, y), 0, 1) ** 1.7
    pixels = np.stack([np.uint8(np.round(255 * light)), np.full(light.shape, 255, np.uint8)], -1)
    return pixels.reshape(GLOW_SIZE // 4, 4, GLOW_SIZE // 4, 4, 2).transpose(0, 2, 1, 3, 4).tobytes()


def encode(image):
    """The pixels and then the 256 colors, in RGB5A3."""
    pixels, palette = encode_ci8(image)[:2]
    return pixels + palette.ljust(512, b"\0")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("art", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--preview", type=Path, help="saves the pictures there as PNG files too")
    args = parser.parse_args()
    cards, posters = bytearray(), bytearray()

    def keep(name, image):
        if args.preview is not None:
            args.preview.mkdir(parents=True, exist_ok=True)
            image.save(args.preview / f"{name}.png")
        return image

    common = encode(keep("back", draw_back())) + encode(keep("ball", finish(draw_ball(BALL_SIZE * 2), (BALL_SIZE, BALL_SIZE)))) + encode_glow()
    common += b"".join(encode(keep(f"base{i}", draw_base(i))) for i in range(len(BASES)))
    wrappers = b"".join(
        encode(keep(f"wrapper{i}", draw_wrapper(load(args.art, name), light, dark))) for i, (name, light, dark) in enumerate(WRAPPERS)
    )
    for tier, characters in enumerate(CARDS):
        for character, count in characters:
            for copy in range(count):
                name = character if count == 1 else f"{character}{copy + 1}"
                image = load(args.art, name)
                cards += encode(keep(name, draw_figure(name, image)))
                if tier == 0:
                    poster = draw_art(name, image, (POSTER_SIZE[0] * 2, POSTER_SIZE[1] * 2), (0.5, 0.41), (0.9, 0.76))
                    posters += encode_cmpr(keep(f"poster_{name}", finish(poster, POSTER_SIZE)))
    season = encode(keep("season_back", draw_season_back()))
    for i, (name, light, dark, lines) in enumerate(SEASON_WRAPPERS):
        season += encode(keep(f"season_wrapper{i}", draw_wrapper(load(args.art, name), light, dark, lines)))
    args.output.write_bytes(common + wrappers + cards + posters + season)
    print(f"{args.output}: {len(common)} + {len(wrappers)} + {len(cards)} + {len(posters)} + {len(season)} bytes")


if __name__ == "__main__":
    main()
