#ifndef __MODS_CARD_LOOK_H_
#define __MODS_CARD_LOOK_H_

#include "main/mods/card_box.h"

// One card in front of everything, with three pages next to it: what its kind adds and what it has done, all of its
// stats, and its skills.

void cardLook_open(void);
BOOL cardLook_update(u16 pressed, u16 repeated); // TRUE when the player goes back

// `profile` is whose stats with the card to show, or PROFILE_NONE. hasOtherHand: the player bats with the other hand than usual.
void cardLook_draw(const Card* card, int place, int profile, BOOL hasOtherHand, int frame);

#endif // !__MODS_CARD_LOOK_H_
