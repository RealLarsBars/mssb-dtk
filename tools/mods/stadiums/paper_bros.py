"""The Bros at work in the Hammer Bros. Toolshed are paper cutouts: the official drawings from Paper Mario: Color Splash. Here the
drawings are cut into a body and a hand with its tool, each with a white edge all around, so that the game can move the hand."""

import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage

# From the Super Mario Wiki. All three stand alike, so what is where in the drawing of the Hammer Bro is true for the others too,
# that many pixels to the side.
ART = {"green": ("PMCS_Hammer_Bro.png", 0), "red": ("PMCS_Fire_Bro.png", -31), "blue": ("PMCS_Boomerang_Bro.png", 9)}
PIXELS = 85.0  # for each meter
EDGE = 6
INK = (17, 20, 17)
# The line of the belly, where the hand ends.
BELLY = [(84, 100), (83, 112), (81, 125), (78, 135), (77.5, 146), (78.5, 152), (79.5, 158), (81.5, 164), (84, 170), (87, 176), (92, 182), (100, 188)]
HAND = (66, 167)  # its middle
FEET = (112, 246)  # the middle of the soles
BODY_BOX = (24, 0, 208, 256)  # what the picture of a body shows
TOOL_BOX = {"hammer": (-10, 102, 102, 202), "pipe": (-88, 128, 112, 264)}
BODY_SIZE = (128, 128)
TOOL_SIZE = {"hammer": (64, 64), "pipe": (128, 64)}
CUT_SCALE = 4


def _figure(img):
    """What is inside the outer black line: neither clear nor the white edge."""
    a = np.asarray(img).astype(int)
    outside = (a[..., 3] < 128) | (a[..., :3].min(-1) > 150)
    outside = np.pad(outside, 1, constant_values=True)
    labels, _ = ndimage.label(outside)
    return labels[1:-1, 1:-1] != labels[0, 0]


def _polygon(shape, points):
    mask = Image.new("L", (shape[1], shape[0]))
    ImageDraw.Draw(mask).polygon(points, fill=1)
    return np.asarray(mask).astype(bool)


def _cutout(colors, mask):
    """The part of a drawing with a new white edge, CUT_SCALE times as large."""
    size = colors.shape[1] * CUT_SCALE, colors.shape[0] * CUT_SCALE
    # The colors go on past the edge of the mask, so that no white of the old edge gets in.
    near = ndimage.distance_transform_edt(~mask, return_distances=False, return_indices=True)
    grown = Image.fromarray(colors[near[0], near[1]].astype(np.uint8)).resize(size, Image.BICUBIC)
    figure = Image.fromarray((mask * 255).astype(np.uint8)).resize(size, Image.BICUBIC).filter(ImageFilter.GaussianBlur(CUT_SCALE * 0.6)).point(lambda v: 255 * (v > 127))
    far = ndimage.distance_transform_edt(np.asarray(figure) == 0)
    out = Image.new("RGBA", size, (255, 255, 255, 0))
    out.putalpha(Image.fromarray(((far <= EDGE * CUT_SCALE) * 255).astype(np.uint8)))
    out.paste(grown, (0, 0), figure)
    return out


def _sheet(img, shift, box):
    """The part of a drawing in a box of the Hammer Bro's drawing, as large as the drawing is."""
    out = Image.new("RGBA", (box[2] - box[0], box[3] - box[1]))
    out.paste(img, (-box[0] - shift, -box[1]))
    return out


def _moved(points, box):
    return [(x - box[0], y - box[1]) for x, y in points]


def _glass():
    """A blowpipe with hot glass on its end, to go behind the hand. In the box of the pipe, CUT_SCALE times as large."""
    box, k = TOOL_BOX["pipe"], CUT_SCALE
    out = Image.new("RGBA", ((box[2] - box[0]) * k, (box[3] - box[1]) * k))
    pen = ImageDraw.Draw(out)
    turn = math.radians(PIPE_TURN)
    ahead, up = np.array((-math.cos(turn), math.sin(turn))), np.array((-math.sin(turn), -math.cos(turn)))

    def spot(along, side):
        return tuple((np.array(HAND) + ahead * along + up * side - box[:2]) * k)

    def bar(a, b, half, color):
        pen.polygon([spot(a, half), spot(b, half), spot(b, -half), spot(a, -half)], fill=color)

    def blob(grow, color, shift=(0, 0), scale=1.0):
        points = []
        for i in range(60):
            t = 2 * math.pi * i / 60
            wide = 1 - 0.2 * math.cos(t)  # like a drop, thin toward the pipe
            points.append(spot(100 + shift[0] + (34 * scale + grow) * math.cos(t), shift[1] + (27 * scale * (2 - wide) + grow) * math.sin(t)))
        pen.polygon(points, fill=color)
    bar(-37, 80, 6.5, INK)
    blob(4, INK)
    bar(-33, 80, 3, (150, 160, 168))
    bar(-33, 80, 0.2, (226, 232, 236))
    blob(0, (240, 112, 24))
    blob(0, (255, 186, 52), (4, 3), 0.72)
    blob(0, (255, 238, 150), (10, 9), 0.3)
    return out


PIPE_TURN = 28  # how far its end hangs down, in degrees


def paper_textures(folder):
    """folder: where the drawings are."""
    out = {}
    sources = {name: Image.open(os.path.join(folder, file)).convert("RGBA") for name, (file, _) in ART.items()}
    # The Fire Bro holds nothing, so where that body is, all have theirs.
    box = BODY_BOX
    plain = _sheet(sources["red"], ART["red"][1], box)
    mask = _figure(plain)
    mask &= ~_polygon(mask.shape, _moved([(-200, 116), (75, 116), *[(x - 2, y) for x, y in BELLY[2:]], (88, 188.5), (60, 189), (-200, 189)], box))
    mask = ndimage.binary_opening(mask)
    for name, img in sources.items():
        sheet = np.asarray(_sheet(img, ART[name][1], box))
        out[f"paper_{name}"] = _cutout(sheet[..., :3], mask).resize(BODY_SIZE, Image.LANCZOS)
    for tool, name in (("hammer", "green"), ("pipe", "red")):
        box = TOOL_BOX[tool]
        sheet = _sheet(sources[name], ART[name][1], box)
        mask = _figure(sheet) & _polygon((sheet.height, sheet.width), _moved([(-200, 117), (70, 117), (70, 143), (78, 146), *[(x + 1.5, y) for x, y in BELLY[5:10]], (86, 184), (81, 189), (-200, 189)], box))
        labels, _ = ndimage.label(mask)
        sizes = np.bincount(labels.ravel())
        mask &= sizes[labels] > 60
        # Its line toward the belly, which stays with the body.
        ImageDraw.Draw(sheet).line(_moved([(76, 146), *BELLY[5:10], (84, 183), (80, 187)], box), fill=(*INK, 255), width=4, joint="curve")
        cut = _cutout(np.asarray(sheet)[..., :3], mask)
        if tool == "pipe":
            glass = _glass()
            far = ndimage.distance_transform_edt(np.asarray(glass)[..., 3] < 128)
            back = Image.new("RGBA", glass.size, (255, 255, 255, 0))
            back.putalpha(Image.fromarray(((far <= EDGE * CUT_SCALE) * 255).astype(np.uint8)))
            back.alpha_composite(glass)
            # The hand holds it, without a white edge between the two.
            solid = np.asarray(Image.fromarray((mask * 255).astype(np.uint8)).resize(glass.size, Image.BICUBIC)) > 127
            hand = np.asarray(cut).copy()
            under = Image.composite(cut, Image.new("RGBA", cut.size, (255, 255, 255, 0)), cut.getchannel("A"))
            under.alpha_composite(back)
            hand[~solid] = 0
            under.alpha_composite(Image.fromarray(hand))
            cut = under
        out[f"paper_{tool}"] = cut.resize(TOOL_SIZE[tool], Image.LANCZOS)
    return out


def body_card():
    """Left, bottom, right and top of a body's picture in meters, from the middle of the soles."""
    return _meters(BODY_BOX, FEET)


def tool_card(tool):
    """The same for a tool, from the middle of the hand."""
    return _meters(TOOL_BOX[tool], HAND)


def _meters(box, middle):
    return (box[0] - middle[0]) / PIXELS, (middle[1] - box[3]) / PIXELS, (box[2] - middle[0]) / PIXELS, (middle[1] - box[1]) / PIXELS
