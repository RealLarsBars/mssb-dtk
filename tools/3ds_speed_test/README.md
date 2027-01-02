# 3DS speed test

Runs the decompiled game's match on an original Nintendo 3DS with no graphics and no sound, and times it. It answers one question: does the processor have enough time left for a port to draw and to play sounds?

The computer plays both teams. Each step does everything that the GameCube's processor did: the rules, the ball, the computer players, the animations, the HUD's layout, bending the bodies and preparing what would be drawn. Calls to the graphics chip, the sound library and the memory card only return.

## How it works

- `prepare.py` copies the game's source to a work folder and changes the places that only the GameCube's compiler accepts. Nothing in `src/` changes.
- The game's code is compiled for the 3DS's processor in big-endian byte order, as on the GameCube, so the game's files, unions and bit fields work as they are. The app around it is a normal 3DS program, and `app/call.s` switches the byte order on the way in and out.
- `shim/` stands in for the GameCube's SDK. Files load at once, without threads. `shim/main.c` sets up the match that the title screen's demo plays, in exhibition mode.
- `app/` is the 3DS program with the timing screen.

## Steps and pictures

The rules run at 60 steps a second, as on the GameCube, but a picture is drawn only for every second step. The rules themselves take a small part of the time (about 150,000 instructions a step), and nearly everything else only shows. So a step without a picture leaves that out:

- The animations' time moves on, but the bones are posed and placed only if something asks for them (`shim/picture.c`): the ball in a hand, a camera or the bat.
- The HUD's time moves on, but nothing is blended or drawn.
- Moving shapes and the test of what is on the screen wait for the next picture.

A player who isn't in the picture is neither posed nor bent. If the play asks for one bone, only that bone and those above it are placed. Poses for a picture use a quicker turn that is off by at most 2 in 100,000, and the play never reads those: if it asks for such a bone later, the bone is posed again exactly.

The work that is left is faster too. `shim/fast.S` has the matrices in assembly and bends the bodies with whole numbers, two at a time. Against the first version, in floating point, a coordinate is off by at most 6/1024 of a unit.

None of this changes the play. `speedtest` prints a number (`play`) for the state of the ball, the pitcher, the batter, the runners and the fielders at all steps so far. With a picture at each step or at every second one (the fourth argument), and with the version before these changes, it was the same for 11,000 steps in both stadiums. Check this again after a change:

```
qemu-armeb WORK/speedtest DATA 11000 0 1 | grep -a ^play > each.txt
qemu-armeb WORK/speedtest DATA 11000 0 2 | grep -a ^play > second.txt
cmp each.txt second.txt
```

Average instructions for two steps and one picture, out of 8.9 million cycles that a 3DS has for them (steps 600 to 3,000, which unpack a few files):

| | Mario Stadium | Peach Garden |
|---|---|---|
| First version | 4.76M | 5.50M |
| Version 3 | 2.50M | 2.63M |
| Now (1,500 steps) | 1.75M | 1.79M |

## Build

You need devkitARM and libctru, and `aaaa.dat` and `ZZZZ.dat` from your own disc in one folder, with `own_files.bin` next to them: the 128 bytes of `ownFiles` (`src/main/mods/new_parks.c`) as `tools/mods/pack_code.py` filled them in, from `main.dol`. Build the normal game once first, as some headers are generated.

```
python tools/3ds_speed_test/build.py WORK --devkitarm /opt/devkitpro/devkitARM
qemu-armeb WORK/speedtest DATA 15000 0 > run0.txt
qemu-armeb WORK/speedtest DATA 15000 4 > run4.txt
python tools/3ds_speed_test/pack.py DATA WORK/files.bin run0.txt run4.txt
python tools/3ds_speed_test/build.py WORK --devkitarm /opt/devkitpro/devkitARM --pack WORK/files.bin
```

The first build also makes `speedtest`, a Linux program for `qemu-armeb` that plays the same match. Its arguments are the folder, the number of steps, the stadium and how many steps there are to a picture. It prints the files that the match reads, and `pack.py` puts those in the app, and with them all others that a match in these stadiums with these players can ask for. `baseball-speed-test.3dsx` then holds game files, so never commit or share it.

## The 3DS's slow memory

About half of the time in version 3 went to waiting for memory. The times of each picture from a real console fit this, with the misses from `cache_model.c`: 1.6 cycles for an instruction, 172 for a line of code that isn't in the cache, and 56 for reading data from a page that wasn't just used.

- `order.txt` is the order of the functions in memory. A search found it by moving functions around and counting the code cache's misses over 66 pictures of both stadiums. It also counts how often the code moves to another page, as each page holds constants that the code reads. Misses went from about 7,800 to 7,100 a picture, and page lookups from 24,000 to 21,700. Functions that aren't in the list follow behind, so a stale list only costs speed.
- Before the match, the app tries where the game's data lies best, in case the system then uses bigger pages. The log has what a read cost at each place.
- After the last part, it counts what the processor waits for with the processor's own counters. An emulator shows nothing useful there.

Version 4 on the same original 3DS XL (2027-01-01) took 58% of the processor in Mario Stadium and 61% in Peach Garden:

| Milliseconds | Mario Stadium | Peach Garden |
|---|---|---|
| Two steps and the work before drawing, average | 19.3 | 20.5 |
| 95 of 100 pictures are faster than | 24.0 | 25.2 |
| Slowest, files not counted | 34.8 | 35.6 |

If drawing and sound took 8 ms of the processor, 2% and 5% of the pictures would be late; with 10 ms, 8% and 12%.

The counters, over 60 pictures each: 1.1 to 1.3 million of about 5 million cycles waited for data, 0.3 to 0.8 million for code, and 0.2 to 0.3 million for stores. There were about 29,000 data read misses, but only 2,100 to 2,300 data page lookups and 300 slow ones. So where the pages are doesn't matter, and the 56 cycles above are really the price of data that isn't in the cache. The search for a better place for the data wasn't worth it: its result also changed between two tries.

### Before version 4

The emulators' times leave out how long the processor waits for memory, and an original 3DS has only 16 KB of cache for code and 16 KB for data. `cache_model.c` counts what such caches would miss: about 9,000 lines of code, 27,000 reads and 9,000 writes for two steps and a picture. What a miss costs on the chip wasn't measured. With a guess of 40 to 80 cycles for each, and 1.2 to 1.8 cycles for an instruction, the match takes about 60% to 100% of the processor, where the first version would have taken 95% to 165%. Only the app on a real 3DS can say which.

It was 76% in Mario Stadium and 81% in Peach Garden on a real original 3DS XL (version 3, 2027-01-01):

| Milliseconds | Mario Stadium | Peach Garden |
|---|---|---|
| Two steps and the work before drawing, average | 25.3 | 27.0 |
| 95 of 100 pictures are faster than | 30.8 | 31.6 |
| Slowest, files not counted | 39.0 | 42.0 |
| Time for a picture at 30 a second | 33.4 | 33.4 |

About 7 ms a picture are left on average, and 2 ms in the busy moments, for drawing and sound, which the test leaves out. If they took 5 ms, 13% and 37% of the pictures would be late. Not bending the bodies ("light") saved 1 ms or less. 16 MB of memory were free during the match.

## The graphics test

`build.py WORK2 --graphics` (in a work folder of its own) makes `baseball-graphics-test.3dsx`, which draws the same match on the top screen and times that: Mario Stadium with A, Peach Garden with B. Its log is in `/baseball-graphics-test/` on the SD card.

- The game's own code and the SDK's GX functions run as on the GameCube. What they would write to its graphics chip goes to `gfx/registers.c` instead, which remembers it. When a shape comes, `gfx/draw.c` tells the 3DS's chip what is different since the last one. `gfx/combine.c` turns the GameCube's texture stages into the 3DS's.
- `gfx/mesh.c` and `gfx/texture.c` keep shapes and pictures in the 3DS's formats and make them again when the game says that it wrote to them. The game must say so: `shim/skin.c` calls `DCStoreRange` for the bodies that it bends, or parts of a player stay where they were. The same goes for files (`shim/files.c`) and for big copies (`shim/libc.c`): the game copies a batter that it loaded ahead over the one before and only its European version says so, which gave Daisy the hair of the batter before her. To look for more of these, compare a picture's checksum with a new one now and then, though nothing says that it changed.
- `gfx/room.c` shares out the memory for shapes and pictures. When it is full, only what wasn't drawn for the longest time goes. Before version 6 everything went at once and some things were missing for a moment. New pictures that don't fit into a picture's own memory start in the slower memory and move to the fast one over the next pictures.
- `gfx/object.c` keeps the finished words for the chip of each object and writes over only the places, lights and the like the next time. To check that, compare the words of both ways: only the addresses in memory may differ.
  From version 7 on those words stay where they are and the chip jumps to them (`gfx_goThrough` in `gfx/draw.c`), so they aren't copied for each picture. If the chip ever stops, the app writes `copy-words-` with its version and `.txt` next to its logs, and that version copies from then on.
- A picture is drawn in the step that made it, so the two lists that the game fills and draws in turns must be one (`drawBufferIndex` in `prepare.py`). Before version 8 the drawn list was always the empty one: no blocks in Peach Garden.
- The GameCube's screen doesn't keep how solid a dot is. Blending that asks for it gets 1 (`tellBlending` in `gfx/draw.c`). With the 3DS's own value the sparks of catches, star swings and magic were black squares.
- A trail, like the ball's, writes new colors into the same list for each picture. `gfx/mesh.c` notices that and draws such shapes from the game's own corners.
- Anything cut from the drawing must still call `rand()` as often as before: the match gets its numbers from the same row.
- `shim/picture.c` also lets players who are less than 30 dots tall keep their pose every second picture. They move as before; only how they are bent is older. With the ball in play that only goes for those of less than 16 dots: in version 8 Diddy Kong stuttered after a throw from deep right, as the camera had moved away from him.
- `shim/pad.c` gives the game the 3DS's buttons. A and B on the menu start a match against the computer, X and Y one between two computer teams, which is what is timed. Each of the two steps of a picture gets the buttons of its own moment. In `speedtest`, a stadium of 10 or more plays with random buttons: 34 is seed 3 in stadium 4.
- A picture is shown two refreshes of the screen after the one before, never sooner. To be ready more often, the chip begins after each third of the shapes (`gfx_letChipBegin`, `sendPart` in `app/picture.c`) instead of at the end. Before version 9 a picture that took the processor and the chip over 48 ms together came one refresh late and the next one early: that looks choppy even at 30 pictures a second. The app keeps its own count of what the chip has finished, as citro3d's can be a step behind.
- What the GameCube shows at every odd step only must not go by the step here, as each picture is an even one. Wario's and Waluigi's star pitches show the ball in two places in turns, so `prepare.py` gives them a second ball and shadow. The same pattern (`& 1` on a counter) is still in the minigames.
- Most of the game's pictures have no smaller copies. `writeHalf` in `gfx/texture.c` makes two for those of 64 by 64 dots and more. Without them the picture of Peach on her castle crawled.
- Parts of the 2D screens can almost touch: two halves of the scoreboard were 0.02 dots apart, and the sky showed through. `prepare.py` rounds their corners.
- `order_graphics.txt` is the order of the functions for this program, found in the same way as `order.txt`. The search has to use each function's real alignment and keep functions of the same name apart. With 4 bytes assumed for all, as before version 9, its gains were only on paper.

The rules for the 3DS's chip (how attributes, command lists and copies to its fast memory have to be set up) were learned from [CitroGX](https://github.com/EstebanPdN/CitroGX) (MIT license) and libctru.

Not drawn: what the game first copies from the finished picture (the water of Peach Garden's fountain, blur) and fog, and the shine on a few bodies that already have three pictures. The names on the lineup cards are empty. There is no sound.

The players' shadows are a picture of their own, 256 by 256 dots, that the chip draws first as the sun sees them. The ground then reads it where the game would read its copy of the screen. `drawDisplayObjectFlat` in `gfx/object.c` draws them from the corners that the bodies have anyway, for about 1 ms of the processor.

Bent bodies have short normals, down to a tenth of the full length. The GameCube makes them whole before it lights anything, so `gfx/program.v.pica` has to as well: without that, versions 1 to 4 had many players in the dark.

A real chip stops at things that an emulator draws well. Version 1 froze on an original 3DS XL (2027-01-02) before the first pitch: the corners of the score display had rows of 24 bytes with only 12 in use, and a row has to be the sum of its parts. `shim/host_linux_check.c` now checks each picture in `speedtest` against the known rules and prints `WRONG:` with what it found. Look for that after each change to the drawing. If the chip still stops, the app notices it after 4 seconds and saves what it was doing in `stopped-001.bin` next to the log.

Version 2 crashed on the same console after step 100 of loading: the game's memory went past 0x0C000000, and a picture's address without its top bits was turned into one 64 MB too low. Azahar reads zeros there and only logs it. So after each change, `azahar_log.txt` must have no line with `unmapped`. For a crash on the console, Luma's dump (`/luma/dumps/arm11/`) has the program counter: `arm-none-eabi-addr2line -f -i -e app/game.elf` names the place.

### New versions and logs over Wi-Fi

`helper/3ds_helper.py` runs on a PC in the same network, next to the app's file and `key.txt`, a word that the app was built with (`--key`). Before and after a match the app waits for it (`app/link.h`): the helper copies new logs and crash reports to `logs/`, and sends the app's file if that is another version. Only the part that differs goes over the network, and the 3DS puts the new file in place only if its checksum is right. Then it asks Luma's loader to start the app again. This works on an original 3DS XL, but version 4 and 5 took seven minutes to copy the rest of their own file. So from version 6 on, put `baseball-graphics-test-program.3dsx` on the PC, under the name of the app: it is the program without the game's files, and the app keeps its old file (`.3dsx.files`) to read those from. Only a 3DS without version 6 or later, or a change to the game's files, needs the whole file.

Azahar's software renderer draws pictures wrongly and crashes; use its OpenGL renderer. Its times for the processor are far too short.

### Where the time goes

On the real console about a third of version 3's pictures in Mario Stadium and half in Peach Garden took longer than 33 ms, and that wasn't from loading: only 18 of 575 late ones came with a new file. It was the steady work, so each millisecond off all pictures counts. By the costs above, version 6 took 37.4 ms and version 7 takes 32.6 ms, and 33.2 ms with the ball in play. Version 8 draws more (the blocks of Peach Garden, the fountain's water), with 32.4 ms. That includes a new search for the order of the code (`order_graphics.txt`), which had gone stale: 14,900 instead of 20,600 missed lines and pages a picture. So search again after bigger changes. Single slow pictures are another matter: when the camera cuts, many pictures and shapes are new at once. On the console that took version 8 up to 400 ms. Version 9 converts eight by eight dots at a time and looks for room only once, which brought the sum of all such pictures in the model from 2,043 to about 900 ms and the slowest from 213 to about 60 ms. The real times were lower than such numbers (about 32 ms for version 3), so only compare them with each other. Version 9 takes 29.7 ms (29.9 ms in a later part of the match that the search for the order didn't see).

The game's text counts its coordinates in dots of a 1024 by 1024 picture, though the letters' picture is 1024 by 108. That is a setting of the GameCube's chip (registers 0x30 and 0x31), which `looseShape` has to follow.

## Limits

- Only a real 3DS gives real times. An emulator counts one cycle for each instruction, so its times are too short.
- On a New 3DS the app turns the faster clock and the extra cache off, but an old one is still the better test.
- The match isn't checked step by step against the GameCube. Square roots, sines and a few other functions are written anew, so a play can go differently.
- Which files a match reads depends on the play. If a play needs a file that isn't packed, the app stops and says so. The results up to there are on the SD card.

## Logs

Each run writes two new files to `/baseball-speed-test/` on the SD card and never overwrites an older run: `log-001.txt` has the results, the console's details, the slowest pictures, the loading and what the game printed, and `pictures-001.csv` has the times of every picture. Both are saved after each part (10 seconds of play), so a run that is stopped or crashes keeps the parts before. After a crash, Luma3DS has more in `/luma/dumps/arm11/`, if its crash screen is on.
