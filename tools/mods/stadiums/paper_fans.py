"""Most fans in the Hammer Bros. Toolshed are paper cutouts: the official drawings from Paper Mario: Sticker Star and Color Splash,
each with a white edge all around. They rock from side to side like the characters in those games."""

import math
import os

import numpy as np
from PIL import Image
from scipy import ndimage

# From the Super Mario Wiki: the drawings of a fan at rest and of the same fan who cheers, how wide the picture is and how tall the
# fan is in it.
FANS = {
    "hammer_bro": ("PMCS_Hammer_Bro.png", None, 64, 57),
    "koopa": ("PMCS_Koopa_Troopa_Art.png", None, 64, 52),
    "paratroopa": ("ParatroopaPMSS.png", None, 64, 54),
    "blue_toad": ("Blue_Toad_Sticker_Star_art.png", "PMSS_-_Blue_Toad_Yay_Artwork.png", 32, 40),
    "goomba": ("PMCS_Goomba_Art.png", None, 32, 36),
    "shy_guy": ("PMCS_Red_Slurp_Guy_Solo.png", None, 32, 38),
    "green_toad": ("PMSS_-_Green_Toad_Wave_Artwork.png", "Green_Toad_Happy_PMSS.png", 32, 40),
}
HEIGHT = 59  # the room for a fan, the rest of the 64 is for the hop
OVER = 6  # they are drawn this many times larger
EDGE = 1.1
LEANS = (-7, -2, 3, 8)  # degrees


def have_fans(folder):
    return folder is not None and all(os.path.exists(os.path.join(folder, name)) for fan in FANS.values() for name in fan[:2] if name)


def _figure(path):
    """The drawing without its clear border, its shadow and its white edge, with a mask of what belongs to it."""
    img = Image.open(path).convert("RGBA")
    if img.height > 700:
        img = img.resize((round(img.width * 700 / img.height), 700), Image.LANCZOS)
    a = np.asarray(img).astype(int)
    clear = a[..., 3] < 200
    # The white edge is what is bright and touches the outside.
    outside = np.pad(clear | (a[..., :3].min(-1) > 175), 1, constant_values=True)
    labels, _ = ndimage.label(outside)
    mask = labels[1:-1, 1:-1] != labels[0, 0]
    mask = ndimage.binary_opening(mask, iterations=2)
    labels, count = ndimage.label(mask)
    if count > 1:
        mask = labels == 1 + np.argmax(ndimage.sum(mask, labels, range(1, count + 1)))
    ys, xs = np.nonzero(mask)
    box = slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1)
    return a[box][..., :3].astype(np.uint8), mask[box]


def _drawn(colors, mask, wide, tall, lean, stretch):
    w, h = wide * OVER, 64 * OVER
    inner = tall * OVER - 2 * EDGE * OVER
    scale = min(inner / colors.shape[0], (w - 2 * (EDGE + 0.6) * OVER) / (colors.shape[1] + 0.22 * colors.shape[0] * (wide == 64)))
    size = max(1, round(colors.shape[1] * scale / math.sqrt(stretch))), max(1, round(colors.shape[0] * scale * stretch))
    near = ndimage.distance_transform_edt(~mask, return_distances=False, return_indices=True)
    grown = Image.fromarray(colors[near[0], near[1]]).resize(size, Image.LANCZOS)
    shape = Image.fromarray((mask * 255).astype(np.uint8)).resize(size, Image.LANCZOS)
    foot = 63 * OVER - EDGE * OVER
    at = (w - size[0]) // 2, round(foot - size[1])
    sheet, solid = Image.new("RGB", (w, h)), Image.new("L", (w, h))
    sheet.paste(grown, at)
    solid.paste(shape, at)
    turn = dict(resample=Image.BICUBIC, center=(w / 2, foot))
    sheet, solid = sheet.rotate(-lean, **turn), np.asarray(solid.rotate(-lean, **turn)) > 127
    near = ndimage.distance_transform_edt(~solid, return_distances=False, return_indices=True)
    far = ndimage.distance_transform_edt(~solid)
    out = np.full((h, w, 4), 236, np.uint8)
    out[..., 3] = np.where(far <= EDGE * OVER, 255, 0)
    out[solid, :3] = np.asarray(sheet)[near[0], near[1]][solid]
    # The game shows a pixel or it doesn't.
    small = np.asarray(Image.fromarray(out).convert("RGBa").resize((wide, 64), Image.BOX).convert("RGBA")).copy()
    small[..., 3] = np.where(small[..., 3] > 110, 255, 0)
    small[small[..., 3] == 0] = 0
    return Image.fromarray(small)


def paper_fan(folder, name):
    """The four pictures of a fan, 64 pixels high."""
    calm, cheer, wide, tall = FANS[name]
    calm = _figure(os.path.join(folder, calm))
    cheer = _figure(os.path.join(folder, cheer)) if cheer else calm
    leans = LEANS if wide == 64 else [0.7 * v for v in LEANS]
    return [_drawn(*(calm if frame < 2 else cheer), wide, tall, lean, stretch) for frame, (lean, stretch) in enumerate(zip(leans, (0.97, 1.0, 1.02, 0.98)))]
