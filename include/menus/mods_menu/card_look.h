#ifndef __MENUS_MODS_MENU_CARD_LOOK_H_
#define __MENUS_MODS_MENU_CARD_LOOK_H_

#include "main/mods/card_box.h"

// One card in front of everything, with three pages next to it: what its kind adds and what it has done, all of its
// stats, and its skills.

void cardLook_open(void);
BOOL cardLook_update(u16 pressed, u16 repeated); // TRUE when the player goes back

// `profile` has the card in Ultimate Team, so it has stats of its own. Otherwise PROFILE_NONE.
void cardLook_draw(const Card* card, int place, int profile, int frame);

#endif // !__MENUS_MODS_MENU_CARD_LOOK_H_
