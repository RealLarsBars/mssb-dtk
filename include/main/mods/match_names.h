#ifndef __MODS_MATCH_NAMES_H_
#define __MODS_MATCH_NAMES_H_

#include "main/ui/ui_records.h"

// Shows the players' profile names on the game settings screen, in the places where the game has P1 to P4: the choices
// of First Bat, and the top of the control options. A player alone who is a guest stays P1 to P4.

void matchNames_start(MenuScene* scene); // after the screen has picked its pictures
void matchNames_stop(void);

#endif // !__MODS_MATCH_NAMES_H_
