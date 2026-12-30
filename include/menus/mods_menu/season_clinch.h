#ifndef __MENUS_MODS_MENU_SEASON_CLINCH_H_
#define __MENUS_MODS_MENU_SEASON_CLINCH_H_

#include "menus/mods_menu/season.h"

// What is certain already about the end of the season, as standings show it: a letter for each team.

typedef enum _CLINCH {
    CLINCH_NOTHING,
    CLINCH_OUT,      // e: it can't reach the playoffs anymore, or first place if there are none
    CLINCH_PLAYOFFS, // x
    CLINCH_GROUP,    // y: it wins its group
    CLINCH_FIRST,    // z: it goes to the playoffs as the best team
    CLINCH_COUNT
} CLINCH;

void seasonClinch_open(void); // works it out, after a game
CLINCH seasonClinch_get(int team);
const char* seasonClinch_getLetter(CLINCH clinch);
BOOL seasonClinch_writeHelp(char* text); // what the letters in the standings mean. FALSE: there are none

#endif // !__MENUS_MODS_MENU_SEASON_CLINCH_H_
