#ifndef __MENUS_MODS_MENU_CARD_THEMES_H_
#define __MENUS_MODS_MENU_CARD_THEMES_H_

#include "main/mods/card_box.h"

// Packs of the Pack Shop that only have cards for some positions. They are filled like any other pack, and then each card
// is changed for one of the theme with the same rarity and kind, so those are as rare as always.

typedef enum _CARD_THEME {
    CARD_THEME_NONE,
    CARD_THEME_PITCHERS,
    CARD_THEME_CATCHERS,
    CARD_THEME_INFIELD,
    CARD_THEME_OUTFIELD,
    CARD_THEME_COUNT
} CARD_THEME;

#define THEME_PACK_PRICE 300 // in dust. The others cost ULTIMATE_PACK_PRICE

const char* cardThemes_getName(CARD_THEME theme); // like "Pitcher Pack"
const char* cardThemes_getHelp(CARD_THEME theme);

// Pays for one and opens it right away, like ultimateTeam_openPack. FALSE: not enough dust
BOOL cardThemes_openPack(CARD_THEME theme, int profile, Card* cards, u16* dust);

int cardThemes_getOdds(CARD_THEME theme, const Card* card); // like cardBox_getOdds

#endif // !__MENUS_MODS_MENU_CARD_THEMES_H_
