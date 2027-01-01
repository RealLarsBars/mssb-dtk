# 3DS speed test

Runs the decompiled game's match on an original Nintendo 3DS with no graphics and no sound, and times it. It answers one question: does the processor have enough time left for a port to draw and to play sounds?

The computer plays both teams. Each step does everything that the GameCube's processor did: the rules, the ball, the computer players, the animations, the HUD's layout, bending the bodies and preparing what would be drawn. Calls to the graphics chip, the sound library and the memory card only return.

## How it works

- `prepare.py` copies the game's source to a work folder and changes the places that only the GameCube's compiler accepts. Nothing in `src/` changes.
- The game's code is compiled for the 3DS's processor in big-endian byte order, as on the GameCube, so the game's files, unions and bit fields work as they are. The app around it is a normal 3DS program, and `app/call.s` switches the byte order on the way in and out.
- `shim/` stands in for the GameCube's SDK. Files load at once, without threads. `shim/main.c` sets up the match that the title screen's demo plays, in exhibition mode.
- `app/` is the 3DS program with the timing screen.

## Build

You need devkitARM and libctru, and `aaaa.dat` and `ZZZZ.dat` from your own disc in one folder, with `own_files.bin` next to them: the 128 bytes of `ownFiles` (`src/main/mods/new_parks.c`) as `tools/mods/pack_code.py` filled them in, from `main.dol`. Build the normal game once first, as some headers are generated.

```
python tools/3ds_speed_test/build.py WORK --devkitarm /opt/devkitpro/devkitARM
qemu-armeb WORK/speedtest DATA 15000 0 > run0.txt
qemu-armeb WORK/speedtest DATA 15000 4 > run4.txt
python tools/3ds_speed_test/pack.py DATA WORK/files.bin run0.txt run4.txt
python tools/3ds_speed_test/build.py WORK --devkitarm /opt/devkitpro/devkitARM --pack WORK/files.bin
```

The first build also makes `speedtest`, a Linux program for `qemu-armeb` that plays the same match. Its arguments are the folder, the number of steps and the stadium. It prints the files that the match reads, and `pack.py` puts only those in the app. `baseball-speed-test.3dsx` then holds game files, so never commit or share it.

## Limits

- Only a real 3DS gives real times. An emulator counts one cycle for each instruction, so its times are too short.
- On a New 3DS the app turns the faster clock and the extra cache off, but an old one is still the better test.
- The match isn't checked step by step against the GameCube. Square roots, sines and a few other functions are written anew, so a play can go differently.
- Which files a match reads depends on the play. If a play needs a file that isn't packed, the app stops and says so. The results up to there are on the SD card.
