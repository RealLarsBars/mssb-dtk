#ifndef __MENUS_MODS_MENU_SEASON_LEADERS_H_
#define __MENUS_MODS_MENU_SEASON_LEADERS_H_

#include "menus/mods_menu/season.h"

// Two pages of the season (season_menu.h): the best players in each category, and all players of a team with their stats.

#define LEADER_PACKS 1 // for Ultimate Team, for each category that a player of the team leads at the end

void seasonLeaders_open(void); // sorts them, after a game
int seasonLeaders_countWon(int team); // how many categories its players lead

void seasonLeaders_draw(void);

int seasonLeaders_countPages(int team);
void seasonLeaders_drawTeam(int team, int page);

#endif // !__MENUS_MODS_MENU_SEASON_LEADERS_H_
