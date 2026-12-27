#ifndef __MENUS_MODS_MENU_SAVED_TEAMS_MENU_H_
#define __MENUS_MODS_MENU_SAVED_TEAMS_MENU_H_

#include "mssbTypes.h"

// The page of saved teams (main/mods/saved_teams.h). START opens it over Select Team Captain to pick a team, and over
// Select Batting Order to save one. Both screens show that next to the buttons at the top.

// Call it every frame that the players choose their captains. TRUE while they should wait for the page.
BOOL savedTeamsMenu_updateCaptainSelect(void);

// The screen function of Select Batting Order, with the page.
void savedTeamsMenu_lineupScreen(void);

#endif // !__MENUS_MODS_MENU_SAVED_TEAMS_MENU_H_
