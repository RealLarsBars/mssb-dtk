#!/usr/bin/env python3
"""Make the letters of the Mods menu out of the words in the game's own menu pictures.

    python tools/mods/build_menu_font.py GLYPHS PANORAMA [--version GYQE01]

The game's menu words are pictures, so new words need letters cut out of them. GLYPHS and PANORAMA are the two unpacked
picture files that the main menu uses (UI_TAG_GLYPH_SHEETS and MENU_UI_TAG_COMMON_TEXTURES). The result is
build/<VERSION>/include/mods/menu_font.inc, which holds game art: never commit it.

Needs numpy and scipy.
"""

import argparse
import struct
from pathlib import Path

import numpy as np
from scipy import ndimage

ROOT = Path(__file__).resolve().parents[2]

CAPITAL_HEIGHT = 17  # of the finished letters, in pixels
ABOVE = 4  # room over the capitals
BELOW = 8  # and under them
MARGIN = 3  # on both sides, for the outline
OUTLINE = 1.7
GAP = 1
SHEET_WIDTH = 512
SLANT = 0.2

# Where each letter comes from: the picture, the word in it, the brightness that separates its letters, and the rows
# that its capitals cover. A None top means that the letter's own height is the capital height.
PLAIN = [
    ("Mario", 0),
    ("Luigi", 1),
    ("Donkey Kong", 2),
    ("Diddy Kong", 3),
    ("Peach", 4),
    ("Daisy", 5),
    ("Yoshi", 6),
    ("Baby Mario", 7),
    ("Bowser", 9),
    ("Wario", 10),
    ("Waluigi", 11),
    ("Toad", 13),
    ("Toadette", 15),
    ("Shy Guy", 16),
    ("Bowser Jr.", 19),
    ("Red Pianta", 22),
    ("Blue Noki", 24),
    ("Hammer Bro", 27),
    ("Purple Toad", 60),
    ("Dixie Kong", 67),
    ("Fire Bro", 80),
]
CAPITALS = [
    ("MAP", 372),
    ("Clamber", 294),
    ("Exit", 363),
    ("OK", 275),
    ("Quick Throw", 307),
    ("NEXT", 432),
]
VALUES = [
    ("AUTO", 345),
    ("View Rules", 347),
    ("#Innings", 252),
    ("10", 352),
    ("20", 353),
    ("30", 354),
    ("40", 355),
    ("50", 356),
    ("6", 220),
    ("7", 129),
    ("8", 222),
    ("9", 130),
]
SLANTED = [
    ("Select Ball Park", 33),
    ("Select Options", 34),
    ("Results", 37),
    ("Records", 38),
    ("Select Level", 39),
    ("Mission Check", 40),
    ("Total Results", 41),
    ("Select Player", 42),
    ("Select Minigame", 44),
    ("Scout Flags", 52),
    ("Game Options", 53),
    ("Swap Positions", 303),
    ("Select Data", 304),
    ("Team Members", 306),
]
FAVORITE_PICTURE = 61  # of PANORAMA: its third word is the only one with an f and a v

# The words come in three weights. The letters of one set are brought to the weight of its own words: their width, and how
# much thinner their upright and level strokes get, in pixels of the finished letter (less than 0 is thicker).
WIDE_TO_PLAIN = (0.76, 0.6, 1.2)
CO_TO_PLAIN = (0.84, 0.0, 0.3)  # C and O come from words with thinner strokes
VALUE_TO_PLAIN = (0.82, 0.2, 0.5)
WIDE_TO_SLANTED = (0.86, 0.0, 0.0)
PLAIN_TO_SLANTED = (1.08, -1.0, -0.3)
FAVORITE_TO_PLAIN = (0.80, 0.5, 0.5)

LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghiklmnoprstuvwxy"
CHARACTERS = LETTERS + "0123456789.,'-"  # the slanted set has only the letters


class Pictures:
    """The textures of one of the game's 2D menu files, as brightness times opacity from 0 to 1."""

    def __init__(self, path: Path) -> None:
        self.data = path.read_bytes()
        self.start = struct.unpack_from(">I", self.data)[0]

    def get(self, index: int) -> np.ndarray:
        record = self.start + index * 0x20
        pixels, palette = struct.unpack_from(">II", self.data, record + 4)
        height, width = struct.unpack_from(">HH", self.data, record + 0xC)
        picture_format, entries, palette_format = (
            self.data[record + 0x1B],
            struct.unpack_from(">H", self.data, record + 0x1C)[0],
            self.data[record + 0x1E],
        )
        blocks_x = (width + 7) // 8
        rows = 8 if picture_format == 8 else 4
        blocks_y = (height + rows - 1) // rows
        if picture_format not in (8, 9) or palette_format not in (0, 2):
            raise ValueError(f"picture {index} has an unexpected format: {picture_format}/{palette_format}")
        raw = np.frombuffer(self.data, np.uint8, blocks_x * blocks_y * 32, self.start + pixels)
        if picture_format == 8:
            raw = np.stack([raw >> 4, raw & 15], 1).reshape(-1)
        indices = raw.reshape(blocks_y, blocks_x, rows, 8).swapaxes(1, 2).reshape(blocks_y * rows, blocks_x * 8)
        colors = np.frombuffer(self.data, ">u2", entries, self.start + palette).astype(int)
        if palette_format == 0:  # IA8
            values = (colors >> 8) / 255.0 * ((colors & 255) / 255.0)
        else:  # RGB5A3
            opaque = np.stack([colors >> shift & 31 for shift in (10, 5, 0)]).max(0) / 31.0
            faded = np.stack([colors >> shift & 15 for shift in (8, 4, 0)]).max(0) / 15.0 * ((colors >> 12 & 7) / 7.0)
            values = np.where(colors & 0x8000, opaque, faded)
        return values[np.minimum(indices[:height, :width], entries - 1)]


def shear(image: np.ndarray, amount: float) -> np.ndarray:
    """Slants each row by its distance from the middle."""
    pad = 8
    height, width = image.shape
    out = np.zeros((height, width + 2 * pad))
    columns = np.arange(width + 2 * pad) - pad
    for y in range(height):
        out[y] = np.interp(columns + amount * (height / 2 - y), np.arange(width), image[y], 0, 0)
    return out


def split(image: np.ndarray, count: int, thresholds) -> list[tuple[int, int]] | None:
    """The column ranges of the letters, at the first brightness that gives the right number of them."""
    for threshold in thresholds:
        lit = np.r_[0, (image.max(0) > threshold / 255.0).astype(int), 0]
        runs = np.flatnonzero(np.diff(lit)).reshape(-1, 2)
        if len(runs) == count:
            return [tuple(run) for run in runs]
    return None


def rows_of(image: np.ndarray) -> tuple[int, int]:
    lit = np.flatnonzero(image.max(1) > 90 / 255.0)
    return lit[0], lit[-1] + 1


def drop_neighbours(image: np.ndarray) -> np.ndarray:
    """Removes the bits of the letters beside it, which touch the picture's sides."""
    labels, count = ndimage.label(image > 0.2)
    if count < 2:
        return image
    areas = ndimage.sum_labels(np.ones_like(image), labels, range(1, count + 1))
    out = image.copy()
    for i, area in enumerate(areas, 1):
        columns = np.flatnonzero((labels == i).any(0))
        if area < 0.2 * areas.max() and (columns[0] <= 1 or columns[-1] >= image.shape[1] - 2) and len(columns) <= 3:
            out[ndimage.binary_dilation(labels == i)] = 0
    return out


class Letters:
    """Letters cut from one set of words that share a size."""

    def __init__(self, sheets: Pictures, words, thresholds, slant: float = 0.0) -> None:
        self.found: dict[str, np.ndarray] = {}
        for word in words:
            text, index = word[0], word[1]
            image = shear(sheets.get(index), slant) if slant else sheets.get(index)
            letters = text.replace(" ", "")
            runs = split(image, len(letters), thresholds)
            if runs is None:
                raise ValueError(f"could not separate the letters of {text!r} (picture {index})")
            for letter, (start, end) in zip(letters, runs):
                self.found.setdefault(letter, drop_neighbours(image[:, max(start - 1, 0) : end + 1]))
        rows = [rows_of(image) for letter, image in self.found.items() if letter in "MLDKPBWTRANO"]
        self.top = float(np.median([top for top, _ in rows]))
        self.bottom = float(np.median([bottom for _, bottom in rows]))


def favorite_letters(panorama: Pictures) -> dict[str, np.ndarray]:
    line = panorama.get(FAVORITE_PICTURE)[234:254]
    line = line / line.max()
    runs = np.flatnonzero(np.diff(np.r_[0, (line.max(0) > 40 / 255.0).astype(int), 0])).reshape(-1, 2)
    words = [list(runs[0])]
    for start, end in runs[1:]:
        if start - words[-1][1] >= 5:
            words.append([start, end])
        else:
            words[-1][1] = end
    word = line[:, words[2][0] - 1 : words[2][1] + 1]
    letters = split(word, len("Favorite"), (60, 90, 120, 150, 180, 200))
    if letters is None:
        raise ValueError("could not separate the letters of 'favorite'")
    return {
        letter: drop_neighbours(word[:, max(letters[i][0] - 1, 0) : letters[i][1] + 1])
        for letter, i in (("f", 0), ("v", 2))
    }


def fit(image: np.ndarray, top: float, bottom: float) -> np.ndarray:
    """Scales a letter so that top to bottom becomes the capital height, and trims its sides."""
    scale = CAPITAL_HEIGHT / (bottom - top)
    scaled = ndimage.zoom(np.clip(image, 0, 1), scale, order=1, grid_mode=True, mode="grid-constant")
    out = np.zeros((ABOVE + CAPITAL_HEIGHT + BELOW, scaled.shape[1]))
    shift = ABOVE - round(top * scale)
    for y in range(scaled.shape[0]):
        if 0 <= y + shift < out.shape[0]:
            out[y + shift] = scaled[y]
    lit = np.flatnonzero(out.max(0) > 0.25)
    return out[:, max(lit[0] - 1, 0) : lit[-1] + 2]


def reweigh(image: np.ndarray, width: float, upright: float, level: float) -> np.ndarray:
    """Changes the width of a finished letter, and how thick its strokes are."""
    detail = 8
    large = ndimage.zoom(image, (detail, detail * width), order=1, grid_mode=True, mode="grid-constant")
    for axis, amount in ((1, upright), (0, level)):
        size = round(abs(amount) * detail)
        if size:
            shape = [1, 1]
            shape[axis] = size + 1
            large = (ndimage.grey_erosion if amount > 0 else ndimage.grey_dilation)(large, size=shape)
    if level > 0:  # back to the full height
        rows = np.flatnonzero(large.max(1) > 0.5)
        middle, scale = (rows[0] + rows[-1]) / 2, (len(rows) + level * detail) / len(rows)
        places = middle + (np.arange(large.shape[0]) - middle) / scale
        large = ndimage.map_coordinates(large, np.meshgrid(places, np.arange(large.shape[1]), indexing="ij"), order=1)
    large = np.pad(large, ((0, 0), (0, -large.shape[1] % detail)))
    small = large.reshape(image.shape[0], detail, -1, detail).mean((1, 3))
    lit = np.flatnonzero(small.max(0) > 0.25)
    return small[:, max(lit[0] - 1, 0) : lit[-1] + 2]


def build_letters(sheets: Pictures, panorama: Pictures, slanted: bool) -> list[np.ndarray]:
    low, high = (20, 40, 70, 100, 130), (150, 180, 210, 230)
    sets = [Letters(sheets, PLAIN, low), Letters(sheets, CAPITALS, low), Letters(sheets, VALUES, high)]
    if slanted:
        sets.insert(0, Letters(sheets, SLANTED, low, SLANT))
    favorite = favorite_letters(panorama)
    values = sets[-1]
    # Of VALUES, CAPITALS, PLAIN and SLANTED
    weights = (
        (WIDE_TO_SLANTED, WIDE_TO_SLANTED, PLAIN_TO_SLANTED, None)
        if slanted
        else (VALUE_TO_PLAIN, WIDE_TO_PLAIN, None)
    )

    def get(character: str) -> np.ndarray:
        if character in favorite:
            image = favorite[character]
            top, bottom = rows_of(image)
            if character == "v":
                top = bottom - (bottom - top) * 1.35
            letter = fit(image, top, bottom)
            return letter if slanted or character != "v" else reweigh(letter, *FAVORITE_TO_PLAIN)
        for letters in sets:
            if character in letters.found and character.isalnum():
                image = letters.found[character]
                top, bottom = letters.top, letters.bottom
                if letters is values or (letters is sets[-2] and character.isupper()):
                    top, bottom = rows_of(image)
                    if character == "Q":  # its tail hangs below the line
                        bottom = top + (bottom - top) * 0.85
                letter = fit(image, top, bottom)
                change = weights[len(sets) - 1 - next(i for i, other in enumerate(sets) if other is letters)]
                if change is WIDE_TO_PLAIN and character in "CO":
                    change = CO_TO_PLAIN
                return reweigh(letter, *change) if change else letter
        if character == "Z":  # an N on its side
            turned = np.rot90(get("N")[ABOVE : ABOVE + CAPITAL_HEIGHT], -1)
            lit = np.flatnonzero(turned.max(1) > 0.25)
            return fit(turned[:, ::1], lit[0], lit[-1] + 1)
        # The marks are blocks, like the game's own.
        base = ABOVE + CAPITAL_HEIGHT
        out = np.zeros((base + BELOW, 9 if character == "-" else 5))
        if character == "-":
            out[base - CAPITAL_HEIGHT // 2 - 2 : base - CAPITAL_HEIGHT // 2 + 1, 1:-1] = 1.0
            return out
        if character == "'":
            out[ABOVE : ABOVE + 5, 1:4] = 1.0
            return out
        if character in ".,":
            out[base - 3 : base, 1:4] = 1.0
            if character == ",":
                out[base : base + 2, 1:3] = 1.0
            return out
        raise ValueError(f"no letter for {character!r}")

    out = []
    for character in LETTERS if slanted else CHARACTERS:
        letter = np.pad(get(character), ((0, 0), (MARGIN + 3 * slanted, MARGIN + 3 * slanted)))
        if slanted:
            offset = [0, -SLANT * (ABOVE + CAPITAL_HEIGHT / 2)]
            letter = ndimage.affine_transform(letter, [[1, 0], [SLANT, 1]], offset=offset, order=1)
        out.append(np.clip(letter, 0, 1))
    return out


def encode(face: np.ndarray) -> np.ndarray:
    """Palette indices: 0 to 5 fade the outline in, and 5 to 15 fade the letter in over it."""
    y, x = np.mgrid[-2:3, -2:3]
    edge = ndimage.gaussian_filter(ndimage.maximum_filter(face, footprint=np.hypot(y, x) <= OUTLINE + 0.4), 0.55)
    edge = np.maximum(edge, 0.75 * ndimage.shift(edge, (1.5, 1.5), order=1))
    return np.where(face > 0.05, 5 + np.round(face * 10), np.round(np.clip(edge, 0, 1) * 5)).astype(np.uint8)


def write_words(values, per_line: int, pattern: str) -> str:
    lines = [values[i : i + per_line] for i in range(0, len(values), per_line)]
    return "\n".join("    " + " ".join(pattern.format(value) for value in line) for line in lines)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("glyphs", type=Path)
    parser.add_argument("panorama", type=Path)
    parser.add_argument("--version", default="GYQE01")
    args = parser.parse_args()

    sheets, panorama = Pictures(args.glyphs), Pictures(args.panorama)
    height = ABOVE + CAPITAL_HEIGHT + BELOW
    x = y = 0
    rows = [np.zeros((height, SHEET_WIDTH), np.uint8)]
    glyphs = []
    for slanted in (False, True):
        for letter in build_letters(sheets, panorama, slanted):
            width = letter.shape[1]
            if x + width > SHEET_WIDTH:
                rows.append(np.zeros((height, SHEET_WIDTH), np.uint8))
                x = 0
                y += height
            rows[-1][:, x : x + width] = encode(letter)
            margin = MARGIN + 3 * slanted
            glyphs.append((x, y, width, margin, width - 2 * margin + GAP))
            x += width
    sheet = np.concatenate(rows)
    sheet = np.pad(sheet, ((0, -sheet.shape[0] % 8), (0, 0)))
    tiles = sheet.reshape(sheet.shape[0] // 8, 8, SHEET_WIDTH // 8, 8).swapaxes(1, 2).reshape(-1)
    packed = (tiles[0::2] << 4) | tiles[1::2]

    outline = [min(i, 5) * 51 << 8 | 0xFF for i in range(16)]
    face = [max(i - 5, 0) * 255 // 10 << 8 | 0xFF for i in range(16)]
    index = [CHARACTERS.find(chr(code)) for code in range(128)]
    text = f"""// Made by tools/mods/build_menu_font.py from the game's own pictures. Never commit this file.
#define MENU_FONT_WIDTH {SHEET_WIDTH}
#define MENU_FONT_HEIGHT {sheet.shape[0]}
#define MENU_FONT_LINE {height}
#define MENU_FONT_CAPITAL {CAPITAL_HEIGHT}
#define MENU_FONT_ABOVE {ABOVE}
#define MENU_FONT_LETTERS {len(LETTERS)}
#define MENU_FONT_CHARACTERS {len(CHARACTERS)}

static const s8 menuFontIndex[128] = {{
{write_words(index, 16, "{:d},")}
}};

// x, y, width, margin, advance. The upright characters, then the slanted letters.
static const u16 menuFontLetters[MENU_FONT_CHARACTERS + MENU_FONT_LETTERS][5] = {{
{write_words(["{ " + ", ".join(map(str, glyph)) + " }" for glyph in glyphs], 4, "{},")}
}};

typedef struct MenuFont {{
    u16 outlinePalette[16];
    u16 facePalette[16];
    u8 pixels[MENU_FONT_WIDTH * MENU_FONT_HEIGHT / 2];
}} MenuFont;

// With room to move the font up to an address that the graphics chip can read.
static struct {{
    MenuFont font;
    u8 room[32];
}} menuFontFile = {{ {{
    {{
{write_words(outline, 8, "0x{:04X},")}
    }},
    {{
{write_words(face, 8, "0x{:04X},")}
    }},
    {{
{write_words(packed.tolist(), 24, "{:d},")}
    }},
}} }};
"""
    out = ROOT / "build" / args.version / "include" / "mods" / "menu_font.inc"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(text, encoding="utf-8")
    print(f"{out}: {len(glyphs)} letters, {SHEET_WIDTH}x{sheet.shape[0]}, {len(packed)} bytes")


if __name__ == "__main__":
    main()
