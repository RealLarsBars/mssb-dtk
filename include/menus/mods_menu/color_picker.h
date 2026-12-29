#ifndef __MENUS_MODS_MENU_COLOR_PICKER_H_
#define __MENUS_MODS_MENU_COLOR_PICKER_H_

#include "mssbTypes.h"

// The popup of character select that shows every color of a character (variantPairs) side by side. Each team has its own, in
// its panel, next to the stat card.

typedef enum _COLOR_PICKER_RESULT {
    COLOR_PICKER_OPEN,
    COLOR_PICKER_MOVED,
    COLOR_PICKER_PICKED, // it has closed, and colorPicker_getColor has the color
    COLOR_PICKER_CLOSED, // without a choice
} COLOR_PICKER_RESULT;

void colorPicker_start(void); // when the team panels open
void colorPicker_stop(void);

// Starts at the character's own color. FALSE: the character has only one.
BOOL colorPicker_open(int team, int charID);
BOOL colorPicker_isOpen(int team);
int colorPicker_getColor(int team); // the CHAR_ID under the cursor

// Call it once a frame while it is open, with the buttons that were pressed and the ones that repeat.
COLOR_PICKER_RESULT colorPicker_update(int team, u16 pressed, u16 repeated);

#endif // !__MENUS_MODS_MENU_COLOR_PICKER_H_
