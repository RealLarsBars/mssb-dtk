"""The crest on the grass of the Hammer Bros. Toolshed: the official drawing of a Hammer Bro, who jumps out of a saw blade."""

import math
import os

from PIL import Image, ImageDraw, ImageFilter

SIZE = 1024
MIDDLE = (512, 520)
OUTSIDE, INSIDE, TEETH, DEPTH = 462, 356, 22, 54
EDGE = 13  # the light line around all of it, which keeps the black hammer apart from the grass
INK = (35, 31, 32)
LIGHT = (246, 240, 220)
STEEL, STEEL_LIGHT = (176, 182, 186), (226, 228, 226)
GLOW, GLOW_LIGHT = (214, 92, 36), (240, 146, 52)
ART = "Hammer-Bro-2D.png"  # Hammer-Bro-2D.svg of the Super Mario Wiki, 1960 x 2048 with nothing behind it


def draw_crest(folder):
    """folder: where the drawing is. Without it, the blade is empty."""
    out = Image.new("RGBA", (SIZE, SIZE))
    pen = ImageDraw.Draw(out)

    def spot(radius, turn):
        return MIDDLE[0] + radius * math.cos(turn), MIDDLE[1] + radius * math.sin(turn)

    def disc(radius, color):
        pen.ellipse([c + s * radius for s in (-1, 1) for c in MIDDLE], fill=(*color, 255))
    # Teeth like those of a circular saw: a long back and a steep front.
    for grow, color in ((16, INK), (0, STEEL)):
        disc(OUTSIDE - DEPTH + grow, color)
        for k in range(TEETH):
            t, step = 2 * math.pi * k / TEETH, 2 * math.pi / TEETH
            low, side = OUTSIDE - DEPTH - 30, grow / OUTSIDE
            pen.polygon([spot(low, t - side), spot(OUTSIDE - DEPTH + grow, t - side), spot(OUTSIDE - 6 + grow, t + step * 0.72 - side),
                         spot(OUTSIDE + grow, t + step * 0.92 + side), spot(low, t + step * 0.86 + side)], fill=(*color, 255))
    disc(INSIDE + 40, STEEL_LIGHT)
    disc(INSIDE + 16, INK)
    disc(INSIDE, GLOW)
    # The glow of the forge in rays.
    for k in range(12):
        t = 2 * math.pi * k / 12 + 0.1
        pen.pieslice([c + s * INSIDE for s in (-1, 1) for c in MIDDLE], math.degrees(t), math.degrees(t) + 15, fill=(*GLOW_LIGHT, 255))
    if folder:
        bro = Image.open(os.path.join(folder, ART)).convert("RGBA")
        bro = bro.crop(bro.getbbox())
        bro = bro.resize((round(bro.width * (SIZE - 56) / bro.height), SIZE - 56), Image.LANCZOS)
        out.alpha_composite(bro, ((SIZE - bro.width) // 2, 28))
    around = out.getchannel("A").filter(ImageFilter.MaxFilter(2 * EDGE + 1)).filter(ImageFilter.GaussianBlur(4)).point(lambda v: 255 * (v > 127))
    back = Image.new("RGBA", out.size, (*LIGHT, 0))
    back.putalpha(around)
    back.alpha_composite(out)
    return back
