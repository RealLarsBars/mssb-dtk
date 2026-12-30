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

// ---- A player's numbers ----

int seasonLeaders_getCharacter(const SeasonStats* stats); // a CHAR_ID
CARD_KIND seasonLeaders_getKind(const SeasonStats* stats);
int seasonLeaders_getAverage(const SeasonStats* stats); // in thousandths
int seasonLeaders_getEarnedRunAverage(const SeasonStats* stats); // in hundredths, for nine innings
BOOL seasonLeaders_hasPitchedEnough(const SeasonStats* stats); // to be ranked
void seasonLeaders_writeAverage(int average, char* text); // like .333
void seasonLeaders_writeEarnedRunAverage(int average, char* text); // like 2.45

#endif // !__MENUS_MODS_MENU_SEASON_LEADERS_H_
