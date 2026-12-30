#ifndef __MENUS_MODS_MENU_CARD_TRADE_MENU_H_
#define __MENUS_MODS_MENU_CARD_TRADE_MENU_H_

#include "mssbTypes.h"

// The page of Ultimate Team where two profiles trade cards: up to three from each, and none that are on a team. It takes all
// places of card_pictures.h.
void cardTradeMenu_open(int profile);

BOOL cardTradeMenu_update(u16 pressed, u16 repeated); // TRUE when it closes
void cardTradeMenu_draw(int frame);

#endif // !__MENUS_MODS_MENU_CARD_TRADE_MENU_H_
