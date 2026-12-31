#ifndef __MODS_NEW_PARKS_H_
#define __MODS_NEW_PARKS_H_

#include "mssbTypes.h"

// The new parks. The game's tables only have room for its own stadiums, so a match in a new park has the StadiumID of
// Mario Stadium, for how the ball bounces, the sounds and the cameras, and this says which park is there instead.
// tools/mods/stadiums makes their files, and tools/mods/pack_code.py puts them on the disc.

// Go on from the STADIUM_IDs in the menus, and never go in g_d_GameSettings.StadiumID.
#define STADIUM_PIANTA_PINTHOUSE (STADIUM_ID_TOY_FIELD + 1)
#define STADIUM_HAMMER_TOOLSHED (STADIUM_ID_TOY_FIELD + 2)
#define STADIUM_LUIGIS_MANSION (STADIUM_ID_TOY_FIELD + 3)
#define STADIUM_TOADSWORTHS_BALLYARD (STADIUM_ID_TOY_FIELD + 4)
#define STADIUM_DRY_BONES_BONEYARD (STADIUM_ID_TOY_FIELD + 5)
#define NEW_PARK_COUNT 5

// What a stadium looks like, set by MOD_STADIUM_LOOK. game/mods/stadium_looks.h paints it.
typedef enum _STADIUM_LOOK {
    STADIUM_LOOK_ORIGINAL,
    STADIUM_LOOK_NIGHT,
    STADIUM_LOOK_SECOND, // another weather or season
    STADIUM_LOOK_COUNT
} STADIUM_LOOK;

// Plays the next match in a STADIUM_ID or a new park, and picks its look.
void newParks_choose(int stadium);

// Where the match is: a STADIUM_ID or a new park.
int newParks_getStadium(void);
BOOL newParks_isIn(int park);

// The look to paint. STADIUM_LOOK_ORIGINAL for Mario Stadium at night too, as the game has a file for that.
int newParks_getLook(void);

// ARAMTransfer asks for these. The first swaps the record of a file for that of the file to load instead of it, and the
// second is TRUE for a record of a file that is in aaaa.dat, not ZZZZ.dat.
void* newParks_getFile(void* record);
BOOL newParks_isOwnFile(const void* record);

// A record for a part of the pictures of the card packs, which aren't compressed. The next call changes it.
void* newParks_getCards(u32 offset, u32 size);

// The record of the pictures for game/mods/dugout_players.c, which aren't compressed either.
void* newParks_getDugoutPlayers(void);

#endif // !__MODS_NEW_PARKS_H_
