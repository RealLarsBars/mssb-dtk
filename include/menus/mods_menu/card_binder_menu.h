#ifndef __MENUS_MODS_MENU_CARD_BINDER_MENU_H_
#define __MENUS_MODS_MENU_CARD_BINDER_MENU_H_

#include "mssbTypes.h"

// The page with every card that a profile has pulled (main/mods/card_binder.h).

// It loads its pictures into TEAM_CARDS places of card_pictures.h, from `place` on.
void cardBinderMenu_open(int profile, int place);

// The cards of a team in Ultimate Team instead, to change and upgrade it. It takes all places of that team.
void cardBinderMenu_openClub(int team);

BOOL cardBinderMenu_update(u16 pressed, u16 repeated); // TRUE when it closes
void cardBinderMenu_draw(int frame);

#endif // !__MENUS_MODS_MENU_CARD_BINDER_MENU_H_
