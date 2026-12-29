#include "menus/mods_menu/side_select.h"
#include "main/mods/achievements.h"
#include "main/mods/doubles.h"
#include "main/mods/mod_settings.h"
#include "main/mods/profiles.h"
#include "main/mods/resume_game.h"
#include "main/mods/start_point.h"
#include "main/mods/tournament.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/main_menu/main_menu.h"
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/resume_menu.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define LAST_FRAME 9999 // of a layout element: its final state

// Pictures and layout elements of GLYPHS
enum {
    ICON_R = 149,
    ICON_L = 150,
    ICON_PLAYER_1 = 208, // P1, then P2 to P4
    ICON_ARROW_UP = 346,
    ICON_TEAMS = 30,
    ELEMENT_RULES_PANEL = 0x10D,
};

#define PANEL_X 60.0f
#define PANEL_Y 50.0f
#define PANEL_ELEMENT_HEIGHT 130.0f
#define TITLES_Y 73.0f
#define ROW_FIRST_Y 107.0f
#define ROW_PITCH 38.0f
#define TIGHT_ROW_PITCH 33.0f // with four players
#define ARROWS_X 74.0f
#define NAME_X 89.0f
#define NAME_WIDTH 104.0f
#define BRACKET_NAME_WIDTH 84.0f
#define PLAYER_X 236.0f // without sides
#define RECORD_X 376.0f
#define COUNT_X 494.0f
#define SERIES_L_X 186.0f
#define SERIES_R_X 556.0f
#define FIRST_SIDE_X 255.0f
#define SIDE_WIDTH 115.0f
#define SLIDE_SPEED 0.2f // how much of the way a player's tag goes each frame

typedef enum _SIDE { SIDE_LEFT, SIDE_NONE, SIDE_RIGHT, SIDE_COUNT } SIDE;

typedef enum _SIDE_SELECT_STEP {
    SIDE_SELECT_STEP_ENTER,
    SIDE_SELECT_STEP_OPEN,
    SIDE_SELECT_STEP_RESUME,
    SIDE_SELECT_STEP_INPUT,
    SIDE_SELECT_STEP_NAME,
    SIDE_SELECT_STEP_LEAVE,
} SIDE_SELECT_STEP;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static SIDE_SELECT_STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static BOOL isDone;    // the players picked everything, and didn't go back
static BOOL isResuming; // they go on with the unfinished game
static BOOL isResumeShown;
static int namingPort; // the controller whose profile gets a name
static int namingProfile;
static int lastPort; // the controller that did something last. The help is about its profile
static f32 tagX[PAD_MAX_CONTROLLERS];

typedef enum _TEAMS_FROM { TEAMS_FROM_ANYONE, TEAMS_FROM_PACKS, TEAMS_FROM_DRAFT, TEAMS_FROM_CLUB, TEAMS_FROM_COUNT } TEAMS_FROM;
static u8 teamsFrom; // kept for the next game

// Kept for the next game.
static u8 sides[PAD_MAX_CONTROLLERS] = { SIDE_LEFT, SIDE_NONE, SIDE_NONE, SIDE_NONE };

// Its row says NEW PROFILE. If the game starts before it has made one, it's a guest.
static BOOL isNew[PAD_MAX_CONTROLLERS];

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

static f32 getRowPitch(void) {
    return countShown() == PAD_MAX_CONTROLLERS ? TIGHT_ROW_PITCH : ROW_PITCH;
}

static f32 getSideX(SIDE side) {
    return FIRST_SIDE_X + SIDE_WIDTH * side;
}

static BOOL isTournament(void) {
    return tournament_getWantedTeams() != 0;
}

static BOOL areCardPacksPicked(void) {
    return isTournament() ? tournament_areCardPacksWanted() : teamsFrom != TEAMS_FROM_ANYONE;
}

static int countChoiceRows(void) {
    return isTournament() ? 3 : 2;
}

static void leave(BOOL isGoingOn) {
    isDone = isGoingOn;
    step = SIDE_SELECT_STEP_LEAVE;
    playModsMenuSound(isGoingOn ? MENU_SFX_CONFIRM : MENU_SFX_CANCEL);
    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

static BOOL isPickedByOther(int port, int profile) {
    int i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (i != port && isShown(i) && profiles_getPicked(i) == profile) {
            return TRUE;
        }
    }
    return FALSE;
}

// Goes round GUEST, the profiles that nobody else has here, and NEW PROFILE if there is room for one.
static void moveProfile(int port, int by) {
    int count = PROFILE_COUNT + 2;
    int next = isNew[port] ? PROFILE_COUNT : profiles_getPicked(port);
    BOOL isFound;

    do {
        next = (next - PROFILE_NONE + by + count) % count + PROFILE_NONE;
        if (next == PROFILE_NONE) {
            isFound = TRUE;
        } else if (next == PROFILE_COUNT) {
            isFound = profiles_getFree() != PROFILE_NONE;
        } else {
            isFound = profiles_isMade(next) && !isPickedByOther(port, next);
        }
    } while (!isFound);
    isNew[port] = next == PROFILE_COUNT;
    profiles_pick(port, isNew[port] ? PROFILE_NONE : next);
    playModsMenuSound(MENU_SFX_CURSOR);
}

// Nobody can play as a profile that hasn't been made, such as one that was erased.
static void updateNew(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        int profile = profiles_getPicked(port);

        if (profile != PROFILE_NONE && !profiles_isMade(profile)) {
            isNew[port] = TRUE;
            profiles_pick(port, PROFILE_NONE);
        }
        if (profiles_getFree() == PROFILE_NONE) {
            isNew[port] = FALSE;
        }
    }
}

// Names the controller's profile. One without a profile makes a new one.
static void openName(int port) {
    namingProfile = profiles_getPicked(port);
    if (namingProfile == PROFILE_NONE) {
        namingProfile = profiles_getFree();
    }
    if (namingProfile == PROFILE_NONE) {
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    assignPlayerPorts(); // for a controller that was plugged in since
    namingPort = port;
    menuKeyboard_open(MENU_KEYBOARD_NAME, profiles[namingProfile].name);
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
        profiles_rename(namingProfile, menuKeyboard_getText());
        profiles_pick(namingPort, namingProfile);
        isNew[namingPort] = FALSE;
        updateNew();
        playModsMenuSound(MENU_SFX_CONFIRM);
        /* fall through */
    case MENU_KEYBOARD_CANCELLED:
        step = SIDE_SELECT_STEP_INPUT;
        break;
    }
}

static void updateResume(void) {
    switch (resumeMenu_update()) {
    case RESUME_CHOICE_RESUME:
        isResuming = TRUE;
        isDone = FALSE;
        step = SIDE_SELECT_STEP_LEAVE;
        playModsMenuSound(MENU_SFX_CONFIRM);
        changeScene(SCENE_TRANSITION_TO_MATCH, MENU_SCENE_DURATION);
        break;
    case RESUME_CHOICE_NEW_GAME:
        step = SIDE_SELECT_STEP_INPUT;
        isResumeShown = FALSE;
        playModsMenuSound(MENU_SFX_OPEN);
        break;
    case RESUME_CHOICE_BACK:
        leave(FALSE);
        break;
    }
}

static void moveSide(int port, int by) {
    if (sides[port] + by >= SIDE_LEFT && sides[port] + by <= SIDE_RIGHT) {
        sides[port] += by;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void moveSeries(int by) {
    int choice = modSettings[MOD_SERIES] + by;

    if (choice >= 0 && choice < mods_getChoiceCount(MOD_SERIES)) {
        mods_set(MOD_SERIES, choice);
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
        if (pad->rep != 0) {
            lastPort = port;
        }
        if (pad->trg & INPUT_BUTTON_B) {
            leave(FALSE);
            return;
        }
        if ((pad->trg & INPUT_BUTTON_Y) || (isNew[port] && (pad->trg & INPUT_BUTTON_A))) {
            openName(port);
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
        } else if (pad->trg & INPUT_BUTTON_X) {
            if (isTournament()) {
                tournament_changeCardPacks();
            } else {
                teamsFrom = (teamsFrom + 1) % TEAMS_FROM_COUNT;
            }
            playModsMenuSound(MENU_SFX_CURSOR);
        } else if (pad->rep & INPUT_BUTTON_UP) {
            moveProfile(port, -1);
        } else if (pad->rep & INPUT_BUTTON_DOWN) {
            moveProfile(port, 1);
        } else if (pad->trg & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
            moveSeries((pad->trg & INPUT_TRIGGER_L) ? -1 : 1);
        } else if (pad->rep & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
            int by = (pad->rep & INPUT_BUTTON_LEFT) ? -1 : 1;

            if (hasSides()) {
                moveSide(port, by);
            } else if (isTournament()) {
                tournament_changeWantedTeams();
                playModsMenuSound(MENU_SFX_CURSOR);
            } else {
                moveSeries(by);
            }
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
        screenDraw_rect(PANEL_X + 10.0f, y - 0.5f * getRowPitch(), 500.0f, 1.0f, 0x14285A59);
    }
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, ARROWS_X, y - 8.0f, 14.0f, 0, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, ARROWS_X, y + 8.0f, 14.0f, 2, COLOR_WHITE);
    menuDraw_text(isNew[port] ? "NEW PROFILE" : profiles_getName(profiles_getPicked(port)), NAME_X, y, 12.5f,
                  hasSides() && getSide(port) == SIDE_NONE ? &titleText : &menuSelectedText, MENU_TEXT_LEFT, NAME_WIDTH);
    if (hasSides()) {
        drawSide(port, y);
    } else {
        drawRecord(port, y);
    }
}

static void drawSeries(f32 y) {
    static const char* const choices[] = { "1 GAME", "BEST OF 3", "BEST OF 5", "BEST OF 7" };

    screenDraw_rect(PANEL_X + 10.0f, y - 0.5f * getRowPitch(), 500.0f, 1.0f, 0x14285A59);
    menuDraw_text("SERIES", NAME_X, y, 12.5f, &menuValueText, MENU_TEXT_LEFT, NAME_WIDTH);
    screenDraw_icon(GLYPHS, ICON_L, SERIES_L_X, y, 20.0f, 0, COLOR_WHITE);
    menuFrame_drawChoices(y, choices, ARRAY_COUNT(choices), modSettings[MOD_SERIES], FALSE);
    screenDraw_icon(GLYPHS, ICON_R, SERIES_R_X, y, 20.0f, 0, COLOR_WHITE);
}

static void drawBracketRow(f32 y) {
    static const char* const choices[] = { "4 TEAMS", "8 TEAMS" };

    screenDraw_rect(PANEL_X + 10.0f, y - 0.5f * getRowPitch(), 500.0f, 1.0f, 0x14285A59);
    menuDraw_text("BRACKET", NAME_X, y, 12.5f, &menuValueText, MENU_TEXT_LEFT, BRACKET_NAME_WIDTH);
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, SERIES_L_X, y, 16.0f, 3, COLOR_WHITE);
    menuFrame_drawChoices(y, choices, ARRAY_COUNT(choices), tournament_getWantedTeams() == TOURNAMENT_MOST_TEAMS, FALSE);
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, SERIES_R_X, y, 16.0f, 1, COLOR_WHITE);
}

static void drawTeamsRow(f32 y) {
    static const char* const choices[] = { "PICK ANYONE", "CARD PACKS", "CARD DRAFT", "ULTIMATE TEAM" };
    static const char* const tournamentChoices[] = { "PICK CAPTAINS", "CARD PACKS" };

    screenDraw_rect(PANEL_X + 10.0f, y - 0.5f * getRowPitch(), 500.0f, 1.0f, 0x14285A59);
    menuDraw_text("TEAMS", NAME_X, y, 12.5f, &menuValueText, MENU_TEXT_LEFT, NAME_WIDTH);
    menuDraw_text("X", SERIES_L_X, y, 13.0f, &menuSelectedText, MENU_TEXT_CENTER, 0.0f);
    if (isTournament()) {
        menuFrame_drawChoices(y, tournamentChoices, ARRAY_COUNT(tournamentChoices), areCardPacksPicked(), FALSE);
    } else {
        menuFrame_drawChoices(y, choices, ARRAY_COUNT(choices), teamsFrom, FALSE);
    }
}

static void drawKeyboard(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    menuFrame_drawHeader("Name This Profile", ICON_TEAMS);
    menuKeyboard_draw();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_drawHelp("Name", "Your stats, records and achievements are kept under\nthis name.", "");
}

static void drawHelp(void) {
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
    char note[144];
    char* end = note;

    note[0] = '\0';
    if (hasSides() && most != 0 && (left == 0 || right == 0)) {
        end = menuFrame_append(end, "The computer plays the other team. ");
    }
    if (tournament_isOpen()) {
        end = menuFrame_append(end, "This goes on with your last bracket. ");
    } else if (areCardPacksPicked()) {
        end = menuFrame_append(end, sideSelect_isCardDraft() && !isTournament() ? "Open 6 packs and take turns picking cards. "
                                                                                : "Open 3 packs each and play with your cards. ");
    } else {
        end = menuFrame_append(end, "X switches to card packs. ");
    }
    if (modSettings[MOD_SERIES] != 0) {
        end = menuFrame_writeNumber(menuFrame_append(end, "The first team with "), modSettings[MOD_SERIES] + 1);
        menuFrame_append(end, tournament_getWantedTeams() != 0 ? " wins goes on to the next round." : " wins takes the series.");
    }
    if (isShown(lastPort) && isNew[lastPort]) {
        menuFrame_drawHelp("New Profile", "Press A to type a name and make your own profile.\nUp and down pick another one. START plays as a guest.",
                           note);
    } else if (hasSides()) {
        menuFrame_drawHelp(titles[most], help[most], note);
    } else {
        menuFrame_drawHelp("Pick a Profile",
                           "Your stats, wins and achievements are saved to your profile.\nNothing is saved for a guest.", note);
    }
}

static void drawTask(void) {
    static const char* const sideNames[SIDE_COUNT] = { "LEFT TEAM", "NOT PLAYING", "RIGHT TEAM" };
    FooterItem sidesFooter[] = {
        { FOOTER_UP_DOWN, "Profile" }, { FOOTER_ARROWS, "Team" }, { FOOTER_A, "Join or Start" }, { FOOTER_Y, "Rename" }, { FOOTER_B, "Back" },
    };
    FooterItem profilesFooter[] = {
        { FOOTER_UP_DOWN, "Profile" }, { FOOTER_ARROWS, "Series" }, { FOOTER_A, "Start" }, { FOOTER_Y, "Rename" }, { FOOTER_B, "Back" },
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
    if (isResumeShown) {
        resumeMenu_draw();
        return;
    }
    menuFrame_drawHeader(isTournament() ? "Tournament" : "Play Ball", ICON_TEAMS);
    screenDraw_element(GLYPHS, ELEMENT_RULES_PANEL, LAST_FRAME, PANEL_X, PANEL_Y, 1.0f,
                       (ROW_FIRST_Y + getRowPitch() * (countShown() + countChoiceRows() - 0.5f) + 4.0f - PANEL_Y) / PANEL_ELEMENT_HEIGHT,
                       COLOR_WHITE);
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
            y += getRowPitch();
        }
    }
    if (isTournament()) {
        profilesFooter[1].text = "Bracket";
        drawBracketRow(y);
        y += getRowPitch();
    }
    drawSeries(y);
    drawTeamsRow(y + getRowPitch());
    drawHelp();
    if (isShown(lastPort) && isNew[lastPort]) {
        static const FooterItem create = { FOOTER_A, "Create" };
        static const FooterItem start = { FOOTER_START, "Play" };

        sidesFooter[2] = profilesFooter[2] = create;
        sidesFooter[3] = profilesFooter[3] = start;
    } else if (isShown(lastPort) && profiles_getPicked(lastPort) == PROFILE_NONE) {
        sidesFooter[3].text = profilesFooter[3].text = "Create";
    }
    if (hasSides()) {
        menuFrame_drawFooter(sidesFooter, ARRAY_COUNT(sidesFooter));
    } else {
        menuFrame_drawFooter(profilesFooter, ARRAY_COUNT(profilesFooter));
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
        isClosing = isDone = isResuming = FALSE;
        startPoint_reset();
        updateNew();
        for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
            tagX[port] = getSideX(getSide(port));
        }
        menuDraw_init();
        insertSceneTask(openBackgroundTask, 0x3000);
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        isResumeShown = resumeGame_isThere() && (unfinishedGame.isTournament != 0) == isTournament();
        step = isResumeShown ? SIDE_SELECT_STEP_RESUME : SIDE_SELECT_STEP_INPUT;
        break;
    case SIDE_SELECT_STEP_RESUME:
        if (sceneTransition.state == SCENE_TRANSITION_NONE) {
            updateResume();
        }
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
            if (isResuming) {
                resumeMenu_prepareMatch();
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

// A tournament opens its own packs.
BOOL sideSelect_hasCardPacks(void) {
    return teamsFrom != TEAMS_FROM_ANYONE && tournament_getWantedTeams() == 0;
}

BOOL sideSelect_isUltimateTeam(void) {
    return teamsFrom == TEAMS_FROM_CLUB;
}

BOOL sideSelect_isCardDraft(void) {
    return teamsFrom == TEAMS_FROM_DRAFT;
}

BOOL sideSelect_takeResume(void) {
    BOOL result = isResuming;

    isResuming = FALSE;
    return result;
}
