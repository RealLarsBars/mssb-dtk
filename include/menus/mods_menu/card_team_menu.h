#ifndef __MENUS_MODS_MENU_CARD_TEAM_MENU_H_
#define __MENUS_MODS_MENU_CARD_TEAM_MENU_H_

#include "mssbTypes.h"

// The page where a player picks nine of their 15 cards (menus/mods_menu/card_packs_menu.h).

void cardTeamMenu_open(int team);

// TRUE when the team is done.
BOOL cardTeamMenu_update(u16 pressed, u16 repeated);
void cardTeamMenu_draw(int frame, const char* note);
BOOL cardTeamMenu_takesBack(void); // B only goes back a step on this page

// Picks the strongest nine for a team, everyone at their best position.
void cardTeamMenu_pickBest(int team);

// A window with a team's nine, for two next to each other
#define CARD_TEAM_WIDTH 300.0f
void cardTeamMenu_drawTeam(int team, f32 x);

#endif // !__MENUS_MODS_MENU_CARD_TEAM_MENU_H_
