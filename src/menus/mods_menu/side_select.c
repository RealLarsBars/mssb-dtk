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
#include "main/team_management/character_tables.h"
#include "main/team_management/orderchange.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/card_packs_menu.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/profile_switch.h"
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
#define ROWS_HEIGHT 151.0f // from the first to the last row at most, so that the start button stays above the help
#define PANEL_BOTTOM 24.0f    // below the last row
#define NAME_X 72.0f
#define NAME_WIDTH 84.0f
#define Z_X 177.0f // beside each name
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
#define SHUFFLE_TURNS 8  // how often the tags trade places before the random teams stand
#define SHUFFLE_TURN_FRAMES 7

typedef enum _SIDE { SIDE_LEFT, SIDE_NONE, SIDE_RIGHT, SIDE_COUNT } SIDE;

typedef enum _SIDE_SELECT_STEP {
    SIDE_SELECT_STEP_ENTER,
    SIDE_SELECT_STEP_OPEN,
    SIDE_SELECT_STEP_RESUME,
    SIDE_SELECT_STEP_INPUT,
    SIDE_SELECT_STEP_LEAVE,
} SIDE_SELECT_STEP;

// What the players can go to with up and down. Left and right change it.
typedef enum _STOP {
    STOP_PROFILE, // the two in the player's own row
    STOP_SIDE,
    STOP_BRACKET,
    STOP_SERIES,
    STOP_TEAMS,
    STOP_RULES, // A opens the Mods menu
    STOP_START,
    STOP_COUNT
} STOP;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static SIDE_SELECT_STEP step;
static BOOL isClosing;  // tells the drawing tasks to end
static BOOL isDone;     // the players picked everything, and didn't go back
static BOOL isResuming; // they go on with the unfinished game
static BOOL isResumeShown;
static BOOL isOpeningRules; // the Mods menu, which comes back here
static BOOL isBackFromRules;
static int lastPort; // the controller that did something last. The help is about its profile
static f32 tagX[PAD_MAX_CONTROLLERS];
static u8 stops[PAD_MAX_CONTROLLERS]; // STOP
static int shuffleTimer; // the frames until the random teams stand, or 0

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

// An unplugged controller keeps its side, but doesn't play.
static SIDE getSide(int port) {
    return profileSwitch_isPluggedIn(port) ? (SIDE)sides[port] : SIDE_NONE;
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
    return profileSwitch_isPluggedIn(port) && (tournament_getWantedTeams() == 0 || port < 2);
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

static BOOL isTournament(void) {
    return tournament_getWantedTeams() != 0;
}

static BOOL hasStop(STOP stop) {
    switch (stop) {
        case STOP_SIDE:
            return hasSides();
        case STOP_BRACKET:
            return isTournament();
        case STOP_TEAMS:
            return !isFromClub;
        default:
            return TRUE;
    }
}

static int countChoiceRows(void) {
    return hasStop(STOP_BRACKET) + hasStop(STOP_TEAMS) + 2; // and the series and the rules
}

static f32 getRowPitch(void) {
    f32 most = ROWS_HEIGHT / (countShown() + countChoiceRows() - 1);

    return most < ROW_PITCH ? most : ROW_PITCH;
}

static void leave(BOOL isGoingOn) {
    isDone = isGoingOn;
    step = SIDE_SELECT_STEP_LEAVE;
    playModsMenuSound(isGoingOn ? MENU_SFX_CONFIRM : MENU_SFX_CANCEL);
    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

// Nobody can play as a profile that hasn't been made, such as one that was erased.
static void dropErased(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (profiles_getPicked(port) != PROFILE_NONE && !profiles_isMade(profiles_getPicked(port))) {
            profiles_pick(port, PROFILE_NONE);
        }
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
            if (tournament_isSeason()) { // it has its own page for the players
                leave(TRUE);
                break;
            }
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
    } else if (teamsFrom + by >= 0 && teamsFrom + by < TEAMS_FROM_CLUB) {
        teamsFrom += by;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void moveBracket(int by) {
    if ((tournament_getWantedTeams() == TOURNAMENT_MOST_TEAMS) != (by > 0)) {
        tournament_changeWantedTeams();
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void moveStop(int port, int by) {
    int stop = stops[port];

    do {
        stop = (stop + by + STOP_COUNT) % STOP_COUNT;
    } while (!hasStop((STOP)stop));
    stops[port] = stop;
}

static void openRules(void) {
    isOpeningRules = TRUE;
    step = SIDE_SELECT_STEP_LEAVE;
    playModsMenuSound(MENU_SFX_OPEN);
    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

// The first thing that still has to be picked. A player who has been here before is ready to go.
static STOP getFirstStop(int port) {
    if (isBackFromRules && stops[port] == STOP_RULES) {
        return STOP_RULES;
    }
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

// Everybody who is here gets a team. With an odd number of them, chance also says which team is bigger.
static void dealSides(void) {
    u8 ports[PAD_MAX_CONTROLLERS];
    int first = randRangeInclusive(0, 1);
    int count = 0;
    int port;
    int i;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (isShown(port)) {
            int place = randRangeInclusive(0, count);

            ports[count++] = ports[place];
            ports[place] = port;
        }
    }
    for (i = 0; i < count; i++) {
        sides[ports[i]] = (i + first) % 2 == 0 ? SIDE_LEFT : SIDE_RIGHT;
    }
}

static void startShuffle(void) {
    menuRandomSeed += OSGetTick();
    shuffleTimer = SHUFFLE_TURNS * SHUFFLE_TURN_FRAMES;
}

static void updateShuffle(void) {
    if (shuffleTimer % SHUFFLE_TURN_FRAMES == 0) {
        dealSides();
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    shuffleTimer--;
    if (shuffleTimer == 0) {
        playModsMenuSound(MENU_SFX_CONFIRM);
    }
}

static void changeStop(int port, int by) {
    switch (stops[port]) {
        case STOP_PROFILE:
            profileSwitch_open(port);
            break;
        case STOP_RULES:
            openRules();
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
    } else if (stops[port] == STOP_PROFILE) {
        profileSwitch_open(port);
    } else if (stops[port] == STOP_RULES) {
        openRules();
    } else if (stops[port] == STOP_SIDE && sides[port] == SIDE_NONE) {
        join(port);
    } else {
        moveStop(port, 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateInput(void) {
    int port;

    if (shuffleTimer > 0) {
        updateShuffle();
        return;
    }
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
        } else if ((pad->trg & INPUT_BUTTON_X) && hasSides()) {
            startShuffle();
            return;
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
    const char* name = profiles_getName(profiles_getPicked(port));

    if (!isFirst) {
        screenDraw_rect(OPTIONS_X, y - 0.5f * getRowPitch(), OPTIONS_WIDTH, 1.0f, 0x14285A59);
    }
    if (stops[port] == STOP_PROFILE) {
        screenDraw_rect(NAME_X - 6.0f, y - 13.0f, OPTIONS_X - NAME_X + 2.0f, 26.0f, 0xFFFFFF6B);
        menuDraw_text(name, NAME_X, y, 11.5f, &menuSelectedText, MENU_TEXT_LEFT, NAME_WIDTH);
    } else {
        menuDraw_text(name, NAME_X, y, 11.5f, hasSides() && getSide(port) == SIDE_NONE ? &titleText : &menuValueText,
                      MENU_TEXT_LEFT, NAME_WIDTH);
    }
    profileSwitch_drawZ(Z_X, y, 18.0f);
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

// The rules as they are now, which the Mods menu changes.
static void drawRules(f32 y) {
    BOOL isSelected = drawCursors(STOP_RULES, ROW_TAGS_LEFT, ROW_TAGS_RIGHT, y);
    char text[MODS_MENU_SUMMARY_LENGTH];

    if (!isSelected) {
        screenDraw_rect(OPTIONS_X, y - 0.5f * getRowPitch(), OPTIONS_WIDTH, 1.0f, 0x14285A59);
    }
    menuFrame_drawRow("RULES", y, TRUE, isSelected);
    modsMenu_describeRules(text);
    menuDraw_text(text, OPTIONS_X + 0.5f * OPTIONS_WIDTH, y, 9.5f, &menuValueText, MENU_TEXT_CENTER, OPTIONS_WIDTH - 24.0f);
}

static void drawStart(f32 y) {
    if (drawCursors(STOP_START, START_X - 0.5f * START_WIDTH, START_X + 0.5f * START_WIDTH, y)) {
        menuDraw_orangePill(START_X - 0.5f * START_WIDTH, y, START_WIDTH, 30.0f);
    } else {
        menuDraw_pill(START_X - 0.5f * START_WIDTH, y, START_WIDTH, 30.0f, 0x0A2250FF);
    }
    menuDraw_text(isTournament() ? "START TOURNAMENT" : "PLAY BALL", START_X, y, 13.0f, &menuValueText,
                  MENU_TEXT_CENTER, START_WIDTH - 20.0f);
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
    if (isFromClub && profiles_getPicked(port) == PROFILE_NONE) {
        menuFrame_drawHelp("Guest", "A guest plays with the cards of 3 new packs, only for this game.\nPress Z to play with "
                                    "the Ultimate Team of a profile.", "");
    } else if (isFromClub) {
        menuFrame_drawHelp("Your Ultimate Team", "You play with the Ultimate Team of this profile.\nPress Z to play with "
                                                 "another one.", "");
    } else if (profiles_getPicked(port) == PROFILE_NONE) {
        menuFrame_drawHelp("Guest", "Nothing is saved for a guest.\nPress Z to pick a profile or make a new one.",
                           "");
    } else {
        menuFrame_drawHelp("Profile", "Your stats, wins and achievements are saved\nto this profile. Press Z to change it.", "");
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
    static const char* const brackets[] = {
        "4 teams play for the cup. The champion wins 2 rounds.\nLosing one round knocks a team out.",
        "8 teams play for the cup. The champion wins 3 rounds.\nLosing one round knocks a team out.",
    };
    int port = isShown(lastPort) ? lastPort : 0;
    char series[160];
    const char* note = "";
    const char* profileNote;

    if (modSettings[MOD_SERIES] == 0) {
        menuFrame_append(series, isTournament() ? "Every round is one game." : "You play a single game.");
    } else {
        menuFrame_append(
            menuFrame_writeNumber(menuFrame_append(series, "The first team with "), modSettings[MOD_SERIES] + 1),
            winsText[isTournament() ? 2 : 1]);
    }
    if (tournament_isOpen()) {
        note = "This goes on with your last bracket.";
    } else if (hasSides() && (countPlayers(SIDE_LEFT) == 0) != (countPlayers(SIDE_RIGHT) == 0)) {
        note = "The computer plays the other team.";
    }
    profileNote = profiles_getPicked(port) == PROFILE_NONE ? "You are a guest. Press Z to pick your profile."
                                                           : "Press Z to change your profile.";
    if (stops[port] == STOP_START && note[0] != '\0') { // there is room for both
        menuFrame_append(menuFrame_append(series + strlen(series), "\n"), note);
        note = "";
    } else if (isFromClub) {
        menuFrame_append(series + strlen(series), hasSides() ? "\nNext, each team picks whose Ultimate Team it plays with."
                                                             : "\nNext, you set up your Ultimate Team.");
    }
    if (note[0] == '\0') {
        note = countShown() > 2 && profiles_getPicked(port) != PROFILE_NONE ? "Press X to put everybody on random teams." : profileNote;
    }
    switch (stops[port]) {
        case STOP_PROFILE:
            drawProfileHelp(port);
            break;
        case STOP_SIDE:
            drawSideHelp(note);
            break;
        case STOP_BRACKET:
            menuFrame_drawHelp("Bracket", brackets[tournament_getWantedTeams() == TOURNAMENT_MOST_TEAMS], note);
            break;
        case STOP_SERIES:
            menuFrame_drawHelp("Series", series, note);
            break;
        case STOP_TEAMS:
            menuFrame_drawHelp("Teams", getTeamsHelp(), note);
            break;
        case STOP_RULES:
            menuFrame_drawHelp("Rules", "Press A to change the innings, the stadiums and\neverything else about the game.", note);
            break;
        default:
            menuFrame_drawHelp(isTournament() ? "Tournament" : "Play Ball", series, note);
            break;
    }
}

static void drawFooter(void) {
    FooterItem footer[] = {
        { FOOTER_UP_DOWN, "Move" },
        { FOOTER_ARROWS, "Change" },
        { FOOTER_A, "Next" },
        { FOOTER_B, "Back" },
        { FOOTER_X, "Random Teams" },
    };
    int port = isShown(lastPort) ? lastPort : 0;
    int count = ARRAY_COUNT(footer) - !hasSides();

    if (hasSides() && getSide(port) == SIDE_NONE && (stops[port] == STOP_START || stops[port] == STOP_SIDE)) {
        footer[2].text = "Join";
    } else if (stops[port] == STOP_START) {
        footer[2].text = "Start";
    } else if (stops[port] == STOP_PROFILE || stops[port] == STOP_RULES) {
        footer[2].text = "Change";
        footer[1] = footer[2];
        footer[2] = footer[3];
        footer[3] = footer[4];
        count--;
    }
    menuFrame_drawFooter(footer, count);
}

static void drawTask(void) {
    static const char* const sideNames[SIDE_COUNT] = { "LEFT TEAM", "NOT PLAYING", "RIGHT TEAM" };
    static const char* const brackets[] = { "4 TEAMS", "8 TEAMS" };
    static const char* const series[] = { "1 GAME", "BEST OF 3", "BEST OF 5", "BEST OF 7" };
    static const char* const teams[] = { "PICK ANYONE", "CARD PACKS", "CARD DRAFT" };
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
    if (isResumeShown) {
        resumeMenu_draw();
        return;
    }
    menuFrame_drawHeader(isTournament() ? "Tournament" : isFromClub ? "Ultimate Team" : "Play Ball", ICON_TEAMS);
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
        drawChoiceRow(STOP_BRACKET, "BRACKET", y, brackets, ARRAY_COUNT(brackets),
                      tournament_getWantedTeams() == TOURNAMENT_MOST_TEAMS);
        y += pitch;
    }
    drawChoiceRow(STOP_SERIES, "SERIES", y, series, ARRAY_COUNT(series), modSettings[MOD_SERIES]);
    y += pitch;
    if (isTournament()) {
        drawChoiceRow(STOP_TEAMS, "TEAMS", y, tournamentTeams, ARRAY_COUNT(tournamentTeams),
                      tournament_areCardPacksWanted());
        y += pitch;
    } else if (hasStop(STOP_TEAMS)) {
        drawChoiceRow(STOP_TEAMS, "TEAMS", y, teams, ARRAY_COUNT(teams), teamsFrom);
        y += pitch;
    }
    drawRules(y);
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
            isClosing = isDone = isResuming = isOpeningRules = FALSE;
            shuffleTimer = 0;
            startPoint_reset();
            dropErased();
            if (!isFromClub && teamsFrom == TEAMS_FROM_CLUB) {
                teamsFrom = TEAMS_FROM_ANYONE;
            }
            for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
                tagX[port] = getSideX(getSide(port));
                stops[port] = getFirstStop(port);
            }
            menuDraw_init();
            insertSceneTask(openBackgroundTask, 0x3000);
            insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            isResumeShown = !isBackFromRules && sideSelect_hasUnfinishedGame();
            resumeMenu_open();
            isBackFromRules = FALSE;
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
                if (isOpeningRules) {
                    isBackFromRules = TRUE;
                    modsMenu_openForPlayBall();
                    changeScreenVariables(MENU_SCREEN_MODS);
                    break;
                }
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

BOOL sideSelect_hasUnfinishedGame(void) {
    return resumeGame_isThere() && unfinishedGame.isTournament == (!isTournament() ? 0 : tournament_isSeason() ? 2 : 1);
}

BOOL sideSelect_canChangeProfile(void) {
    return step == SIDE_SELECT_STEP_INPUT || (step == SIDE_SELECT_STEP_RESUME && resumeMenu_isSwitchingSides());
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
