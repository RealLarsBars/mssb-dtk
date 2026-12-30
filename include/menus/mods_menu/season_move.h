#ifndef __MENUS_MODS_MENU_SEASON_MOVE_H_
#define __MENUS_MODS_MENU_SEASON_MOVE_H_

#include "main/mods/season_store.h"

// Takes the season to the other memory card, from the Profiles screen (menus/mods_menu/card_merge_menu.h). It goes on
// there with the same people, as their profiles on that card. The first card doesn't keep it, so nobody can finish it
// twice and get its rewards twice.
//
// The new place gets written first, and only then the old one gets cleared. If that breaks off in between, both have
// it, and the one that has moved less often is left over.

typedef enum SEASON_MOVE {
    SEASON_MOVE_NONE, // there is no season
    SEASON_MOVE_TO_SLOT_B,
    SEASON_MOVE_TO_SLOT_A,
    SEASON_MOVE_CLEAR_SLOT_A, // it is left over there
    SEASON_MOVE_CLEAR_SLOT_B,
    SEASON_MOVE_TWO_SEASONS, // both cards have one that isn't over
    SEASON_MOVE_SAME,        // one card is a copy of the other
} SEASON_MOVE;

void seasonMove_readSlotA(void); // the season of the game
void seasonMove_readSlotB(const u8* bytes, int size); // size 0: there is none
SEASON_MOVE seasonMove_find(void);
BOOL seasonMove_isReplacing(void); // for a move: a season that is over goes away for it

// The people of the season that moves, by their teams. FALSE: that team has no profile.
BOOL seasonMove_getPerson(int team, const char** name, int* target); // PROFILE_NONE: no profile there

int seasonMove_prepare(u8* bytes); // writes what the other card gets, and returns its size
void seasonMove_putInGame(void);   // the game gets that, with SEASON_MOVE_TO_SLOT_A
int seasonMove_clearSlotB(u8* bytes); // writes what stays of it there, and returns its size
void seasonMove_undo(void);
void seasonMove_clearGame(void);

// "6 teams, day 4". Without a season, "NO SEASON"
void seasonMove_write(char* text);

#endif // !__MENUS_MODS_MENU_SEASON_MOVE_H_
