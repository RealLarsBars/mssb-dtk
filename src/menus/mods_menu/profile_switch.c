#include "menus/mods_menu/profile_switch.h"
#include "main/mods/doubles.h"
#include "main/mods/menu_draw.h"
#include "main/mods/menu_frame.h"
#include "main/mods/profiles.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/ui/scene_transition.h"
#include "main/ui/ui_records.h"
#include "menus/mods_menu/auto_share.h"
#include "menus/mods_menu/card_packs_menu.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/system/menu_screen.h"
#include "static/menu_control.h"

#define INPUT_PRIORITY 0 // before any screen looks at the controllers: the Records menu does at 2
#define SWITCH_LAYER 2   // in front of the screens, but not of the fades between them

#define HOLD_FRAMES 24 // on the character screens
#define OPEN_STEP 48   // of 255 a frame

#define PICTURE_A 147 // of UI_TAG_GLYPH_SHEETS
#define PICTURE_B 148
#define PICTURE_ARROW_UP 346

#define WINDOW_WIDTH 300.0f
#define WINDOW_HEIGHT 134.0f
#define WINDOW_X (320.0f - 0.5f * WINDOW_WIDTH)
#define WINDOW_Y (224.0f - 0.5f * WINDOW_HEIGHT)
#define NAME_Y (WINDOW_Y + 53.0f)
#define NAME_WIDTH 210.0f
#define NOTE_Y (WINDOW_Y + 79.0f)
#define BUTTONS_Y (WINDOW_Y + 100.0f)

#define HINT_X 606.0f
#define HINT_Y 408.0f

#define NOBODY (-1)

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle quietText = { 0xC4D4E4FF, 0xA8BCD0FF, FALSE, TRUE };

static s8 openPort = NOBODY;               // the controller whose window is open
static s8 shownPort;                       // the last one, while the window fades out
static s8 choice;                          // a profile, or PROFILE_NONE: a guest
static int shown;                          // 0 to 255
static u8 heldFrames[PAD_MAX_CONTROLLERS]; // of Z, on the character screens

// ---- Which screens ----

// Where a press of the first controller is the only one that counts.
static BOOL isForEveryone(void) {
    switch (menuControlVariables->currentScreen) {
        case MENU_SCREEN_TITLE:
        case MENU_SCREEN_MODS:
        case MENU_SCREEN_MAIN_MENU:
        case MENU_SCREEN_OPTIONS:
        case MENU_SCREEN_DICTIONARY:
        case MENU_SCREEN_RECORDS:
        case MENU_SCREEN_CHALLENGE_SAVE_SELECT:
        case MENU_SCREEN_PROFILES:
        case MENU_SCREEN_TOURNAMENT:
        case MENU_SCREEN_LAB:
        case MENU_SCREEN_SEASON:
            return TRUE;
        case MENU_SCREEN_CARD_PACKS:
            return cardPacks_isHome();
        default:
            return FALSE;
    }
}

static BOOL isCharacterScreen(void) {
    u16 screen = menuControlVariables->currentScreen;

    return screen == MENU_SCREEN_CAPTAIN_SELECT || screen == MENU_SCREEN_CHARACTER_SELECT ||
           screen == MENU_SCREEN_TEAM_MANAGEMENT;
}

// The Play Ball and Profiles pages have their own places for it. When packs are opened for a game, the cards already
// belong to the profiles.
static BOOL canOpen(void) {
    if (sceneTransition.state != SCENE_TRANSITION_NONE) {
        return FALSE;
    }
    switch (menuControlVariables->currentScreen) {
        case MENU_SCREEN_MODS:
        case MENU_SCREEN_MAIN_MENU:
        case MENU_SCREEN_OPTIONS:
        case MENU_SCREEN_DICTIONARY:
        case MENU_SCREEN_RECORDS:
        case MENU_SCREEN_STADIUM_SELECT:
        case MENU_SCREEN_GAME_SETTINGS:
        case MENU_SCREEN_TOURNAMENT:
        case MENU_SCREEN_LAB:
        case MENU_SCREEN_SEASON:
            return TRUE;
        case MENU_SCREEN_CARD_PACKS:
            return cardPacks_canChangeProfile();
        default:
            return isCharacterScreen();
    }
}

// ---- The controllers ----

static void addPad(PadInput* to, const PadInput* from) {
    to->hold |= from->hold;
    to->trg |= from->trg;
    to->rep |= from->rep;
    if (from->stickX * from->stickX + from->stickY * from->stickY > to->stickX * to->stickX + to->stickY * to->stickY) {
        to->stickX = from->stickX;
        to->stickY = from->stickY;
    }
}

// No screen sees a press until the window is closed. What the real controllers hold stays, as the next frame compares
// with it.
static void clearPads(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        PadInput* pad = &g_PadInput[port];

        g_RealPads[port].trg = g_RealPads[port].rep = 0;
        pad->hold = pad->trg = pad->rep = 0;
        pad->stickX = pad->stickY = pad->substickX = pad->substickY = 0;
    }
}

// ---- The window ----

static void open(int port) {
    openPort = shownPort = port;
    choice = profiles_getPicked(port);
    if (choice != PROFILE_NONE && !profiles_isMade(choice)) {
        choice = PROFILE_NONE;
    }
    menuDraw_init();
    playModsMenuSound(MENU_SFX_OPEN);
}

static void move(int direction) {
    int places = PROFILE_COUNT + 1; // the last one is the guest
    int place = choice == PROFILE_NONE ? PROFILE_COUNT : choice;

    do {
        place = (place + places + direction) % places;
    } while (place != PROFILE_COUNT && !profiles_isMade(place));
    choice = place == PROFILE_COUNT ? PROFILE_NONE : place;
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void pick(void) {
    profiles_pick(openPort, choice);
    if (menuControlVariables->currentScreen == MENU_SCREEN_CARD_PACKS && choice != PROFILE_NONE) {
        cardPacks_changeProfile(choice);
    } else if (menuControlVariables->currentScreen == MENU_SCREEN_MAIN_MENU) {
        autoShare_noteOpened(); // saves it
    }
    openPort = NOBODY;
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static void updateWindow(void) {
    const PadInput* pad = &g_RealPads[openPort];

    if (pad->trg & INPUT_BUTTON_A) {
        pick();
    } else if ((pad->trg & (INPUT_BUTTON_B | INPUT_TRIGGER_Z)) || pad->err == PAD_ERR_NO_CONTROLLER) {
        openPort = NOBODY;
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (pad->rep & INPUT_BUTTON_LEFT) {
        move(-1);
    } else if (pad->rep & INPUT_BUTTON_RIGHT) {
        move(1);
    }
}

// On the character screens a short press of Z reaches the screen when Z is let go.
static BOOL isHeldLong(int port) {
    PadInput* pad = &g_RealPads[port];

    if (pad->trg & INPUT_TRIGGER_Z) {
        pad->trg &= ~INPUT_TRIGGER_Z;
        heldFrames[port] = 1;
    } else if (heldFrames[port] != 0) {
        if (pad->hold & INPUT_TRIGGER_Z) {
            return ++heldFrames[port] >= HOLD_FRAMES;
        }
        heldFrames[port] = 0;
        pad->trg |= INPUT_TRIGGER_Z;
    }
    return FALSE;
}

static void clearHeldFrames(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        heldFrames[port] = 0;
    }
}

static void updateTask(void) {
    int port;

    if (openPort != NOBODY) {
        updateWindow();
        clearPads();
        return;
    }
    if (canOpen()) {
        BOOL isHolding = isCharacterScreen();

        for (port = 0; port < PAD_MAX_CONTROLLERS && openPort == NOBODY; port++) {
            if (isHolding ? isHeldLong(port) : (g_RealPads[port].trg & INPUT_TRIGGER_Z) != 0) {
                open(port);
            }
        }
        if (openPort != NOBODY) {
            clearHeldFrames();
            clearPads();
            return;
        }
        if (isHolding) {
            doubles_updatePads();
        }
    } else {
        clearHeldFrames();
    }
    if (isForEveryone()) {
        for (port = 1; port < PAD_MAX_CONTROLLERS; port++) {
            if (g_RealPads[port].err != PAD_ERR_NO_CONTROLLER) {
                addPad(&g_PadInput[0], &g_RealPads[port]);
            }
        }
    }
}

static const char* getNote(char* text) {
    int port;

    if (choice == PROFILE_NONE) {
        return "Guest games don't count for any profile";
    }
    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (port != shownPort && g_RealPads[port].err != PAD_ERR_NO_CONTROLLER && profiles_getPicked(port) == choice) {
            char* end = menuFrame_append(text, "Trades with Controller ");

            menuFrame_writeNumber(end, port + 1);
            return text;
        }
    }
    return "Your stats and records count for this profile";
}

static void drawButton(int picture, const char* text, f32 x) {
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, picture, x, BUTTONS_Y, 17.0f, 0, COLOR_WHITE);
    menuDraw_text(text, x + 13.0f, BUTTONS_Y, 9.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
}

static void drawTask(void) {
    char text[40];
    char* end;

    shown += openPort != NOBODY ? OPEN_STEP : -OPEN_STEP;
    if (shown > 255) {
        shown = 255;
    } else if (shown <= 0) {
        shown = 0;
        return;
    }
    screenDraw_begin(SWITCH_LAYER);
    screenDraw_setAlpha(shown);
    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    end = menuFrame_append(text, "Controller ");
    end = menuFrame_writeNumber(end, shownPort + 1);
    menuFrame_append(end, " Plays As");
    menuDraw_text(text, 320.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_orangePill(320.0f - 0.5f * NAME_WIDTH, NAME_Y, NAME_WIDTH, 26.0f);
    menuDraw_text(choice == PROFILE_NONE ? "GUEST" : profiles_getName(choice), 320.0f, NAME_Y, 12.0f, &menuSelectedText,
                  MENU_TEXT_CENTER, NAME_WIDTH - 24.0f);
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_ARROW_UP, 320.0f - 0.5f * NAME_WIDTH - 15.0f, NAME_Y, 18.0f, 3,
                    COLOR_WHITE);
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_ARROW_UP, 320.0f + 0.5f * NAME_WIDTH + 15.0f, NAME_Y, 18.0f, 1,
                    COLOR_WHITE);
    menuDraw_text(getNote(text), 320.0f, NOTE_Y, 8.5f, &quietText, MENU_TEXT_CENTER,
                  WINDOW_WIDTH - 4.0f * MENU_WINDOW_SIDE);
    drawButton(PICTURE_A, "Choose", 252.0f);
    drawButton(PICTURE_B, "Cancel", 338.0f);
}

void profileSwitch_drawHint(void) {
    f32 width = menuDraw_text("Change Profile", HINT_X, HINT_Y, 9.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);

    menuDraw_text("Z", HINT_X - width - 7.0f, HINT_Y, 9.0f, &menuSelectedText, MENU_TEXT_RIGHT, 0.0f);
}

void profileSwitch_start(void) {
    insertSceneTask(updateTask, INPUT_PRIORITY);
    insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY + 1);
}
