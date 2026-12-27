#ifndef __MENUS_MODS_MENU_SIDE_SELECT_H_
#define __MENUS_MODS_MENU_SIDE_SELECT_H_

#include "mssbTypes.h"

// The Play Ball page between the main menu and captain select or the tournament. Every controller picks or makes its
// profile, and picks its team if there is more than one. The players also pick the length of the series.
void sideSelectScreen(void);

// TRUE once after the players are done there, for the main menu to go on.
BOOL sideSelect_takeResult(void);

#endif // !__MENUS_MODS_MENU_SIDE_SELECT_H_
