#include "menus/mods_menu/side_select.h"
#include "main/mods/achievements.h"
#include "main/mods/doubles.h"
#include "main/mods/profiles.h"
#include "main/mods/tournament.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/main_menu/main_menu.h"
#include "menus/mods_menu/menu_frame.h"
#include "menus/mods_menu/menu_keyboard.h"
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
#define ARROWS_X 74.0f
#define NAME_X 89.0f
#define NAME_WIDTH 104.0f
#define PLAYER_X 236.0f // without sides
#define RECORD_X 376.0f
#define COUNT_X 494.0f
#define FIRST_SIDE_X 255.0f
#define SIDE_WIDTH 115.0f
#define SLIDE_SPEED 0.2f // how much of the way a player's tag goes each frame

typedef enum _SIDE { SIDE_LEFT, SIDE_NONE, SIDE_RIGHT, SIDE_COUNT } SIDE;

typedef enum _SIDE_SELECT_STEP {
    SIDE_SELECT_STEP_ENTER,
    SIDE_SELECT_STEP_OPEN,
    SIDE_SELECT_STEP_INPUT,
    SIDE_SELECT_STEP_NAME,
    SIDE_SELECT_STEP_LEAVE,
} SIDE_SELECT_STEP;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static SIDE_SELECT_STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static BOOL isDone;    // the players picked everything, and didn't go back
static int namingPort; // the controller whose profile gets a name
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

// Only the first two controllers can play in a tournament, each with its own team.
static BOOL isShown(int port) {
    return isPluggedIn(port) && (tournament_getWantedTeams() == 0 || port < 2);
}

static int countShown(void) {
    int count = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        count += isShown(port);
    }
    return count;
}

// Without them, the players only pick their profiles.
static BOOL hasSides(void) {
    return tournament_getWantedTeams() == 0 && countShown() > 1;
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

// Goes round all of them and GUEST.
static void moveProfile(int port, int by) {
    int count = PROFILE_COUNT + 1;
    int next = (profiles_getPicked(port) - PROFILE_NONE + by + count) % count;

    profiles_pick(port, next + PROFILE_NONE);
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void openName(int port) {
    if (profiles_getPicked(port) == PROFILE_NONE) {
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    assignPlayerPorts(); // for a controller that was plugged in since
    namingPort = port;
    menuKeyboard_open(MENU_KEYBOARD_NAME, profiles[profiles_getPicked(port)].name);
    step = SIDE_SELECT_STEP_NAME;
    playModsMenuSound(MENU_SFX_OPEN);
}

static void updateName(void) {
    int player;

    // The keyboard reads the players' input, who aren't numbered like their controllers.
    for (player = 0; player < PAD_MAX_CONTROLLERS - 1; player++) {
        if (Static_Stats_Tables.playerNumberByPort[player] == namingPort) {
            break;
        }
    }
    switch (isPluggedIn(namingPort) ? menuKeyboard_update(player) : MENU_KEYBOARD_CANCELLED) {
    case MENU_KEYBOARD_OPEN:
        break;
    case MENU_KEYBOARD_DONE:
        profiles_rename(profiles_getPicked(namingPort), menuKeyboard_getText());
        playModsMenuSound(MENU_SFX_CONFIRM);
        /* fall through */
    case MENU_KEYBOARD_CANCELLED:
        step = SIDE_SELECT_STEP_INPUT;
        break;
    }
}

static void moveSide(int port, int by) {
    if (sides[port] + by >= SIDE_LEFT && sides[port] + by <= SIDE_RIGHT) {
        sides[port] += by;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateInput(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        const PadInput* pad = &g_RealPads[port];

        if (!isShown(port)) {
            continue;
        }
        if (pad->trg & INPUT_BUTTON_B) {
            leave(FALSE);
            return;
        }
        if (pad->trg & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
            if (!hasSides() && tournament_getWantedTeams() == 0) {
                sides[port] = SIDE_LEFT;
            }
            if (!hasSides() || sides[port] != SIDE_NONE) {
                leave(TRUE);
                return;
            }
            sides[port] = countPlayers(SIDE_RIGHT) < countPlayers(SIDE_LEFT) ? SIDE_RIGHT : SIDE_LEFT;
            playModsMenuSound(MENU_SFX_CURSOR);
        } else if (pad->trg & INPUT_BUTTON_Y) {
            openName(port);
            return;
        } else if (pad->rep & INPUT_BUTTON_UP) {
            moveProfile(port, -1);
        } else if (pad->rep & INPUT_BUTTON_DOWN) {
            moveProfile(port, 1);
        } else if (hasSides() && (pad->rep & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT))) {
            moveSide(port, (pad->rep & INPUT_BUTTON_LEFT) ? -1 : 1);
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

static void drawSide(int port, f32 y) {
    SIDE side = getSide(port);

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

static void drawRecord(int port, f32 y) {
    int profile = profiles_getPicked(port);
    char text[32];

    screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, PLAYER_X, y, 24.0f, 0, COLOR_WHITE);
    if (profile == PROFILE_NONE) {
        return;
    }
    menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, profiles[profile].wins), "-"),
                          profiles[profile].losses);
    menuDraw_text(text, RECORD_X, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, achievements_count(profile)), " of "),
                          ACHIEVEMENT_COUNT);
    menuDraw_text(text, COUNT_X, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

static void drawRow(int port, f32 y, BOOL isFirst) {
    if (!isFirst) {
        screenDraw_rect(PANEL_X + 10.0f, y - 0.5f * ROW_PITCH, 500.0f, 1.0f, 0x14285A59);
    }
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, ARROWS_X, y - 8.0f, 14.0f, 0, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, ARROWS_X, y + 8.0f, 14.0f, 2, COLOR_WHITE);
    menuDraw_text(profiles_getName(profiles_getPicked(port)), NAME_X, y, 12.5f,
                  hasSides() && getSide(port) == SIDE_NONE ? &titleText : &menuSelectedText, MENU_TEXT_LEFT, NAME_WIDTH);
    if (hasSides()) {
        drawSide(port, y);
    } else {
        drawRecord(port, y);
    }
}

static void drawProfilesHelp(void) {
    menuFrame_drawHelp("Pick a Profile",
                       "Your stats, wins and achievements are saved to your profile.\nNothing is saved for a guest.", "");
}

static void drawKeyboard(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    menuFrame_drawHeader("Name This Profile", ICON_TEAMS);
    menuKeyboard_draw();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_drawHelp("Name", "Your stats, records and achievements are kept under\nthis name.", "");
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
    static const FooterItem sidesFooter[] = {
        { FOOTER_UP_DOWN, "Profile" }, { FOOTER_ARROWS, "Team" }, { FOOTER_A, "Join or Start" }, { FOOTER_Y, "Rename" }, { FOOTER_B, "Back" },
    };
    static const FooterItem profilesFooter[] = {
        { FOOTER_UP_DOWN, "Profile" }, { FOOTER_A, "Start" }, { FOOTER_Y, "Rename" }, { FOOTER_B, "Back" },
    };
    f32 y = ROW_FIRST_Y;
    int i;

    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    if (step == SIDE_SELECT_STEP_NAME) {
        drawKeyboard();
        return;
    }
    menuFrame_drawHeader(hasSides() ? "Profiles and Teams" : "Pick Your Profile", ICON_TEAMS);
    screenDraw_element(GLYPHS, ELEMENT_RULES_PANEL, LAST_FRAME, PANEL_X, PANEL_Y, 1.0f,
                       (ROW_FIRST_Y + ROW_PITCH * (countShown() - 0.5f) + 8.0f - PANEL_Y) / PANEL_ELEMENT_HEIGHT, COLOR_WHITE);
    menuDraw_text("PROFILE", NAME_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    if (hasSides()) {
        for (i = 0; i < SIDE_COUNT; i++) {
            menuDraw_text(sideNames[i], getSideX((SIDE)i), TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, SIDE_WIDTH - 12.0f);
        }
    } else {
        menuDraw_text("WON-LOST", RECORD_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
        menuDraw_text("ACHIEVED", COUNT_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    }
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (isShown(i)) {
            drawRow(i, y, y == ROW_FIRST_Y);
            y += ROW_PITCH;
        }
    }
    if (hasSides()) {
        menuFrame_drawFooter(sidesFooter, ARRAY_COUNT(sidesFooter));
        drawSidesHelp();
    } else {
        menuFrame_drawFooter(profilesFooter, ARRAY_COUNT(profilesFooter));
        drawProfilesHelp();
    }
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
    case SIDE_SELECT_STEP_NAME:
        updateName();
        break;
    case SIDE_SELECT_STEP_LEAVE:
        if (sceneTransition.covered) {
            if (isDone && tournament_getWantedTeams() == 0) {
                // Everyone who was on a side may have been unplugged since.
                isDone = countPlayers(SIDE_NONE) != PAD_MAX_CONTROLLERS;
                if (isDone) {
                    startDoubles();
                }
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
