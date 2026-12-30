#ifndef __MENUS_MODS_MENU_CARD_BINDER_MENU_H_
#define __MENUS_MODS_MENU_CARD_BINDER_MENU_H_

#include "mssbTypes.h"

// The pages with all cards that a team keeps (card_club.h), to put them on the team. In Ultimate Team they have a place for
// every card there is, and the profile can upgrade its cards. It takes all places of the team in card_pictures.h.
void cardBinderMenu_open(int team);

BOOL cardBinderMenu_update(u16 pressed, u16 repeated); // TRUE when it closes
BOOL cardBinderMenu_isLooking(void); // at one card, over the page
void cardBinderMenu_draw(int frame);

#endif // !__MENUS_MODS_MENU_CARD_BINDER_MENU_H_
