#ifndef __GAME_MODS_LAB_MENU_H_
#define __GAME_MODS_LAB_MENU_H_

#include "mssbTypes.h"

// The settings of the practice lab in a match, which START opens in place of the pause menu, and what it shows about a
// hit.

void labMenu_start(void); // draws from now on. Call it every frame

// Before each pitch. TRUE: the settings are open, and the match waits.
BOOL labMenu_update(void);

#endif // !__GAME_MODS_LAB_MENU_H_
