#!/usr/bin/env python3
"""Makes the file with the pictures of the card packs.

    python tools/mods/cards/card_pictures.py ART_DIR OUTPUT [--preview DIR]

ART_DIR has one picture for every card, named as in CARDS. main/mods/card_box.c has the cards in the same order, and
menus/mods_menu/card_pictures.c has the sizes of the pictures and their order in the file. The art belongs to Nintendo:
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
    "petey": ("e8f7c0", "2f8a3c"), "birdo": ("ffe0ec", "d85a92"), "yoshi": ("d9f7ff", "3aa0c8"),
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
    "bowser": (0.55, 0.0), "dk1": (0.45, 0.45), "dk2": (0.4, 0.75), "boo3": (0.5, 0.5), "kingboo1": (0.75, 0.3),
    "kingboo2": (0.5, 0.35), "kingboo4": (0.5, 0.2), "luigi1": (0.7, 0.4), "mario1": (0.45, 0.35),
}  # fmt: skip
PAINTING_BORDER = {"boo3": 0.09, "kingboo1": 0.0}  # how much of each side to leave out

# The tiers, their characters and how many cards of each
CARDS = [
    [("bowser", 1), ("dk", 2), ("petey", 2), ("birdo", 3), ("yoshi", 3), ("kingboo", 4), ("boo", 4), ("hammer", 3),
     ("fire", 3), ("boomerang", 3), ("magiblue", 3), ("magired", 3), ("magiyellow", 3), ("magigreen", 3)],
    [("mario", 3), ("luigi", 3), ("waluigi", 3), ("wario", 3), ("toadsworth", 3), ("rpianta", 3), ("gbones", 4),
     ("noki", 4), ("gpara", 4)],
    [("toadette", 1), ("daisy", 1), ("jr", 1), ("diddy", 1), ("dixie", 1), ("bpianta", 1), ("bnoki", 1),
     ("bbones", 1), ("rbones", 1), ("ypianta", 1)],
    [("monty", 1), ("babyluigi", 1), ("babymario", 1), ("goomba", 1), ("paragoomba", 1), ("rtoad", 1),
     ("gkoopa", 1), ("rpara", 1), ("peach", 1), ("bshyguy", 1)],
]  # fmt: skip
FRAMES = [("ffb545", "c4560c"), ("3fbf83", "0f6a48"), ("4f9bd8", "1b4f8a"), ("9aa4b6", "4c5668")]
BOWSER_FRAME = ("fff2b8", "e08a10")

# Characters whose picture ends in a straight cut on the left and right. There they fade into the background.
CUT_SIDES = {"yoshi3"}

# The wrappers: the art on them and their colors
WRAPPERS = [
    ("mario2", "ff8a3c", "b8200c"), ("waluigi3", "9a6ae0", "35157a"), ("petey2", "6cc850", "0f5c2c"),
    ("birdo1", "ff9ac4", "b02468"), ("kingboo3", "5a78e8", "141a5c"), ("yoshi1", "4cd0e0", "0c5c84"),
]  # fmt: skip

# The sizes in the file. A card is 300x420 and a wrapper 300x460 when they are drawn, so their pixels aren't square.
CARD_SIZE = (184, 256)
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


def draw_frame(frame):
    f = FINER
    size = (CARD[0] * f, CARD[1] * f)
    card = Image.new("RGBA", size)
    card.paste(color("a88a6c"), (0, 0), rounded(size, (f, f, size[0] - f, size[1] - f), 16 * f))
    card.paste(color("06070c"), (0, 0), rounded(size, (4 * f, 4 * f, size[0] - 4 * f, size[1] - 4 * f), 14 * f))
    x, y = grid(size)
    shine = mix(color(frame[0]), color(frame[1]), 1 - np.abs(x + y - 1))
    card.paste(shine, (0, 0), rounded(size, (10 * f, 10 * f, size[0] - 10 * f, size[1] - 10 * f), 9 * f))
    return card


def draw_card(name, image, frame):
    f = FINER
    card = draw_frame(frame)
    inside = (15 * f, 15 * f, card.width - 15 * f, card.height - 15 * f)
    size = (inside[2] - inside[0], inside[3] - inside[1])
    window = draw_art(name, image, size, (0.5, 0.43), (0.94, 0.72))
    layer = Image.new("RGBA", card.size)
    layer.paste(window, inside[:2])
    card.paste(layer, (0, 0), rounded(card.size, inside, 6 * f))
    return finish(card, CARD_SIZE)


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


def draw_back():
    f = FINER
    size = (CARD[0] * f, CARD[1] * f)
    card = Image.new("RGBA", size)
    card.paste(color("a88a6c"), (0, 0), rounded(size, (f, f, size[0] - f, size[1] - f), 16 * f))
    card.paste(color("06070c"), (0, 0), rounded(size, (4 * f, 4 * f, size[0] - 4 * f, size[1] - 4 * f), 14 * f))
    field = mix(color("2a78b8"), color("0b3568"), grid(size)[1])
    lines = Image.new("RGBA", size)
    draw = ImageDraw.Draw(lines)
    for at in range(0, size[1], 12 * f):
        draw.line((0, at, size[0], at), fill=(255, 255, 255, 20), width=f)
        draw.line((at, 0, at, size[1]), fill=(255, 255, 255, 20), width=f)
    field.alpha_composite(lines)
    card.paste(field, (0, 0), rounded(size, (12 * f, 12 * f, size[0] - 12 * f, size[1] - 12 * f), 8 * f))
    ball = draw_ball(92 * f)
    card.alpha_composite(ball, ((size[0] - ball.width) // 2, (size[1] - ball.height) // 2))
    return finish(card, CARD_SIZE)


def draw_wrapper(image, light, dark):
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
    wrappers = b"".join(
        encode(keep(f"wrapper{i}", draw_wrapper(load(args.art, name), light, dark))) for i, (name, light, dark) in enumerate(WRAPPERS)
    )
    for tier, characters in enumerate(CARDS):
        for character, count in characters:
            for copy in range(count):
                name = character if count == 1 else f"{character}{copy + 1}"
                image = load(args.art, name)
                cards += encode(keep(name, draw_card(name, image, BOWSER_FRAME if name == "bowser" else FRAMES[tier])))
                if tier == 0:
                    poster = draw_art(name, image, (POSTER_SIZE[0] * 2, POSTER_SIZE[1] * 2), (0.5, 0.41), (0.9, 0.76))
                    posters += encode_cmpr(keep(f"poster_{name}", finish(poster, POSTER_SIZE)))
    args.output.write_bytes(common + wrappers + cards + posters)
    print(f"{args.output}: {len(common)} + {len(wrappers)} + {len(cards)} + {len(posters)} bytes")


if __name__ == "__main__":
    main()
