#!/usr/bin/env python3
"""Puts the pictures of a new park in the file with the game's menu pictures, for Stadium Select.

    python tools/mods/stadiums/menu_pictures.py GLYPHS PANORAMA VIEW THUMBNAIL OUTPUT

They take the place of the pictures for a locked stadium, as the mods unlock everything. GLYPHS and PANORAMA are the two
unpacked picture files that build_menu_font.py uses too. VIEW and THUMBNAIL are pictures of the park. The result holds
game art: never commit it.

Needs numpy, scipy and Pillow.
"""

import argparse
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from build_menu_font import ABOVE, CAPITAL_HEIGHT, CHARACTERS, GAP, MARGIN, Pictures, build_letters, encode  # noqa: E402
from stadium_file import CMPR, encode_cmpr  # noqa: E402

NAME = "Pianta Pinthouse"
DESCRIPTION = ["A beachside beer hall with", "a giant spinning coaster."]

THUMBNAIL, TITLE, TEXT, VIEW, VIEW_NAME = 116, 117, 118, 119, 121  # the locked ones
SPACE = 6  # in the menu font
STRETCH = 1.12  # the stadiums' names and descriptions are in wider and bolder letters than the menu font

# The name on the view is in another font. Each picture with one, its letters, and the brightness that separates them.
VIEW_NAMES = {4: ("PeachGarden", 120), 2: ("WarioPalace", 120), 1: ("BowserCastle", 210), 5: ("DonkeyKongJungle", 180)}


def record(data, index):
    return struct.unpack_from(">I", data)[0] + 0x20 * index


def size(data, index):
    height, width = struct.unpack_from(">HH", data, record(data, index) + 0xC)
    return width, height


def replace(data, index, pixels):
    start = struct.unpack_from(">I", data)[0] + struct.unpack_from(">I", data, record(data, index) + 4)[0]
    data[start : start + len(pixels)] = pixels


def put_picture(data, index, picture, frame=None):
    """In a format with better colors that takes as much room."""
    width, height = size(data, index)
    pixels = np.asarray(picture.convert("RGB").resize((width, height), Image.LANCZOS)).copy()
    if frame is not None:
        for edge in (np.s_[0], np.s_[-1], np.s_[:, 0], np.s_[:, -1]):
            pixels[edge] = frame
    pixels = np.pad(pixels, ((0, -height % 8), (0, -width % 8), (0, 0)), mode="edge")
    replace(data, index, encode_cmpr(Image.fromarray(pixels)))
    data[record(data, index) + 0x1B] = CMPR
    struct.pack_into(">H", data, record(data, index) + 0x1C, 0)


def put_brightness(data, index, light, alpha):
    """In the 16 colors that the picture already has, which are shades of gray with their own alpha."""
    width, height = size(data, index)
    at = record(data, index)
    palette, entries = struct.unpack_from(">I", data, at + 8)[0], struct.unpack_from(">H", data, at + 0x1C)[0]
    colors = np.frombuffer(bytes(data), ">u2", entries, struct.unpack_from(">I", data)[0] + palette).astype(float)
    colors = np.stack([colors // 256, colors % 256], -1)  # alpha and light
    wanted = np.stack([alpha, light], -1)[:, :, None]
    weight = np.stack([np.ones_like(alpha), alpha / 255], -1)[:, :, None]
    nearest = (((wanted - colors) * weight) ** 2).sum(-1).argmin(-1).astype(np.uint8)
    nearest = np.pad(nearest, ((0, -height % 8), (0, -width % 8)), constant_values=int(colors.sum(-1).argmin()))
    tiles = nearest.reshape(nearest.shape[0] // 8, 8, -1, 8).swapaxes(1, 2).reshape(-1)
    replace(data, index, (tiles[0::2] << 4 | tiles[1::2]).tobytes())


def write_line(letters, text, capital_height):
    """The menu font's letters and their outline, as light and alpha."""
    widths = [SPACE if c == " " else letters[CHARACTERS.index(c)].shape[1] - 2 * MARGIN + GAP - 2 for c in text]
    height = letters[0].shape[0]
    sheet = np.zeros((height, sum(widths) + 2 * MARGIN + 2))
    x = 0
    for c, width in zip(text, widths):
        if c != " ":
            letter = letters[CHARACTERS.index(c)]
            if c != "A":  # it comes from bolder words
                letter = np.maximum(letter, np.pad(letter, ((0, 0), (1, 0)))[:, :-1])
            sheet[:, x : x + letter.shape[1]] = np.maximum(sheet[:, x : x + letter.shape[1]], letter)
        x += width
    shades = encode(sheet).astype(float)
    alpha, light = np.minimum(shades, 5) * 51, np.maximum(shades - 5, 0) * 25.5
    scale = capital_height / CAPITAL_HEIGHT
    to = (round(sheet.shape[1] * scale * STRETCH), round(height * scale))
    # Scaled with the alpha, so that the edges stay clean.
    ink = np.asarray(Image.fromarray((light * alpha / 255).astype(np.float32)).resize(to, Image.LANCZOS))
    alpha = np.asarray(Image.fromarray(alpha.astype(np.float32)).resize(to, Image.LANCZOS)).clip(0, 255)
    return (ink * 255 / np.maximum(alpha, 1)).clip(0, 255), alpha, round(ABOVE * scale)


def put_lines(data, index, letters, lines, capital_height, tops):
    width, height = size(data, index)
    light, alpha = np.zeros((height, width)), np.zeros((height, width))
    for text, top in zip(lines, tops):
        line, cover, above = write_line(letters, text, capital_height)
        assert line.shape[1] <= width, f"{text} is {line.shape[1]} pixels wide, not {width}"
        x, y = (width - line.shape[1]) // 2, top - above
        rows = min(height - y, line.shape[0])
        more = cover[:rows] > alpha[y : y + rows, x : x + line.shape[1]]
        light[y : y + rows, x : x + line.shape[1]][more] = line[:rows][more]
        alpha[y : y + rows, x : x + line.shape[1]][more] = cover[:rows][more]
    put_brightness(data, index, light, alpha)


def cut_view_letters(pictures):
    letters = {}
    for index, (text, threshold) in VIEW_NAMES.items():
        picture = pictures.get(index) * 255
        inside = np.diff(np.r_[0, (picture.max(0) > threshold).astype(int), 0])
        starts, ends = np.flatnonzero(inside == 1), np.flatnonzero(inside == -1)
        assert len(starts) == len(text), f"{text} fell into {len(starts)} parts"
        for c, start, end in zip(text, starts, ends):
            letters.setdefault(c, picture[:, max(start - 1, 0) : end + 1])
    return letters


def put_view_name(data, index, pictures, text):
    """On the right, as the others are. The letters overlap by the soft pixel on both of their sides."""
    width, height = size(data, index)
    letters = cut_view_letters(pictures)
    alpha = np.zeros((height, width))
    x = width
    for c in reversed(text):
        if c == " ":
            x -= 4
            continue
        letter = letters[c]
        x -= letter.shape[1] - 1
        end = min(x + letter.shape[1], width)
        alpha[:, x:end] = np.maximum(alpha[:, x:end], letter[:, : end - x])
    put_brightness(data, index, np.full_like(alpha, 255), alpha)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("glyphs", "panorama", "view", "thumbnail", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()

    pictures = Pictures(args.panorama)
    letters = build_letters(Pictures(args.glyphs), pictures, False)
    data = bytearray(pictures.data)
    put_picture(data, VIEW, Image.open(args.view))
    put_picture(data, THUMBNAIL, Image.open(args.thumbnail), frame=(150, 150, 150))
    put_lines(data, TITLE, letters, [NAME], 13, [5])
    put_lines(data, TEXT, letters, DESCRIPTION, 10, [10, 30])
    put_view_name(data, VIEW_NAME, pictures, NAME)
    args.output.write_bytes(data)
    print(f"{args.output}: {len(data)} bytes")


if __name__ == "__main__":
    main()
