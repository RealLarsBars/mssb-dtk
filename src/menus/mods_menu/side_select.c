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
#include "menus/mods_menu/card_packs_menu.h"
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/resume_menu.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"
#include "string.h"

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
#define OPTIONS_X 197.0f // the blue part of the panel
#define OPTIONS_WIDTH 346.0f
#define TITLES_Y 70.0f
#define ROW_FIRST_Y 98.0f
#define ROW_PITCH 34.0f
#define TIGHT_ROW_PITCH 29.0f // with four players
#define PANEL_BOTTOM 24.0f    // below the last row
#define NAME_X 72.0f
#define NAME_WIDTH 112.0f
#define PICKED_NAME_X 129.0f // between the arrows
#define PICKED_NAME_WIDTH 90.0f
#define PLAYER_X 236.0f // without sides
#define RECORD_X 376.0f
#define COUNT_X 494.0f
#define START_X 320.0f
#define START_WIDTH 190.0f
#define START_BELOW 26.0f    // the bottom of the panel
#define CURSOR_TAG_OUT 18.0f // from the edge of what the player is on
#define CURSOR_TAG_WIDTH 29.0f
#define ROW_TAGS_LEFT 64.0f
#define ROW_TAGS_RIGHT 578.0f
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

// What the players can go to with up and down. Left and right change it.
typedef enum _STOP {
    STOP_PROFILE, // the two in the player's own row
    STOP_SIDE,
    STOP_BRACKET,
    STOP_SERIES,
    STOP_TEAMS,
    STOP_START,
    STOP_COUNT
} STOP;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static SIDE_SELECT_STEP step;
static BOOL isClosing;  // tells the drawing tasks to end
static BOOL isDone;     // the players picked everything, and didn't go back
static BOOL isResuming; // they go on with the unfinished game
static BOOL isResumeShown;
static int namingPort; // the controller whose profile gets a name
static int namingProfile;
static int lastPort; // the controller that did something last. The help is about its profile
static f32 tagX[PAD_MAX_CONTROLLERS];
static u8 stops[PAD_MAX_CONTROLLERS]; // STOP

typedef enum _TEAMS_FROM {
    TEAMS_FROM_ANYONE,
    TEAMS_FROM_PACKS,
    TEAMS_FROM_DRAFT,
    TEAMS_FROM_CLUB,
    TEAMS_FROM_COUNT
} TEAMS_FROM;
static u8 teamsFrom; // kept for the next game
static BOOL isFromClub; // the page of Ultimate Team opened this one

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

// Only the first two controllers can play in a tournament or a season, each with its own team.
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

static int countChoiceRows(void) {
    return tournament_isSeason() ? 1 : isTournament() ? 3 : 2;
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

static void moveTeamsFrom(int by) {
    if (isTournament()) {
        if (tournament_areCardPacksWanted() != (by > 0)) {
            tournament_changeCardPacks();
            playModsMenuSound(MENU_SFX_CURSOR);
        }
    } else if (teamsFrom + by >= 0 && teamsFrom + by < TEAMS_FROM_COUNT) {
        teamsFrom += by;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

typedef enum _FORMAT { FORMAT_4_TEAMS, FORMAT_8_TEAMS, FORMAT_SEASON, FORMAT_COUNT } FORMAT;

static int getFormat(void) {
    return tournament_isSeason()                                  ? FORMAT_SEASON
           : tournament_getWantedTeams() == TOURNAMENT_MOST_TEAMS ? FORMAT_8_TEAMS
                                                                  : FORMAT_4_TEAMS;
}

static void moveBracket(int by) {
    int format = getFormat() + by;

    if (format < 0 || format >= FORMAT_COUNT) {
        return;
    }
    tournament_setSeason(format == FORMAT_SEASON);
    if (format != FORMAT_SEASON && getFormat() != format) {
        tournament_changeWantedTeams();
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

static BOOL hasStop(STOP stop) {
    switch (stop) {
        case STOP_SIDE:
            return hasSides();
        case STOP_BRACKET:
            return isTournament();
        case STOP_SERIES:
        case STOP_TEAMS:
            return !tournament_isSeason();
        default:
            return TRUE;
    }
}

static void moveStop(int port, int by) {
    int stop = stops[port];

    do {
        stop = (stop + by + STOP_COUNT) % STOP_COUNT;
    } while (!hasStop((STOP)stop));
    stops[port] = stop;
}

// The first thing that still has to be picked. A player who has been here before is ready to go.
static STOP getFirstStop(int port) {
    if (profiles_getPicked(port) == PROFILE_NONE) {
        return STOP_PROFILE;
    }
    return hasSides() && getSide(port) == SIDE_NONE ? STOP_SIDE : STOP_START;
}

static void join(int port) {
    sides[port] = countPlayers(SIDE_RIGHT) < countPlayers(SIDE_LEFT) ? SIDE_RIGHT : SIDE_LEFT;
    playModsMenuSound(MENU_SFX_CURSOR);
}

// Those who aren't on a team have to join one first.
static void tryStart(int port) {
    if (hasSides()) {
        if (sides[port] == SIDE_NONE) {
            join(port);
            stops[port] = STOP_SIDE;
            return;
        }
    } else if (!isTournament()) {
        sides[port] = SIDE_LEFT;
    }
    leave(TRUE);
}

static void changeStop(int port, int by) {
    switch (stops[port]) {
        case STOP_PROFILE:
            moveProfile(port, by);
            break;
        case STOP_SIDE:
            moveSide(port, by);
            break;
        case STOP_BRACKET:
            moveBracket(by);
            break;
        case STOP_SERIES:
            moveSeries(by);
            break;
        case STOP_TEAMS:
            moveTeamsFrom(by);
            break;
    }
}

static void confirmStop(int port) {
    if (stops[port] == STOP_START) {
        tryStart(port);
    } else if (stops[port] == STOP_PROFILE && isNew[port]) {
        openName(port);
    } else if (stops[port] == STOP_SIDE && sides[port] == SIDE_NONE) {
        join(port);
    } else {
        moveStop(port, 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateInput(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS && step == SIDE_SELECT_STEP_INPUT; port++) {
        const PadInput* pad = &g_RealPads[port];

        if (!isShown(port)) {
            continue;
        }
        if (!hasStop((STOP)stops[port])) { // a controller was plugged in or out
            moveStop(port, 1);
        }
        if (pad->rep != 0) {
            lastPort = port;
        }
        if (pad->trg & INPUT_BUTTON_B) {
            leave(FALSE);
        } else if (pad->trg & INPUT_BUTTON_START) {
            tryStart(port);
        } else if (pad->trg & INPUT_BUTTON_A) {
            confirmStop(port);
        } else if (pad->rep & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
            moveStop(port, (pad->rep & INPUT_BUTTON_UP) ? -1 : 1);
            playModsMenuSound(MENU_SFX_CURSOR);
        } else if (pad->rep & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
            changeStop(port, (pad->rep & INPUT_BUTTON_LEFT) ? -1 : 1);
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

static void drawArrows(f32 left, f32 right, f32 y) {
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, left, y, 14.0f, 3, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, right, y, 14.0f, 1, COLOR_WHITE);
}

static void drawSide(int port, f32 y) {
    SIDE side = getSide(port);

    if (stops[port] == STOP_SIDE) {
        screenDraw_rect(OPTIONS_X, y - 13.0f, OPTIONS_WIDTH, 26.0f, 0xFFFFFF6B);
    }
    tagX[port] += (getSideX(side) - tagX[port]) * SLIDE_SPEED;
    if (side != SIDE_NONE) {
        menuDraw_orangePill(tagX[port] - 36.0f, y, 72.0f, 24.0f);
    } else {
        menuDraw_pill(tagX[port] - 36.0f, y, 72.0f, 24.0f, 0x0A2250A0);
    }
    screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, tagX[port], y, 22.0f, 0, COLOR_WHITE);
    if (stops[port] == STOP_SIDE) {
        if (side != SIDE_LEFT) {
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, tagX[port] - 47.0f, y, 14.0f, 3, COLOR_WHITE);
        }
        if (side != SIDE_RIGHT) {
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, tagX[port] + 47.0f, y, 14.0f, 1, COLOR_WHITE);
        }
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
    const char* name = isNew[port] ? "NEW PROFILE" : profiles_getName(profiles_getPicked(port));

    if (!isFirst) {
        screenDraw_rect(OPTIONS_X, y - 0.5f * getRowPitch(), OPTIONS_WIDTH, 1.0f, 0x14285A59);
    }
    if (stops[port] == STOP_PROFILE) {
        screenDraw_rect(NAME_X - 6.0f, y - 13.0f, OPTIONS_X - NAME_X + 2.0f, 26.0f, 0xFFFFFF6B);
        drawArrows(NAME_X + 3.0f, OPTIONS_X - 13.0f, y);
        menuDraw_text(name, PICKED_NAME_X, y, 11.5f, &menuSelectedText, MENU_TEXT_CENTER, PICKED_NAME_WIDTH);
    } else {
        menuDraw_text(name, NAME_X, y, 11.5f, hasSides() && getSide(port) == SIDE_NONE ? &titleText : &menuValueText,
                      MENU_TEXT_LEFT, NAME_WIDTH);
    }
    if (hasSides()) {
        drawSide(port, y);
    } else {
        drawRecord(port, y);
    }
}

// The players who are on something they share have their tags beside it. Returns whether there is one.
static BOOL drawCursors(STOP stop, f32 left, f32 right, f32 y) {
    int count = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (isShown(port) && stops[port] == stop) {
            if (countShown() > 1) {
                f32 out = CURSOR_TAG_OUT + CURSOR_TAG_WIDTH * (count / 2);

                screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, count % 2 == 0 ? left - out : right + out, y, 17.0f, 0,
                                COLOR_WHITE);
            }
            count++;
        }
    }
    return count != 0;
}

static void drawChoiceRow(STOP stop, const char* name, f32 y, const char* const* choices, int count, int chosen) {
    BOOL isSelected = drawCursors(stop, ROW_TAGS_LEFT, ROW_TAGS_RIGHT, y);

    if (!isSelected) {
        screenDraw_rect(OPTIONS_X, y - 0.5f * getRowPitch(), OPTIONS_WIDTH, 1.0f, 0x14285A59);
    }
    menuFrame_drawRow(name, y, TRUE, isSelected);
    menuFrame_drawChoices(y, choices, count, chosen, FALSE);
    if (isSelected) {
        drawArrows(OPTIONS_X - 12.0f, OPTIONS_X + OPTIONS_WIDTH + 12.0f, y);
    }
}

static void drawStart(f32 y) {
    if (drawCursors(STOP_START, START_X - 0.5f * START_WIDTH, START_X + 0.5f * START_WIDTH, y)) {
        menuDraw_orangePill(START_X - 0.5f * START_WIDTH, y, START_WIDTH, 30.0f);
    } else {
        menuDraw_pill(START_X - 0.5f * START_WIDTH, y, START_WIDTH, 30.0f, 0x0A2250FF);
    }
    menuDraw_text(tournament_isSeason() ? "START SEASON" : isTournament() ? "START TOURNAMENT" : "PLAY BALL", START_X, y, 13.0f, &menuValueText,
                  MENU_TEXT_CENTER, START_WIDTH - 20.0f);
}

static void drawKeyboard(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    menuFrame_drawHeader("Name This Profile", ICON_TEAMS);
    menuKeyboard_draw();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_drawHelp("Name", "Your stats, records and achievements are kept under\nthis name.", "");
}

static void drawSideHelp(const char* note) {
    static const char* const help[PAD_MAX_CONTROLLERS + 1] = {
        "Left and right put you on a team.",
        "A player alone on a team does everything,\nbatting, running, pitching and fielding.",
        "Two on a team take turns at bat. One pitches, the other\nfields hit balls, and they swap jobs every inning.",
        "Three on a team take turns at bat. One pitches, one plays\ninfield, one plays outfield. The jobs rotate every "
        "inning.",
        "Four on a team take turns at bat. In the field, one rests and\nthree pitch, play infield and outfield. It "
        "changes every inning.",
    };
    static const char* const titles[PAD_MAX_CONTROLLERS + 1] = {
        "Pick a Team", "One on a Team", "Two on a Team", "Three on a Team", "Four on a Team",
    };
    int left = countPlayers(SIDE_LEFT);
    int right = countPlayers(SIDE_RIGHT);
    int most = left > right ? left : right;

    menuFrame_drawHelp(titles[most], help[most], note);
}

static void drawProfileHelp(int port) {
    if (isNew[port]) {
        menuFrame_drawHelp(
            "New Profile",
            "Press A to type a name and make your own profile.\nIt keeps your stats, wins and achievements.", "");
    } else if (profiles_getPicked(port) == PROFILE_NONE) {
        menuFrame_drawHelp("Guest", "Nothing is saved for a guest.\nLeft and right pick a profile or make a new one.",
                           "");
    } else {
        menuFrame_drawHelp("Profile", "Your stats, wins and achievements are saved\nto this profile.", "");
    }
}

static const char* getTeamsHelp(void) {
    static const char* const help[TEAMS_FROM_COUNT] = {
        "Both teams pick their players from all characters.",
        "Everyone opens 3 packs of 5 cards and builds a team\nfrom the characters inside.",
        "6 packs are opened for everyone to see, and the players\ntake turns picking cards for their teams.",
        "Your profile keeps the cards it opens and builds a team of them.\nGet a new pack after every finished game "
        "between two people.",
    };

    if (isTournament()) {
        return tournament_areCardPacksWanted()
                   ? "Everyone opens 3 packs of 5 cards and plays the whole\ntournament with a team from them."
                   : "Everyone picks a captain, who gets random teammates,\nor one of the saved teams.";
    }
    return help[teamsFrom];
}

static void drawHelp(void) {
    static const char* const winsText[] = { "", " wins takes the series.", " wins goes on to the next round." };
    static const char* const formats[FORMAT_COUNT] = {
        "4 teams play for the cup. The champion wins 2 rounds.\nLosing one round knocks a team out.",
        "8 teams play for the cup. The champion wins 3 rounds.\nLosing one round knocks a team out.",
        "Up to 12 players with their own teams or card packs.\nYou choose the groups, the games and the playoffs.",
    };
    int port = isShown(lastPort) ? lastPort : 0;
    char series[120];
    const char* note = "";

    if (tournament_isSeason()) {
        strcpy(series, formats[FORMAT_SEASON]);
    } else if (modSettings[MOD_SERIES] == 0) {
        menuFrame_append(series, isTournament() ? "Every round is one game." : "You play a single game.");
    } else {
        menuFrame_append(
            menuFrame_writeNumber(menuFrame_append(series, "The first team with "), modSettings[MOD_SERIES] + 1),
            winsText[isTournament() ? 2 : 1]);
    }
    if (tournament_isOpen()) {
        note = tournament_isSeason() ? "This goes on with your season." : "This goes on with your last bracket.";
    } else if (hasSides() && (countPlayers(SIDE_LEFT) == 0) != (countPlayers(SIDE_RIGHT) == 0)) {
        note = "The computer plays the other team.";
    }
    switch (stops[port]) {
        case STOP_PROFILE:
            drawProfileHelp(port);
            break;
        case STOP_SIDE:
            drawSideHelp(note);
            break;
        case STOP_BRACKET:
            menuFrame_drawHelp(getFormat() == FORMAT_SEASON ? "Season" : "Bracket", formats[getFormat()], note);
            break;
        case STOP_SERIES:
            menuFrame_drawHelp("Series", series, note);
            break;
        case STOP_TEAMS:
            menuFrame_drawHelp("Teams", getTeamsHelp(), note);
            break;
        default:
            menuFrame_drawHelp(tournament_isSeason() ? "Season"
                               : isTournament()      ? "Tournament"
                                                     : "Play Ball",
                               series, note);
            break;
    }
}

static void drawFooter(void) {
    FooterItem footer[] = {
        { FOOTER_UP_DOWN, "Move" },
        { FOOTER_ARROWS, "Change" },
        { FOOTER_A, "Next" },
        { FOOTER_B, "Back" },
    };
    int port = isShown(lastPort) ? lastPort : 0;

    if (hasSides() && getSide(port) == SIDE_NONE && (stops[port] == STOP_START || stops[port] == STOP_SIDE)) {
        footer[2].text = "Join";
    } else if (stops[port] == STOP_START) {
        footer[2].text = "Start";
    } else if (stops[port] == STOP_PROFILE && isNew[port]) {
        footer[2].text = "Create";
    }
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
}

static void drawTask(void) {
    static const char* const sideNames[SIDE_COUNT] = { "LEFT TEAM", "NOT PLAYING", "RIGHT TEAM" };
    static const char* const brackets[] = { "4 TEAMS", "8 TEAMS", "SEASON" };
    static const char* const series[] = { "1 GAME", "BEST OF 3", "BEST OF 5", "BEST OF 7" };
    static const char* const teams[] = { "PICK ANYONE", "CARD PACKS", "CARD DRAFT", "ULTIMATE" };
    static const char* const tournamentTeams[] = { "PICK CAPTAINS", "CARD PACKS" };
    f32 pitch = getRowPitch();
    f32 y = ROW_FIRST_Y;
    f32 bottom;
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
    bottom = ROW_FIRST_Y + pitch * (countShown() + countChoiceRows() - 1) + PANEL_BOTTOM;
    menuFrame_drawPanel(bottom - MENU_PANEL_Y);
    menuDraw_text("PROFILE", NAME_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    if (hasSides()) {
        for (i = 0; i < SIDE_COUNT; i++) {
            menuDraw_text(sideNames[i], getSideX((SIDE)i), TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER,
                          SIDE_WIDTH - 12.0f);
        }
    } else {
        menuDraw_text("WON-LOST", RECORD_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
        menuDraw_text("ACHIEVED", COUNT_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    }
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (isShown(i)) {
            drawRow(i, y, y == ROW_FIRST_Y);
            y += pitch;
        }
    }
    if (isTournament()) {
        drawChoiceRow(STOP_BRACKET, "FORMAT", y, brackets, ARRAY_COUNT(brackets), getFormat());
        y += pitch;
    }
    if (!tournament_isSeason()) {
        drawChoiceRow(STOP_SERIES, "SERIES", y, series, ARRAY_COUNT(series), modSettings[MOD_SERIES]);
        y += pitch;
    }
    if (tournament_isSeason()) {
        // The season has its own page for the teams.
    } else if (isTournament()) {
        drawChoiceRow(STOP_TEAMS, "TEAMS", y, tournamentTeams, ARRAY_COUNT(tournamentTeams),
                      tournament_areCardPacksWanted());
    } else {
        drawChoiceRow(STOP_TEAMS, "TEAMS", y, teams, ARRAY_COUNT(teams), teamsFrom);
    }
    drawStart(bottom + START_BELOW);
    drawHelp();
    drawFooter();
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
                stops[port] = getFirstStop(port);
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
                if (isFromClub && !isDone && !isResuming) {
                    cardPacksScreen_openHome();
                    changeScreenVariables(MENU_SCREEN_CARD_PACKS);
                } else {
                    changeScreenVariables(MENU_SCREEN_MAIN_MENU);
                }
                isFromClub = FALSE;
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

void sideSelect_openForUltimateTeam(void) {
    teamsFrom = TEAMS_FROM_CLUB;
    isFromClub = TRUE;
}

BOOL sideSelect_isCardDraft(void) {
    return teamsFrom == TEAMS_FROM_DRAFT;
}

BOOL sideSelect_takeResume(void) {
    BOOL result = isResuming;

    isResuming = FALSE;
    return result;
}
