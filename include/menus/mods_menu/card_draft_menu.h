#ifndef __MENUS_MODS_MENU_CARD_DRAFT_MENU_H_
#define __MENUS_MODS_MENU_CARD_DRAFT_MENU_H_

#include "mssbTypes.h"

// Card Draft: the 30 cards of all packs lie on the table, and the teams take turns until each has 15 of them.

void cardDraftMenu_open(void); // takes the cards of cardTeams
int cardDraftMenu_getTeam(void); // whose turn it is
int cardDraftMenu_getMateTurn(void); // which of its turns, for card_turns.h
BOOL cardDraftMenu_update(u16 pressed, u16 repeated); // TRUE when all cards are taken
BOOL cardDraftMenu_takesBack(void); // B only goes back a step on this page
void cardDraftMenu_draw(int frame, const char* note);

#endif // !__MENUS_MODS_MENU_CARD_DRAFT_MENU_H_
