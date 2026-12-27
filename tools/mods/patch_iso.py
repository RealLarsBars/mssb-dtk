#!/usr/bin/env python3
"""Make a disc image with modded code files from the original one.

    python patch_iso.py ORIGINAL.iso CODE_DIR OUTPUT.iso

CODE_DIR holds main.dol and aaaa.dat from pack_code.py. The original image is only read. The new image has every file of
the game close together and ends after the last one, so it is only as big as its data. The game finds its files by the
disc's own list, which is changed to match. The game's name in lists of games comes from the output's file name, so that
builds can be told apart: "Mario Superstar Baseball Modded - Test 3.iso" is listed as "Test 3 (Mario Superstar Baseball
Modded)". This script needs nothing else from the repository.
"""

import argparse
import struct
import sys
from io import BytesIO
from pathlib import Path
from typing import BinaryIO

GAME_ID = b"GYQE01"
# Its own ID keeps saves apart from the original's, and keeps cheats made for the original from loading. The first four
# letters stay, as loaders go by them for the game and region.
MOD_GAME_ID = b"GYQEMD"
TITLE_FIELD = 0x20
MOD_TITLE = "Mario Superstar Baseball Modded"
BANNER_FILE = "opening.bnr"
# Where the banner keeps the short and the long name, and their sizes.
BANNER_NAMES = ((0x1820, 0x20), (0x1860, 0x40))
DOL_FIELD = 0x420
FST_FIELD = 0x424
ENTRY = struct.Struct(">III")
CODE_FILE = "aaaa.dat"
ALIGN = 0x8000  # streamed music must start on it
APPLOADER = 0x2440
APPLOADER_HEADER = 0x20
APPLOADER_SIZES = 0x14
COPY_SIZE = 4 << 20


def align(value: int) -> int:
    return (value + ALIGN - 1) // ALIGN * ALIGN


def name_field(name: str, size: int) -> bytes:
    return name.encode("ascii", "replace")[: size - 1].ljust(size, b"\0")


def put(source: BinaryIO, output: BinaryIO, offset: int, size: int, at: int) -> None:
    """Copies a part of source to `at`, and reads it back."""
    source.seek(offset)
    output.seek(at)
    while size:
        data = source.read(min(size, COPY_SIZE))
        if not data:
            sys.exit("The original image ends too early")
        output.write(data)
        output.seek(-len(data), 1)
        if output.read(len(data)) != data:
            sys.exit("The new image doesn't hold what was written")
        output.seek(0, 1)  # so that writing may follow reading
        size -= len(data)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("original", type=Path)
    parser.add_argument("code", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    dol = (args.code / "main.dol").read_bytes()
    aaaa = (args.code / CODE_FILE).read_bytes()
    if args.output.exists() and args.output.samefile(args.original):
        sys.exit("The output must not be the original image")

    with args.original.open("rb") as iso:
        if iso.read(6) != GAME_ID:
            sys.exit(f"{args.original} is not the USA version of the game")
        iso.seek(FST_FIELD)
        fst_offset, fst_size = struct.unpack(">II", iso.read(8))
        iso.seek(fst_offset)
        fst = bytearray(iso.read(fst_size))
        iso.seek(APPLOADER + APPLOADER_SIZES)
        system_end = APPLOADER + APPLOADER_HEADER + sum(struct.unpack(">II", iso.read(8)))
        iso.seek(0)
        system = bytearray(iso.read(system_end))

    count = ENTRY.unpack_from(fst, 0)[2]
    strings = count * ENTRY.size
    names: list[str] = []
    files = []
    for i in range(1, count):
        name, offset, size = ENTRY.unpack_from(fst, i * ENTRY.size)
        start = strings + (name & 0xFFFFFF)
        names.append(fst[start : fst.index(0, start)].decode("ascii", "replace"))
        if not name >> 24:
            files.append((offset, size, i))
    for name in (CODE_FILE, BANNER_FILE):
        if names.count(name) != 1:
            sys.exit(f"{name} is not on the disc exactly once")
    files.sort()

    build = args.output.stem.removeprefix(MOD_TITLE).strip(" -")
    title = f"{build} ({MOD_TITLE})" if build else MOD_TITLE

    dol_at = align(system_end)
    fst_at = align(dol_at + len(dol))
    system[: len(MOD_GAME_ID)] = MOD_GAME_ID
    system[TITLE_FIELD : TITLE_FIELD + 0x40] = name_field(title, 0x40)
    struct.pack_into(">II", system, DOL_FIELD, dol_at, fst_at)

    with args.original.open("rb") as iso, args.output.open("w+b") as output:
        end = align(fst_at + len(fst))
        for offset, size, i in files:
            source = iso
            name = names[i - 1]
            if name == CODE_FILE:
                source, offset, size = BytesIO(aaaa), 0, len(aaaa)
            elif name == BANNER_FILE:
                iso.seek(offset)
                banner = bytearray(iso.read(size))
                for field, room in BANNER_NAMES:
                    banner[field : field + room] = name_field(title, room)
                source, offset = BytesIO(banner), 0
            put(source, output, offset, size, end)
            ENTRY.pack_into(fst, i * ENTRY.size, ENTRY.unpack_from(fst, i * ENTRY.size)[0], end, size)
            end = align(end + size)
        put(BytesIO(system), output, 0, len(system), 0)
        put(BytesIO(dol), output, 0, len(dol), dol_at)
        put(BytesIO(fst), output, 0, len(fst), fst_at)
        output.truncate(end)
    print(f"{args.output}: {end / 1e6:.0f} MB, {len(files)} files")


if __name__ == "__main__":
    main()
