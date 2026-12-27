#!/usr/bin/env python3
"""Check a disc image that patch_iso.py made.

    python check_iso.py ORIGINAL.iso CODE_DIR MODDED.iso

Every file must be on the disc whole and the same as in the original or in CODE_DIR. Prints what is wrong, or "all good".
"""

import struct
import sys
from pathlib import Path

ENTRY = struct.Struct(">III")
BANNER_NAMES = (0x1820, 0x1860), (0x1860, 0x18A0)


def read_disc(path: str) -> tuple[dict[str, tuple[int, int]], int, bytes]:
    """Every file by its path in the disc's list, where main.dol is, and the header."""
    with open(path, "rb") as iso:
        header = iso.read(0x440)
        dol, fst_at, fst_size = struct.unpack_from(">III", header, 0x420)
        iso.seek(fst_at)
        fst = iso.read(fst_size)
    count = ENTRY.unpack_from(fst, 0)[2]
    files = {}
    folders = [("", count)]
    for i in range(1, count):
        while i >= folders[-1][1]:
            folders.pop()
        name, offset, size = ENTRY.unpack_from(fst, i * ENTRY.size)
        start = count * ENTRY.size + (name & 0xFFFFFF)
        full = folders[-1][0] + "/" + fst[start : fst.index(0, start)].decode("ascii", "replace")
        if name >> 24:
            folders.append((full, size))
        else:
            files[full] = offset, size
    return files, dol, header


def is_same(a, b, a_at: int, b_at: int, size: int) -> bool:
    a.seek(a_at)
    b.seek(b_at)
    while size:
        step = min(size, 4 << 20)
        data = a.read(step)
        if len(data) != step or data != b.read(step):
            return False
        size -= step
    return True


def main() -> None:
    original, code, modded = sys.argv[1:]
    old, _, old_header = read_disc(original)
    new, dol_at, header = read_disc(modded)
    dol = Path(code, "main.dol").read_bytes()
    aaaa = Path(code, "aaaa.dat").read_bytes()
    disc_size = Path(modded).stat().st_size
    wrong = []
    if old.keys() != new.keys():
        wrong.append("the lists of files differ")
    fst_at, fst_size = struct.unpack_from(">II", header, 0x424)
    used = [(0, 0x2440, "header"), (dol_at, dol_at + len(dol), "main.dol"), (fst_at, fst_at + fst_size, "list of files")]
    with open(original, "rb") as a, open(modded, "rb") as b:
        b.seek(dol_at)
        if b.read(len(dol)) != dol:
            wrong.append("main.dol")
        a.seek(0x2440)
        apploader = a.read(0x20)
        if not is_same(a, b, 0x440, 0x440, 0x2020 + sum(struct.unpack_from(">II", apploader, 0x14))):
            wrong.append("the disc's own start-up code")
        for name, (offset, size) in new.items():
            used.append((offset, offset + size, name))
            if offset % 0x8000:
                wrong.append(f"{name} starts at {offset:#x}")
            b.seek(offset)
            if name == "/aaaa.dat":
                same = b.read(size) == aaaa
            elif name == "/opening.bnr":
                data = b.read(size)
                a.seek(old[name][0])
                before = a.read(old[name][1])
                start, end = BANNER_NAMES[0][0], BANNER_NAMES[1][1]
                same = data[:start] + data[end:] == before[:start] + before[end:]
            else:
                same = size == old[name][1] and is_same(a, b, old[name][0], offset, size)
            if not same:
                wrong.append(name)
    used.sort()
    wrong += [f"{x[2]} overlaps {y[2]}" for x, y in zip(used, used[1:]) if x[1] > y[0]]
    if max(end for _, end, _ in used) > disc_size:
        wrong.append("the image ends too early")
    if header[:6] != b"GYQEMD" or old_header[:6] != b"GYQE01":
        wrong.append("the game IDs")
    title = header[0x20:0x60].rstrip(b"\0").decode()
    print(f"{title}: {disc_size / 1e6:.0f} MB, {len(new)} files")
    print("WRONG: " + ", ".join(wrong) if wrong else "all good")
    sys.exit(bool(wrong))


if __name__ == "__main__":
    main()
