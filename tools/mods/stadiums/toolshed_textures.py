"""The Hammer Bros. Toolshed's own textures, drawn in code. Nothing here comes from the game."""

import math

import numpy as np
from PIL import Image, ImageChops, ImageDraw

from pinthouse_textures import (CREAM, DIGIT, DIGIT_HEIGHT, INK, LAMP, LAMP_Y, LAMPS, NARROW_DIGIT, RED, SCALE, SCOREBOARD, SLATE,
                                SLATE_ROWS, SLATES, YELLOW, canvas, ellipse, eyes, font, grain, grass_edge, lettering,
                                metal, mushroom, noise, paint, planks, shade, shrink)

ORANGE, TEAL, STEEL = (244, 132, 32, 255), (44, 140, 138, 255), (176, 184, 196, 255)
BRO_GREEN, BRO_RED, BRO_BLUE = (30, 170, 60, 255), (222, 52, 34, 255), (38, 92, 222, 255)
PEG = (222, 178, 118, 255)


def clear(img, color=INK):
    """Gives the see-through pixels the color of what is beside them, so that edges don't get a halo."""
    a = np.asarray(img).copy()
    a[a[..., 3] < 8, :3] = color[:3]
    return Image.fromarray(a)


def box(*v):
    return [k * SCALE for k in v]


# The brick wall. Both pictures show one part of the wall with the same bricks, so that they fit next to each other.
COURSES = 8


def bricks():
    w = 128
    img, d = canvas(w, w, (228, 196, 158, 255))
    rng = np.random.default_rng(31)
    h, length = w / COURSES, w / 4
    for r in range(COURSES):
        for k in range(4):
            x = k * length + (length / 2 if r % 2 else 0)
            base = np.array(((206, 98, 62), (192, 82, 52), (218, 116, 74))[rng.integers(3)]) * (0.95 + rng.random() * 0.1)
            for ox in (0, -w):
                for inset, light in ((1.0, 0.72), (1.6, 1.16), (3.0, 1.0)):
                    b = inset + (0.9 if inset == 3.0 else 0)
                    d.rounded_rectangle(box(x + ox + inset, r * h + inset, x + ox + length - inset, r * h + h - b), 3 * SCALE,
                                        fill=tuple(int(min(255, v * light)) for v in base) + (255,))
    return shade(shrink(img), 0.95 + noise(w, w, 8, 8, 32) * 0.1)


ARCH = (0.17, 0.83, 0.74)  # the opening in the picture of an arch: its left and right side, and its height, in parts of it


def arch():
    """An opening in the bricks with fat stones around it. What is behind it shows through."""
    w = 128
    img = bricks().resize((w * SCALE,) * 2, Image.BICUBIC)
    d = ImageDraw.Draw(img)
    left, right, high = (v * w for v in ARCH)
    r = (right - left) / 2
    x, y = (left + right) / 2, w - high + r
    ring = 15
    d.pieslice(box(x - r - ring - 2, y - r - ring - 2, x + r + ring + 2, y + r + ring + 2), 180, 360, fill=INK)
    d.rectangle(box(x - r - ring + 1, y, x + r + ring - 1, w), fill=INK)
    count = 7
    for k in range(count):
        a, c = 180 + 180 * k / count + 1.2, 180 + 180 * (k + 1) / count - 1.2
        key = k == count // 2
        for grow, color in ((0, (170, 122, 70, 255)), (2, (255, 226, 160, 255) if not key else (255, 214, 74, 255)), (4, (240, 200, 128, 255) if not key else (246, 178, 34, 255))):
            d.pieslice(box(x - r - ring + grow, y - r - ring + grow, x + r + ring - grow, y + r + ring - grow), a + grow * 0.4, c - grow * 0.4, fill=color)
    stones = 3
    for side in (-1, 1):
        for k in range(stones):
            y0, y1 = y + (w - y) * k / stones, y + (w - y) * (k + 1) / stones
            x0, x1 = sorted((x + side * r, x + side * (r + ring - 1)))
            for grow, color in ((1, (170, 122, 70, 255)), (2, (255, 226, 160, 255)), (4, (240, 200, 128, 255))):
                d.rounded_rectangle(box(x0 + grow * 0.6, y0 + grow * 0.6, x1 - grow * 0.6, y1 - grow * 0.6), 2 * SCALE, fill=color)
    hole = Image.new("L", img.size, 255)
    pen = ImageDraw.Draw(hole)
    pen.pieslice(box(x - r, y - r, x + r, y + r), 180, 360, fill=0)
    pen.rectangle(box(x - r, y - 1, x + r, w), fill=0)
    img.putalpha(hole)
    return clear(shrink(img))


def tunnel():
    """What is seen through an arch: a warm glow deep inside, and a chute of boards."""
    w = 64
    y, x = np.mgrid[0:w, 0:w] / (w - 1)
    glow = np.exp(-(((x - 0.5) / 0.34) ** 2 + ((y - 0.62) / 0.4) ** 2))[..., None]
    a = np.array((44, 24, 22)) * (1 - glow) + np.array((178, 92, 34)) * glow
    img = Image.fromarray(np.dstack([a, np.full((w, w), 255)]).astype(np.uint8)).resize((w * SCALE,) * 2)
    d = ImageDraw.Draw(img)
    for k in range(-3, 4):
        d.line(box(32 + k * 5, 38, 32 + k * 14, 64), fill=(60, 28, 18, 255), width=SCALE)
    d.line(box(8, 38, 56, 38), fill=(60, 28, 18, 255), width=SCALE)
    return shrink(img)


def lumber():
    """The ends of stacked beams, some of them painted."""
    w = 256
    img, d = canvas(w, 128, (92, 46, 22, 255))
    rng = np.random.default_rng(41)
    y = 0
    for r, h in enumerate((32, 24, 40, 32)):
        x, first = 0, None
        widths = {32: (40, 32, 48, 32, 56, 48), 24: (48, 40, 56, 40, 72), 40: (48, 64, 40, 56, 48)}[h]
        shift = (0, 18, 7, 26)[r]
        for k, width in enumerate(widths):
            base = np.array(((240, 186, 112), (228, 166, 92), (248, 204, 136))[rng.integers(3)])
            painted = ((214, 62, 44), (52, 150, 142), (246, 190, 44))[rng.integers(3)] if rng.random() < 0.18 else None
            cx, cy = x + width * (0.35 + rng.random() * 0.3), y + h * (0.4 + rng.random() * 0.3)
            for ox in (shift, shift - w):
                for inset, c in ((0.8, base * 0.62), (1.8, base * 1.06), (3.4, base * 0.98 if painted is None else np.array(painted))):
                    d.rounded_rectangle(box(x + ox + inset, y + inset, x + ox + width - inset, y + h - inset), 3 * SCALE, fill=tuple(int(min(255, v)) for v in c) + (255,))
                cell = Image.new("RGBA", img.size)
                pen = ImageDraw.Draw(cell)
                ink = tuple(int(v * 0.74) for v in (base if painted is None else painted)) + (255,)
                for q in range(1, 7):
                    pen.ellipse(box(cx + ox - q * 5.6, cy - q * 4.4, cx + ox + q * 5.6, cy + q * 4.4), outline=ink, width=int(1.3 * SCALE))
                mask = Image.new("L", img.size)
                ImageDraw.Draw(mask).rounded_rectangle(box(x + ox + 4, y + 4, x + ox + width - 4, y + h - 4), 3 * SCALE, fill=255)
                img.paste(cell, (0, 0), ImageChops.multiply(mask, cell.getchannel("A")))
            x += width
        y += h
    return shade(shrink(img), 0.96 + noise(w, 128, 10, 6, 42) * 0.08)


def logs():
    """The wall in right center: a stack of logs, seen from their ends. A few have been painted for the saw."""
    w, h, size = 256, 128, 32
    img, d = canvas(w, h, (66, 36, 22, 255))
    rng = np.random.default_rng(171)
    paints = {(0, 5): (214, 62, 44), (1, 2): (52, 150, 142), (2, 6): (246, 190, 44), (3, 3): (214, 62, 44)}
    for r in range(4):
        for k in range(8):
            x, y = k * size + (size if r % 2 else size / 2), (r + 0.5) * size
            base = np.array(((246, 200, 128), (236, 182, 108), (250, 210, 146))[rng.integers(3)])
            dx, dy = rng.random() * 4 - 2, rng.random() * 4 - 2
            for ox in (0, -w):
                for radius, color in ((16.6, (66, 36, 22)), (15.6, (150, 92, 50)), (14.6, (112, 64, 34)), (12.6, base)):
                    ellipse(d, x + ox, y, radius, radius * 0.99, tuple(int(v) for v in color) + (255,))
                ink = tuple(int(v * 0.78) for v in base) + (255,)
                for q in (2.4, 5.4, 8.6):
                    d.ellipse(box(x + ox + dx * (1 - q / 11) - q, y + dy * (1 - q / 11) - q, x + ox + dx * (1 - q / 11) + q, y + dy * (1 - q / 11) + q), outline=ink, width=int(1.2 * SCALE))
                d.arc(box(x + ox - 11.4, y - 11.4, x + ox + 11.4, y + 11.4), 200, 290, fill=(255, 238, 196, 255), width=int(1.4 * SCALE))
                if (r, k) in paints:
                    for a in (45, 135):
                        t = math.radians(a)
                        d.line(box(x + ox - 7 * math.cos(t), y - 7 * math.sin(t), x + ox + 7 * math.cos(t), y + 7 * math.sin(t)), fill=(*paints[r, k], 255), width=int(4 * SCALE))
            # A small one fills the gap between four large ones.
            for ox in (0, -w):
                ellipse(d, x + size / 2 + ox, y, 1.5, 3, (120, 70, 38, 255))
    return shrink(img)


def hammer(d, x, y, size, turn=0.0, line=1.6, handle=(224, 150, 70, 255), head=STEEL):
    """A mallet like those of the Hammer Bros., its middle at x, y."""
    c, s = math.cos(turn), math.sin(turn)

    def shape(x0, y0, x1, y1, grow, color):
        points = ((x0 - grow, y0 - grow), (x1 + grow, y0 - grow), (x1 + grow, y1 + grow), (x0 - grow, y1 + grow))
        d.polygon([((x + px * c - py * s) * SCALE, (y + px * s + py * c) * SCALE) for px, py in points], fill=color)
    dark = tuple(int(v * 0.72) for v in head[:3]) + (255,)
    bright = tuple(int(v + (255 - v) * 0.6) for v in head[:3]) + (255,)
    for grow, colors in ((line, (INK,) * 5), (0, (handle, head, dark, bright, bright))):
        shape(-size * 0.055, -size * 0.3, size * 0.055, size * 0.5, grow, colors[0])
        shape(-size * 0.3, -size * 0.5, size * 0.3, -size * 0.18, grow, colors[1])
        if not grow:
            shape(-size * 0.3, -size * 0.27, size * 0.3, -size * 0.18, 0, colors[2])
            shape(-size * 0.26, -size * 0.46, size * 0.26, -size * 0.41, 0, colors[3])
            for side in (-1, 1):
                a, b = sorted((side * size * 0.2, side * size * 0.24))
                shape(a, -size * 0.5, b, -size * 0.18, 0, dark)


def wrench(d, x, y, size, turn=0.0, line=1.6, color=STEEL):
    c, s = math.cos(turn), math.sin(turn)

    def at(px, py):
        return ((x + px * c - py * s) * SCALE, (y + px * s + py * c) * SCALE)
    for grow, fill in ((line, INK), (0, color)):
        w = size * 0.07 + grow
        d.polygon([at(-w, -size * 0.32), at(w, -size * 0.32), at(w, size * 0.36), at(-w, size * 0.36)], fill=fill)
        for py, r in ((-size * 0.36, 0.17), (size * 0.38, 0.13)):
            q = at(0, py)
            d.ellipse([v + k * (r * size + grow) * SCALE for k in (-1, 1) for v in q], fill=fill)
    w = size * 0.06
    for grow, fill in ((line, INK), (0, PEG)):
        d.polygon([at(-w + grow, -size * 0.6), at(w - grow, -size * 0.6), at(w - grow, -size * 0.36 - grow), at(-w + grow, -size * 0.36 - grow)], fill=fill)
    q = at(0, size * 0.38)
    d.ellipse([v + k * size * 0.055 * SCALE for k in (-1, 1) for v in q], fill=INK)
    d.line((*at(-size * 0.025, -size * 0.2), *at(-size * 0.025, size * 0.24)), fill=(236, 242, 248, 255), width=int(size * 0.03 * SCALE))


def hand_saw(d, x, y, size, line=1.6):
    teeth = [(x + size * (0.5 - 0.72 * k / 14), y + size * (0.16 if k % 2 else 0.1)) for k in range(15)]
    blade = [(x - size * 0.22, y - size * 0.18), (x + size * 0.5, y - size * 0.02)] + teeth
    points = [(px * SCALE, py * SCALE) for px, py in blade]
    d.line(points + points[:2], fill=INK, width=int(2 * line * SCALE), joint="curve")
    d.polygon(points, fill=(200, 208, 218, 255))
    for grow, fill in ((line, INK), (0, (222, 60, 44, 255))):
        d.rounded_rectangle(box(x - size * 0.5 - grow, y - size * 0.2 - grow, x - size * 0.2 + grow, y + size * 0.16 + grow), size * 0.08 * SCALE, fill=fill)
    d.rounded_rectangle(box(x - size * 0.42, y - size * 0.1, x - size * 0.29, y + size * 0.07), size * 0.05 * SCALE, fill=INK)


def screwdriver(d, x, y, size, color, line=1.6):
    for grow, fill in ((line, INK), (0, STEEL)):
        d.rectangle(box(x - size * 0.045 - grow, y - 0.02 * size, x + size * 0.045 + grow, y + size * 0.5 + grow), fill=fill)
    for grow, fill in ((line, INK), (0, color)):
        d.rounded_rectangle(box(x - size * 0.14 - grow, y - size * 0.5 - grow, x + size * 0.14 + grow, y + grow), size * 0.1 * SCALE, fill=fill)
    d.rounded_rectangle(box(x - size * 0.09, y - size * 0.44, x - size * 0.03, y - size * 0.06), size * 0.03 * SCALE, fill=tuple(int(v + (255 - v) * 0.55) for v in color[:3]) + (255,))


def pegboard():
    """The low wall in left field: a board full of holes, with a tool on every hook."""
    w, h = 512, 128
    img, d = canvas(w, h, PEG)
    s = SCALE
    for y in range(20, 116, 12):
        for x in range(8, w, 12):
            ellipse(d, x, y, 1.7, 1.7, (150, 104, 58, 255))
            ellipse(d, x, y + 0.7, 1.2, 1.1, (108, 68, 36, 255))
    # A painted shape behind each tool shows where it goes.
    hammer(d, 58, 66, 78, 0.16, line=5), hammer(d, 58, 66, 78, 0.16)
    wrench(d, 124, 66, 78, -0.12, line=4)
    hand_saw(d, 204, 66, 92, line=4)
    for k, color in enumerate((RED, YELLOW, (50, 120, 220, 255))):
        screwdriver(d, 276 + 26 * k, 66, 62 + 8 * (k == 1), color, line=3)
    hammer(d, 372, 66, 78, -0.2, handle=(222, 60, 44, 255), head=(84, 92, 108, 255), line=4)
    wrench(d, 430, 66, 78, 0.14, color=(246, 192, 48, 255), line=4)
    for grow, color in ((3, INK), (0, YELLOW)):
        ellipse(d, 484, 64, 21 + grow, 21 + grow, color)  # a roll of tape
    ellipse(d, 484, 64, 13, 13, (236, 160, 20, 255)), ellipse(d, 484, 64, 9, 9, INK), ellipse(d, 484, 64, 6, 6, PEG)
    # The rail on top and the shelf at the foot.
    for y0, y1, color in ((0, 11, (206, 60, 42, 255)), (117, 128, (150, 82, 38, 255))):
        d.rectangle(box(0, y0, w, y1), fill=color)
        d.rectangle(box(0, y0 + 1.5, w, y0 + 4), fill=tuple(int(v + (255 - v) * 0.35) for v in color[:3]) + (255,))
        d.rectangle(box(0, y1 - 1 if y0 == 0 else y0 - 1, w, y1 + 1 if y0 == 0 else y0 + 1), fill=INK)
    return shade(shrink(img), 0.97 + noise(w, h, 12, 4, 51) * 0.06)


def hazard():
    """Slanted stripes in yellow and black."""
    img, d = canvas(64, 32, YELLOW)
    for k in range(-2, 5):
        x = k * 32
        d.polygon([(px * SCALE, py * SCALE) for px, py in ((x, 33), (x + 16, 33), (x + 32 + 16, -1), (x + 32, -1))], fill=(48, 42, 48, 255))
    d.rectangle(box(0, 0, 64, 2), fill=(255, 236, 140, 255))
    d.rectangle(box(0, 29.5, 64, 32), fill=(150, 104, 20, 255))
    return shrink(img)


def tread_plate():
    """The warning track: worn steel with raised marks, warm enough to go with the grass."""
    w = 64
    img, d = canvas(w, w, (176, 164, 148, 255))
    for i in range(4):
        for k in range(4):
            x, y, a = 8 + 16 * i, 8 + 16 * k, 45 if (i + k) % 2 else -45
            cell, pen = canvas(24, 24)
            for dy, color in ((1.0, (140, 128, 116, 255)), (0, (194, 184, 168, 255)), (-0.6, (212, 204, 190, 255))):
                pen.ellipse(box(4.5, 9.9 + dy + 0.3 * (dy < 0), 19.5, 14.1 + dy - 0.9 * (dy < 0)), fill=color)
            cell = cell.rotate(a, resample=Image.BICUBIC)
            for ox in (0, -w, w):
                for oy in (0, -w, w):
                    img.paste(cell, (int((x + ox - 12) * SCALE), int((y + oy - 12) * SCALE)), cell)
    return shrink(img)


def sawdust():
    """The infield: packed sawdust with shavings in it."""
    w = 256
    base = noise(w, w, 6, 6, 61) * 0.5 + noise(w, w, 24, 24, 62) * 0.3 + noise(w, w, 90, 90, 63) * 0.2
    a = np.array((222, 172, 112))[None, None] * (0.92 + 0.16 * base[..., None])
    img = Image.fromarray(np.dstack([np.clip(a, 0, 255), np.full((w, w), 255)]).astype(np.uint8)).resize((w * SCALE,) * 2, Image.BICUBIC)
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(64)
    for k in range(230):
        x, y, r = rng.random() * w, rng.random() * w, 1.6 + rng.random() * 2.6
        a0 = rng.random() * 360
        color = ((246, 210, 154, 255), (196, 138, 80, 255), (238, 194, 132, 255))[k % 3]
        for ox in (0, w, -w):
            for oy in (0, w, -w):
                if -8 < x + ox < w + 8 and -8 < y + oy < w + 8:
                    d.arc(box(x + ox - r, y + oy - r, x + ox + r, y + oy + r), a0, a0 + 200, fill=color, width=int(1.2 * SCALE))
    return shrink(img)


def saw_blade():
    """A round blade, around the bases and on the shed. The gaps between its teeth are see-through."""
    w, c = 256, 128
    img, d = canvas(w, w)
    count = 20
    for grow, color in ((0, INK), (3.4, (196, 202, 212, 255))):
        points = []
        for k in range(count):
            t = 2 * math.pi * k / count
            for dt, r in ((0.0, 126), (0.045, 125), (0.2, 107), (0.29, 107)):
                points.append(((c + (r - grow * (1.3 if r > 110 else 1)) * math.cos(t + dt)) * SCALE, (c + (r - grow * (1.3 if r > 110 else 1)) * math.sin(t + dt)) * SCALE))
        d.polygon(points, fill=color)
    # Two bright wedges, like the shine on a real one.
    y, x = np.mgrid[0:w, 0:w] - c + 0.5
    shine = 1 + 0.2 * np.cos(2 * np.arctan2(y, x) + 0.9)
    for r, width, color in ((97, 2.4, (140, 146, 160, 255)), (72, 1.6, (166, 172, 184, 255))):
        d.ellipse(box(c - r, c - r, c + r, c + r), outline=color, width=int(width * SCALE))
    for k in range(5):
        t = 2 * math.pi * k / 5 + 0.3
        ellipse(d, c + 85 * math.cos(t), c + 85 * math.sin(t), 5, 5, (92, 96, 112, 255))
    ellipse(d, c, c, 45, 45, BRO_RED, 2.4)
    ellipse(d, c, c, 38, 38, CREAM)
    ellipse(d, c, c, 34, 34, BRO_RED)
    hammer(d, c, c + 2, 50, 0.5)
    return clear(shade(shrink(img), np.where(np.hypot(x, y) > 48, shine, 1.0)), (150, 156, 168, 255))


def bolt():
    """The mound: the head of a giant bolt in its washer."""
    w, c = 128, 64
    img, d = canvas(w, w, (150, 156, 170, 255))
    ellipse(d, c, c, 63, 63, (206, 212, 222, 255))
    ellipse(d, c, c, 58, 58, (176, 182, 196, 255))
    for r, color in ((50, INK), (47.5, (236, 172, 40, 255)), (43, (255, 212, 92, 255)), (40, (246, 190, 56, 255))):
        d.polygon([((c + r * math.cos(math.pi * k / 3)) * SCALE, (c + r * math.sin(math.pi * k / 3)) * SCALE) for k in range(6)], fill=color)
    ellipse(d, c, c, 31, 31, (255, 212, 92, 255), 1.4, (206, 138, 24, 255))
    ellipse(d, c, c, 27, 27, (246, 190, 56, 255))
    return shrink(img)


def cutting_mat():
    """The turf inside the bases: grass under a cutting mat's lines."""
    w = 256
    img = Image.new("RGBA", (w, w), (74, 150, 92, 255))
    img = shade(img, 0.9 + noise(w, w, 60, 60, 71) * 0.14 + noise(w, w, 9, 9, 72) * 0.06).resize((w * SCALE,) * 2, Image.BICUBIC)
    d = ImageDraw.Draw(img)
    for k in range(9):
        v, wide = k * 32, 2.4 if k % 4 == 0 else 1.1
        color = (226, 240, 176, 255) if k % 4 == 0 else (146, 200, 132, 255)
        d.line(box(v, 0, v, w), fill=color, width=int(wide * SCALE)), d.line(box(0, v, w, v), fill=color, width=int(wide * SCALE))
        for q in range(0, w, 8):
            if k % 4 == 0:
                d.line(box(v - 3, q, v + 3, q), fill=color, width=SCALE), d.line(box(q, v - 3, q, v + 3), fill=color, width=SCALE)
    return shrink(img)


def tape():
    """The foul lines: a tape measure, one meter for each part of the picture."""
    w, h = 256, 32
    img, d = canvas(w, h, (255, 214, 44, 255))
    d.rectangle(box(0, 0, w, 2), fill=(255, 246, 190, 255)), d.rectangle(box(0, 30, w, 32), fill=(255, 246, 190, 255))
    for k in range(32):
        long = 20 if k % 8 == 0 else 13 if k % 4 == 0 else 8
        d.line(box(k * 8 + 1.5, 2, k * 8 + 1.5, 2 + long), fill=INK, width=int((2.2 if k % 8 == 0 else 1.4) * SCALE))
    for k in range(4):
        d.text(((k * 64 + 18) * SCALE, 22 * SCALE), str(k + 1), font=font(15), fill=(210, 40, 30, 255) if k == 3 else INK, anchor="mm")
    return shrink(img)


def siding():
    """The shed's red boards."""
    img = planks(128, 128, 5, [(206, 66, 46), (192, 54, 40), (214, 78, 54)], 81, gap=(96, 22, 20))
    d = ImageDraw.Draw(img)
    for x in range(5):
        for y in (8, 118):
            px = (x + 0.5) * 128 / 5
            d.ellipse((px - 2, y - 2, px + 2, y + 2), fill=(120, 32, 26, 255))
    return img


def corrugated():
    """A tin roof."""
    x = np.arange(64) * 2 * math.pi * 4 / 64
    v = 0.86 + 0.2 * np.sin(x) + 0.12 * np.maximum(0, np.sin(x + 0.7)) ** 8
    a = np.clip(np.array((116, 168, 170))[None, None] * v[None, :, None].repeat(64, 0), 0, 255)
    img = shade(Image.fromarray(np.dstack([a, np.full((64, 64), 255)]).astype(np.uint8)), 0.95 + noise(64, 64, 4, 4, 91) * 0.1)
    d = ImageDraw.Draw(img)
    d.rectangle((0, 60, 63, 63), fill=(70, 112, 118, 255))
    for k in range(4):
        px = 16 * k + 4
        d.ellipse((px - 2, 54, px + 1, 57), fill=(228, 240, 236, 255))
    return img


def saw_edge():
    """A long saw blade, teeth down, along the edges of the roofs."""
    w, h = 128, 32
    img, d = canvas(w, h)
    for grow, color in ((0, INK), (1.8, (206, 212, 222, 255))):
        points = [(-9, 0), (w + 9, 0)]
        for k in range(9, -2, -1):
            points += [(k * 16 + 14 - grow, 16 - grow * 0.4), (k * 16 + 2, 30 - grow * 1.6), (k * 16 - 1 + grow * 0.4, 16 - grow * 0.4)]
        d.polygon([(x * SCALE, y * SCALE) for x, y in points], fill=color)
    d.rectangle(box(0, 0, w, 2), fill=INK), d.rectangle(box(0, 4, w, 6.5), fill=(244, 248, 250, 255)), d.rectangle(box(0, 11, w, 12.5), fill=(150, 158, 172, 255))
    return clear(shrink(img))


def shop_front():
    """The concourse between the rows: food stands and workbenches under lights, with a fan or two waiting."""
    w, h = 512, 128
    img = planks(w, h, 26, [(196, 134, 76), (182, 120, 64)], 101).resize((w * SCALE, h * SCALE), Image.BICUBIC)
    d = ImageDraw.Draw(img)
    for x in range(0, w + 1, 128):
        for grow, color in ((0, INK), (2, (150, 82, 38, 255)), (5, (200, 120, 58, 255))):
            d.rectangle(box(x - 9 + grow, 0, x + 9 - grow, h), fill=color)
    shops = (("BOLTS", (222, 52, 34, 255)), ("SNACKS", (30, 140, 134, 255)), ("TOOLS", (240, 150, 30, 255)), ("SHAKES", (40, 96, 214, 255)))
    for i, (name, color) in enumerate(shops):
        x0 = i * 128
        d.rounded_rectangle(box(x0 + 16, 46, x0 + 112, 98), 5 * SCALE, fill=INK)
        d.rounded_rectangle(box(x0 + 18, 48, x0 + 110, 98), 4 * SCALE, fill=(255, 214, 128, 255))
        ellipse(d, x0 + 64, 62, 34, 14, (255, 240, 180, 255))
        d.rectangle(box(x0 + 18, 76, x0 + 110, 79), fill=(140, 76, 34, 255))
        if i == 0:
            for k in range(4):
                c = (STEEL, YELLOW)[k % 2]
                for grow, fill in ((1.4, INK), (0, c)):
                    d.polygon([((x0 + 31 + 22 * k + (8 + grow) * math.cos(math.pi * q / 3)) * SCALE, (68 + (8 + grow) * math.sin(math.pi * q / 3)) * SCALE) for q in range(6)], fill=fill)
                ellipse(d, x0 + 31 + 22 * k, 68, 3, 3, INK)
        elif i == 1:
            for k in range(3):
                mushroom(d, x0 + 36 + 28 * k, 66, 19, (RED, (38, 176, 62, 255), YELLOW)[k])
        elif i == 2:
            hammer(d, x0 + 36, 66, 21, 0.3), wrench(d, x0 + 64, 66, 20, -0.3), hammer(d, x0 + 92, 66, 21, -0.3, head=(222, 60, 44, 255))
        else:
            for k, c in enumerate(((250, 130, 170, 255), (130, 220, 150, 255), (255, 200, 90, 255))):
                px = x0 + 36 + 28 * k
                for grow, fill in ((1.4, INK), (0, c)):
                    d.polygon([(a * SCALE, b * SCALE) for a, b in ((px - 6 - grow, 60 - grow), (px + 6 + grow, 60 - grow), (px + 4 + grow, 76), (px - 4 - grow, 76))], fill=fill)
                ellipse(d, px, 59, 6.6, 4, (255, 250, 236, 255), 1.2)
        # The counter, the striped roof over it and the name.
        d.rectangle(box(x0 + 12, 96, x0 + 116, 120), fill=INK), d.rectangle(box(x0 + 14, 98, x0 + 114, 120), fill=color)
        d.rectangle(box(x0 + 14, 98, x0 + 114, 102), fill=CREAM)
        for k in range(8):
            c = color if k % 2 == 0 else CREAM
            d.rounded_rectangle(box(x0 + 12 + 13 * k, 34, x0 + 25 + 13 * k, 54), 6 * SCALE, fill=INK)
            d.rounded_rectangle(box(x0 + 13 + 13 * k, 34, x0 + 24.6 + 13 * k, 52), 5.5 * SCALE, fill=c)
        for grow, c in ((2, INK), (0, color)):
            d.rounded_rectangle(box(x0 + 14 - grow, 9 - grow, x0 + 114 + grow, 34 + grow), 6 * SCALE, fill=c)
        lettering(img, x0 + 64, 21.5, name, 19, (CREAM,), 3, 0.02, 1.6)
    return shrink(img)


def shed_wall():
    """The side of a workshop: red boards, white beams, a wide lit window with tools in it."""
    w = 256
    img = siding().resize((w * SCALE,) * 2, Image.BICUBIC)
    img.paste(siding().resize((w // 2 * SCALE,) * 2, Image.BICUBIC).crop((0, 0, w // 2 * SCALE, w // 2 * SCALE)), (0, 0))
    tile = siding().resize((w // 2 * SCALE,) * 2, Image.BICUBIC)
    for x in (0, 1):
        for y in (0, 1):
            img.paste(tile, (x * w // 2 * SCALE, y * w // 2 * SCALE))
    d = ImageDraw.Draw(img)

    def bar(x0, y0, x1, y1, width=13):
        for grow, color in ((3, INK), (0, (232, 222, 200, 255)), (-5, (255, 250, 234, 255))):
            d.line(box(x0, y0, x1, y1), fill=color, width=int((width + grow) * SCALE))
    bar(4, 250, 118, 136), bar(138, 136, 252, 250)
    for y in (0, 128, 256):
        bar(0, y, w, y)
    for x in (0, 128, 256):
        bar(x, 128 if x == 128 else 0, x, w)
    for grow, color in ((9, INK), (6, (255, 250, 234, 255)), (1.5, INK), (0, (255, 214, 116, 255))):
        d.rounded_rectangle(box(46 - grow, 34 - grow, 210 + grow, 104 + grow), 8 * SCALE, fill=color)
    ellipse(d, 128, 66, 70, 26, (255, 240, 176, 255))
    hammer(d, 80, 70, 50, 0.25), wrench(d, 128, 70, 50, 0.1), hand_saw(d, 176, 72, 52)
    d.rectangle(box(100, 34, 104, 104), fill=INK), d.rectangle(box(152, 34, 156, 104), fill=INK)
    return shrink(img)


def toolbox():
    """A dugout is an open toolbox: a bench in the shade, with helmets on hooks and hammers and bats in a rack."""
    img, d = canvas(256, 64, (92, 30, 26, 255))

    def rect(x0, y0, x1, y1, color, r=0):
        d.rounded_rectangle(box(x0, y0, x1, y1), r * SCALE, fill=color)
    for x in range(0, 256, 32):
        rect(x, 0, x + 30, 64, (108, 38, 32, 255))
    rect(0, 0, 256, 9, (54, 20, 20, 255)), rect(0, 58, 256, 64, (86, 90, 104, 255))
    rect(18, 40, 172, 46, INK, 1), rect(19, 41, 171, 45, (232, 172, 98, 255), 1)
    for x in (28, 92, 156):
        rect(x, 46, x + 5, 59, (120, 128, 144, 255))
    rect(22, 14, 152, 17, STEEL)
    for i, x in enumerate(range(32, 146, 17)):
        color = (BRO_GREEN, BRO_RED, BRO_BLUE)[i % 3]
        ellipse(d, x, 24, 6.4, 6, color, 1), rect(x - 6, 26, x + 6, 30, CREAM, 2)
    for k in range(3):
        hammer(d, 188 + 15 * k, 40, 30, 0, line=1.0)
    for k in range(3):
        rect(228 + 8 * k, 22, 232 + 8 * k, 56, INK, 2), rect(228.8 + 8 * k, 23, 231.2 + 8 * k, 56, (238, 184, 106, 255), 1)
    rect(178, 48, 252, 51, STEEL)
    return shrink(img)


def pennant():
    """Three flags in the Bros.' colors, side by side, with a hammer on each."""
    img, d = canvas(192, 64)
    for k, color in enumerate((BRO_GREEN, BRO_RED, BRO_BLUE)):
        x = 64 * k
        for grow, fill in ((0, INK), (2, color)):
            d.polygon([(a * SCALE, b * SCALE) for a, b in ((x + grow, 2 + grow), (x + 63 - grow * 2.4, 32), (x + grow, 62 - grow))], fill=fill)
        hammer(d, x + 20, 32, 26, 0.0, line=1.0)
    return clear(shrink(img))


def shingles():
    w = 128
    img, d = canvas(w, w, (40, 74, 92, 255))
    rng = np.random.default_rng(121)
    for r in range(8, -1, -1):
        for k in range(-1, 6):
            x, y = k * 25.6 + 12.8 * (r % 2), r * 16 - 16
            tone = 0.92 + 0.16 * np.random.default_rng((r % 8) * 5 + k % 5).random()
            for grow, base in ((0, (32, 60, 78)), (1.4, (112, 160, 176)), (3, (84, 134, 154))):
                d.rounded_rectangle(box(x + grow, y - 6, x + 25.6 - grow, y + 22 - grow * 1.2), 5 * SCALE, fill=tuple(int(v * tone) for v in base) + (255,))
    del rng
    return shrink(img)


def leather():
    """The work glove."""
    w = 128
    a = np.array((226, 168, 92))[None, None] * (0.9 + 0.12 * noise(w, w, 7, 7, 131) + 0.08 * noise(w, w, 40, 40, 132))[..., None]
    img = Image.fromarray(np.dstack([np.clip(a, 0, 255), np.full((w, w), 255)]).astype(np.uint8))
    d = ImageDraw.Draw(img)
    for x in (32, 96):
        for y in range(2, w, 12):
            d.line((x, y, x, y + 6), fill=(255, 226, 160, 255), width=3)
            d.line((x + 3, y, x + 3, y + 6), fill=(158, 98, 44, 255), width=1)
    return img


def cuff():
    img, d = canvas(64, 64, BRO_RED)
    for y in (12, 34):
        d.rectangle(box(0, y, 64, y + 10), fill=CREAM)
    return shade(shrink(img), 0.95 + noise(64, 64, 20, 20, 133) * 0.1)


def brick_block():
    """A Brick Block."""
    w = 64
    img, d = canvas(w, w, (64, 26, 12, 255))
    for r in range(4):
        for k in range(-1, 3):
            x = k * 32 + (0 if r % 2 else 16)
            for inset, color in ((1, (252, 176, 104, 255)), (2.6, (214, 106, 46, 255)), (4.4, (228, 122, 56, 255))):
                d.rounded_rectangle(box(x + inset, r * 16 + inset, x + 32 - inset * 0.8, r * 16 + 16 - inset * 0.8), 2 * SCALE, fill=color)
    return shrink(img)


def question_block():
    w = 64
    img, d = canvas(w, w, INK)
    for inset, color in ((1.5, (255, 238, 140, 255)), (4, (236, 150, 20, 255)), (5.5, (255, 192, 36, 255))):
        d.rounded_rectangle(box(inset, inset, w - inset, w - inset), 6 * SCALE, fill=color)
    for x in (10, 54):
        for y in (10, 54):
            ellipse(d, x, y, 2.6, 2.6, (150, 84, 12, 255))
    lettering(img, 32, 32, "?", 44, ((255, 255, 255, 255),), 0, 0, 2.4)
    return shrink(img)


def bark():
    img = planks(64, 64, 3, [(150, 94, 52), (134, 82, 44)], 141, vertical=False, gap=(74, 40, 20))
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(142)
    for _ in range(14):
        x, y = rng.integers(0, 64), rng.integers(0, 64)
        d.line((x, y, x + rng.integers(6, 18), y), fill=(92, 52, 26, 255))
    return img


def log_end():
    img, d = canvas(64, 64)
    for r, color in ((31.5, INK), (30, (150, 94, 52, 255)), (25, (250, 208, 142, 255)), (20, (222, 164, 94, 255)), (18, (246, 200, 132, 255)),
                     (12, (222, 164, 94, 255)), (10, (246, 200, 132, 255)), (4.5, (206, 144, 78, 255))):
        ellipse(d, 32, 32, r, r, color)
    return clear(shrink(img))


def big_sign():
    """The park's name on a plank, with a hammer through it."""
    w, h = 512, 256
    img, d = canvas(w, h)
    wood = planks(w, h, 7, [(240, 186, 108), (226, 166, 88)], 151, vertical=False, gap=(150, 90, 40)).resize(img.size, Image.BICUBIC)
    for inset, r, color in ((0, 26, INK), (4, 23, (222, 60, 44, 255)), (13, 16, INK)):
        d.rounded_rectangle(box(14 + inset, 46 + inset, w - 14 - inset, h - 6 - inset), r * SCALE, fill=color)
    mask = Image.new("L", img.size)
    ImageDraw.Draw(mask).rounded_rectangle(box(30, 62, w - 30, h - 22), 14 * SCALE, fill=255)
    img.paste(wood, (0, 0), mask)
    for x in (44, w - 44):
        for y in (76, h - 36):
            ellipse(d, x, y, 6, 6, STEEL, 2), ellipse(d, x - 1.5, y - 2, 2.4, 2, (255, 255, 255, 255))
    hammer(d, 442, 92, 150, 0.45, line=3.4)
    lettering(img, 212, 94, "HAMMER BROS.", 47, (BRO_GREEN, BRO_RED, BRO_BLUE, YELLOW), 4, 0.04, line=4, rim=3.4)
    lettering(img, 256, 178, "TOOLSHED", 86, (YELLOW, ORANGE), 4, 0.03, line=5, rim=4)
    return clear(shrink(img))


def adverts():
    """Four painted boards, side by side."""
    w, h = 512, 128
    img, d = canvas(w, h, INK)
    boards = (((36, 110, 200, 255), "BRO & BRO", "BUILDERS"), ((196, 44, 34, 255), "FIRE BRO", "WELDING"), ((250, 196, 50, 255), "BULLET BILL", "DELIVERY"), ((36, 146, 92, 255), "KOOPA", "SHELLWORKS"))
    for i, (color, top, low) in enumerate(boards):
        x = i * 128
        d.rounded_rectangle(box(x + 2, 2, x + 126, 126), 8 * SCALE, fill=CREAM), d.rounded_rectangle(box(x + 6, 6, x + 122, 122), 6 * SCALE, fill=color)
        if i == 0:
            hammer(d, x + 50, 40, 52, -0.6), hammer(d, x + 78, 40, 52, 0.6)
        elif i == 1:
            for r, c in ((26, INK), (24, (255, 120, 30, 255)), (15, (255, 226, 90, 255))):
                ellipse(d, x + 64, 44, r * 0.8, r, c)
            eyes(d, x + 64, 47, 17)
        elif i == 2:
            d.rounded_rectangle(box(x + 30, 20, x + 86, 60), 20 * SCALE, fill=INK), d.rectangle(box(x + 60, 20, x + 86, 60), fill=INK), d.rectangle(box(x + 90, 17, x + 99, 63), fill=INK)
            ellipse(d, x + 46, 35, 5, 7, (255, 255, 255, 255)), ellipse(d, x + 45, 36, 2, 4, INK)
            d.arc(box(x + 32, 36, x + 60, 54), 20, 100, fill=(255, 255, 255, 255), width=3 * SCALE)
        else:
            d.pieslice(box(x + 34, 14, x + 94, 78), 180, 360, fill=INK), d.pieslice(box(x + 37, 17, x + 91, 75), 180, 360, fill=(80, 206, 70, 255))
            d.rounded_rectangle(box(x + 32, 44, x + 96, 60), 8 * SCALE, fill=INK), d.rounded_rectangle(box(x + 35, 46, x + 93, 57), 6 * SCALE, fill=CREAM)
        lettering(img, x + 64, 81, top, 15 if len(top) > 9 else 18, (CREAM,), 2, 0.02, 1.8), lettering(img, x + 64, 104, low, 19 if len(low) < 9 else 17, (YELLOW if i != 2 else CREAM,), 2, 0.02, 1.8)
    return shrink(img)


SLATE_COLOR, TOTAL_COLOR, BOARD_COLOR = (255, 248, 226, 255), (255, 214, 96, 255), (38, 92, 96, 255)


def scoreboard():
    """The scoreboard on the shed, with the digits and lamps for the game under it. All places are those of the Pinthouse's,
    so that the game writes on both the same way."""
    width, height = SCOREBOARD
    img, d = canvas(width, height, INK)
    s = SCALE
    for inset, r, fill in ((2, 10, (222, 60, 44, 255)), (4, 9, (248, 106, 78, 255)), (6, 8, (222, 60, 44, 255)), (9, 6, INK), (11, 5, BOARD_COLOR)):
        d.rounded_rectangle(box(inset, inset, width - inset, height - inset), r * s, fill=fill)
    for i, (x, label) in enumerate(zip(SLATES, "123456789RHE")):
        lettering(img, x + SLATE[0] / 2, 22, label, 16, ((255, 236, 170, 255) if i < 9 else (255, 180, 70, 255),), 0, 0, 1.6)
    for y, name, color in zip(SLATE_ROWS, ("GUEST", "HOME"), ((110, 206, 255, 255), (140, 230, 110, 255))):
        lettering(img, 82, y + SLATE[1] / 2, name, 27, (color,), 3, 0.03, 2.2)
        for i, x in enumerate(SLATES):
            d.rounded_rectangle(box(x, y, x + SLATE[0], y + SLATE[1]), 4 * s, fill=INK)
            d.rounded_rectangle(box(x + 1.2, y + 1.2, x + SLATE[0] - 1.2, y + SLATE[1] - 1.2), 3 * s, fill=TOTAL_COLOR if i > 8 else SLATE_COLOR)
    for label, (x, _) in LAMPS.items():
        lettering(img, x - {"BALL": 32, "STRIKE": 40, "OUT": 28}[label], LAMP_Y + LAMP / 2, label, 15, (CREAM,), 0, 0, 1.4)
    out = Image.new("RGBA", (width, height + DIGIT_HEIGHT), BOARD_COLOR)
    out.paste(shrink(img), (0, 0))
    x = 0
    for size in (DIGIT, NARROW_DIGIT):
        for ink, paper in (((40, 48, 96, 255), SLATE_COLOR), ((190, 34, 26, 255), TOTAL_COLOR)):
            for digit in "0123456789":
                cell, pen = canvas(20, DIGIT_HEIGHT, paper)
                pen.text((10 * s, DIGIT_HEIGHT / 2 * s), digit, font=font(23), fill=ink, anchor="mm")
                cell = cell.crop((int(2.5 * s), 0, int(17.5 * s), DIGIT_HEIGHT * s))
                out.paste(cell.resize((size, DIGIT_HEIGHT), Image.LANCZOS), (x, height))
                x += size
    for k, color in enumerate(((20, 50, 54, 255), (90, 232, 90, 255), (255, 214, 40, 255), (255, 70, 50, 255))):
        cell, pen = canvas(LAMP, LAMP, BOARD_COLOR)
        ellipse(pen, LAMP / 2, LAMP / 2, 4.6, 4.6, color, 1.3)
        if k:
            ellipse(pen, LAMP / 2 - 1.4, LAMP / 2 - 1.6, 1.3, 1.1, (255, 255, 255, 255))
        out.paste(shrink(cell), (x + LAMP * (k % 2), height + LAMP * (k // 2)))
    off = out.crop((x, height, x + LAMP, height + LAMP))
    for left, count in LAMPS.values():
        for k in range(count):
            out.paste(off, (left + (LAMP + 3) * k, LAMP_Y))
    return out


def glow():
    """The light around a lamp that is on."""
    w = 64
    y, x = np.mgrid[0:w, 0:w] - (w - 1) / 2
    r = np.hypot(x, y) / (w / 2)
    rays = 1 + 0.25 * np.cos(8 * np.arctan2(y, x))
    alpha = np.clip(1 - r / np.minimum(1, 0.8 * rays), 0, 1) ** 1.3 * 255
    core = np.clip(1.3 - r * 2.6, 0, 1)[..., None]
    rgb = np.array([255, 196, 50]) * (1 - core) + np.array([255, 255, 226]) * core
    return Image.fromarray(np.dstack([rgb, np.where(r < 0.26, 255, alpha)]).astype(np.uint8))


def houses():
    """Workshops on far hills, a little pale."""
    w, h = 512, 64
    img, d = canvas(w, h)
    line = (74, 104, 116, 255)
    for x, rx, ry, color in ((60, 90, 34, (142, 196, 142, 255)), (210, 110, 42, (126, 184, 138, 255)), (380, 100, 32, (142, 196, 142, 255)), (480, 80, 38, (126, 184, 138, 255))):
        for ox in (0, -w, w):
            ellipse(d, x + ox, h, rx, ry, color, 1.2, line)
    for x, y, bw, bh, wall, roof, chimney in ((30, 38, 26, 16, (238, 206, 166), (206, 106, 86), 1), (78, 42, 20, 14, (214, 226, 222), (96, 150, 166), 0), (150, 36, 24, 18, (240, 216, 176), (96, 150, 166), 1),
                                              (204, 30, 34, 20, (222, 128, 104), (110, 128, 146), 1), (256, 40, 22, 16, (238, 206, 166), (206, 106, 86), 0), (330, 42, 24, 16, (214, 226, 222), (206, 106, 86), 1),
                                              (388, 38, 30, 18, (240, 216, 176), (96, 150, 166), 1), (450, 34, 26, 18, (222, 128, 104), (110, 128, 146), 0)):
        if chimney:
            d.rectangle(box(x + bw * 0.2, y - 17, x + bw * 0.2 + 5, y), fill=line), d.rectangle(box(x + bw * 0.2 + 1, y - 16, x + bw * 0.2 + 4, y), fill=(196, 110, 92, 255))
            for k in range(3):
                ellipse(d, x + bw * 0.2 + 4 + 3 * k, y - 20 - 4 * k, 2.4 + k, 2 + k * 0.8, (246, 248, 246, 255))
        d.rectangle(box(x - bw / 2 - 1, y - 1, x + bw / 2 + 1, y + bh), fill=line), d.rectangle(box(x - bw / 2, y, x + bw / 2, y + bh), fill=(*wall, 255))
        d.polygon([(a * SCALE, b * SCALE) for a, b in ((x - bw / 2 - 4, y + 1), (x + bw / 2 + 4, y + 1), (x, y - 12))], fill=line)
        d.polygon([(a * SCALE, b * SCALE) for a, b in ((x - bw / 2 - 2, y), (x + bw / 2 + 2, y), (x, y - 10))], fill=(*roof, 255))
        for k in (-1, 1):
            d.rectangle(box(x + k * bw / 4 - 2, y + 4, x + k * bw / 4 + 2, y + 9), fill=(255, 236, 160, 255))
    return clear(shrink(img), line)


def own_textures():
    oak = [(236, 176, 104), (222, 158, 86)]
    return {
        "bricks": bricks(), "arch": arch(), "tunnel": tunnel(), "lumber": lumber(), "logs": logs(), "toolbox": toolbox(), "pennant": pennant(), "pegboard": pegboard(), "hazard": hazard(),
        "tread_plate": tread_plate(), "sawdust": sawdust(), "saw_blade": saw_blade(), "bolt": bolt(), "grass_mat": cutting_mat(), "tape": tape(),
        "siding": siding(), "corrugated": corrugated(), "saw_edge": saw_edge(), "shop_front": shop_front(), "shed_wall": shed_wall(),
        "shingles": shingles(), "leather": leather(), "cuff": cuff(), "brick_block": brick_block(), "question_block": question_block(),
        "bark": bark(), "log_end": log_end(), "big_sign": big_sign(), "adverts": adverts(), "scoreboard": scoreboard(), "glow": glow(),
        "houses": houses(), "grass_edge": grass_edge(),
        "steel": metal((184, 192, 206)), "dark_steel": metal((104, 112, 130)), "red_metal": metal((222, 60, 44)), "yellow_metal": metal((250, 190, 40)),
        "red": paint((222, 60, 44)), "yellow": paint((250, 196, 40)), "teal": paint((52, 146, 142)), "cream": paint((250, 238, 210)),
        "bench": planks(128, 128, 4, oak, 161, vertical=False), "post": planks(64, 64, 2, oak, 162),
        "dark_wood": planks(128, 128, 4, [(158, 92, 48), (142, 78, 38)], 163),
    }


if __name__ == "__main__":
    import sys
    images = own_textures()
    sheet, x, y, high = Image.new("RGB", (1560, 1500), (120, 60, 120)), 0, 0, 0
    for img in images.values():
        if x + img.width > sheet.width:
            x, y, high = 0, y + high + 6, 0
        sheet.paste(img, (x, y), img)
        x, high = x + img.width + 6, max(high, img.height)
    sheet.save(sys.argv[1])
