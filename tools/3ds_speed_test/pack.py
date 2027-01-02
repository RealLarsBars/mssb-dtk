#!/usr/bin/env python3
"""Packs the files that a match reads for the app: those that the test on a PC printed, and with somebody to play all others
that a match with the same players and stadiums can ask for. Never commit the result.

    python tools/3ds_speed_test/pack.py FOLDER_WITH_THE_GAME'S_FILES OUTPUT LOG...
"""

import re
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

# What a match doesn't read, by the names in include/main/file/assets.h
NOT_IN_A_MATCH = re.compile(r"movie/|audio/|prop/(challenge_map|captain_select|skin_test|toy_ball|mushroom|pitching_machine|chain)|hand/|"
                            r".*(_minigame|_practice|_toy_field|_test|_select|_50hz)$|stadium/|tex/(boot_|title_|debug_|challenge_|records_|options_|help_screens|"
                            r"menu_screen_backgrounds|practice_|blank_|loading_tip|captain_artwork)")
text = (Path(__file__).resolve().parents[2] / "include/main/file/assets.h").read_text()
text = text[text.rindex("#else"):]  # the last part is that of the USA's game
assets = {name: (int(offset, 16), int(size, 16)) for offset, size, name in
          re.findall(r"^#define ASSET_\w+\s+0x\w+, 0x\w+, 0x(\w+), 0x(\w+)\s*/\* ([^ ,.]+)", text, flags=re.M)}
places = {offset: name for name, (offset, size) in assets.items()}
used = {places[offset].rsplit("/", 1)[0] for file, offset in pieces if file == 1 and places.get(offset, "").startswith("char/")}
for name, (offset, size) in assets.items():
    if (name.startswith("char/") and name.rsplit("/", 1)[0] not in used) or NOT_IN_A_MATCH.match(name):
        continue
    size = (size + 31) & ~31
    pieces[1, offset] = max(size, pieces.get((1, offset), 0))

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
