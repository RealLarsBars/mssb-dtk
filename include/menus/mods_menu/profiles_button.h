#ifndef __MENUS_MODS_MENU_PROFILES_BUTTON_H_
#define __MENUS_MODS_MENU_PROFILES_BUTTON_H_

#include "menus/dictionary/dictionary.h"

// The option of the Records menu that opens the player profiles. The game has no picture for its name, so it is drawn along
// with the menu's own options. Its row is right after theirs.

#define RECORDS_OPTION_PROFILES 4
#define RECORDS_MENU_OPTIONS 5

// The options are this much closer together, to make room for it.
#define RECORDS_OPTION_SHIFT(row) (-4.0f - 10.0f * (row))

// `records` is the task that has the menu's UI records. Stop it before they are removed.
void profilesButton_start(const MenuTableTask* records);
void profilesButton_stop(void);

#endif // !__MENUS_MODS_MENU_PROFILES_BUTTON_H_
