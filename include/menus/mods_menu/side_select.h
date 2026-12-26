#ifndef __MENUS_MODS_MENU_SIDE_SELECT_H_
#define __MENUS_MODS_MENU_SIDE_SELECT_H_

#include "mssbTypes.h"

// Whether Exhibition starts with the side select screen: it does when more than one controller is plugged in.
BOOL sideSelect_isNeeded(void);

// The screen between the main menu and captain select, where every controller picks a team.
void sideSelectScreen(void);

// TRUE once after the players picked their sides, for the main menu to go on to captain select.
BOOL sideSelect_takeResult(void);

#endif // !__MENUS_MODS_MENU_SIDE_SELECT_H_
