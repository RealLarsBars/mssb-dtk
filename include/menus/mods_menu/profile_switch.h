#ifndef __MENUS_MODS_MENU_PROFILE_SWITCH_H_
#define __MENUS_MODS_MENU_PROFILE_SWITCH_H_

#include "mssbTypes.h"

// Z on any screen of the menus opens a small window where that controller chooses its profile, or makes a new one. The
// screen behind waits. If another controller plays as the chosen one, the window asks before taking it over. On the character
// screens Z already opens a character's details, so there it has to be held.

// Starts it, and lets every controller do what the first one can on the screens that only listen to that one.
void profileSwitch_start(void);

// Opens the window for a controller, as Z does.
void profileSwitch_open(int port);

// Asks whether the controller may take a profile over. FALSE: it doesn't have to, as nobody else plays as that one.
BOOL profileSwitch_ask(int port, int profile);

// Whether a controller is there. It stays TRUE while one is missing for a few frames.
BOOL profileSwitch_isPluggedIn(int port);

// Everyone's profile and what Z does, below the big buttons of a page. Call it while drawing.
void profileSwitch_drawPlayers(void);

// The Z button. `x` is its center.
void profileSwitch_drawZ(f32 x, f32 y, f32 height);

#endif // !__MENUS_MODS_MENU_PROFILE_SWITCH_H_
