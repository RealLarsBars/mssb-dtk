"""Capitals and digits cut by hand, for the signs of the Pianta Pinthouse. No font: every letter is drawn here.

Like the signs of the game's own parks, a word is packed tightly, its top and foot follow curves, and no two copies of a
letter are the same.
"""

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

# For each: its width, its outline, and its holes. The height is 1, and y is down.
_P_HOLE = [(.34, .21), (.43, .20), (.48, .30), (.43, .41), (.35, .42)]
GLYPHS = {
    "A": (.86, [(.27, .00), (.61, .02), (.88, .98), (.55, 1.0), (.51, .82), (.35, .81), (.31, 1.0), (.00, .97)], [[(.42, .30), (.49, .59), (.37, .58)]]),
    "B": (.74, [(.00, .02), (.44, .00), (.64, .09), (.68, .28), (.59, .46), (.73, .60), (.74, .84), (.54, 1.0), (.03, .98)],
          [[(.32, .21), (.41, .20), (.43, .28), (.40, .36), (.32, .37)], [(.32, .60), (.42, .59), (.45, .68), (.41, .78), (.33, .78)]]),
    "C": (.73, [(.27, .01), (.68, .00), (.73, .30), (.46, .27), (.35, .37), (.33, .61), (.43, .73), (.72, .68), (.70, .97), (.25, 1.0), (.03, .78), (.00, .28)], []),
    "E": (.65, [(.00, .02), (.64, .00), (.61, .28), (.33, .28), (.33, .37), (.57, .35), (.55, .62), (.33, .62), (.34, .72), (.66, .69), (.65, 1.0), (.03, .98)], []),
    "F": (.63, [(.00, .02), (.65, .00), (.61, .29), (.33, .29), (.33, .41), (.57, .39), (.55, .66), (.33, .67), (.36, 1.0), (.03, .98)], []),
    "G": (.79, [(.27, .01), (.69, .00), (.74, .29), (.45, .27), (.35, .37), (.33, .62), (.41, .73), (.49, .72), (.49, .63), (.40, .63), (.41, .42), (.79, .41),
                (.78, .90), (.56, 1.0), (.23, .99), (.02, .77), (.00, .28)], []),
    "H": (.80, [(.00, .00), (.33, .02), (.31, .34), (.49, .34), (.47, .00), (.81, .02), (.78, 1.0), (.46, .98), (.49, .62), (.31, .63), (.34, 1.0), (.02, .98)], []),
    "I": (.36, [(.00, .02), (.37, .00), (.33, .50), (.36, 1.0), (.01, .98), (.04, .50)], []),
    "K": (.83, [(.00, .02), (.33, .00), (.32, .33), (.47, .00), (.82, .03), (.59, .46), (.86, .97), (.50, 1.0), (.34, .67), (.35, 1.0), (.02, .98)], []),
    "L": (.60, [(.00, .00), (.34, .02), (.33, .71), (.62, .67), (.61, 1.0), (.02, .98)], []),
    "M": (1.02, [(.05, .00), (.36, .02), (.51, .40), (.67, .00), (.97, .02), (1.03, 1.0), (.71, .98), (.69, .53), (.59, .83), (.43, .84), (.33, .53), (.31, 1.0), (.00, .98)], []),
    "N": (.83, [(.00, .02), (.31, .00), (.53, .49), (.50, .02), (.83, .00), (.81, 1.0), (.51, .98), (.29, .52), (.33, 1.0), (.02, .98)], []),
    "O": (.84, [(.25, .02), (.60, .00), (.80, .21), (.85, .68), (.63, .99), (.23, 1.0), (.03, .77), (.00, .28)], [[(.37, .27), (.48, .28), (.53, .40), (.52, .65), (.45, .74), (.36, .72), (.31, .60), (.31, .37)]]),
    "P": (.72, [(.00, .02), (.43, .00), (.66, .09), (.74, .30), (.65, .52), (.46, .64), (.35, .64), (.38, 1.0), (.03, .98)], [_P_HOLE]),
    "R": (.79, [(.00, .02), (.43, .00), (.66, .09), (.73, .30), (.62, .53), (.81, .97), (.47, 1.0), (.35, .67), (.37, 1.0), (.03, .98)], [_P_HOLE]),
    "S": (.72, [(.25, .01), (.66, .00), (.69, .29), (.42, .25), (.34, .31), (.39, .38), (.62, .45), (.74, .65), (.67, .89), (.46, 1.0), (.03, .98), (.00, .69),
                (.31, .75), (.40, .69), (.35, .62), (.12, .54), (.00, .35), (.07, .11)], []),
    "T": (.75, [(.00, .03), (.77, .00), (.73, .30), (.53, .28), (.57, 1.0), (.21, .98), (.24, .28), (.02, .31)], []),
    "U": (.80, [(.00, .02), (.34, .00), (.33, .60), (.38, .71), (.45, .71), (.49, .60), (.46, .02), (.81, .00), (.78, .72), (.59, .98), (.22, 1.0), (.03, .76)], []),
    "W": (1.10, [(.00, .02), (.32, .00), (.38, .49), (.46, .14), (.64, .14), (.72, .49), (.80, .00), (1.11, .02), (.94, 1.0), (.64, .98), (.55, .60), (.46, 1.0), (.15, .98)], []),
    "Y": (.82, [(.00, .02), (.35, .00), (.42, .30), (.50, .02), (.84, .00), (.57, .62), (.60, 1.0), (.25, .98), (.27, .63)], []),
    "0": (.70, [(.21, .02), (.50, .00), (.67, .21), (.70, .70), (.52, .99), (.19, 1.0), (.02, .77), (.00, .28)], [[(.31, .27), (.39, .28), (.41, .40), (.41, .65), (.36, .74), (.30, .70), (.28, .40)]]),
    "1": (.43, [(.12, .03), (.42, .00), (.40, .50), (.43, 1.0), (.09, .98), (.12, .36), (.00, .39), (.00, .16)], []),
    "2": (.70, [(.04, .07), (.41, .00), (.65, .12), (.68, .38), (.42, .70), (.70, .68), (.69, 1.0), (.00, .98), (.02, .70), (.35, .38), (.31, .28), (.03, .35)], []),
    "3": (.69, [(.02, .02), (.60, .00), (.66, .20), (.54, .46), (.69, .62), (.67, .86), (.46, 1.0), (.02, .98), (.00, .69), (.31, .73), (.37, .65), (.32, .60), (.14, .61),
                (.13, .37), (.32, .37), (.34, .29), (.02, .31)], []),
    "4": (.71, [(.28, .00), (.61, .02), (.59, .52), (.71, .51), (.70, .77), (.60, .77), (.62, 1.0), (.30, .98), (.31, .78), (.00, .78), (.00, .55)], [[(.33, .33), (.32, .54), (.21, .54)]]),
    "5": (.69, [(.06, .02), (.63, .00), (.60, .29), (.35, .28), (.34, .36), (.53, .36), (.68, .53), (.67, .82), (.46, 1.0), (.03, .98), (.00, .69), (.30, .73), (.37, .66), (.32, .60), (.05, .63)], []),
    "6": (.69, [(.27, .02), (.60, .00), (.58, .27), (.42, .28), (.36, .37), (.51, .36), (.68, .53), (.67, .84), (.48, 1.0), (.20, .98), (.02, .78), (.00, .30)], [[(.33, .60), (.40, .59), (.41, .76), (.33, .77)]]),
    "7": (.67, [(.00, .02), (.67, .00), (.65, .29), (.44, 1.0), (.10, .98), (.32, .30), (.02, .33)], []),
    "8": (.69, [(.20, .02), (.48, .00), (.64, .14), (.63, .35), (.56, .47), (.69, .62), (.67, .86), (.50, 1.0), (.18, .98), (.02, .86), (.00, .62), (.12, .48), (.05, .36), (.05, .13)],
          [[(.29, .22), (.39, .21), (.39, .35), (.30, .36)], [(.28, .60), (.40, .59), (.41, .77), (.29, .78)]]),
}
GLYPHS["9"] = (.69, [(.69 - x, 1 - y) for x, y in GLYPHS["6"][1]], [[(.69 - x, 1 - y) for x, y in GLYPHS["6"][2][0]]])


def _dense(points, step=0.06):
    """More points on the lines, so that they can bend."""
    out = []
    for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]):
        count = max(1, int(np.hypot(x1 - x0, y1 - y0) / step))
        out += [(x0 + (x1 - x0) * k / count, y0 + (y1 - y0) * k / count) for k in range(count)]
    return out


def cut_word(size, text, left, right, top, foot, scale, seed=1, gap=0.06, wobble=0.014, swap=None, middle=False, stretch=1.35):
    """The shape of a word. left, right: where it may be. top, foot: a number, or a function of how far along the word it is, from
    0 to 1. gap, wobble: the space between letters, and how far their corners are off, in letter heights. swap: other glyphs for
    letters, by their place. middle: in the middle instead of on the left. stretch: how wide letters may get to fill the room.
    Gives the shape and where each letter is."""
    rng = np.random.default_rng(seed)
    top_at = top if callable(top) else lambda u: top
    foot_at = foot if callable(foot) else lambda u: foot
    glyphs = [(swap or {}).get(i, GLYPHS.get(c)) for i, c in enumerate(text)]
    widths = [glyph[0] + gap if glyph else 0.42 for glyph in glyphs]
    # A letter is as wide as it is high there.
    middles = (np.cumsum(widths) - np.array(widths) / 2) / sum(widths)
    widths = [w * (foot_at(u) - top_at(u)) for w, u in zip(widths, middles)]
    wide = min((right - left) / sum(widths), stretch)
    at = (left + right - sum(widths) * wide) / 2 if middle else left
    first, length = at, sum(widths) * wide
    shape = Image.new("L", size)
    places = []
    for glyph, w in zip(glyphs, widths):
        if glyph:
            outline, holes = glyph[1:]
            unit = w * wide / (glyph[0] + gap)
            lean = rng.uniform(-0.05, 0.05)
            cell = Image.new("L", size)
            d = ImageDraw.Draw(cell)
            for points, fill in [(outline, 255)] + [(hole, 0) for hole in holes]:
                loose = [(x + rng.uniform(-wobble, wobble), y + rng.uniform(-wobble, wobble) * (0.4 if fill else 1)) for x, y in points]
                bent = []
                for x, y in _dense(loose):
                    px = at + (x + gap / 2 + lean * (0.5 - y)) * unit
                    u = (px - first) / length
                    bent.append((px * scale, (top_at(u) + (foot_at(u) - top_at(u)) * y) * scale))
                d.polygon(bent, fill=fill)
            shape = ImageChops.lighter(shape, cell)
            places.append((at, at + w * wide))
        else:
            places.append(None)
        at += w * wide
    # A knife rounds the corners a little.
    height = foot_at(0.5) - top_at(0.5)
    return shape.filter(ImageFilter.GaussianBlur(height * 0.022 * scale)).point(lambda v: max(0, min(255, (v - 128) * 6 + 128))), places


def grow(shape, distance):
    """The shape with an edge around it."""
    soft = shape
    left = int(distance)
    while left > 0:
        step = min(left, 6)
        soft = soft.filter(ImageFilter.MaxFilter(2 * step + 1))
        left -= step
    return soft.filter(ImageFilter.GaussianBlur(distance * 0.3)).point(lambda v: max(0, min(255, (v - 128) * 5 + 128)))
