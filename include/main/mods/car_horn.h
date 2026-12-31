#ifndef __MAIN_MODS_CAR_HORN_H_
#define __MAIN_MODS_CAR_HORN_H_

#include "mssbTypes.h"

// The horn of Toadsworth's car: a sound that isn't in the game's sound banks. It is a public domain recording, tools/mods/music/make_horn.py says which.

// Starts it, unless it is still sounding. volume: up to 127, pan: 0 is left, 64 the middle, 127 right.
void carHorn_play(int volume, int pan);

#endif // !__MAIN_MODS_CAR_HORN_H_
