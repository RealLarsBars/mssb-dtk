#ifndef __MENUS_MODS_MENU_SEASON_SETTLE_H_
#define __MENUS_MODS_MENU_SEASON_SETTLE_H_

#include "mssbTypes.h"

// The window over the season's pages (season_menu.h) in which the chosen game gets played, or ends without a match: with
// the score of a game that was played somewhere else, by chance, or as a forfeit.

typedef enum _SETTLE {
    SETTLE_NOTHING,
    SETTLE_PLAY,
    SETTLE_ENDED, // the season has the result
    SETTLE_CHANGE_RULES
} SETTLE;

void seasonSettle_open(void);
BOOL seasonSettle_isOpen(void);
SETTLE seasonSettle_update(u16 pressed, u16 repeated);
const char* seasonSettle_getResult(void); // of the last game that ended here, like "Alex 5, Sam 3"
void seasonSettle_draw(void); // with the help and the footer

#endif // !__MENUS_MODS_MENU_SEASON_SETTLE_H_
