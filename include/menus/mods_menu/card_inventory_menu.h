#ifndef __MENUS_MODS_MENU_CARD_INVENTORY_MENU_H_
#define __MENUS_MODS_MENU_CARD_INVENTORY_MENU_H_

#include "main/mods/card_box.h"

// What a profile owns in Ultimate Team: its packs, dust and cards of each kind, and its best ones. L and R go to its
// achievements.

void cardInventoryMenu_open(int team); // of cardTeams, after cardClubMenu_open
BOOL cardInventoryMenu_update(u16 pressed, u16 repeated); // TRUE when the player goes back
void cardInventoryMenu_draw(int frame);

#endif // !__MENUS_MODS_MENU_CARD_INVENTORY_MENU_H_
