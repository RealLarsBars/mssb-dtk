#!/usr/bin/env python3
"""Draws the paper cutout of every character for the dugouts (src/game/mods/dugout_players.c).

    python tools/mods/dugouts/dugout_players.py ART_DIR OUTPUT [--sheet PICTURE]

The drawings are from the Super Mario Wiki: Paper Mario's own (The Origami King, Color Splash, The Thousand-Year Door) for
everyone who was ever in one of those games, and official flat artwork for the others. ART_DIR and OUTPUT hold game art, never
commit them.

OUTPUT has one record for each CHAR_ID: 16 RGB5A3 colors, the first of them clear, and then 64 by 64 pixels in the GameCube's
C4 format. Everyone stands on the bottom of the picture, in the middle.
"""

import argparse
import colorsys
from pathlib import Path

import numpy as np
from PIL import Image
from scipy import ndimage

SIZE = 64
OVER = 8  # they are drawn this many times larger first
EDGE = 1.25  # the white paper around them, in pixels
COLORS = 16
WHITE_EDGE = 175  # brighter than this and touching the outside: the drawing's own edge or background


def _hsv(rgb):
    v = np.vectorize(colorsys.rgb_to_hsv)(*(rgb[..., i] / 255 for i in range(3)))
    return np.stack(v, -1)


def _rgb(hsv):
    v = np.vectorize(colorsys.hsv_to_rgb)(*(hsv[..., i] for i in range(3)))
    return np.rint(np.stack(v, -1) * 255).clip(0, 255).astype(np.uint8)


def turn_hue(low, high, hue, saturation=1.0, value=1.0):
    """Gives everything with a hue between low and high (degrees) another one."""

    def paint(rgb):
        hsv = _hsv(rgb)
        chosen = (hsv[..., 0] * 360 >= low) & (hsv[..., 0] * 360 <= high) & (hsv[..., 1] > 0.12)
        hsv[..., 0] = np.where(chosen, hue / 360, hsv[..., 0])
        hsv[..., 1] = np.where(chosen, (hsv[..., 1] * saturation).clip(0, 1), hsv[..., 1])
        hsv[..., 2] = np.where(chosen, (hsv[..., 2] * value).clip(0, 1), hsv[..., 2])
        return _rgb(hsv)

    return paint


def shell(color):
    """The shell of Dry Bones: the gray part on its back."""

    def paint(rgb):
        out = rgb.astype(float)
        gray = np.ptp(out, axis=-1) < 24
        bright = out.mean(-1)
        chosen = gray & (bright > 95) & (bright < 200)
        chosen[:, : int(rgb.shape[1] * 0.45)] = False
        out[chosen] = np.array(color) * bright[chosen][:, None] / 150
        return out.clip(0, 255).astype(np.uint8)

    return paint


def dark_bones(rgb):
    hsv = _hsv(rgb)
    skull = (hsv[..., 0] * 360 > 170) & (hsv[..., 0] * 360 < 250)
    hsv[..., 1] = np.where(skull, hsv[..., 1] * 0.25, hsv[..., 1])
    return _rgb(hsv)


# In the order of CHAR_ID: the drawing, a change of color, whether its white edge has to go
PLAYERS = [
    ("PMTOK_Mario_sprite",),
    ("PMTOK_Luigi_sprite",),
    ("DonkeyKong2Dshaded",),
    ("DiddyKong2Dshaded",),
    ("PMTOK_Peach_sprite",),
    ("Princess_Daisy_2D_shaded_artwork",),
    ("Yoshi_PMCS",),
    ("MnL2_BabyMario",),
    ("MnL2_BabyLuigi",),
    ("PMTOK_Bowser_sprite",),
    ("Wario2dshaded",),
    ("waluigi2d",),
    ("Koopa_Troopa_PMTOK_sprite",),
    ("Toad_red_PMTOK_sprite",),
    ("PMCS_Boo_1",),
    ("PMTTYD_Toadette_Sprite",),
    ("Shy_Guy_PMTOK_sprite",),
    ("PMTOK_Birdo_sprite",),
    ("PMTOK_Monty_Mole_Sprite",),
    ("Bowser_Jr_PMTOK_sprite",),
    ("Koopa_Paratroopa_PMTOK_sprite",),
    ("PMTTYD_Frankie_Sprite",),
    ("PMTTYD_Frankie_Sprite", turn_hue(170, 230, 318, 1.15)),
    ("PMTTYD_Frankie_Sprite", turn_hue(170, 230, 50, 1.9)),
    ("MSS_Model_Noki_(Blue)", None, False),
    ("MSS_Model_Noki_(Red)", None, False),
    ("MSS_Model_Noki_(Green)", None, False),
    ("Hammer_Bro_PMTOK_sprite",),
    ("PMTTYD_NS_Toadsworth_Sprite",),
    ("Toad_blue_PMTOK_sprite",),
    ("Toad_yellow_PMTOK_sprite",),
    ("Toad_green_PMTOK_sprite",),
    ("Toad_purple_PMTOK_sprite",),
    ("Kamek_PMTOK_sprite",),
    ("Kamek_PMTOK_sprite", turn_hue(200, 235, 2, 1.25, 1.05)),
    ("Kamek_PMTOK_sprite", turn_hue(200, 235, 135, 1.1, 0.85)),
    ("Kamek_PMTOK_sprite", turn_hue(200, 235, 48, 1.3, 1.2)),
    ("King_Boo_Artwork_MSS", None, False),
    ("PMCS_Petea_Piranha",),
    ("Dixie_2D_art_shaded",),
    ("Goomba_PMTOK_sprite",),
    ("PMCS_Paragoomba",),
    ("Koopa_Troopa_red_PMTOK_sprite",),
    ("Koopa_Paratroopa_green_PMCS_sprite",),
    ("Shy_Guy_blue_PMTOK_sprite",),
    ("Shy_Guy_yellow_PMTOK_sprite",),
    ("Shy_Guy_green_PMTOK_sprite",),
    ("Black_Shy_Guy_PMTOK_sprite",),
    ("PMTOK_Dry_Bones_sprite",),
    ("PMTOK_Dry_Bones_sprite", shell((70, 165, 70))),
    ("PMTTYDDarkBones", dark_bones),
    ("PMTOK_Dry_Bones_sprite", shell((65, 100, 200))),
    ("PMCS_Fire_Bro",),
    ("PMCS_Boomerang_Bro",),
]


def read_drawing(path, has_edge):
    """The colors, and which pixels belong to the figure."""
    img = Image.open(path).convert("RGBA")
    if max(img.size) > 700:
        img.thumbnail((700, 700), Image.LANCZOS)
    a = np.asarray(img).astype(int)
    outside = a[..., 3] < 200
    if has_edge:
        outside |= a[..., :3].min(-1) > WHITE_EDGE
    labels, _ = ndimage.label(np.pad(outside, 1, constant_values=True))
    mask = labels[1:-1, 1:-1] != labels[0, 0]
    labels, count = ndimage.label(mask)
    if count > 1:  # only the figure, without shadows and dust
        sizes = ndimage.sum(mask, labels, range(1, count + 1))
        mask = np.isin(labels, 1 + np.nonzero(sizes > 0.03 * sizes.max())[0])
    ys, xs = np.nonzero(mask)
    box = slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1)
    return a[box][..., :3].astype(np.uint8), mask[box]


def draw(colors, mask):
    room = SIZE - 2 * EDGE - 0.5
    scale = room * OVER / max(mask.shape)
    size = round(mask.shape[1] * scale), round(mask.shape[0] * scale)
    near = ndimage.distance_transform_edt(~mask, return_distances=False, return_indices=True)
    grown = Image.fromarray(colors[near[0], near[1]]).resize(size, Image.LANCZOS)
    shape = Image.fromarray((mask * 255).astype(np.uint8)).resize(size, Image.LANCZOS)
    big = SIZE * OVER
    at = (big - size[0]) // 2, round(big - EDGE * OVER - size[1])
    sheet, solid = Image.new("RGB", (big, big)), Image.new("L", (big, big))
    sheet.paste(grown, at)
    solid.paste(shape, at)
    solid = np.asarray(solid) > 127
    out = np.full((big, big, 4), 240, np.uint8)
    out[..., 3] = np.where(ndimage.distance_transform_edt(~solid) <= EDGE * OVER, 255, 0)
    out[solid, :3] = np.asarray(sheet)[solid]
    small = np.asarray(Image.fromarray(out).convert("RGBa").resize((SIZE, SIZE), Image.BOX).convert("RGBA")).copy()
    small[..., 3] = np.where(small[..., 3] > 110, 255, 0)
    return small


def encode(picture):
    solid = picture[..., 3] > 0
    row = Image.fromarray(picture[solid][:, :3][None])
    few = row.quantize(COLORS - 1, Image.Quantize.MAXCOVERAGE, kmeans=4, dither=Image.Dither.NONE)
    palette = np.asarray(few.getpalette()[: 3 * (COLORS - 1)] + [0] * 45)[: 3 * (COLORS - 1)].reshape(-1, 3)
    index = np.zeros((SIZE, SIZE), np.uint8)
    index[solid] = 1 + np.asarray(few)[0]
    five = (palette * 31 + 127) // 255
    words = [0] + [0x8000 | int(r) << 10 | int(g) << 5 | int(b) for r, g, b in five]
    blocks = index.reshape(SIZE // 8, 8, SIZE // 8, 8).transpose(0, 2, 1, 3).reshape(-1, 2)
    shown = np.zeros((SIZE, SIZE, 4), np.uint8)
    shown[solid, :3] = (five * 255 // 31)[index[solid] - 1]
    shown[solid, 3] = 255
    return b"".join(w.to_bytes(2, "big") for w in words) + (blocks[:, 0] << 4 | blocks[:, 1]).tobytes(), Image.fromarray(shown)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("art", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--sheet", type=Path)
    args = parser.parse_args()
    data, pictures = b"", []
    for name, *rest in PLAYERS:
        paint, has_edge = (rest + [None, True][len(rest) :])[:2]
        colors, mask = read_drawing(args.art / f"{name}.png", has_edge)
        record, picture = encode(draw(paint(colors) if paint else colors, mask))
        data += record
        pictures.append(picture)
    args.output.write_bytes(data)
    print(f"{len(pictures)} players, {len(data)} bytes")
    if args.sheet:
        sheet = Image.new("RGB", (9 * 140, 6 * 140), (70, 110, 80))
        for i, picture in enumerate(pictures):
            sheet.paste(picture.resize((128, 128), 0), (i % 9 * 140 + 6, i // 9 * 140 + 6), picture.resize((128, 128), 0))
        sheet.save(args.sheet)


if __name__ == "__main__":
    main()
