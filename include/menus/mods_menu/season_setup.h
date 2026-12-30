#ifndef __MENUS_MODS_MENU_SEASON_SETUP_H_
#define __MENUS_MODS_MENU_SEASON_SETUP_H_

#include "menus/mods_menu/season.h"

// The pages where a new season gets its rules and its teams (menus/mods_menu/season_menu.h).

typedef enum _SETUP_RESULT { SETUP_RESULT_NONE, SETUP_RESULT_BACK, SETUP_RESULT_BEGIN } SETUP_RESULT;

void seasonSetup_open(void);
void seasonSetup_openChange(void); // only the rules of the games, for a season that has begun. They are in it after SETUP_RESULT_BEGIN
SETUP_RESULT seasonSetup_update(u16 pressed, u16 repeated);
void seasonSetup_draw(void);

// Puts the rules and the teams in `season` and starts it.
void seasonSetup_createSeason(void);

// How the rules read, like "Knockout of 4 teams"
char* seasonSetup_writePlayoffs(const SeasonRules* rules, char* end);

// The rules of the chosen game, like "7 innings, mercy at 10 runs"
void seasonSetup_writeGameRules(char* text);

#endif // !__MENUS_MODS_MENU_SEASON_SETUP_H_
