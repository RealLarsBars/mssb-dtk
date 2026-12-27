#!/usr/bin/env python3
"""Copy a disc image and put modded code files in the copy.

    python patch_iso.py ORIGINAL.iso CODE_DIR OUTPUT.iso

CODE_DIR holds main.dol and aaaa.dat from pack_code.py. The original image is only read. The new files go in the
unused space in the middle of the disc, so no other file moves. The game's name in lists of games comes from the
output's file name, so that builds can be told apart: "Mario Superstar Baseball Modded - Test 3.iso" is listed as
"Test 3 (Mario Superstar Baseball Modded)". This script needs nothing else from the repository.
"""

import argparse
import shutil
import struct
import sys
from pathlib import Path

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
ALIGN = 0x8000


def align(value: int) -> int:
    return (value + ALIGN - 1) // ALIGN * ALIGN


def name_field(name: str, size: int) -> bytes:
    return name.encode("ascii", "replace")[: size - 1].ljust(size, b"\0")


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

    count = ENTRY.unpack_from(fst, 0)[2]
    strings = count * ENTRY.size
    used = [(0, fst_offset + fst_size)]
    code_entry = None
    banner = None
    for i in range(1, count):
        name, offset, size = ENTRY.unpack_from(fst, i * ENTRY.size)
        if name >> 24:
            continue
        start = strings + (name & 0xFFFFFF)
        if fst[start : fst.index(0, start)] == CODE_FILE.encode():
            code_entry = i
        if fst[start : fst.index(0, start)] == BANNER_FILE.encode():
            banner = offset
        used.append((offset, offset + size))
    if code_entry is None:
        sys.exit(f"{CODE_FILE} is not on the disc")

    build = args.output.stem.removeprefix(MOD_TITLE).strip(" -")
    title = f"{build} ({MOD_TITLE})" if build else MOD_TITLE
    names = [(TITLE_FIELD, name_field(title, 0x40))]
    if banner is not None:
        names += [(banner + field, name_field(title, size)) for field, size in BANNER_NAMES]

    # The largest gap between files.
    used.sort()
    gaps = [(b[0] - a[1], a[1]) for a, b in zip(used, used[1:])]
    room, start = max(gaps)
    dol_at = align(start)
    aaaa_at = align(dol_at + len(dol))
    if aaaa_at + len(aaaa) > start + room:
        sys.exit("The new code doesn't fit in the unused space")

    ENTRY.pack_into(
        fst, code_entry * ENTRY.size, ENTRY.unpack_from(fst, code_entry * ENTRY.size)[0], aaaa_at, len(aaaa)
    )
    shutil.copyfile(args.original, args.output)
    with args.output.open("r+b") as iso:
        for offset, data in (
            (dol_at, dol),
            (aaaa_at, aaaa),
            (fst_offset, fst),
            (DOL_FIELD, struct.pack(">I", dol_at)),
            (0, MOD_GAME_ID),
            *names,
        ):
            iso.seek(offset)
            iso.write(data)
            iso.seek(offset)
            if iso.read(len(data)) != data:
                sys.exit("The new image doesn't hold what was written")
    print(f"{args.output}: main.dol at {dol_at:#x}, {CODE_FILE} at {aaaa_at:#x}")


if __name__ == "__main__":
    main()
