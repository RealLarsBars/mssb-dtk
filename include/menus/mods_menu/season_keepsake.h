#ifndef __MENUS_MODS_MENU_SEASON_KEEPSAKE_H_
#define __MENUS_MODS_MENU_SEASON_KEEPSAKE_H_

#include "mssbTypes.h"

// Once a season with cards is over, everybody picks one card of their team there and keeps it for good in Ultimate Team.
// It takes two people with profiles, as for the other rewards.

BOOL seasonKeepsake_areWaiting(void); // somebody can still pick theirs
int seasonKeepsake_getNext(void);     // the first team that can

// The page for it, for one person after the other. It takes all places of card_pictures.h.
void seasonKeepsake_open(void);
BOOL seasonKeepsake_update(u16 pressed, u16 repeated); // TRUE when it closes
void seasonKeepsake_draw(int frame);

#endif // !__MENUS_MODS_MENU_SEASON_KEEPSAKE_H_
