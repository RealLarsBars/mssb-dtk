#!/usr/bin/env python3
"""Pack a modded build into the two disc files that hold the game's code.

    python tools/mods/pack_code.py OUTPUT_DIR [--version GYQE01]

Reads main.dol and the RELs from build/<VERSION>, compresses each REL the way the game expects, and writes main.dol and
aaaa.dat to OUTPUT_DIR. A REL that equals the original keeps its original compressed data. Then put both files in a
disc image with patch_iso.py.
"""

import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

from decompress import (  # noqa: E402
    COMPRESSION_FLAG,
    DESCRIPTOR,
    FIRST_REL_OFFSET,
    LOOKBACK_BITS,
    REL_NAMES,
    REPETITION_BITS,
    ArchiveDecompressor,
    find_rels,
)

SECTOR = 0x800
MIN_MATCH = 2
MAX_MATCH = MIN_MATCH + (1 << REPETITION_BITS) - 1
WINDOW = 1 << LOOKBACK_BITS
MAX_CANDIDATES = 64


class BitWriter:
    """Fields fill each big-endian word from its low end. One that doesn't fit puts its high bits in the old word."""

    def __init__(self) -> None:
        self.out = bytearray()
        self.word = 0
        self.used = 0

    def write(self, value: int, count: int) -> None:
        free = 32 - self.used
        if count <= free:
            self.word |= value << self.used
            self.used += count
            return
        rest = count - free
        self.word |= (value >> rest) << self.used
        self.out += self.word.to_bytes(4, "big")
        self.word = value & ((1 << rest) - 1)
        self.used = rest

    def finish(self) -> bytes:
        if self.used:
            self.out += self.word.to_bytes(4, "big")
        return bytes(self.out)


def compress(data: bytes) -> bytes:
    bits = BitWriter()
    positions: dict[bytes, list[int]] = {}
    size = len(data)

    def remember(at: int) -> None:
        if at + 3 <= size:
            positions.setdefault(data[at : at + 3], []).append(at)

    def longest(at: int) -> tuple[int, int]:
        best_length, best_from = 0, 0
        limit = min(MAX_MATCH, size - at)
        for start in reversed(positions.get(data[at : at + 3], [])[-MAX_CANDIDATES:]):
            if at - start > WINDOW:
                break
            length = 0
            while length < limit and data[start + length] == data[at + length]:
                length += 1
            if length > best_length:
                best_length, best_from = length, start
                if length == limit:
                    break
        return best_length, best_from

    at = 0
    while at < size:
        length, start = longest(at)
        if length >= 3:
            bits.write(0, 1)
            bits.write(at - start - 1, LOOKBACK_BITS)
            bits.write(length - MIN_MATCH, REPETITION_BITS)
        else:
            length = 1
            bits.write(1, 1)
            bits.write(data[at], 8)
        for i in range(at, at + length):
            remember(i)
        at += length
    return bits.finish()


def descriptor_offset(dol: bytes, rels: list[tuple[int, int, int]]) -> int:
    rows = b"".join(
        DESCRIPTOR.pack(REPETITION_BITS << 8 | LOOKBACK_BITS, COMPRESSION_FLAG << 28 | size, offset, compressed)
        for offset, compressed, size in rels
    )
    if dol.count(rows) != 1:
        raise ValueError("the REL table is not in main.dol exactly once")
    return dol.index(rows)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output", type=Path)
    parser.add_argument("--version", default="GYQE01")
    args = parser.parse_args()

    orig = ROOT / "orig" / args.version
    build = ROOT / "build" / args.version
    aaaa = (orig / "files" / "aaaa.dat").read_bytes()
    dol = bytearray((build / "main.dol").read_bytes())
    rels = find_rels(bytes(dol), len(aaaa))
    table = descriptor_offset(bytes(dol), rels)

    packed = bytearray(aaaa[:FIRST_REL_OFFSET])
    for i, (name, (offset, compressed, size)) in enumerate(zip(REL_NAMES, rels)):
        new = (build / name.removesuffix(".rel") / name).read_bytes()
        if new == (orig / "files" / name).read_bytes():
            stored = aaaa[offset : offset + compressed]
        else:
            stored = compress(new)
            if ArchiveDecompressor(stored, LOOKBACK_BITS, REPETITION_BITS, len(new)).decompress()[: len(new)] != new:
                raise ValueError(f"{name} did not survive compression")
        DESCRIPTOR.pack_into(
            dol,
            table + i * DESCRIPTOR.size,
            REPETITION_BITS << 8 | LOOKBACK_BITS,
            COMPRESSION_FLAG << 28 | len(new),
            len(packed),
            len(stored),
        )
        print(f"{name}: {len(new)} bytes, {len(stored)} compressed")
        packed += stored
        packed += bytes(-len(packed) % SECTOR)

    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "main.dol").write_bytes(dol)
    (args.output / "aaaa.dat").write_bytes(packed)


if __name__ == "__main__":
    main()
