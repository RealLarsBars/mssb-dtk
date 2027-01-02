#!/usr/bin/env python3
"""Compiles the game's code for the 3DS's processor. See README.md.

    python tools/3ds_speed_test/build.py WORK_DIR --devkitarm DIR
"""

import argparse
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
INCLUDES = ["include", "build/GYQE01/include", "libs/PowerPC_EABI_Support/include",
            "libs/PowerPC_EABI_Support/include/stl", "libs/Musyx/include", "libs/C3/include", "libs/HVQM4/include"]
# Big-endian, as on the GameCube, so that the game's files and bit fields need no conversion
CPU = ["-mbig-endian", "-mbe8", "-march=armv6k", "-mtune=mpcore", "-mfloat-abi=hard", "-mfpu=vfpv2", "-marm"]
# The processor reads and writes words at any address, and the vertices that the game writes aren't aligned
FLAGS = ["-munaligned-access", "-g", "-w", "-std=gnu11", "-fpermissive", "-fcommon", "-nostdinc", "-fno-builtin", "-fno-strict-aliasing", "-fsigned-char",
         "-fno-short-enums", "-ffunction-sections", "-fdata-sections", "-ffp-contract=off", "-fwrapv",
         "-fno-delete-null-pointer-checks", "-fno-math-errno", "-DVERSION=3", "-DNDEBUG=1"]


def run(*args, **kwargs):
    done = subprocess.run([str(a) for a in args], capture_output=True, text=True, **kwargs)
    errors = [l for l in done.stderr.splitlines() if "multiple definition" not in l and "first defined here" not in l and ("in function" not in l or "undefined" in l)]
    if done.returncode:
        sys.exit("\n".join(sorted(errors, key=lambda l: "error" not in l and "undefined" not in l)[:20]))
    return done.stdout


def link(tools, work, objects, script, output, graphics):
    """Some files have a copy of the same helper, so the first one counts: the shim's objects go first.
    order.txt (order_graphics.txt with graphics) puts functions that run together side by side, which the small cache for code needs."""
    names = (HERE / ("order_graphics.txt" if graphics else "order.txt")).read_text().split()
    order = work / "order.ld"
    order.write_text(".text : {\n" + "".join(f"  *(.text.{name})\n" for name in names) + "}\n")
    script = [*script, f"-Wl,--section-ordering-file,{order}"]
    run(tools / "arm-none-eabi-gcc", "-mbig-endian", "-mbe8", "-nostdlib", "-static", "-Wl,-z,muldefs,--gc-sections,--no-warn-mismatch", *script, *objects, "-o",
        output, cwd=work)


def build_app(tools, work, objects, pack, graphics, key):
    """The app: the game's side as plain bytes inside a program for the 3DS."""
    app = work / "app"
    app.mkdir(exist_ok=True)
    entries = app / "entries.o"
    define = ["-DGRAPHICS"] if graphics else []
    run(tools / "arm-none-eabi-gcc", *CPU, *define, "-c", HERE / "app/game_entries.S", "-o", entries)
    game = app / "game.elf"
    link(tools, work, [entries, *(o for o in objects if "host_linux" not in o.name)], ["-Wl,-T," + str(HERE / "app/game.ld")], game, graphics)
    run(tools / "arm-none-eabi-objcopy", "-O", "binary", "-j", ".entries", "-j", ".text", game, app / "code.bin")
    run(tools / "arm-none-eabi-objcopy", "-O", "binary", "-j", ".data", game, app / "data.bin")
    symbols = {line.split()[2]: int(line.split()[0], 16) for line in run(tools / "arm-none-eabi-nm", "-n", game).splitlines() if len(line.split()) == 3}
    data = (app / "data.bin").read_bytes()
    (app / "data.bin").write_bytes(data + bytes(-len(data) % 4) + (symbols["game_end"] - symbols["game_start"]).to_bytes(4, "little"))
    # The SDK's layout, with the game's code at a fixed place behind the start code
    layout = (tools.parent / "arm-none-eabi/lib/3dsx.ld").read_text()
    start = "\t\tKEEP( *(.init) )\n\t\t. = ALIGN(4);\n"
    if start not in layout:
        sys.exit("3dsx.ld isn't as expected")
    (app / "app.ld").write_text(layout.replace(start, start + "\t\t*(.fixedcheck)\n\t\t. = 0x2000;\n\t\tKEEP( *(.gamecode) )\n", 1))
    specs = (tools.parent / "arm-none-eabi/lib/3dsx.specs").read_text().replace("3dsx.ld%s", str(app / "app.ld"))
    (app / "app.specs").write_text(specs)
    sdk = tools.parents[1]
    sources, libraries, name, title, about = [HERE / "app/main.c"], [], "baseball-speed-test", "Baseball speed test", "Times a match without graphics"
    if graphics:
        run(sdk / "tools/bin/picasso", "-o", app / "program.shbin", HERE / "gfx/program.v.pica")
        sources, libraries, name = [HERE / "app/graphics.c", HERE / "app/picture.c", "-Wa,--defsym,GRAPHICS=1"], ["-lcitro3d"], "baseball-graphics-test"
        title, about = "Baseball graphics test", "Draws and times a match"
    run(tools / "arm-none-eabi-gcc", "-march=armv6k", "-mtune=mpcore", "-mfloat-abi=hard", "-mtp=soft", "-O2", "-Wall", "-Wno-unused-function", "-D__3DS__", *define, f'-DLINK_KEY="{key}"', f'-DBUILD_ID="{int(time.time()):x}"', f"-I{sdk}/libctru/include",
        *sources, HERE / "app/call.s", f"-Wa,-I{app}", f"-specs={app / 'app.specs'}", f"-L{sdk}/libctru/lib", *libraries, "-Wl,--wrap=GPUCMD_Split,--wrap=GX_BindQueue", "-lctru", "-lm", "-o", app / "app.elf")
    romfs = app / "romfs"
    romfs.mkdir(exist_ok=True)
    (romfs / "files.bin").write_bytes(pack.read_bytes())
    sdk_tools = sdk / "tools/bin"
    run(sdk_tools / "smdhtool", "--create", title, about, "MSSB decomp", sdk / "libctru/default_icon.png", app / "app.smdh")
    run(sdk_tools / "3dsxtool", app / "app.elf", work / f"{name}.3dsx", f"--smdh={app / 'app.smdh'}", f"--romfs={romfs}")
    # For a 3DS that has the whole app already: only the program, which is what goes there over Wi-Fi
    run(sdk_tools / "3dsxtool", app / "app.elf", work / f"{name}-program.3dsx", f"--smdh={app / 'app.smdh'}")
    print(work / f"{name}.3dsx")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("work", type=Path)
    parser.add_argument("--devkitarm", required=True)
    parser.add_argument("--opt", default="-O2")
    parser.add_argument("--pack", type=Path, help="the game's files from pack.py: makes the app too")
    parser.add_argument("--key", default="", help="the word that helper/3ds_helper.py has to know, at most 31 letters")
    parser.add_argument("--graphics", action="store_true", help="the test that draws the match; needs a work folder of its own")
    args = parser.parse_args()
    work = args.work.resolve()
    graphics = ["--graphics"] if args.graphics else []
    subprocess.run([sys.executable, HERE / "prepare.py", work / "src", *graphics], check=True)
    inc = work / "inc"
    if not (inc / "dolphin").exists():
        (inc / "dolphin").symlink_to("Dolphin")
    obj = work / "obj"
    obj.mkdir(exist_ok=True)
    gcc = f"{args.devkitarm}/bin/arm-none-eabi-gcc"
    includes = [f"-I{HERE / 'inc'}", f"-I{inc}"] + [f"-I{ROOT / i}" for i in INCLUDES]
    sources = sorted((work / "src").rglob("*.c")) + sorted((HERE / "shim").glob("*.[cS]"))
    if args.graphics:
        sources += sorted((HERE / "gfx").glob("*.c"))
    newest = max(p.stat().st_mtime for p in (HERE / "build.py", HERE / "compat.h", *(HERE / "inc").rglob("*.*"), *(HERE / "gfx").glob("*.h")))

    def compile_one(path):
        base = work / "src" if path.is_relative_to(work) else HERE
        out = obj / (path.relative_to(base).as_posix().replace("/", "_") + ".o")
        if out.exists() and out.stat().st_mtime > max(path.stat().st_mtime, newest):
            return None
        pre = [] if path.suffix == ".S" else ["-include", str(HERE / "compat.h"), *(["-DGRAPHICS", "-include", str(HERE / "gfx/registers.h")] if graphics else [])]
        run = subprocess.run([gcc, *CPU, args.opt, *FLAGS, *pre, *includes, "-c", str(path), "-o", str(out)],
                             capture_output=True, text=True, cwd=ROOT)
        if run.returncode:
            out.unlink(missing_ok=True)
            return f"{path.relative_to(base)}: " + next((l for l in run.stderr.splitlines() if "error" in l), run.stderr[:200])
        return None

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        failed = [e for e in pool.map(compile_one, sources) if e]
    print("\n".join(failed))
    print(f"{len(sources)} files, {len(failed)} failed")
    if failed:
        return True
    objects = sorted(obj.glob("*.o"), key=lambda o: (not o.name.startswith("shim_"), o.name))
    tools = Path(args.devkitarm) / "bin"
    link(tools, work, objects, ["-Wl,-e,_start,-Ttext-segment=0x00100000"], work / "speedtest", args.graphics)
    if args.pack:
        build_app(tools, work, objects, args.pack, args.graphics, args.key)
    return False


sys.exit(main())
