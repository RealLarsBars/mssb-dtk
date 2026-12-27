"""Reads stadium files and characters' models out of ZZZZ.dat, for what the new parks share with the game."""

import os
import re
import struct

import numpy as np
from PIL import Image

ASSETS = os.path.join(os.path.dirname(__file__), "../../../config/GYQE01/assets.txt")


def decompress(data, size, length_bits, repeat_bits):
    """LZSS. Bits are taken low end first from big-endian words."""
    words = iter(struct.unpack(">%dI" % (len(data) // 4), data[:len(data) // 4 * 4]))
    buffer = count = 0
    out = bytearray()
    kinds = (1, 8, length_bits, repeat_bits)
    masks = {n: (1 << n) - 1 for n in kinds}

    def bits(n):
        nonlocal buffer, count
        if count >= n:
            value = buffer & masks[n]
            buffer >>= n
            count -= n
            return value
        need = n - count
        value = buffer << need
        buffer = next(words, 0)
        value |= buffer & ((1 << need) - 1)
        buffer >>= need
        count = 32 - need
        return value
    while len(out) < size:
        if bits(1):
            out.append(bits(8))
        else:
            back = bits(length_bits) + 1
            for _ in range(bits(repeat_bits) + 2):
                out.append(out[-back])
    return bytes(out[:size])


class GameFiles:
    def __init__(self, pieces, icons=None):
        """pieces: (path, start) of ZZZZ.dat with start 0, or of parts of it that begin at start.
        icons: a folder with pictures from other games, for the parks that use some."""
        self.icons = icons
        self.pieces, self.files = pieces, {}
        self.entries = {}
        for line in open(ASSETS):
            m = re.match(r"(?:stadium/|char/(?=\w+/(?:model|anim_fielding)))([\w/]+)\.dat (\w+) (\w+) (\w+) (\d+) (\d+)", line)
            if m:
                self.entries[m[1]] = [int(v, 0) for v in m.groups()[1:]]

    def file(self, name):
        if name not in self.files:
            offset, packed, size, length_bits, repeat_bits = self.entries[name]
            path, start = next((p, s) for p, s in self.pieces if s <= offset and offset + packed <= s + os.path.getsize(p))
            with open(path, "rb") as f:
                f.seek(offset - start)
                self.files[name] = decompress(f.read(packed), size & 0xFFFFFF, length_bits, repeat_bits)
        return self.files[name]

    def sun_textures(self, name):
        data = self.file(name)
        start, end = struct.unpack_from(">2I", data, 0x28)
        return data[start:end or len(data)]

    def __call__(self, name, number):
        """One texture of a stadium or a character as a picture."""
        data = self.file(name)
        base = struct.unpack_from(">I", data, 0 if "/" in name else 0x14)[0]
        at = base + 4 + 32 * number
        pixels, tlut, h, w = struct.unpack_from(">IIHH", data, at)
        fmt, entries, tlut_format = struct.unpack_from(">BHB", data, at + 23)
        block_w, block_h, size = {8: (8, 8, 32), 9: (8, 4, 32), 14: (8, 8, 32)}[fmt]
        columns, rows = -(-w // block_w), -(-h // block_h)
        raw = np.frombuffer(data, np.uint8, columns * rows * size, base + pixels)
        if fmt == 14:
            image = decode_cmpr(raw, columns, rows)
        else:
            if fmt == 8:
                raw = np.stack([raw >> 4, raw & 15], -1).reshape(-1)
            index = raw.reshape(rows, columns, block_h, block_w).transpose(0, 2, 1, 3).reshape(rows * block_h, columns * block_w)
            palette = np.frombuffer(data, ">u2", entries, base + tlut).astype(int)
            image = palette_colors(palette, tlut_format)[np.minimum(index, entries - 1)]
        return Image.fromarray(image[:h, :w].astype(np.uint8))


def rgb565(v):
    return np.stack([(v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31, np.full_like(v, 255)], -1)


def palette_colors(v, kind):
    if kind == 1:
        return rgb565(v)
    if kind == 0:
        return np.stack([v & 255] * 3 + [v >> 8], -1)
    solid = np.stack([(v >> 10 & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v & 31) * 255 // 31, np.full_like(v, 255)], -1)
    clear = np.stack([(v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17, (v >> 12 & 7) * 255 // 7], -1)
    return np.where((v & 0x8000)[:, None] != 0, solid, clear)


def decode_cmpr(raw, columns, rows):
    b = np.frombuffer(raw.tobytes(), np.dtype([("a", ">u2"), ("b", ">u2"), ("i", ">u4")]))
    a, c = b["a"].astype(int), b["b"].astype(int)
    p, q = rgb565(a), rgb565(c)
    four = (a > c)[:, None]
    palette = np.stack([p, q, np.where(four, (2 * p + q) // 3, (p + q) // 2), np.where(four, (p + 2 * q) // 3, 0)], 1)
    index = (b["i"][:, None] >> np.arange(30, -2, -2)) & 3
    blocks = palette[np.arange(len(b))[:, None], index.astype(int)].reshape(rows, columns, 2, 2, 4, 4, 4)
    return blocks.transpose(0, 2, 4, 1, 3, 5, 6).reshape(rows * 8, columns * 8, 4)
