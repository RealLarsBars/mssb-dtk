#!/usr/bin/env python3
"""Packs the files that a match reads, as the test on a PC printed them, for the app. Never commit the result.

    python tools/3ds_speed_test/pack.py FOLDER_WITH_THE_GAME'S_FILES OUTPUT LOG...
"""

import struct
import sys
from pathlib import Path

NAMES = ("aaaa.dat", "ZZZZ.dat", "own_files.bin")

folder, output, logs = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3:]
pieces = {}
for log in logs:
    for line in open(log, errors="replace"):
        if line.startswith("read "):
            file, offset, size = (int(x, 16) for x in line.split()[1:])
            pieces[file, offset] = max(size, pieces.get((file, offset), 0))
at = 8 + 16 * len(pieces)
head, body = struct.pack("<II", 0x4B434150, len(pieces)), []
for (file, offset), size in sorted(pieces.items()):
    with open(folder / NAMES[file], "rb") as source:
        source.seek(offset)
        body.append(source.read(size))
    head += struct.pack("<IIII", file, offset, size, at)
    at += size
output.write_bytes(head + b"".join(body))
print(f"{len(pieces)} files, {output.stat().st_size / 1e6:.1f} MB")
