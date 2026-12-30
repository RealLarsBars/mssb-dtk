#ifndef __MENUS_MODS_MENU_CARD_TRADE_MENU_H_
#define __MENUS_MODS_MENU_CARD_TRADE_MENU_H_

#include "mssbTypes.h"

// The page where two profiles of Ultimate Team, or two people in a season, trade up to three cards each. In Ultimate Team
// the cards of a team can't go. In the season they can, but both sides give the same number. It takes all places of
// card_pictures.h.
void cardTradeMenu_open(int profile);
void cardTradeMenu_openForSeason(int team); // its number in season.teams

BOOL cardTradeMenu_update(u16 pressed, u16 repeated); // TRUE when it closes
void cardTradeMenu_draw(int frame);

#endif // !__MENUS_MODS_MENU_CARD_TRADE_MENU_H_
