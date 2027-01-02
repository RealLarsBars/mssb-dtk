#ifndef __MENUS_MODS_MENU_CARD_TURNS_H_
#define __MENUS_MODS_MENU_CARD_TURNS_H_

#include "mssbTypes.h"

// Teammates take turns with the packs and in Card Draft (main/mods/doubles.h). On all other pages, the whole team has the
// controls, and so has one whose turn belongs to an unplugged controller.

#define CARD_TURNS_SHARED -1 // instead of a turn: everybody at once

void cardTurns_start(int team, int player); // who has turn 0
void cardTurns_startRandom(int team);
void cardTurns_set(int team, int turn); // from 0, or CARD_TURNS_SHARED
void cardTurns_stop(void);              // all teams share their controls

// The controller whose turn it is, or -1 if that's everybody
int cardTurns_getPort(int team);

BOOL cardTurns_hasMates(int team); // who take turns
// Who has a turn, or the name of a team without mates
const char* cardTurns_getName(int team, int turn);

#endif // !__MENUS_MODS_MENU_CARD_TURNS_H_
