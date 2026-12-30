#ifndef __MENUS_MODS_MENU_MENU_KEYBOARD_H_
#define __MENUS_MODS_MENU_MENU_KEYBOARD_H_

#include "mssbTypes.h"

typedef enum _MENU_KEYBOARD {
    MENU_KEYBOARD_NAME, // a name of up to MODS_PRESET_NAME_LENGTH characters
    MENU_KEYBOARD_CODE, // a mod code, with only the characters that codes have
} MENU_KEYBOARD;

typedef enum _MENU_KEYBOARD_RESULT {
    MENU_KEYBOARD_OPEN,
    MENU_KEYBOARD_DONE,
    MENU_KEYBOARD_CANCELLED,
} MENU_KEYBOARD_RESULT;

void menuKeyboard_open(MENU_KEYBOARD type, const char* text);

// Handles a player's input for a frame. `port` is the one of controllerInputs.
MENU_KEYBOARD_RESULT menuKeyboard_update(int port);
MENU_KEYBOARD_RESULT menuKeyboard_updateInput(u16 pressed, u16 repeated);

// Until menuKeyboard_update has said that it is done or cancelled.
BOOL menuKeyboard_isOpen(void);
void menuKeyboard_draw(void);
const char* menuKeyboard_getText(void);

#endif // !__MENUS_MODS_MENU_MENU_KEYBOARD_H_
