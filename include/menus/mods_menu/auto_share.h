#ifndef __MENUS_MODS_MENU_AUTO_SHARE_H_
#define __MENUS_MODS_MENU_AUTO_SHARE_H_

#include "mssbTypes.h"

// Two memory cards that have shared their profiles before (profile_merge.h) share the new games by themselves, the first
// time that the main menu opens after the start of the game or after a match.

// It also saves what changed on the pages behind the main menu: opened packs, the rewards of a tournament, new profiles.
void autoShare_noteOpened(void);

// Call it every frame that the main menu could take input. TRUE: it has to wait.
BOOL autoShare_update(void);

void autoShare_draw(void);

#endif // !__MENUS_MODS_MENU_AUTO_SHARE_H_
