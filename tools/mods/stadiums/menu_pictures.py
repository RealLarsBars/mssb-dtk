#!/usr/bin/env python3
"""Puts the pictures of the new parks in the file with the game's menu pictures, for Stadium Select.

    python tools/mods/stadiums/menu_pictures.py GLYPHS PANORAMA OUTPUT PINTHOUSE_VIEW PINTHOUSE_THUMBNAIL TOOLSHED_VIEW TOOLSHED_THUMBNAIL MANSION_VIEW MANSION_THUMBNAIL BALLYARD_VIEW BALLYARD_THUMBNAIL BONEYARD_VIEW BONEYARD_THUMBNAIL

The Pinthouse takes the place of the pictures for a locked stadium, as the mods unlock everything. The Toolshed takes that of
two of the three views of Bowser's Castle, Luigi's Mansion that of two of Peach Garden, Toadsworth's Ballyard that of two of
Wario Palace, and the Dry Bones Boneyard that of two of DK Jungle, so the file and its memory don't grow. stadium_select_ui.c knows which texture is which. GLYPHS and PANORAMA are the two unpacked picture files that build_menu_font.py uses too. The others are pictures
of the parks. PANORAMA is the game's own file, not an earlier result. The result holds game art: never commit it.

Needs numpy, scipy and Pillow.
"""

import argparse
import struct
import sys
from pathlib import Path
from typing import NamedTuple

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from build_menu_font import ABOVE, CAPITAL_HEIGHT, CHARACTERS, GAP, MARGIN, Pictures, build_letters, encode  # noqa: E402
from stadium_file import CMPR, encode_cmpr  # noqa: E402

SPACE = 6  # in the menu font
STRETCH = 1.12  # the stadiums' names and descriptions are in wider and bolder letters than the menu font


class Park(NamedTuple):
    name: str
    description: list[str]
    thumbnail: int  # and the others: the textures
    title: int
    text: int
    view: int
    view_name: int
    title_height: int = 13  # of its capitals
    title_stretch: float = STRETCH


LOCKED = (116, 117, 118, 119, 121)
CASTLE_VIEWS = (32, 33)  # the second and the third
GARDEN_VIEWS = (36, 41)
PALACE_VIEWS = (34, 39)
JUNGLE_VIEWS = (37, 42)
COUNT = 122  # of the game's own textures; the ones after them are new
PINTHOUSE = Park("Pianta Pinthouse", ["A beachside beer hall with", "two spinning coasters."], *LOCKED)
TOOLSHED = Park("Hammer Bros. Toolshed", ["Furnaces, tape measures", "and crooked plywood walls."], 33, 122, 123, 32, 124, 12, 0.92)
MANSION = Park("Luigi's Mansion", ["Haunted furniture floats", "over the outfield."], 41, 125, 126, 36, 127)
BALLYARD = Park("Toadsworth's Ballyard", ["Old ivy stops a ball cold.", "Mind the old car out there."], 39, 128, 129, 34, 130, 12, 0.92)
BONEYARD = Park("Dry Bones Boneyard", ["The tar pit in left field", "spits during plays."], 42, 131, 132, 37, 133, 12, 0.92)

# The name on the view is in another font. Each picture with one, its letters, and the brightness that separates them.
VIEW_NAMES = {4: ("PeachGarden", 120), 2: ("WarioPalace", 120), 1: ("BowserCastle", 210), 5: ("DonkeyKongJungle", 180)}
VIEW_NAME_TOP, VIEW_NAME_BOTTOM = 3, 19  # the rows of its capitals


def record(data, index):
    return struct.unpack_from(">I", data)[0] + 0x20 * index


def size(data, index):
    height, width = struct.unpack_from(">HH", data, record(data, index) + 0xC)
    return width, height


def replace(data, index, pixels):
    start = struct.unpack_from(">I", data)[0] + struct.unpack_from(">I", data, record(data, index) + 4)[0]
    data[start : start + len(pixels)] = pixels


def add_textures(data, last):
    """Makes room for the small pictures of a park where the last view of a stadium was."""
    start = struct.unpack_from(">I", data)[0]
    table = start + 4  # of records of 0x20
    count = struct.unpack_from(">H", data, start)[0]
    space = struct.unpack_from(">I", data, table + 0x20 * last)[0]
    width, height = size(data, last)
    end = space + (width + 7) // 8 * ((height + 7) // 8) * 32
    new = [bytearray(data[table + 0x20 * index :][:0x20]) for index in (LOCKED[0], LOCKED[1], LOCKED[2], LOCKED[4])]
    grown = 0x20 * (len(new) - 1)  # one of them has the record of the view
    data[table + 0x20 * count + grown : start + space + grown] = data[table + 0x20 * count : start + space]
    at = space + grown

    for index in range(count):
        record_at = table + 0x20 * index
        for field in (0, 4):  # the pixels and the colors
            (offset,) = struct.unpack_from(">I", data, record_at + field)
            if 0 < offset < space:
                struct.pack_into(">I", data, record_at + field, offset + grown)
    for index, row in zip((last, count, count + 1, count + 2), new):
        colors = struct.unpack_from(">I", row, 4)[0]
        struct.pack_into(">II", row, 0, at, colors + grown if 0 < colors < space else colors)
        data[table + 0x20 * index : table + 0x20 * index + 0x20] = row
        height, width = struct.unpack_from(">HH", row, 8)
        at += (width + 7) // 8 * ((height + 7) // 8) * 32
    assert at <= end
    struct.pack_into(">H", data, start, count + len(new) - 1)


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


def write_line(letters, text, capital_height, stretch=STRETCH):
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
    to = (round(sheet.shape[1] * scale * stretch), round(height * scale))
    # Scaled with the alpha, so that the edges stay clean.
    ink = np.asarray(Image.fromarray((light * alpha / 255).astype(np.float32)).resize(to, Image.LANCZOS))
    alpha = np.asarray(Image.fromarray(alpha.astype(np.float32)).resize(to, Image.LANCZOS)).clip(0, 255)
    return (ink * 255 / np.maximum(alpha, 1)).clip(0, 255), alpha, round(ABOVE * scale)


def put_lines(data, index, letters, lines, capital_height, tops, stretch=STRETCH):
    width, height = size(data, index)
    light, alpha = np.zeros((height, width)), np.zeros((height, width))
    for text, top in zip(lines, tops):
        line, cover, above = write_line(letters, text, capital_height, stretch)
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
    # Mario Stadium ends with the only m, and nothing has the ones after it.
    picture = pictures.get(0) * 255
    start = np.flatnonzero(np.diff((picture.max(0) > 150).astype(int)) == 1)[-1]
    letters["m"] = picture[:, start:]
    edges = np.diff(np.r_[0, (picture.max(0) > 150).astype(int), 0])
    first, end = np.flatnonzero(edges == 1)[0], np.flatnonzero(edges == -1)[0]
    letters["M"] = picture[:, max(first - 1, 0) : end + 1]
    # A p is a d upside down, with its bowl where that of an o is.
    top = np.flatnonzero(letters["o"].max(1) > 120)[0]
    turned = letters["d"][VIEW_NAME_TOP:VIEW_NAME_BOTTOM + 1][::-1, ::-1]
    letters["p"] = np.zeros_like(letters["d"])
    letters["p"][top:] = turned[: picture.shape[0] - top]
    for c, columns in {"H": ((0, 5, 0, 1), (5, 7, 0.38, 0.6), (7, 12, 0, 1)), "T": ((0, 12, 0, 0.2), (3, 9, 0, 1)), ".": ((0, 5, 0.75, 1),),
                       "L": ((0, 5, 0, 1), (5, 11, 0.8, 1)), "'": ((0, 4, 0, 0.3),)}.items():
        letter = np.zeros((picture.shape[0], columns[-1][1] + 2 if c != "T" else 14))
        for left, right, top, bottom in columns:
            rows = [VIEW_NAME_TOP + round(share * (VIEW_NAME_BOTTOM - VIEW_NAME_TOP)) for share in (top, bottom)]
            letter[rows[0] : rows[1], left + 1 : right + 1] = 255
        letters[c] = letter
    return letters


def put_view_name(data, index, pictures, text):
    """On the right, as the others are. The letters overlap by the soft pixel on both of their sides."""
    width, height = size(data, index)
    letters = cut_view_letters(pictures)
    alpha = np.zeros((height, 2 * width))
    x = 2 * width
    for c in reversed(text):
        if c == " ":
            x -= 4
            continue
        letter = letters[c]
        x -= letter.shape[1] - 1
        end = min(x + letter.shape[1], 2 * width)
        alpha[:, x:end] = np.maximum(alpha[:, x:end], letter[:, : end - x])
    if 2 * width - x > width:  # narrower letters, as in Donkey Kong Jungle
        alpha = np.asarray(Image.fromarray(alpha[:, x:].astype(np.float32)).resize((width, height), Image.LANCZOS)).clip(0, 255)
    alpha = alpha[:, -width:]
    put_brightness(data, index, np.full_like(alpha, 255), alpha)


def put_park(data, park, pictures, letters, view, thumbnail):
    put_picture(data, park.view, Image.open(view))
    put_picture(data, park.thumbnail, Image.open(thumbnail), frame=(150, 150, 150))
    put_lines(data, park.title, letters, [park.name], park.title_height, [5], park.title_stretch)
    put_lines(data, park.text, letters, park.description, 10, [10, 30])
    put_view_name(data, park.view_name, pictures, park.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    names = ("glyphs", "panorama", "output", "pinthouse_view", "pinthouse_thumbnail", "toolshed_view", "toolshed_thumbnail", "mansion_view", "mansion_thumbnail", "ballyard_view", "ballyard_thumbnail", "boneyard_view", "boneyard_thumbnail")
    for name in names:
        parser.add_argument(name, type=Path)
    args = parser.parse_args()

    pictures = Pictures(args.panorama)
    letters = build_letters(Pictures(args.glyphs), pictures, False)
    data = bytearray(pictures.data)
    add_textures(data, CASTLE_VIEWS[1])
    add_textures(data, GARDEN_VIEWS[1])
    add_textures(data, PALACE_VIEWS[1])
    add_textures(data, JUNGLE_VIEWS[1])
    put_park(data, PINTHOUSE, pictures, letters, args.pinthouse_view, args.pinthouse_thumbnail)
    put_park(data, TOOLSHED, pictures, letters, args.toolshed_view, args.toolshed_thumbnail)
    put_park(data, MANSION, pictures, letters, args.mansion_view, args.mansion_thumbnail)
    put_park(data, BALLYARD, pictures, letters, args.ballyard_view, args.ballyard_thumbnail)
    put_park(data, BONEYARD, pictures, letters, args.boneyard_view, args.boneyard_thumbnail)
    assert len(data) == len(pictures.data)
    args.output.write_bytes(data)
    print(f"{args.output}: {len(data)} bytes")


if __name__ == "__main__":
    main()
