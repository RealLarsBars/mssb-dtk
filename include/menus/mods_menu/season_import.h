#ifndef __MENUS_MODS_MENU_SEASON_IMPORT_H_
#define __MENUS_MODS_MENU_SEASON_IMPORT_H_

#include "menus/mods_menu/season_settle.h"

// Takes a finished game that wasn't a game of the season as the result of the chosen one, with its stats
// (main/mods/recent_games.h). It can be from this save file or from the memory card in Slot B, and the players tell who is
// who. A part of the window in season_settle.h.

void seasonImport_open(void);

// SETTLE_NOTHING while it is open, SETTLE_ENDED once there is a game for seasonImport_finish, and SETTLE_PLAY to go back
SETTLE seasonImport_update(u16 pressed, u16 repeated);
void seasonImport_draw(f32 x, f32 y, f32 width); // of the window
void seasonImport_readRuns(u8* runs); // by the match's teams
void seasonImport_finish(void);       // the season gets the game

#endif // !__MENUS_MODS_MENU_SEASON_IMPORT_H_
