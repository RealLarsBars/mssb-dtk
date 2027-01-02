#!/usr/bin/env python3
"""Turns the counters of a build with --count into the profile that build.py --profile uses. See README.md.

    python tools/3ds_speed_test/profile.py WORK/counted WORK/profile MEMORY_FILE...
"""

import struct
import subprocess
import sys
from pathlib import Path

program, out, memories = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3:]
out.mkdir(exist_ok=True)
MAGIC, FUNCTION, ARCS, SUMMARY = 0x67636461, 0x01000000, 0x01A10000, 0xA1000000
COUNTER_KINDS = 10  # as in gcov-counter.def of GCC 16
NM = "arm-none-eabi-nm"  # from devkitARM, which must be on the PATH
symbols = {}
for line in subprocess.run([NM, program], capture_output=True, text=True).stdout.splitlines():
    parts = line.split()
    if len(parts) == 3:
        symbols[parts[2]] = int(parts[0], 16)
start = symbols["__data_start"]
runs = [Path(m).read_bytes() for m in memories]
data = runs[0]


def word(at):
    return struct.unpack_from(">I", data, at - start)[0]


def inside(at):
    return start <= at < start + len(data) - 4 and at % 4 == 0


merge, files, most = symbols["__gcov_merge_add"], 0, 0
elf = program.read_bytes()
head = struct.unpack_from(">HHIIIIIHHHHHH", elf, 16)
segments = [struct.unpack_from(">IIIIIIII", elf, head[4] + i * head[8]) for i in range(head[9])]


def text(at):  # from the program, as names aren't in the memory that changes
    for kind, offset, address, _, size, *_ in segments:
        if kind == 1 and address <= at < address + size:
            place = offset + at - address
            return elf[place:elf.index(b"\0", place)].decode()
    return ""


for at in range(start, start + len(data) - 80, 4):  # struct gcov_info
    if word(at + 20) != merge or not text(word(at + 16)).endswith(".gcda"):
        continue
    version, _, stamp, checksum, name = struct.unpack_from(">5I", data, at - start)
    count, functions = struct.unpack_from(">II", data, at - start + 20 + COUNTER_KINDS * 4)
    records, peak = [], 0
    for i in range(count):
        function = word(functions + i * 4)
        if not inside(function) or word(function) != at:
            continue
        _, ident, lines, flow, number, values = struct.unpack_from(">6I", data, function - start)
        totals = [sum(v) for v in zip(*(struct.unpack_from(f">{number}Q", r, values - start) for r in runs))]
        peak = max([peak, *totals])
        records.append(struct.pack("<8I", FUNCTION, 12, ident, lines, flow, ARCS, number * 8, 0)[:-4] + struct.pack(f"<{number}Q", *totals))
    most = max(most, peak)
    target = out / (Path(text(name)).name)
    target.write_bytes(struct.pack("<4I", MAGIC, version, stamp, checksum) + struct.pack("<4I", SUMMARY, 8, 1, min(peak, 0xFFFFFFFF)) + b"".join(records) + bytes(4))
    files += 1
print(f"{files} files, the most frequent place ran {most} times")
