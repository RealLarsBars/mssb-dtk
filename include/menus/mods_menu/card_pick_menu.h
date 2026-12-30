#ifndef __MENUS_MODS_MENU_CARD_PICK_MENU_H_
#define __MENUS_MODS_MENU_CARD_PICK_MENU_H_

#include "main/mods/card_box.h"

// All cards that a team keeps (card_club.h), to pick one for a place of its field or its bench (card_team_menu.h). The ones
// that play best there come first. The pictures are in the places of the team, which has to load its own again afterwards.

typedef enum _CARD_PICK { CARD_PICK_OPEN, CARD_PICK_CLOSED, CARD_PICK_DONE } CARD_PICK;

// `spot` is one of CardTeam.spots, and `rate` says how good a card is there.
void cardPickMenu_open(int team, int spot, int (*rate)(const Card* card, int spot));

CARD_PICK cardPickMenu_update(u16 pressed, u16 repeated);
const Card* cardPickMenu_getCard(void); // the picked one
void cardPickMenu_draw(int frame);

#endif // !__MENUS_MODS_MENU_CARD_PICK_MENU_H_
