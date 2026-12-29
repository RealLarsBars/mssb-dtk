#ifndef __MENUS_MODS_MENU_CARD_CLUB_MENU_H_
#define __MENUS_MODS_MENU_CARD_CLUB_MENU_H_

#include "main/mods/card_box.h"

// The first page of Ultimate Team (main/mods/ultimate_team.h): a profile's team, its packs and its dust.

typedef enum _CLUB_ACTION {
    CLUB_ACTION_NONE,
    CLUB_ACTION_BACK,
    CLUB_ACTION_PLAY,
    CLUB_ACTION_OPEN_PACK,
    CLUB_ACTION_CARDS,
} CLUB_ACTION;

void cardClubMenu_open(int team); // also loads the profile's cards into cardTeams
CLUB_ACTION cardClubMenu_update(u16 pressed, u16 repeated);
void cardClubMenu_draw(int frame);

#endif // !__MENUS_MODS_MENU_CARD_CLUB_MENU_H_
