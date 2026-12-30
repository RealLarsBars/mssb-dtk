#ifndef __MENUS_MODS_MENU_HUB_MENU_H_
#define __MENUS_MODS_MENU_HUB_MENU_H_

#include "menus/mods_menu/button_page.h"

// The pages behind two buttons of the main menu, More Modes and Profiles, each with buttons of its own (MENU_SCREEN_HUB). What
// they open belongs to the main menu, which comes back here afterwards.

typedef enum _HUB {
    HUB_MORE_MODES,
    HUB_PROFILES,
    HUB_COUNT,
} HUB;

typedef enum _HUB_RESULT {
    HUB_RESULT_NONE,
    // More Modes
    HUB_RESULT_CHALLENGE,
    HUB_RESULT_TOY_FIELD,
    HUB_RESULT_MINIGAMES,
    HUB_RESULT_PRACTICE,
    // Profiles
    HUB_RESULT_PROFILES,
    HUB_RESULT_STATS,
    HUB_RESULT_ACHIEVEMENTS,
    HUB_RESULT_SAVED_TEAMS,
    HUB_RESULT_MEMORY_CARDS,
    HUB_RESULT_RECORDS,
} HUB_RESULT;

// Their pictures on the main menu
extern const ButtonPicture moreModesPicture;
extern const ButtonPicture profilesPicture;

void hubMenuScreen(void);

// Call this just before the screen opens. Its last button is still selected.
void hubMenu_open(HUB hub);

// What the player chose, once.
HUB_RESULT hubMenu_takeResult(void);

// TRUE once after that, for the main menu to open the page again. It stays closed after a match.
BOOL hubMenu_isReturning(void);

#endif // !__MENUS_MODS_MENU_HUB_MENU_H_
