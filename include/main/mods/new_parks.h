#ifndef __MODS_NEW_PARKS_H_
#define __MODS_NEW_PARKS_H_

#include "mssbTypes.h"

// The new parks. The game's tables only have room for its own stadiums, so a match in a new park has the StadiumID of
// Mario Stadium, for how the ball bounces, the sounds and the cameras, and this says which park is there instead.
// tools/mods/stadiums makes their files, and tools/mods/pack_code.py puts them on the disc.

// Go on from the STADIUM_IDs in the menus, and never go in g_d_GameSettings.StadiumID.
#define STADIUM_PIANTA_PINTHOUSE (STADIUM_ID_TOY_FIELD + 1)
#define STADIUM_HAMMER_TOOLSHED (STADIUM_ID_TOY_FIELD + 2)
#define STADIUM_MAGIC_HOUSE (STADIUM_ID_TOY_FIELD + 3)
#define NEW_PARK_COUNT 3

// Plays the next match in a STADIUM_ID or a new park. Mario Stadium is at night with MOD_MARIO_STADIUM.
void newParks_choose(int stadium);

// Where the match is: a STADIUM_ID or a new park.
int newParks_getStadium(void);
BOOL newParks_isIn(int park);

// ARAMTransfer asks for these. The first swaps the record of a file for that of the file to load instead of it, and the
// second is TRUE for a record of a file that is in aaaa.dat, not ZZZZ.dat.
void* newParks_getFile(void* record);
BOOL newParks_isOwnFile(const void* record);

// A record for a part of the pictures of the card packs, which aren't compressed. The next call changes it.
void* newParks_getCards(u32 offset, u32 size);

#endif // !__MODS_NEW_PARKS_H_
