#ifndef __MENUS_MODS_MENU_PROFILE_SWITCH_H_
#define __MENUS_MODS_MENU_PROFILE_SWITCH_H_

#include "mssbTypes.h"

// Z on any screen of the menus opens a small window where that controller chooses its profile. The screen behind waits.
// On the character screens Z already opens a character's details, so there it has to be held.

// Starts it, and lets every controller do what the first one can on the screens that only listen to that one.
void profileSwitch_start(void);

// What Z does, for the main menu. Call it while drawing.
void profileSwitch_drawHint(void);

#endif // !__MENUS_MODS_MENU_PROFILE_SWITCH_H_
