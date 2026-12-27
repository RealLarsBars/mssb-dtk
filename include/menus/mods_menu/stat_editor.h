#ifndef __MENUS_MODS_MENU_STAT_EDITOR_H_
#define __MENUS_MODS_MENU_STAT_EDITOR_H_

#include "mssbTypes.h"

// The view of the Mods menu for main/mods/stat_edits.h: a page of characters, and three pages of stats for each of them.
void statEditor_open(void);

// FALSE when the players leave it.
BOOL statEditor_update(u16 pressed, u16 repeated);

void statEditor_draw(void);

#endif // !__MENUS_MODS_MENU_STAT_EDITOR_H_
