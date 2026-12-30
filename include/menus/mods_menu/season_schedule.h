#ifndef __MENUS_MODS_MENU_SEASON_SCHEDULE_H_
#define __MENUS_MODS_MENU_SEASON_SCHEDULE_H_

#include "menus/mods_menu/season.h"

// The page of the season (season_menu.h) with all of its games: who plays whom, on which day and in which stadium.

void seasonSchedule_open(void); // with the cursor on the chosen game
void seasonSchedule_move(int direction);    // to the next game. It becomes the chosen one if people can play it now
void seasonSchedule_moveDay(int direction); // to the first game of another day or round
const char* seasonSchedule_getProblem(void); // why nobody can play the game at the cursor, or NULL
void seasonSchedule_draw(void);

// Who plays in a game of the playoffs, or where they come from
void seasonSchedule_writePlayoffSide(int game, int side, char* text);

#endif // !__MENUS_MODS_MENU_SEASON_SCHEDULE_H_
