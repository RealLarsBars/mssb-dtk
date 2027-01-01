#!/usr/bin/env python3
"""Copies the game's C source to a work folder and changes the few places that only the GameCube compiler accepts.

    python tools/3ds_speed_test/prepare.py OUTPUT_DIR
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(sys.argv[1]).resolve()
FOLDERS = ("src/main", "src/game", "src/menus", "libs/C3/src", "libs/Dolphin/src/mtx", "libs/Dolphin/src/gd", "libs/PowerPC_EABI_Support/src/MSL_C/MSL_Common_Embedded/Math")
SKIP = {"src/main/movie/movie.c", "libs/C3/src/skinning/GQRSetup.c", "libs/C3/src/skinning/SKNAsm.c", "libs/C3/src/skinning/SKNControl.c", "libs/Dolphin/src/mtx/vec.c", "libs/Dolphin/src/mtx/psmtx.c",
        "libs/Dolphin/src/mtx/mtx44vec.c"}

COPY_LOOP = re.compile(r"asm \{\s*mr r27, lookBack\s*mtctr repetition\s*\}.*?bdnz loop \}[^\n]*\n", re.S)


def unpacker(text):
    text = re.sub(r"asm \{\s*lis v.*?\}", "v = &gDataDecompressorValues;", text, flags=re.S)
    text = re.sub(r"asm \{ subf bytesLeft, repetition, src \}", "bytesLeft = (s32)src - repetition;", text)
    return COPY_LOOP.sub("dst = v->DataWriteTop;\n            do { *dst = *(dst - lookBack); dst++; } while (--repetition);\n", text)


def own_statics(*names):
    def change(text):
        for name in names:
            text = re.sub(rf"^static (?=[^\n;(]*\b{name}\b)", "", text, flags=re.M)
        return text
    return change


def replaced(*pairs):
    def change(text):
        for old, new in pairs:
            text, count = re.subn(old, new, text, flags=re.S | re.M)
            if not count:
                sys.exit(f"Not found: {old}")
        return text
    return change


CHANGES = {
    "src/main/file/dvdsys.c": replaced((r"^void\* ARAMTransfer\(", "void* ARAMTransferOnThreads(")),  # shim/files.c has it
    "src/main/mods/new_parks.c": own_statics("ownFiles"),
    "src/game/match_setup/game_rel_entry.c": replaced((r"\b_prolog\b", "gameProlog"), (r"\b_epilog\b", "gameEpilog")),
    "src/game/minigame/minigame_winner_spotlight.c": lambda t: t.replace("0xCC008000", "fifoSink"),
    # Words of its display lists are at odd addresses, where this processor can only read and write whole numbers
    "src/main/graphics/sprt.c": lambda t: re.sub(r"\*\((u16|u32)\*\)", r"*(Loose_\1*)", t),
    # No sounds are loaded
    "src/main/sound/sound_setup.c": replaced((r"(audioFileDescriptors\.files\[task->fileIndex\] = )ARAMTransfer\([^;]*;", r"\1speedTest_makeSoundFile();")),
    # The code is already there
    "src/main/system/rel_loader.c": replaced(
        (r"#define LINK_REL\(node\) \{.*?\n\}", "#define LINK_REL(node) speedTest_startCode((node)->loaderState == REL_LOADER_LINK_GAME);"),
        (r"module = node->module; *\\\n *\(\(void \(\*\)\(void\)\)module->epilog\)\(\); *\\\n *OSUnlink\(&module->info\); *\\", r"speedTest_endCode(); \\"),
        (r"node->module = \(OSModuleHeader\*\)ARAMTransfer\([^;]*;", "")),
    "libs/C3/src/control/control.c": lambda t: re.sub(r"\bcosf\b", "cosfOwn", re.sub(r"\bsinf\b", "sinfOwn", t)),
    "src/main/file/disk_read.c": unpacker,
    "src/main/mcard/mcard.c": own_statics("mcardWorkArea", "mcardStat", "mcardComment", "mcardFileName", "mcardSerialNo"),
    "src/main/graphics/shadow_blob.c": own_statics("g_ShadowBlobTable"),
    "src/game/ball/collision_primitives.c": lambda t: re.sub(r"\bO_TRI (\+?)= ([^;]+);", lambda m: f"_triangleGroup = (void*)({'O_TRI + ' if m[1] else ''}{m[2]});", t.replace("O_TRI++;", "O_TRI += 1;")),
}


def keep_c_functions(text):
    """Drops the functions that are written in assembly or use it. shim/matrix.c has those in C."""
    out, at = [], 0
    for start in re.finditer(r"^(?:asm |static |inline |const )*[A-Za-z_][\w ]*[ *]+\w+\([^;{}]*\)\s*\{", text, flags=re.M):
        if start.start() < at:
            continue
        depth, end = 1, start.end()
        while depth:
            depth += {"{": 1, "}": -1}.get(text[end], 0)
            end += 1
        out.append(text[at:start.start()])
        body = text[start.start():end]
        out.append("" if re.search(r"\basm\b|\bregister\b", body) else body)
        at = end
    return "".join(out) + text[at:]


def main():
    wanted = set()
    for folder in FOLDERS:
        for path in sorted((ROOT / folder).rglob("*.c")):
            name = path.relative_to(ROOT).as_posix()
            if name in SKIP:
                continue
            text = path.read_text(encoding="utf-8", errors="surrogateescape")
            text = re.sub(r"static inline f64 fabs\(", "static inline f64 fabsOwn(", text)
            if "fabsOwn(" in text:
                text = re.sub(r"(static inline f64 fabsOwn\(.*?\n\})", r"\1\n#define fabs fabsOwn", text, count=1, flags=re.S)
            if name in CHANGES:
                text = CHANGES[name](text)
            if name.startswith("libs/Dolphin/src/mtx/"):
                text = keep_c_functions(text)
            text = f'#line 1 "{name}"\n{text}'
            target = OUT / name
            wanted.add(target)
            target.parent.mkdir(parents=True, exist_ok=True)
            data = text.encode("utf-8", errors="surrogateescape")
            if not target.exists() or target.read_bytes() != data:  # an unchanged file isn't compiled again
                target.write_bytes(data)
    sdk = ROOT / "libs/Dolphin/include"
    for path in sorted(sdk.rglob("*.h")):  # writes to the graphics chip and the console's fixed addresses go to plain memory
        text = path.read_text(encoding="utf-8", errors="surrogateescape")
        text = text.replace("#define GXFIFO_ADDR 0xCC008000", "extern unsigned char fifoSink[32];\n#define GXFIFO_ADDR fifoSink")
        target = OUT.parent / "inc" / path.relative_to(sdk)
        target.parent.mkdir(parents=True, exist_ok=True)
        data = text.encode("utf-8", errors="surrogateescape")
        if not target.exists() or target.read_bytes() != data:
            target.write_bytes(data)
    for path in OUT.rglob("*.c"):
        if path not in wanted:
            path.unlink()


main()
