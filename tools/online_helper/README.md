# Online play with Dolphin

`online_helper.py` lets Dolphin take the place of one of the two Wiis in a build with `ONLINE_TEST`. It does for the game
in Dolphin what Nintendont's kernel does on a Wii: it passes the packets on to the home network. It needs Python 3 and
nothing else, on Windows or Linux.

1. Start the helper and the game in Dolphin, in any order. Keep the helper open.
2. On the main menu, hold X+Y+START for half a second.

`--ip` names the computer's address on the home network, if it has several. Two Dolphins on one Linux computer work with
`--ip 127.0.0.2 --pid A` and `--ip 127.0.0.3 --pid B`.
