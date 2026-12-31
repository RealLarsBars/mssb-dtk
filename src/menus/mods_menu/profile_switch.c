#include "menus/mods_menu/profile_switch.h"
#include "main/frontend/game_settings_screen.h"
#include "main/mcard/mcard_scene.h"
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
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/profiles_screen.h"
#include "menus/mods_menu/side_select.h"
#include "menus/system/menu_screen.h"
#include "static/menu_control.h"

#define INPUT_PRIORITY 0 // before any screen looks at the controllers: the Records menu does at 2
#define SWITCH_LAYER 2   // in front of the screens, but not of the fades between them

#define GONE_FRAMES 45 // that a controller has to be missing to count as unplugged
#define HOLD_FRAMES 24 // on the character screens
#define OPEN_STEP 48   // of 255 a frame

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    ICON_A = 147,
    ICON_B = 148,
    ICON_PLAYER_1 = 208, // P1, then P2 to P4
};

#define ROW_PITCH 26.0f
#define SHOWN_ROWS 6
#define WINDOW_WIDTH 330.0f
#define WINDOW_HEIGHT (MENU_WINDOW_TOP + SHOWN_ROWS * ROW_PITCH + 72.0f)
#define WINDOW_X (320.0f - 0.5f * WINDOW_WIDTH)
#define WINDOW_Y (224.0f - 0.5f * WINDOW_HEIGHT)
#define TITLE_Y (WINDOW_Y + 15.0f)
#define FIRST_ROW_Y (WINDOW_Y + MENU_WINDOW_TOP + 4.0f + 0.5f * ROW_PITCH)
#define ROW_X (WINDOW_X + MENU_WINDOW_SIDE + 4.0f)
#define ROW_WIDTH (WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE - 8.0f)
#define NAME_X (ROW_X + 14.0f)
#define NAME_WIDTH 170.0f
#define USERS_RIGHT (ROW_X + ROW_WIDTH - 14.0f)
#define NOTE_Y (WINDOW_Y + WINDOW_HEIGHT - 55.0f)
#define BUTTONS_Y (WINDOW_Y + WINDOW_HEIGHT - 32.0f)

// Who plays as whom, below the pages with big buttons
#define PLAYERS_X 264.0f
#define PLAYERS_RIGHT 612.0f
#define PLAYERS_Y 409.0f
#define PLAYER_ICON_WIDTH 27.0f

#define Z_COLOR 0x6450D2FF // like the button of the controller
#define Z_SHAPE 1.45f      // its width for a height
#define Z_HEIGHT 16.0f
#define Z_GAP 6.0f // to the text beside it

// The same for one controller, in the left end of a page's footer
#define FOOTER_Z_X 22.0f
#define FOOTER_TEXT_X 37.0f
#define FOOTER_PLAYER_X 110.0f
#define FOOTER_NAME_X 124.0f
#define FOOTER_NAME_WIDTH 54.0f
#define FOOTER_Y_CENTER 425.0f
#define FOOTER_TURN_FRAMES 180 // for each controller

// The game's own screens have no room for the name, so they only say what Z does.
#define TIP_FIRST_FRAME 12
#define TIP_FADE_FRAMES 12
#define TIP_X 358.0f // between the page's name and "Back"
#define TIP_Y 24.5f
#define CHARACTER_TIP_X 320.0f // the character screens have more buttons up there, so below the help text
#define CHARACTER_TIP_Y 441.0f
#define CHARACTER_TIP_HEIGHT 12.0f

#define NOBODY (-1)

typedef enum _VIEW { VIEW_LIST, VIEW_TAKE_OVER, VIEW_NAME } VIEW;

// The rows of the list are the made profiles, then these.
enum { ROW_NEW = PROFILE_COUNT, ROW_GUEST };

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle quietText = { 0xC4D4E4FF, 0xA8BCD0FF, FALSE, TRUE };

static s8 openPort = NOBODY;               // the controller whose window is open
static s8 shownPort;                       // the last one, while the window fades out
static VIEW view;
static s8 choice;                          // a profile, ROW_NEW or ROW_GUEST
static s8 firstRow;                        // that the list shows
static int shown;                          // 0 to 255
static PageFade nameFade;
static u8 heldFrames[PAD_MAX_CONTROLLERS]; // of Z, on the character screens
static u8 seenFrames[PAD_MAX_CONTROLLERS]; // that are left until the controller counts as unplugged
static u16 tipScreen;                      // the MENU_SCREEN of tipFrames
static int tipFrames;
static int footerFrames;

// A controller can be missing for a few frames. That neither closes its window nor frees its profile.
BOOL profileSwitch_isPluggedIn(int port) {
    return seenFrames[port] != 0;
}

static void updateSeen(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (g_RealPads[port].err != PAD_ERR_NO_CONTROLLER) {
            seenFrames[port] = GONE_FRAMES;
        } else if (seenFrames[port] != 0) {
            seenFrames[port]--;
        }
    }
}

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
        case MENU_SCREEN_HUB:
        case MENU_SCREEN_SAVED_TEAMS:
            return TRUE;
        case MENU_SCREEN_CARD_PACKS:
            return cardPacks_isHome();
        default:
            return FALSE;
    }
}

// Where everybody chooses for the match together, also those who only watch it. The control options are each player's own.
static BOOL isForMatch(void) {
    switch (menuControlVariables->currentScreen) {
        case MENU_SCREEN_STADIUM_SELECT:
            return TRUE;
        case MENU_SCREEN_GAME_SETTINGS:
            return gameSettings.page == GAME_SETTINGS_PAGE_SETTINGS;
        default:
            return FALSE;
    }
}

static BOOL isCharacterScreen(void) {
    u16 screen = menuControlVariables->currentScreen;

    return screen == MENU_SCREEN_CAPTAIN_SELECT || screen == MENU_SCREEN_CHARACTER_SELECT ||
           screen == MENU_SCREEN_TEAM_MANAGEMENT;
}

// A save, or a question about the memory card.
static BOOL isCardBusy(void) {
    int i;

    for (i = 0; i < ARRAY_COUNT(DSS_Head1); i++) {
        if (DSS_Head1[i].func == memoryCardTask) {
            return TRUE;
        }
    }
    return FALSE;
}

// When packs are opened for a game, the cards already belong to the profiles.
static BOOL canOpen(void) {
    if (sceneTransition.state != SCENE_TRANSITION_NONE || menuKeyboard_isOpen() || isCardBusy()) {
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
        case MENU_SCREEN_HUB:
        case MENU_SCREEN_SAVED_TEAMS:
            return TRUE;
        case MENU_SCREEN_SIDES:
            return sideSelect_canChangeProfile();
        case MENU_SCREEN_PROFILES:
            return profilesScreen_canChangeProfile();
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

// The first player gets every press. The second one's own would count twice.
static void sharePads(void) {
    int port;

    for (port = 1; port < PAD_MAX_CONTROLLERS; port++) {
        g_PadInput[port].hold = g_PadInput[port].trg = g_PadInput[port].rep = 0;
    }
    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (profileSwitch_isPluggedIn(port)) {
            addPad(&g_PadInput[0], &g_RealPads[port]);
        }
    }
}

// ---- The window ----

static int listRows(s8* rows) {
    int count = 0;
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (profiles_isMade(i)) {
            rows[count++] = i;
        }
    }
    if (profiles_getFree() != PROFILE_NONE) {
        rows[count++] = ROW_NEW;
    }
    rows[count++] = ROW_GUEST;
    return count;
}

static int findRow(const s8* rows) {
    int row = 0;

    while (rows[row] != choice && rows[row] != ROW_GUEST) {
        row++;
    }
    return row;
}

// Another controller that plays as this profile, or NOBODY.
static int getOtherPort(int profile) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (port != shownPort && profileSwitch_isPluggedIn(port) && profiles_getPicked(port) == profile) {
            return port;
        }
    }
    return NOBODY;
}

void profileSwitch_open(int port) {
    openPort = shownPort = port;
    view = VIEW_LIST;
    firstRow = 0;
    choice = profiles_getPicked(port);
    if (choice == PROFILE_NONE || !profiles_isMade(choice)) {
        choice = profiles_isMade(0) ? 0 : ROW_NEW; // they probably want one
    }
    menuDraw_init();
    playModsMenuSound(MENU_SFX_OPEN);
}

static void close(void) {
    openPort = NOBODY;
}

static void move(int direction) {
    s8 rows[PROFILE_COUNT + 2];
    int count = listRows(rows);

    choice = rows[(findRow(rows) + count + direction) % count];
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void take(int profile) {
    profiles_takeOver(openPort, profile);
    if (menuControlVariables->currentScreen == MENU_SCREEN_CARD_PACKS && profile != PROFILE_NONE) {
        cardPacks_changeProfile(profile);
    } else if (menuControlVariables->currentScreen == MENU_SCREEN_PROFILES) {
        profilesScreen_changeProfile(openPort, profile);
    } else if (menuControlVariables->currentScreen == MENU_SCREEN_MAIN_MENU) {
        autoShare_noteOpened(); // saves it
    }
    choice = profile == PROFILE_NONE ? ROW_GUEST : profile;
    close();
    playModsMenuSound(MENU_SFX_CONFIRM);
}

BOOL profileSwitch_ask(int port, int profile) {
    shownPort = port;
    if (getOtherPort(profile) == NOBODY) {
        return FALSE;
    }
    profileSwitch_open(port);
    choice = profile;
    view = VIEW_TAKE_OVER;
    return TRUE;
}

static void choose(void) {
    if (choice == ROW_GUEST) {
        take(PROFILE_NONE);
    } else if (choice == ROW_NEW) {
        menuKeyboard_open(MENU_KEYBOARD_NAME, "");
        view = VIEW_NAME;
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (getOtherPort(choice) != NOBODY) {
        view = VIEW_TAKE_OVER;
        playModsMenuSound(MENU_SFX_OPEN);
    } else {
        take(choice);
    }
}

static void updateName(const PadInput* pad) {
    int profile = profiles_getFree();

    switch (menuKeyboard_updateInput(pad->trg, pad->rep)) {
        case MENU_KEYBOARD_OPEN:
            break;
        case MENU_KEYBOARD_DONE:
            profiles_rename(profile, menuKeyboard_getText());
            take(profile);
            break;
        case MENU_KEYBOARD_CANCELLED:
            view = VIEW_LIST;
            break;
    }
}

static void updateWindow(void) {
    const PadInput* pad = &g_RealPads[openPort];

    if (view == VIEW_NAME) {
        updateName(pad);
    } else if (!profileSwitch_isPluggedIn(openPort)) {
        close();
    } else if (pad->trg & INPUT_BUTTON_A) {
        if (view == VIEW_TAKE_OVER) {
            take(choice);
        } else {
            choose();
        }
    } else if (pad->trg & (INPUT_BUTTON_B | INPUT_TRIGGER_Z)) {
        if (view == VIEW_TAKE_OVER) {
            view = VIEW_LIST;
        } else {
            close();
        }
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (view == VIEW_LIST && (pad->rep & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN))) {
        move((pad->rep & INPUT_BUTTON_UP) ? -1 : 1);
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

    updateSeen();
    if (openPort != NOBODY) {
        updateWindow();
        clearPads();
        return;
    }
    if (canOpen()) {
        BOOL isHolding = isCharacterScreen();

        for (port = 0; port < PAD_MAX_CONTROLLERS && openPort == NOBODY; port++) {
            if (isHolding ? isHeldLong(port) : (g_RealPads[port].trg & INPUT_TRIGGER_Z) != 0) {
                profileSwitch_open(port);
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
            if (profileSwitch_isPluggedIn(port)) {
                addPad(&g_PadInput[0], &g_RealPads[port]);
            }
        }
    } else if (isForMatch()) {
        sharePads();
    }
}

// ---- Drawing ----

void profileSwitch_drawZ(f32 x, f32 y, f32 height) {
    menuDraw_pill(x - 0.5f * Z_SHAPE * height, y, Z_SHAPE * height, height, Z_COLOR);
    menuDraw_text("Z", x, y, 0.6f * height, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

static const char* getNote(void) {
    if (choice == ROW_GUEST) {
        return "Guest games don't count for any profile.";
    }
    if (choice == ROW_NEW) {
        return "Type a name to start a new profile.";
    }
    if (choice == profiles_getPicked(shownPort)) {
        return "You are playing as this profile now.";
    }
    return getOtherPort(choice) != NOBODY ? "In use, but you can take it over."
                                          : "Your games will count for this profile.";
}

static void drawButtons(const char* yes, const char* no) {
    f32 yesWidth = menuDraw_textWidth(yes, 9.5f, &menuValueText);
    f32 x = 320.0f - 0.5f * (yesWidth + menuDraw_textWidth(no, 9.5f, &menuValueText) + 74.0f);

    screenDraw_icon(GLYPHS, ICON_A, x + 8.0f, BUTTONS_Y, 17.0f, 0, COLOR_WHITE);
    menuDraw_text(yes, x + 21.0f, BUTTONS_Y, 9.5f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
    x += yesWidth + 45.0f;
    screenDraw_icon(GLYPHS, ICON_B, x + 8.0f, BUTTONS_Y, 17.0f, 0, COLOR_WHITE);
    menuDraw_text(no, x + 21.0f, BUTTONS_Y, 9.5f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
}

// The controllers that play as it, from the right.
static void drawUsers(int profile, f32 y) {
    f32 x = USERS_RIGHT;
    int port;

    for (port = PAD_MAX_CONTROLLERS - 1; port >= 0; port--) {
        if (profileSwitch_isPluggedIn(port) && profiles_getPicked(port) == profile) {
            screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, x - 14.0f, y, 17.0f, 0, COLOR_WHITE);
            x -= 32.0f;
        }
    }
}

static void drawList(void) {
    s8 rows[PROFILE_COUNT + 2];
    char title[32];
    int count = listRows(rows);
    int i;

    menuFrame_append(menuFrame_writeNumber(menuFrame_append(title, "Controller "), shownPort + 1), " Plays As");
    menuDraw_text(title, 320.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    firstRow = menuFrame_scroll(firstRow, findRow(rows), SHOWN_ROWS);
    for (i = firstRow; i < count && i < firstRow + SHOWN_ROWS; i++) {
        int row = rows[i];
        f32 y = FIRST_ROW_Y + ROW_PITCH * (i - firstRow);

        if (row == choice) {
            menuDraw_orangePill(ROW_X, y, ROW_WIDTH, ROW_PITCH - 3.0f);
        }
        menuDraw_text(row == ROW_NEW ? "New Profile" : row == ROW_GUEST ? "Guest" : profiles_getName(row), NAME_X, y, 11.5f,
                      row < PROFILE_COUNT || row == choice ? &menuValueText : &quietText, MENU_TEXT_LEFT, NAME_WIDTH);
        drawUsers(row == ROW_NEW ? PROFILE_COUNT : row == ROW_GUEST ? PROFILE_NONE : row, y);
    }
    menuFrame_drawMore(WINDOW_X + WINDOW_WIDTH - 11.0f, FIRST_ROW_Y - 8.0f, FIRST_ROW_Y + ROW_PITCH * (SHOWN_ROWS - 1) + 8.0f,
                       firstRow > 0, firstRow + SHOWN_ROWS < count);
    menuDraw_text(getNote(), 320.0f, NOTE_Y, 9.0f, &quietText, MENU_TEXT_CENTER, ROW_WIDTH);
    drawButtons("Choose", "Cancel");
}

static void drawTakeOver(void) {
    int other = getOtherPort(choice);
    char text[64];
    f32 y = FIRST_ROW_Y + 1.4f * ROW_PITCH;

    menuFrame_append(menuFrame_append(text, "Take Over "), profiles_getName(choice));
    menuDraw_text(text, 320.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_CENTER, ROW_WIDTH);
    if (other != NOBODY) { // or else they were unplugged just now
        screenDraw_icon(GLYPHS, ICON_PLAYER_1 + other, 320.0f, y - 0.9f * ROW_PITCH, 26.0f, 0, COLOR_WHITE);
        menuFrame_append(menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Controller "), other + 1), " is playing as "),
                         profiles_getName(choice));
        menuDraw_text(text, 320.0f, y + 0.4f * ROW_PITCH, 10.5f, &menuValueText, MENU_TEXT_CENTER, ROW_WIDTH);
        menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Take it over and Controller "), other + 1), " becomes a guest.");
        menuDraw_text(text, 320.0f, y + 1.3f * ROW_PITCH, 9.5f, &quietText, MENU_TEXT_CENTER, ROW_WIDTH);
        menuDraw_text("They can pick another profile with Z.", 320.0f, y + 2.0f * ROW_PITCH, 9.5f, &quietText, MENU_TEXT_CENTER,
                      ROW_WIDTH);
    }
    drawButtons("Take Over", "Go Back");
}

static void drawName(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    menuFrame_drawHeader("Name Your Profile", ICON_TEAMS);
    menuKeyboard_draw();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_drawHelp("Name", "Your stats, records and achievements are kept under\nthis name.", "");
}

// One that nobody has made yet gets made when they play.
static BOOL hasMadeProfile(int port) {
    return profiles_getPicked(port) != PROFILE_NONE && profiles_isMade(profiles_getPicked(port));
}

static const char* getPickedName(int port) {
    if (profiles_getPicked(port) != PROFILE_NONE && !hasMadeProfile(port)) {
        return "NEW"; // "NEW PROFILE" has no room beside four controllers
    }
    return profiles_getName(profiles_getPicked(port));
}

void profileSwitch_drawPlayers(void) {
    const char* text;
    BOOL hasProfile = FALSE; // any of them
    int count = 0;
    int port;
    f32 right;
    f32 width;
    f32 x = PLAYERS_X;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (profileSwitch_isPluggedIn(port)) {
            count++;
            hasProfile |= hasMadeProfile(port);
        }
    }
    text = hasProfile ? count > 2 ? "Profile" : "Change Profile" : "Choose Your Profile";
    right = PLAYERS_RIGHT - menuDraw_textWidth(text, 9.0f, &menuValueText) - Z_GAP - Z_SHAPE * Z_HEIGHT;
    if (!hasProfile) {
        menuDraw_orangePill(right - 9.0f, PLAYERS_Y, PLAYERS_RIGHT - right + 18.0f, 22.0f);
    }
    menuDraw_text(text, PLAYERS_RIGHT, PLAYERS_Y, 9.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
    profileSwitch_drawZ(right + 0.5f * Z_SHAPE * Z_HEIGHT, PLAYERS_Y, Z_HEIGHT);
    width = count != 0 ? (right - 16.0f - PLAYERS_X) / count : 0.0f;
    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (profileSwitch_isPluggedIn(port)) {
            screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, x + 0.5f * PLAYER_ICON_WIDTH, PLAYERS_Y, 15.0f, 0, COLOR_WHITE);
            if (hasProfile || count <= 2) { // beside the longer text there is no room for more names
                menuDraw_text(getPickedName(port), x + PLAYER_ICON_WIDTH + 1.0f, PLAYERS_Y, 9.0f, &menuValueText, MENU_TEXT_LEFT,
                              width - PLAYER_ICON_WIDTH - 6.0f);
            }
            x += width;
        }
    }
}

// The controllers take turns.
static void drawFooterPlayer(void) {
    int port = footerFrames / FOOTER_TURN_FRAMES % PAD_MAX_CONTROLLERS;

    footerFrames++;
    if (!profileSwitch_isPluggedIn(port)) {
        for (port = 0; port < PAD_MAX_CONTROLLERS - 1 && !profileSwitch_isPluggedIn(port); port++) {
        }
        footerFrames = port * FOOTER_TURN_FRAMES;
    }
    if (openPort != NOBODY) {
        port = openPort;
    }
    profileSwitch_drawZ(FOOTER_Z_X, FOOTER_Y_CENTER, Z_HEIGHT);
    menuDraw_text("Profile", FOOTER_TEXT_X, FOOTER_Y_CENTER, 9.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
    screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, FOOTER_PLAYER_X, FOOTER_Y_CENTER, 15.0f, 0, COLOR_WHITE);
    menuDraw_text(getPickedName(port), FOOTER_NAME_X, FOOTER_Y_CENTER, 9.0f, &menuValueText, MENU_TEXT_LEFT, FOOTER_NAME_WIDTH);
}

static BOOL hasTip(void) {
    switch (menuControlVariables->currentScreen) {
        case MENU_SCREEN_OPTIONS:
        case MENU_SCREEN_RECORDS:
        case MENU_SCREEN_STADIUM_SELECT:
            return TRUE;
        case MENU_SCREEN_GAME_SETTINGS:
            return gameSettings.step != GAME_SETTINGS_STEP_START_POINT; // its title is there
        default:
            return isCharacterScreen();
    }
}

static void drawTip(void) {
    BOOL isBelow = isCharacterScreen();
    f32 y = isBelow ? CHARACTER_TIP_Y : TIP_Y;
    f32 height = isBelow ? CHARACTER_TIP_HEIGHT : Z_HEIGHT;
    f32 holdWidth;
    f32 width;
    f32 x;
    int fade;

    if (tipScreen != menuControlVariables->currentScreen) {
        tipScreen = menuControlVariables->currentScreen;
        tipFrames = 0;
        if (hasTip()) {
            menuDraw_init();
        }
    }
    if (!hasTip() || !canOpen()) {
        return;
    }
    if (tipFrames < TIP_FIRST_FRAME + TIP_FADE_FRAMES) {
        tipFrames++;
    }
    fade = tipFrames - TIP_FIRST_FRAME;
    if (fade <= 0) {
        return;
    }
    holdWidth = isBelow ? menuDraw_textWidth("Hold", 9.0f, &menuValueText) + Z_GAP : 0.0f;
    width = holdWidth + Z_SHAPE * height + Z_GAP + menuDraw_textWidth("Change Profile", 9.0f, &menuValueText);
    x = (isBelow ? CHARACTER_TIP_X : TIP_X) - 0.5f * width;
    screenDraw_setAlpha(255 * fade / TIP_FADE_FRAMES);
    if (isBelow) {
        menuDraw_text("Hold", x, y, 9.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
    } else {
        menuDraw_pill(x - 8.0f, y, width + 18.0f, 20.0f, 0x0A2250E0);
    }
    profileSwitch_drawZ(x + holdWidth + 0.5f * Z_SHAPE * height, y, height);
    menuDraw_text("Change Profile", x + width, y, 9.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
    screenDraw_setAlpha(255);
}

static void drawTask(void) {
    BOOL hasFooter = menuFrame_takeFooter();

    shown += openPort != NOBODY ? OPEN_STEP : -OPEN_STEP;
    shown = shown < 0 ? 0 : shown > 255 ? 255 : shown;
    screenDraw_begin(SWITCH_LAYER);
    if (menuFrame_drawPage(&nameFade, openPort != NOBODY && view == VIEW_NAME, SWITCH_LAYER)) {
        drawName();
    }
    if (nameFade.background != 0) {
        menuFrame_takeFooter();
        return;
    }
    screenDraw_setAlpha(255);
    if (hasFooter && canOpen() && !isCharacterScreen()) {
        drawFooterPlayer();
    }
    drawTip();
    if (shown == 0) {
        return;
    }
    screenDraw_setAlpha(shown);
    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    if (view == VIEW_TAKE_OVER) {
        drawTakeOver();
    } else {
        drawList();
    }
}

void profileSwitch_start(void) {
    insertSceneTask(updateTask, INPUT_PRIORITY);
    insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY + 1);
}
