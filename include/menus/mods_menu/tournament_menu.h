#ifndef __MENUS_MODS_MENU_TOURNAMENT_MENU_H_
#define __MENUS_MODS_MENU_TOURNAMENT_MENU_H_

#include "mssbTypes.h"

// The screens of a tournament (main/mods/tournament.h): picking its teams, and its bracket. Exhibition opens them from the
// main menu, and the match goes back to them.
void tournamentScreen(void);

// TRUE once after the players started a game, for the main menu to go on to the match.
BOOL tournamentScreen_takeResult(void);

// Makes the main menu open the bracket right away.
void tournamentScreen_return(void);

// TRUE once after that.
BOOL tournamentScreen_isReturning(void);

#endif // !__MENUS_MODS_MENU_TOURNAMENT_MENU_H_
