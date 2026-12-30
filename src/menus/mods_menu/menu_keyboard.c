#include "menus/mods_menu/menu_keyboard.h"
#include "main/mods/mod_settings.h"
#include "main/system/input_types.h"
#include "main/team_management/roster_data.h"
#include "main/ui/ui_records.h"
#include "menus/mods_menu/mod_codes.h"
#include "menus/mods_menu/mods_menu.h"
#include "string.h"

#define ROWS 4 // of characters; the row of actions is below them
#define KEY_WIDTH 44.0f
#define KEY_HEIGHT 28.0f
#define KEY_PITCH_X 48.0f
#define KEY_PITCH_Y 34.0f
#define FIRST_KEY_Y 132.0f
#define ACTION_Y 274.0f
#define ACTION_WIDTH 124.0f
#define ACTION_PITCH 136.0f
#define FIELD_Y 82.0f
#define KEY_COLOR 0x10588EFF
#define FIELD_COLOR 0x0A1C44E0
#define BLINK_FRAMES 32

enum { ACTION_SPACE, ACTION_DELETE, ACTION_DONE, ACTION_COUNT };

static const char* const actionNames[ACTION_COUNT] = { "SPACE", "DELETE", "DONE" };

static const char nameKeys[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,-'0123456789";
static const char codeKeys[] = MOD_CODE_CHARACTERS;

static const MenuTextStyle fieldText = { 0xFFFFFFFF, 0xE1E1E8FF, FALSE, TRUE };

typedef struct MenuKeyboard {
    MENU_KEYBOARD type;
    int row; // ROWS: the actions
    int column;
    int length;
    int frame;
    char text[MOD_CODE_LENGTH + 1];
} MenuKeyboard;

static MenuKeyboard keyboard;
static BOOL isOpen;

static int getColumnCount(void) {
    return keyboard.type == MENU_KEYBOARD_CODE ? 8 : 10;
}

static int getMostCharacters(void) {
    return keyboard.type == MENU_KEYBOARD_CODE ? MOD_CODE_LENGTH : MODS_PRESET_NAME_LENGTH;
}

// Codes have no spaces.
static int getFirstAction(void) {
    return keyboard.type == MENU_KEYBOARD_CODE ? ACTION_DELETE : ACTION_SPACE;
}

static char getKey(int row, int column) {
    const char* keys = keyboard.type == MENU_KEYBOARD_CODE ? codeKeys : nameKeys;

    return keys[row * getColumnCount() + column];
}

void menuKeyboard_open(MENU_KEYBOARD type, const char* text) {
    memset(&keyboard, 0, sizeof(keyboard));
    keyboard.type = type;
    isOpen = TRUE;
    while (text[keyboard.length] != '\0' && keyboard.length < getMostCharacters()) {
        keyboard.text[keyboard.length] = text[keyboard.length];
        keyboard.length++;
    }
}

const char* menuKeyboard_getText(void) {
    return keyboard.text;
}

static void type(char character) {
    if (keyboard.length == getMostCharacters()) {
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    keyboard.text[keyboard.length++] = character;
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static void deleteLast(void) {
    if (keyboard.length == 0) {
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    keyboard.text[--keyboard.length] = '\0';
    playModsMenuSound(MENU_SFX_CANCEL);
}

static void moveCursor(u16 pressed) {
    int actions = ACTION_COUNT - getFirstAction();
    int columns = keyboard.row == ROWS ? actions : getColumnCount();
    int row = keyboard.row;

    if (pressed & INPUT_BUTTON_LEFT) {
        keyboard.column = (keyboard.column + columns - 1) % columns;
    } else if (pressed & INPUT_BUTTON_RIGHT) {
        keyboard.column = (keyboard.column + 1) % columns;
    } else if (pressed & INPUT_BUTTON_UP) {
        row = (row + ROWS) % (ROWS + 1);
    } else if (pressed & INPUT_BUTTON_DOWN) {
        row = (row + 1) % (ROWS + 1);
    } else {
        return;
    }
    // The actions are wider than the keys, so the cursor goes to the nearest one.
    if (row == ROWS && keyboard.row != ROWS) {
        keyboard.column = keyboard.column * actions / getColumnCount();
    } else if (row != ROWS && keyboard.row == ROWS) {
        keyboard.column = (2 * keyboard.column + 1) * getColumnCount() / (2 * actions);
    }
    keyboard.row = row;
    playModsMenuSound(MENU_SFX_CURSOR);
}

BOOL menuKeyboard_isOpen(void) {
    return isOpen;
}

MENU_KEYBOARD_RESULT menuKeyboard_update(int port) {
    controllerInputStruct* input = &Static_Stats_Tables.controllerInputs[port];

    return menuKeyboard_updateInput(input->newInput, input->processedInput);
}

MENU_KEYBOARD_RESULT menuKeyboard_updateInput(u16 pressed, u16 repeated) {
    BOOL isDone = FALSE;

    keyboard.frame++;
    if (pressed & INPUT_BUTTON_START) {
        isDone = TRUE;
    } else if (pressed & INPUT_BUTTON_A) {
        if (keyboard.row < ROWS) {
            type(getKey(keyboard.row, keyboard.column));
        } else {
            switch (getFirstAction() + keyboard.column) {
            case ACTION_SPACE:
                type(' ');
                break;
            case ACTION_DELETE:
                deleteLast();
                break;
            case ACTION_DONE:
                isDone = TRUE;
                break;
            }
        }
    } else if (pressed & INPUT_BUTTON_B) {
        if (keyboard.length == 0) {
            playModsMenuSound(MENU_SFX_CANCEL);
            isOpen = FALSE;
            return MENU_KEYBOARD_CANCELLED;
        }
        deleteLast();
    } else {
        moveCursor(repeated);
    }
    isOpen = !isDone;
    return isDone ? MENU_KEYBOARD_DONE : MENU_KEYBOARD_OPEN;
}

static void drawKey(const char* text, f32 centerX, f32 centerY, f32 width, BOOL isSelected) {
    if (isSelected) {
        menuDraw_orangePill(centerX - 0.5f * width, centerY, width, KEY_HEIGHT);
    } else {
        menuDraw_pill(centerX - 0.5f * width, centerY, width, KEY_HEIGHT, KEY_COLOR);
    }
    menuDraw_text(text, centerX, centerY, 11.0f, &menuValueText, MENU_TEXT_CENTER, width - 8.0f);
}

static void drawField(void) {
    char shown[MOD_CODE_SIZE];
    f32 width;

    menuDraw_pill(130.0f, FIELD_Y, 380.0f, 36.0f, FIELD_COLOR);
    if (keyboard.type == MENU_KEYBOARD_CODE) {
        modCodes_addDashes(keyboard.text, shown);
    } else {
        strcpy(shown, keyboard.text);
    }
    width = menuDraw_text(shown, 320.0f, FIELD_Y, 14.0f, &fieldText, MENU_TEXT_CENTER, 340.0f);
    if (keyboard.frame % BLINK_FRAMES < BLINK_FRAMES / 2 && keyboard.length < getMostCharacters()) {
        screenDraw_rect(320.0f + 0.5f * width + 3.0f, FIELD_Y - 9.0f, 2.0f, 18.0f, 0xFFB03CFF);
    }
}

void menuKeyboard_draw(void) {
    int columns = getColumnCount();
    int actions = ACTION_COUNT - getFirstAction();
    int row;
    int column;

    drawField();
    for (row = 0; row < ROWS; row++) {
        for (column = 0; column < columns; column++) {
            char key[2];

            key[0] = getKey(row, column);
            key[1] = '\0';
            drawKey(key, 320.0f + (column - 0.5f * (columns - 1)) * KEY_PITCH_X, FIRST_KEY_Y + row * KEY_PITCH_Y, KEY_WIDTH,
                    row == keyboard.row && column == keyboard.column);
        }
    }
    for (column = 0; column < actions; column++) {
        drawKey(actionNames[getFirstAction() + column], 320.0f + (column - 0.5f * (actions - 1)) * ACTION_PITCH, ACTION_Y,
                ACTION_WIDTH, keyboard.row == ROWS && column == keyboard.column);
    }
}
