#ifndef __MENUS_MODS_MENU_SAVED_TEAMS_MENU_H_
#define __MENUS_MODS_MENU_SAVED_TEAMS_MENU_H_

#include "main/mods/saved_teams.h"
#include "mssbTypes.h"

// The page of saved teams (main/mods/saved_teams.h). START opens it over Select Team Captain to pick a team, and over
// Select Batting Order to save one. Both screens show that next to the buttons at the top.

// Call it every frame that the players choose their captains. TRUE while they should wait for the page.
BOOL savedTeamsMenu_updateCaptainSelect(void);

// The screen function of Select Batting Order, with the page.
void savedTeamsMenu_lineupScreen(void);

// The window on the right of the page, which the tournament's screen has too: empty, or with a team in it.
void savedTeamsMenu_drawWindow(const char* title);
void savedTeamsMenu_drawTeam(const SavedTeam* team);
void savedTeamsMenu_drawNoTeam(void);

// The window on the left, with all saved teams.
void savedTeamsMenu_drawList(const char* title, int row);

#endif // !__MENUS_MODS_MENU_SAVED_TEAMS_MENU_H_
