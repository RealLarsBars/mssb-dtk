#ifndef __MENUS_MODS_MENU_SEASON_HISTORY_H_
#define __MENUS_MODS_MENU_SEASON_HISTORY_H_

#include "menus/mods_menu/season_awards.h"

// The seasons that are over: their final standings and awards, in seasonExtras.history. The oldest ones make room for new
// ones. A season of 4 teams takes 96 bytes and one of 12 teams 224, so there is room for 4 to 10 of them.

typedef struct SeasonPastTeam {
    char name[SAVED_TEAM_NAME_LENGTH + 1];
    u8 wins; // before the playoffs
    u8 losses;
    u8 spare;
} SeasonPastTeam;

typedef struct SeasonPast {
    u16 id;     // Season.id
    u16 number; // from 1 on
    u8 teamCount;
    u8 spare[3];
    SeasonAward awards[AWARD_COUNT];
    SeasonPastTeam teams[SEASON_MOST_TEAMS]; // the champion first. Only teamCount of them are there
} SeasonPast;

void seasonHistory_add(void); // the season that is over, unless it is there already
int seasonHistory_count(void);

void seasonHistory_open(void); // at the last one
void seasonHistory_move(int direction);
void seasonHistory_draw(void);

#endif // !__MENUS_MODS_MENU_SEASON_HISTORY_H_
