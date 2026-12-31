#!/usr/bin/env python3
"""Pack a modded build into the two disc files that hold the game's code.

    python tools/mods/pack_code.py OUTPUT_DIR MENU_PICTURES PINTHOUSE TOOLSHED MANSION BALLYARD BONEYARD CARDS DUGOUTS MUSIC
        [--version GYQE01]

Reads main.dol and the RELs from build/<VERSION>, compresses each REL the way the game expects, and writes main.dol and
aaaa.dat to OUTPUT_DIR. A REL that equals the original keeps its original compressed data. Then put both files in a
disc image with patch_iso.py.

The mods' own files go at the end of aaaa.dat: MENU_PICTURES from tools/mods/stadiums/menu_pictures.py, and PINTHOUSE,
TOOLSHED, MANSION, BALLYARD and BONEYARD from tools/mods/stadiums/build_stadium.py. CARDS is from
tools/mods/cards/card_pictures.py and DUGOUTS from tools/mods/dugouts/dugout_players.py. Both stay uncompressed, because the
game loads parts of them. Their records are in src/main/mods/new_parks.c.
MUSIC is from tools/mods/music/make_music.py, for the table in src/main/mods/own_music.c.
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
OWN_FILE_MARK = 0x4E500000
OWN_TRACK_MARK = 0x4E510000
STREAM_ALIGN = 0x8000  # what the disc drive needs of the start and the length of a song that it streams
PRELOAD_SIZE = 0xF0000 - 0x2BC0  # of the ARAM that a compressed stadium is loaded into before a match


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


def compress_checked(name: str, data: bytes) -> bytes:
    stored = compress(data)
    if ArchiveDecompressor(stored, LOOKBACK_BITS, REPETITION_BITS, len(data)).decompress()[: len(data)] != data:
        raise ValueError(f"{name} did not survive compression")
    return stored


def own_file_record(dol: bytes, number: int) -> int:
    """Where main.dol has the record that newParks_getFile gives for the mods' own file."""
    row = DESCRIPTOR.pack(REPETITION_BITS << 8 | LOOKBACK_BITS, 0, OWN_FILE_MARK + number, 0)
    if dol.count(row) != 1:
        raise ValueError(f"the record of own file {number} is not in main.dol exactly once")
    return dol.index(row)


def pack_music(dol: bytearray, packed: bytearray, music: bytes) -> None:
    """Appends the songs, and writes where each one is to the ownTracks table of main.dol."""
    sizes = []
    while size := int.from_bytes(music[4 * len(sizes) : 4 * len(sizes) + 4], "big"):
        sizes.append(size)
    marks = b"".join((OWN_TRACK_MARK + i).to_bytes(4, "big") + bytes(4) for i in range(len(sizes)))
    next_mark = (OWN_TRACK_MARK + len(sizes)).to_bytes(4, "big")
    if dol.count(marks) != 1 or dol.count(next_mark) != 0:
        raise ValueError("main.dol and the music have different songs")
    if STREAM_ALIGN + sum(sizes) != len(music) or any(size % STREAM_ALIGN for size in sizes):
        raise ValueError("the music file is damaged")
    table = dol.index(marks)
    packed += bytes(-len(packed) % STREAM_ALIGN)
    start = len(packed)
    for i, size in enumerate(sizes):
        dol[table + 8 * i : table + 8 * i + 8] = start.to_bytes(4, "big") + size.to_bytes(4, "big")
        start += size
    packed += music[STREAM_ALIGN:]
    print(f"{len(sizes)} songs: {len(music) - STREAM_ALIGN} bytes")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output", type=Path)
    parser.add_argument("menu_pictures", type=Path)
    parser.add_argument("pinthouse", type=Path)
    parser.add_argument("toolshed", type=Path)
    parser.add_argument("mansion", type=Path)
    parser.add_argument("ballyard", type=Path)
    parser.add_argument("boneyard", type=Path)
    parser.add_argument("cards", type=Path)
    parser.add_argument("dugouts", type=Path)
    parser.add_argument("music", type=Path)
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
            stored = compress_checked(name, new)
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

    parks = (args.pinthouse, args.toolshed, args.mansion, args.ballyard, args.boneyard)
    for number, path in enumerate((args.menu_pictures, *parks, args.cards, args.dugouts)):
        new = path.read_bytes()
        is_compressed = path not in (args.cards, args.dugouts)
        stored = compress_checked(path.name, new) if is_compressed else new
        if path in parks and len(stored) > PRELOAD_SIZE:
            raise ValueError(f"{path.name} is {len(stored)} bytes compressed, more than the {PRELOAD_SIZE} for a stadium")
        DESCRIPTOR.pack_into(
            dol,
            own_file_record(bytes(dol), number),
            REPETITION_BITS << 8 | LOOKBACK_BITS,
            is_compressed * COMPRESSION_FLAG << 28 | len(new),
            len(packed),
            len(stored),
        )
        print(f"{path.name}: {len(new)} bytes, {len(stored)} stored")
        packed += stored
        packed += bytes(-len(packed) % SECTOR)

    pack_music(dol, packed, args.music.read_bytes())

    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "main.dol").write_bytes(dol)
    (args.output / "aaaa.dat").write_bytes(packed)


if __name__ == "__main__":
    main()
