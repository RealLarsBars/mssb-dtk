#include "menus/mods_menu/side_select.h"
#include "main/mods/doubles.h"
#include "main/mods/profiles.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/menu_frame.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define LAST_FRAME 9999 // of a layout element: its final state

// Pictures and layout elements of GLYPHS
enum {
    ICON_PLAYER_1 = 208, // P1, then P2 to P4
    ICON_ARROW_UP = 346,
    ICON_TEAMS = 30,
    ELEMENT_RULES_PANEL = 0x10D,
};

#define PANEL_X 60.0f
#define PANEL_Y 50.0f
#define PANEL_ELEMENT_HEIGHT 130.0f
#define TITLES_Y 73.0f
#define ROW_FIRST_Y 112.0f
#define ROW_PITCH 45.0f
#define FIRST_SIDE_X 255.0f
#define SIDE_WIDTH 115.0f
#define SLIDE_SPEED 0.2f // how much of the way a player's tag goes each frame

typedef enum _SIDE { SIDE_LEFT, SIDE_NONE, SIDE_RIGHT, SIDE_COUNT } SIDE;

typedef enum _SIDE_SELECT_STEP {
    SIDE_SELECT_STEP_ENTER,
    SIDE_SELECT_STEP_OPEN,
    SIDE_SELECT_STEP_INPUT,
    SIDE_SELECT_STEP_LEAVE,
} SIDE_SELECT_STEP;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static SIDE_SELECT_STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static BOOL isDone;    // the players picked their sides, and didn't go back
static f32 tagX[PAD_MAX_CONTROLLERS];

// Kept for the next game.
static u8 sides[PAD_MAX_CONTROLLERS] = { SIDE_LEFT, SIDE_NONE, SIDE_NONE, SIDE_NONE };

static BOOL isPluggedIn(int port) {
    return g_RealPads[port].err != PAD_ERR_NO_CONTROLLER;
}

// An unplugged controller keeps its side, but doesn't play.
static SIDE getSide(int port) {
    return isPluggedIn(port) ? (SIDE)sides[port] : SIDE_NONE;
}

static int countPlayers(SIDE side) {
    int count = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (getSide(port) == side) {
            count++;
        }
    }
    return count;
}

BOOL sideSelect_isNeeded(void) {
    int count = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        count += isPluggedIn(port);
    }
    return count > 1;
}

static f32 getSideX(SIDE side) {
    return FIRST_SIDE_X + SIDE_WIDTH * side;
}

static void leave(BOOL isGoingOn) {
    isDone = isGoingOn;
    step = SIDE_SELECT_STEP_LEAVE;
    playModsMenuSound(isGoingOn ? MENU_SFX_CONFIRM : MENU_SFX_CANCEL);
    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

// All of them, and then playing as a guest
static void pickNextProfile(int port) {
    int next = profiles_getPicked(port) + 1;

    profiles_pick(port, next < PROFILE_COUNT ? next : PROFILE_NONE);
}

static void updateInput(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        const PadInput* pad = &g_RealPads[port];

        if (!isPluggedIn(port)) {
            continue;
        }
        if (pad->trg & INPUT_BUTTON_B) {
            leave(FALSE);
            return;
        }
        if (pad->trg & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
            if (sides[port] != SIDE_NONE) {
                leave(TRUE);
                return;
            }
            sides[port] = countPlayers(SIDE_RIGHT) < countPlayers(SIDE_LEFT) ? SIDE_RIGHT : SIDE_LEFT;
            playModsMenuSound(MENU_SFX_CURSOR);
        } else if (pad->trg & INPUT_BUTTON_Y) {
            pickNextProfile(port);
            playModsMenuSound(MENU_SFX_CURSOR);
        } else if ((pad->rep & INPUT_BUTTON_LEFT) && sides[port] > SIDE_LEFT) {
            sides[port]--;
            playModsMenuSound(MENU_SFX_CURSOR);
        } else if ((pad->rep & INPUT_BUTTON_RIGHT) && sides[port] < SIDE_RIGHT) {
            sides[port]++;
            playModsMenuSound(MENU_SFX_CURSOR);
        }
    }
}

// The left team is team 0, unless it's empty: the game wants its first team to have a player.
static void startDoubles(void) {
    SIDE firstSide = countPlayers(SIDE_LEFT) != 0 ? SIDE_LEFT : SIDE_RIGHT;
    s8 teams[PAD_MAX_CONTROLLERS];
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        SIDE side = getSide(port);

        teams[port] = side == SIDE_NONE ? DOUBLES_NOBODY : side != firstSide;
    }
    // One player on the first controller is the game's own start, where a second player can still join.
    if (teams[0] == 0 && countPlayers(SIDE_NONE) == PAD_MAX_CONTROLLERS - 1) {
        return;
    }
    doubles_start(teams);
}

// ---- Drawing ----

static void drawRow(int port, f32 y) {
    SIDE side = getSide(port);

    screenDraw_rect(PANEL_X + 10.0f, y - 0.5f * ROW_PITCH, 500.0f, 1.0f, 0x14285A59);
    menuDraw_text(profiles_getName(profiles_getPicked(port)), 72.0f, y, 12.5f, side == SIDE_NONE ? &titleText : &menuSelectedText, MENU_TEXT_LEFT, 118.0f);
    tagX[port] += (getSideX(side) - tagX[port]) * SLIDE_SPEED;
    if (side != SIDE_NONE) {
        menuDraw_orangePill(tagX[port] - 40.0f, y, 80.0f, 32.0f);
    } else {
        menuDraw_pill(tagX[port] - 40.0f, y, 80.0f, 32.0f, 0x0A2250A0);
    }
    screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, tagX[port], y, 24.0f, 0, COLOR_WHITE);
    if (side != SIDE_LEFT) {
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, tagX[port] - 51.0f, y, 14.0f, 3, COLOR_WHITE);
    }
    if (side != SIDE_RIGHT) {
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, tagX[port] + 51.0f, y, 14.0f, 1, COLOR_WHITE);
    }
}

static void drawSidesHelp(void) {
    static const char* const help[PAD_MAX_CONTROLLERS + 1] = {
        "Press A, left or right to join a team.",
        "A player alone on a team does everything,\nbatting, running, pitching and fielding.",
        "Two on a team take turns at bat. One pitches, the other\nfields hit balls, and they swap jobs every inning.",
        "Three on a team take turns at bat. One pitches, one plays\ninfield, one plays outfield. The jobs rotate every inning.",
        "Four on a team take turns at bat. In the field, one rests and\nthree pitch, play infield and outfield. It changes every inning.",
    };
    static const char* const titles[PAD_MAX_CONTROLLERS + 1] = {
        "Pick a Side", "One on a Team", "Two on a Team", "Three on a Team", "Four on a Team",
    };
    int left = countPlayers(SIDE_LEFT);
    int right = countPlayers(SIDE_RIGHT);
    int most = left > right ? left : right;
    const char* note = "";

    if (most != 0 && (left == 0 || right == 0)) {
        note = "The computer plays the other team.";
    }
    menuFrame_drawHelp(titles[most], help[most], note);
}

static void drawTask(void) {
    static const char* const sideNames[SIDE_COUNT] = { "LEFT TEAM", "NOT PLAYING", "RIGHT TEAM" };
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Join or Start" }, { FOOTER_Y, "Change Profile" }, { FOOTER_B, "Back" } };
    f32 y = ROW_FIRST_Y;
    int rows = 0;
    int i;

    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        rows += isPluggedIn(i);
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    menuFrame_drawHeader("Pick Your Sides", ICON_TEAMS);
    screenDraw_element(GLYPHS, ELEMENT_RULES_PANEL, LAST_FRAME, PANEL_X, PANEL_Y, 1.0f,
                       (ROW_FIRST_Y + ROW_PITCH * (rows - 0.5f) + 8.0f - PANEL_Y) / PANEL_ELEMENT_HEIGHT, COLOR_WHITE);
    for (i = 0; i < SIDE_COUNT; i++) {
        menuDraw_text(sideNames[i], getSideX((SIDE)i), TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, SIDE_WIDTH - 12.0f);
    }
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (isPluggedIn(i)) {
            drawRow(i, y);
            y += ROW_PITCH;
        }
    }
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    drawSidesHelp();
}

static void updateBackgroundTask(void) {
    if (isClosing) {
        removeGraphicsElementFromScene(currentDrawingItem);
        removeCurrentDrawingItem();
    }
}

static void openBackgroundTask(void) {
    addGraphicsElementToScene(currentDrawingItem, menuFrame_background);
    currentDrawingItem->func = updateBackgroundTask;
}

// ---- The screen ----

void sideSelectScreen(void) {
    int port;

    switch (step) {
    case SIDE_SELECT_STEP_ENTER:
        if (sceneTransition.covered) {
            step = SIDE_SELECT_STEP_OPEN;
        }
        break;
    case SIDE_SELECT_STEP_OPEN:
        isClosing = isDone = FALSE;
        for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
            tagX[port] = getSideX(getSide(port));
        }
        menuDraw_init();
        insertSceneTask(openBackgroundTask, 0x3000);
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        step = SIDE_SELECT_STEP_INPUT;
        break;
    case SIDE_SELECT_STEP_INPUT:
        if (sceneTransition.state == SCENE_TRANSITION_NONE) {
            updateInput();
        }
        break;
    case SIDE_SELECT_STEP_LEAVE:
        if (sceneTransition.covered) {
            // Everyone who was on a side may have been unplugged since.
            isDone = isDone && countPlayers(SIDE_NONE) != PAD_MAX_CONTROLLERS;
            if (isDone) {
                startDoubles();
            }
            isClosing = TRUE;
            step = SIDE_SELECT_STEP_ENTER;
            changeScreenVariables(MENU_SCREEN_MAIN_MENU);
        }
        break;
    }
}

BOOL sideSelect_takeResult(void) {
    BOOL result = isDone;

    isDone = FALSE;
    return result;
}
