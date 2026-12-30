#ifndef __MENUS_MODS_MENU_CARD_CLUB_MENU_H_
#define __MENUS_MODS_MENU_CARD_CLUB_MENU_H_

#include "menus/mods_menu/card_themes.h"

// The first page of Ultimate Team (main/mods/ultimate_team.h): a profile's team, its cards, and the shop with its packs and its
// dust. The main menu opens it for any profile, and before a match it is there for each player.

typedef enum _CLUB_ACTION {
    CLUB_ACTION_NONE,
    CLUB_ACTION_BACK,
    CLUB_ACTION_PLAY,
    CLUB_ACTION_OPEN_PACK,
    CLUB_ACTION_OPEN_THEME, // a pack of cardClubMenu_getTheme
    CLUB_ACTION_CARDS,
    CLUB_ACTION_TEAM,
    CLUB_ACTION_TRADE,
    CLUB_ACTION_INVENTORY,
    CLUB_ACTION_LAST_PROFILE,
    CLUB_ACTION_NEXT_PROFILE,
} CLUB_ACTION;

void cardClubMenu_setHome(BOOL isHome); // it is open without a match
void cardClubMenu_open(int team); // also loads the profile's cards into cardTeams
CLUB_ACTION cardClubMenu_update(u16 pressed, u16 repeated);
CARD_THEME cardClubMenu_getTheme(void);
void cardClubMenu_draw(int frame);
const char* cardClubMenu_getNews(void); // what the last game earned, after ultimateTeam_takeNews

#endif // !__MENUS_MODS_MENU_CARD_CLUB_MENU_H_
