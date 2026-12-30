#ifndef __MODS_SAVE_LAYOUT_H_
#define __MODS_SAVE_LAYOUT_H_

#include "main/mcard/save.h"

// Where the mods keep their parts of the main part of the save file: offsets in SaveImage.padding, with the room each part
// has. The profiles and their cards are objects of their own (save_store.h).
#define SAVE_SETUP_OFFSET 0x0000 // mod_save.c
#define SAVE_SETUP_ROOM 0x0400
#define SAVE_TEAMS_OFFSET 0x0400 // saved_teams.c
#define SAVE_TEAMS_ROOM 0x0200
#define SAVE_STAT_EDITS_OFFSET 0x0600 // stat_edits.c
#define SAVE_STAT_EDITS_ROOM 0x0800
#define SAVE_PICKS_OFFSET 0x0E00 // profiles.c
#define SAVE_PICKS_ROOM 0x0020
#define SAVE_DIRECTORY_OFFSET 0x0E20 // save_store.c
#define SAVE_DIRECTORY_ROOM 0x01E0
#define SAVE_GAME_OFFSET 0x1000 // resume_game.c
#define SAVE_GAME_ROOM 0x14FC
#define SAVE_TOURNAMENT_OFFSET 0x2800 // tournament.c
#define SAVE_TOURNAMENT_ROOM 0x0300
#define SAVE_RECENT_OFFSET 0x2B1C // recent_games.c. On a multiple of 32 in memory
#define SAVE_RECENT_ROOM 0x05E4
#define SAVE_SHARING_OFFSET 0x3100 // card_sharing.c
#define SAVE_SHARING_ROOM 0x0300

// So that the padding is where the offsets below expect it
#ifdef __MWERKS__
typedef char SaveImageHasItsSize[sizeof(SaveImage) == SAVE_IMAGE_BYTES ? 1 : -1];
#endif

// Stops the build if a part grows out of its room.
#define SAVE_CHECK_ROOM(type, room) typedef char type##FitsInItsRoom[sizeof(type) <= (room) ? 1 : -1]

#endif // !__MODS_SAVE_LAYOUT_H_
