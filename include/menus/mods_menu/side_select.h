#ifndef __MENUS_MODS_MENU_SIDE_SELECT_H_
#define __MENUS_MODS_MENU_SIDE_SELECT_H_

#include "mssbTypes.h"

// The screen between the main menu and captain select or the tournament, where every controller picks its profile, and
// its team if there is more than one.
void sideSelectScreen(void);

// TRUE once after the players are done there, for the main menu to go on.
BOOL sideSelect_takeResult(void);

#endif // !__MENUS_MODS_MENU_SIDE_SELECT_H_
