#ifndef __MENUS_MODS_MENU_SEASON_MENU_H_
#define __MENUS_MODS_MENU_SEASON_MENU_H_

#include "mssbTypes.h"

// The screens of a season (menus/mods_menu/season.h): starting one, its table, the results and the player's team. The tournament's
// button opens them (MENU_SCREEN_SEASON) when the players chose SEASON there, and the match goes back to them.
void seasonScreen(void);

// TRUE once after the player started a game, for the main menu to go on to the match.
BOOL seasonScreen_takeResult(void);

#endif // !__MENUS_MODS_MENU_SEASON_MENU_H_
