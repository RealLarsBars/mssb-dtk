#ifndef __GAME_MODS_REMATCH_MENU_H_
#define __GAME_MODS_REMATCH_MENU_H_

#include "main/ui/ui_records.h"

// The Rematch button beside To Main Menu and Score Book after an Exhibition game. It opens two buttons in their place:
// Same Teams and Random Teams. In a series that nobody has won yet it is Next Game instead, and opens nothing.

#define REMATCH_CURSOR 2 // pauseControl.cursor on the Rematch button

BOOL rematchMenu_isOffered(void);

// Places the game's two buttons and draws the third. `menu` is the record that they slide in and out with.
void rematchMenu_start(UIRecord* menu, UIRecord* toMainMenu, UIRecord* scoreBook);

// Call it before the records go away.
void rematchMenu_stop(void);

// Handles the buttons of the controller for this frame. Returns TRUE when a rematch was picked.
BOOL rematchMenu_control(u32 newButtons);

// Whether the cursor is on the Rematch button or in what it opens. The game's own buttons need this frame's input then.
BOOL rematchMenu_hasCursor(void);

#endif // !__GAME_MODS_REMATCH_MENU_H_
