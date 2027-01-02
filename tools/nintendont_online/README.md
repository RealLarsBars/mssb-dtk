# Nintendont for online play

The mod's online test (`ONLINE_TEST` in `include/main/mods/net_sockets.h`) reaches the network through the socket
interface that Nintendont has in its kernel for games with a broadband adapter. A normal Nintendont only turns it on for
those games. `socket_interface.patch` turns it on for this game too:

- `kernel/Patch.c`: for the title id `GYQ` the interface runs, no matter what BBA Emulation is set to, and a mark
  (`GYQ1` at `0x13026C9C`) tells the game so. No code of the game is patched for it. `src/main/mods/net_sockets.c` talks
  to the interface directly.
- `kernel/sock.c`: the game looks for finished commands itself, so it gets no interrupt. A command that is still running
  when the game restarts no longer shuts the console down.
- `multidol/Makefile`: a warning of newer compilers isn't an error.

Other games run as before.

## Build

The patch is for Nintendont 6.510 (https://github.com/FIX94/Nintendont, GPLv2). With devkitPPC, devkitARM and libogc
installed and `DEVKITPRO`, `DEVKITPPC` and `DEVKITARM` set:

```
patch -p1 --binary < socket_interface.patch
make
```

`loader/loader.dol` is the app. Put it on the SD card as `apps/Nintendont-Online/boot.dol`, next to the normal one.
