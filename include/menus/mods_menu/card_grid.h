#ifndef __MENUS_MODS_MENU_CARD_GRID_H_
#define __MENUS_MODS_MENU_CARD_GRID_H_

#include "main/mods/card_box.h"

// Pages of cards to look through, the rarest first: those of many packs at once, those that a profile can trade, or those
// that can come on a team.

typedef enum _CARD_GRID_ACTION { CARD_GRID_ACTION_NONE, CARD_GRID_ACTION_CHOOSE, CARD_GRID_ACTION_BACK } CARD_GRID_ACTION;

// It takes all places of `team` in card_pictures.h. `profile` is whose stats to show with a card.
void cardGrid_start(int team, int profile);
void cardGrid_showPosition(int position); // each card shows how good it is there
void cardGrid_add(const Card* card, int copies, BOOL isNew); // a card that it has already only gets more copies
void cardGrid_sort(void); // after all cards
void cardGrid_open(void); // after that

int cardGrid_getCount(void);
const Card* cardGrid_getCard(int index);
const Card* cardGrid_getChosen(void);
BOOL cardGrid_isLooking(void); // at one card

CARD_GRID_ACTION cardGrid_update(u16 pressed, u16 repeated);
void cardGrid_draw(int frame); // without the header and the footer
void cardGrid_drawLook(int frame); // the card that the player looks at, after everything else

#endif // !__MENUS_MODS_MENU_CARD_GRID_H_
