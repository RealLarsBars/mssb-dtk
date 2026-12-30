#include "menus/mods_menu/resume_menu.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/character_names.h"
#include "main/mods/doubles.h"
#include "main/mods/new_parks.h"
#include "main/mods/profiles.h"
#include "main/mods/resume_game.h"
#include "main/mods/series.h"
#include "main/mods/stadium_names.h"
#include "main/mods/start_point.h"
#include "menus/mods_menu/season.h"
#include "main/mods/tournament.h"
#include "main/mods/variant_chemistry.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/team_management.h"
#include "main/ui/spani_default.h"
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/mods_menu.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_INNINGS = 31,
    PICTURE_FACES = 153, // + CHAR_ID
};

#define TITLES_Y 67.0f
#define ROW_FIRST_Y 92.0f
#define ROW_PITCH 32.0f
#define VALUE_X 215.0f
#define FACE_X 227.0f
#define NAME_X 247.0f
#define NAME_WIDTH 150.0f
#define RUNS_X 440.0f
#define HITS_X 500.0f
#define VALUE_END 532.0f
#define BASE_PITCH 100.0f

typedef enum _ROW { ROW_AWAY, ROW_HOME, ROW_INNING, ROW_AT_BAT, ROW_ON_BASE, ROW_STADIUM, ROW_COUNT } ROW;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

#define match unfinishedGame.match

// The team of a side. Side 0 bats first.
static int getTeam(int side) {
    return side ^ unfinishedGame.battingFirst;
}

static int getCharacter(int side, int rosterID) {
    return unfinishedGame.teams[getTeam(side)].players[rosterID].character;
}

static BOOL isPluggedIn(int port) {
    return port >= 0 && port < PAD_MAX_CONTROLLERS && g_RealPads[port].err != PAD_ERR_NO_CONTROLLER;
}

static BOOL isHumanTeam(int team) {
    return unfinishedGame.playerCode == P2_CPU_CODE_2_PLAYER_GAME ||
           unfinishedGame.playerCode == (team == 0 ? P2_CPU_CODE_1_PLAYER_GAME : P2_CPU_CODE_CPU_VS_1_PLAYER);
}

// The first controller of a team that has none plugged in, or -1. In Doubles, one of the team's is enough.
static int getMissingPort(void) {
    int team;
    int port;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        int missing = -1;

        if (!isHumanTeam(team)) {
            continue;
        }
        if (!unfinishedGame.isDoubles) {
            if (!isPluggedIn(unfinishedGame.teams[team].port)) {
                return unfinishedGame.teams[team].port;
            }
            continue;
        }
        for (port = PAD_MAX_CONTROLLERS - 1; port >= 0; port--) {
            if (unfinishedGame.doublesTeams[port] == team) {
                if (isPluggedIn(port)) {
                    missing = -1;
                    break;
                }
                missing = port;
            }
        }
        if (missing >= 0) {
            return missing;
        }
    }
    return -1;
}

RESUME_CHOICE resumeMenu_update(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        u16 pressed = isPluggedIn(port) ? g_RealPads[port].trg : 0;

        if (pressed & INPUT_BUTTON_B) {
            return RESUME_CHOICE_BACK;
        }
        if (pressed & INPUT_BUTTON_Y) {
            return RESUME_CHOICE_NEW_GAME;
        }
        if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
            if (getMissingPort() < 0) {
                return RESUME_CHOICE_RESUME;
            }
            playModsMenuSound(MENU_SFX_DENIED);
        }
    }
    return RESUME_CHOICE_NONE;
}

// ---- Drawing ----

static f32 getRowY(ROW row) {
    return ROW_FIRST_Y + row * ROW_PITCH;
}

static f32 drawValue(const char* text, f32 x, ROW row) {
    return menuDraw_text(text, x, getRowY(row), 11.0f, &menuValueText, MENU_TEXT_LEFT, VALUE_END - x);
}

static void drawFace(int character, f32 x, ROW row) {
    screenDraw_icon(GLYPHS, PICTURE_FACES + character, x, getRowY(row), 26.0f, 0, COLOR_WHITE);
}

static void drawPlayer(int character, ROW row) {
    drawFace(character, FACE_X, row);
    menuDraw_text(characterNames[character], NAME_X, getRowY(row), 11.0f, &menuValueText, MENU_TEXT_LEFT, NAME_WIDTH);
}

static void drawNumber(int number, f32 x, ROW row) {
    char text[8];

    menuFrame_writeNumber(text, number);
    menuDraw_text(text, x, getRowY(row), 13.0f, &menuSelectedText, MENU_TEXT_CENTER, 0.0f);
}

static void drawScore(void) {
    int side;

    menuDraw_text("RUNS", RUNS_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("HITS", HITS_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    for (side = 0; side < TEAMS_PER_GAME; side++) {
        drawPlayer(unfinishedGame.teams[getTeam(side)].captain, (ROW)(ROW_AWAY + side));
        drawNumber(match.scores.scores[side].total, RUNS_X, (ROW)(ROW_AWAY + side));
        drawNumber(match.scores.hits[side].total, HITS_X, (ROW)(ROW_AWAY + side));
    }
}

static const char* getOrdinal(int number) {
    static const char* const endings[] = { "th", "st", "nd", "rd" };

    return endings[number < (int)ARRAY_COUNT(endings) ? number : 0];
}

static void drawInning(void) {
    char text[40];
    char* end = menuFrame_append(text, match.scores.halfInning == 0 ? "Top of the " : "Bottom of the ");

    end = menuFrame_append(menuFrame_writeNumber(end, match.scores.Inning), getOrdinal(match.scores.Inning));
    end = menuFrame_writeNumber(menuFrame_append(end, ", "), match.outs);
    menuFrame_append(end, match.outs == 1 ? " out" : " outs");
    drawValue(text, VALUE_X, ROW_INNING);
}

static void drawAtBat(void) {
    int side = match.scores.halfInning;
    char text[32];
    char* end = menuFrame_writeNumber(text, match.balls);

    drawPlayer(getCharacter(side, match.lineups[side][match.batters[side]][0]), ROW_AT_BAT);
    end = menuFrame_append(end, match.balls == 1 ? " ball, " : " balls, ");
    menuFrame_append(menuFrame_writeNumber(end, match.strikes), match.strikes == 1 ? " strike" : " strikes");
    menuDraw_text(text, VALUE_END, getRowY(ROW_AT_BAT), 10.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

static void drawOnBase(void) {
    static const char* const bases[] = { "1st", "2nd", "3rd" };
    f32 x = VALUE_X;
    int i;

    for (i = 0; i < ARRAY_COUNT(match.runners); i++) {
        int runner = match.runners[i].rosterID;

        if (runner >= 0) {
            f32 width = drawValue(bases[i], x, ROW_ON_BASE);

            drawFace(getCharacter(match.scores.halfInning, runner), x + width + 20.0f, ROW_ON_BASE);
            x += BASE_PITCH;
        }
    }
    if (x == VALUE_X) {
        drawValue("Nobody", x, ROW_ON_BASE);
    }
}

void resumeMenu_draw(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Resume" }, { FOOTER_Y, "New Game" }, { FOOTER_B, "Back" } };
    static const char* const names[ROW_COUNT] = { "Away", "Home", "Inning", "At Bat", "On Base", "Stadium" };
    int missing = getMissingPort();
    char note[64];
    int i;

    note[0] = '\0';
    if (missing >= 0) {
        menuFrame_append(menuFrame_writeNumber(menuFrame_append(note, "Plug in controller "), missing + 1),
                         " to resume.");
    }
    menuFrame_drawHeader("Unfinished Game", ICON_INNINGS);
    menuFrame_drawPanel(getRowY(ROW_COUNT) - 0.5f * ROW_PITCH + 6.0f - MENU_PANEL_Y);
    for (i = 0; i < ROW_COUNT; i++) {
        menuFrame_drawRow(names[i], getRowY((ROW)i), FALSE, FALSE);
    }
    drawScore();
    drawInning();
    drawAtBat();
    drawOnBase();
    drawValue(stadiumNames_get(unfinishedGame.stadium), VALUE_X, ROW_STADIUM);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_drawHelp("Resume or Start Over",
                       "Resume goes on from here, with the same teams, stats and rules.\nA new game replaces this one "
                       "at its first pitch.",
                       note);
}

// ---- Going on ----

static void prepareTeam(int team) {
    const ResumeTeam* saved = &unfinishedGame.teams[team];
    int i;

    Static_Stats_Tables.captainSelectedID[team] = saved->captain;
    Static_Stats_Tables.teamName[team] = saved->logo;
    Static_Stats_Tables.startingChemStars[team] = saved->chemStars;
    g_d_GameSettings.PlayerPorts[team] = saved->port;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const ResumePlayer* player = &saved->players[i];
        int id = player->character;
        CharacterStats* stats = &inMemRoster[team][i];

        *stats = Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW];
        stats->stats.BattingStance = player->battingStance;
        stats->stats.FieldingArm = player->fieldingArm;
        resumeGame_setStats(&stats->stats, player->picked);
        resumeGame_setBars(&stats->stats, player->bars);
        Static_Stats_Tables.charIsStarred[team][i] = player->isStarred;
        cursorPositions.roster.rosterCharID[team][i] = id;
        lineUpInfoStruct[team][i] = saved->lineup[i];
    }
}

// It may have been played since, or this is another season now.
static BOOL isSeasonGame(void) {
    int team;

    season_load();
    if (!season_chooseGame(unfinishedGame.seriesWins[0], unfinishedGame.seriesWins[1])) {
        return FALSE;
    }
    for (team = 0; team < TEAMS_PER_GAME && !season.rules.hasCards; team++) {
        if (SAVED_TEAM_CAPTAIN(&season.teams[season_getMatchTeam(team)].u.fixed) != unfinishedGame.teams[team].captain) {
            return FALSE;
        }
    }
    season_startMatch();
    return TRUE;
}

// Another game of the tournament may have been played since.
static BOOL isTournamentGame(void) {
    int team;

    if (unfinishedGame.isTournament == 2) {
        return isSeasonGame();
    }
    if (!unfinishedGame.isTournament || tournament.teamCount == 0 || tournament_getNextGame() == TOURNAMENT_NOBODY) {
        return FALSE;
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        if (SAVED_TEAM_CAPTAIN(&tournament.teams[tournament_getMatchTeam(team)].team) !=
            unfinishedGame.teams[team].captain) {
            return FALSE;
        }
    }
    return TRUE;
}

void resumeMenu_prepareMatch(void) {
    int i;

    startPoint_reset();
    resumeGame_start();
    mods_updateVariantChemistry();
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        int profile = unfinishedGame.pickedProfiles[i];

        profiles_pick(i, profile != PROFILE_NONE && profiles_isMade(profile) ? profile : PROFILE_NONE);
        Static_Stats_Tables.playerNumberByPort[i] = unfinishedGame.ports[i];
    }
    g_d_GameSettings.GameModeSelected = GAME_TYPE_EXHIBITION_GAME;
    g_d_GameSettings.p2_CPU_match_code = unfinishedGame.playerCode;
    g_d_GameSettings.home_AwaySetting = unfinishedGame.battingFirst;
    inningSetting = unfinishedGame.rules;
    newParks_choose(unfinishedGame.stadium);
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        prepareTeam(i);
    }
    buildHighChemTeammates(0);
    buildHighChemTeammates(1);
    setCaptainLocInRoster();
    series_resume(unfinishedGame.seriesLength, unfinishedGame.seriesWins[0], unfinishedGame.seriesWins[1]);
    if (unfinishedGame.isDoubles) {
        doubles_start(unfinishedGame.doublesTeams);
    }
    if (isTournamentGame()) {
        tournament_setSeason(unfinishedGame.isTournament == 2);
        tournament_startGame();
    }
}
