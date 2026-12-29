#ifndef __MODS_SAVE_LAYOUT_H_
#define __MODS_SAVE_LAYOUT_H_

#include "main/mcard/save.h"

// Where the mods keep their parts of the save file: offsets in SaveImage.padding, with the room each part has.
#define SAVE_SETUP_OFFSET 0x0000 // mod_save.c
#define SAVE_SETUP_ROOM 0x0400
#define SAVE_TEAMS_OFFSET 0x0400 // saved_teams.c
#define SAVE_TEAMS_ROOM 0x0200
#define SAVE_STAT_EDITS_OFFSET 0x0600 // stat_edits.c
#define SAVE_STAT_EDITS_ROOM 0x0800
#define SAVE_BINDERS_OFFSET 0x0E00 // card_binder.c
#define SAVE_BINDERS_ROOM 0x0200
#define SAVE_GAME_OFFSET 0x1000 // resume_game.c. It ends with a block of the memory card, which it writes during matches
#define SAVE_GAME_ROOM 0x14FC
#define SAVE_OLD_BINDERS_OFFSET 0x2500 // card_binder.c, before each kind of a card counted
#define SAVE_CLUBS_OFFSET 0x2600 // ultimate_team.c
#define SAVE_CLUBS_ROOM 0x0200
#define SAVE_TOURNAMENT_OFFSET 0x2800 // tournament.c
#define SAVE_TOURNAMENT_ROOM 0x0300
#define SAVE_SHARING_OFFSET 0x2B00 // card_sharing.c
#define SAVE_SHARING_ROOM 0x0100
#define SAVE_SEASON_OFFSET 0x2C00 // season.c
#define SAVE_SEASON_ROOM 0x0500
#define SAVE_COPIES_OFFSET 0x3100 // ultimate_team.c
#define SAVE_COPIES_ROOM 0x0300
#define SAVE_PROFILES_OFFSET 0x3400 // profiles.c
#define SAVE_PROFILES_ROOM 0x7780
#define SAVE_CARD_STATS_OFFSET 0xAB80 // card_stats.c
#define SAVE_CARD_STATS_ROOM (sizeof(((SaveImage*)0)->padding) - SAVE_CARD_STATS_OFFSET)

// So that the padding is where the offsets below expect it
#ifdef __MWERKS__
typedef char SaveImageHasItsSize[sizeof(SaveImage) == SAVE_IMAGE_BYTES ? 1 : -1];
#endif

// Stops the build if a part grows out of its room.
#define SAVE_CHECK_ROOM(type, room) typedef char type##FitsInItsRoom[sizeof(type) <= (room) ? 1 : -1]

// The first test versions kept three Challenge files, and the parts of the mods after them.
#define OLD_SAVE_MODS_OFFSET ((SAVE_CHALLENGE_SLOTS_IN_GAME - SAVE_CHALLENGE_SLOTS) * sizeof(SaveChallengeSlot))
#define OLD_SAVE_STATS_OFFSET (OLD_SAVE_MODS_OFFSET + 0x800)
#define OLD_SAVE_DETAILS_OFFSET (OLD_SAVE_MODS_OFFSET + 0x1000)

#endif // !__MODS_SAVE_LAYOUT_H_
