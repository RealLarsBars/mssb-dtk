#include "game/mods/box_score.h"
#include "game/hud/hud_scoreboard.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_end.h"
#include "game/match_setup/match_loading.h"
#include "game/mods/book_draw.h"
#include "game/mods/hit_log.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_draw.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"

#define NO_VALUE (-1)
#define OUTS_PER_NINE_INNINGS 27

#define FADE_FRAMES 8

#define PANEL_X 20.0f
#define PANEL_Y 72.0f
#define PANEL_WIDTH 600.0f
#define PANEL_EDGE 6.0f
#define TITLES_HEIGHT 26.0f
#define ROW_HEIGHT 27.0f
#define ROWS_Y (PANEL_Y + TITLES_HEIGHT)
#define TOTAL_HEIGHT 28.0f
#define PANEL_HEIGHT (TITLES_HEIGHT + ROW_HEIGHT * PLAYERS_PER_TEAM + TOTAL_HEIGHT + PANEL_EDGE)
#define FACE_X 42.0f
#define NAME_X 60.0f
#define NAME_WIDTH 104.0f
#define POSITION_X 184.0f
#define COLUMNS_X 202.0f
#define COLUMNS_WIDTH 408.0f
#define TEXT_SIZE 10.0f
#define VALUE_SIZE 12

#define HEADER_Y 44.0f
#define TABS_X 288.0f
#define TAB_WIDTH 72.0f

#define PICTURE_B 148 // of the glyph sheets

#define NOTES_KEY \
    "1 Pitcher  2 Catcher  3 First  4 Second  5 Third  6 Short  7 Left  8 Center  9 Right   F Fly  L Liner"

typedef enum _VALUE_FORMAT {
    VALUE_NUMBER,
    VALUE_AVERAGE,  // thousandths
    VALUE_TENTHS,
    VALUE_INNINGS,  // from outs
    VALUE_RUN_AVERAGE, // hundredths
} VALUE_FORMAT;

typedef struct Column {
    const char* title;
    int (*getValue)(int team, int player);
    u8 format;
    u8 hasNoTotal;
} Column;

typedef struct Page {
    const char* name;
    const Column* columns;
    int columnCount;
} Page;

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xDCE0E4FF, FALSE, FALSE };
static const MenuTextStyle quietTitleText = { 0xB4BEBEFF, 0x96A0A0FF, FALSE, TRUE };
static const MenuTextStyle chosenTabText = { 0xFFFFFFFF, 0xFFFFFFFF, FALSE, TRUE };
static const MenuTextStyle nameText = { BOOK_INK, BOOK_INK, FALSE, FALSE };
static const MenuTextStyle hitText = { 0xC83200FF, 0xC83200FF, FALSE, FALSE };
static const MenuTextStyle zeroText = { 0x788282FF, 0x788282FF, FALSE, FALSE };


static int shownTeam; // side of the screen, as g_GameLogic has it
static int shownPage;
static int shownAlpha;
static s8 rows[PLAYERS_PER_TEAM];
static int rowCount;

// ---- The stats ----

#define BATTING_STAT(name, field) \
    static int name(int team, int player) { return BatterStats_P1_P2[team][player].field; }
#define PITCHING_STAT(name, field) \
    static int name(int team, int player) { return PitcherStats_P1_P2[team][player].field; }

BATTING_STAT(getAtBats, AtBats)
BATTING_STAT(getRuns, runs)
BATTING_STAT(getHits, Hits)
BATTING_STAT(getDoubles, Doubles)
BATTING_STAT(getTriples, Triples)
BATTING_STAT(getHomeRuns, HomeRuns)
BATTING_STAT(getRunsBattedIn, RBI)
BATTING_STAT(getWalks, Walks_4Balls)
BATTING_STAT(getStrikeouts, Strikeouts)
BATTING_STAT(getSteals, BasesStolen)
BATTING_STAT(getBallsFielded, fielder_playsInvolvedIn)
BATTING_STAT(getErrors, runnersAdvancedAgainst)
BATTING_STAT(getBigPlays, BigPlays)
BATTING_STAT(getStarSwings, StarHitsActivated)
PITCHING_STAT(getOutsPitched, outsAsPitcher)
PITCHING_STAT(getHitsAllowed, hitsAllowed)
PITCHING_STAT(getRunsAllowed, runsAllowed)
PITCHING_STAT(getEarnedRuns, earnedRunsAllowed)
PITCHING_STAT(getWalksAllowed, walks)
PITCHING_STAT(getPitcherStrikeouts, strikeouts)
PITCHING_STAT(getHomeRunsAllowed, homeRunsAllowed)
PITCHING_STAT(getPitches, pitchesThrown)

static int orNoValue(int value) { return value != 0 ? value : NO_VALUE; }

static int getTopSpeed(int team, int player) { return orNoValue(hitLog[team][player].topSpeed); }
static int getLongestHomer(int team, int player) { return orNoValue(hitLog[team][player].longestHomer); }

static int addUp(int (*getValue)(int team, int player), int team) {
    int sum = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        sum += getValue(team, i);
    }
    return sum;
}

// These two have a total of their own: `player` is NO_VALUE for the whole team.
static int getStat(int (*getValue)(int team, int player), int team, int player) {
    return player == NO_VALUE ? addUp(getValue, team) : getValue(team, player);
}

static int getAverage(int team, int player) {
    int atBats = getStat(getAtBats, team, player);

    return atBats != 0 ? (2000 * getStat(getHits, team, player) + atBats) / (2 * atBats) : NO_VALUE;
}

static int getRunAverage(int team, int player) {
    int outs = getStat(getOutsPitched, team, player);

    return outs != 0 ? (200 * OUTS_PER_NINE_INNINGS * getStat(getEarnedRuns, team, player) + outs) / (2 * outs) : NO_VALUE;
}

static const Column battingColumns[] = {
    { "AB", getAtBats }, { "R", getRuns },          { "H", getHits },     { "2B", getDoubles },
    { "3B", getTriples }, { "HR", getHomeRuns },    { "RBI", getRunsBattedIn }, { "BB", getWalks },
    { "K", getStrikeouts }, { "SB", getSteals },    { "AVG", getAverage, VALUE_AVERAGE },
};
static const Column pitchingColumns[] = {
    { "IP", getOutsPitched, VALUE_INNINGS }, { "H", getHitsAllowed }, { "R", getRunsAllowed }, { "ER", getEarnedRuns },
    { "BB", getWalksAllowed }, { "K", getPitcherStrikeouts }, { "HR", getHomeRunsAllowed }, { "Pitches", getPitches },
    { "ERA", getRunAverage, VALUE_RUN_AVERAGE },
};
static const Column fieldingColumns[] = {
    { "Fielded", getBallsFielded }, { "Errors", getErrors }, { "Big Plays", getBigPlays },
    { "Star Swings", getStarSwings }, { "Top Hit mph", getTopSpeed, VALUE_TENTHS, TRUE },
    { "Long HR ft", getLongestHomer, VALUE_NUMBER, TRUE },
};
static const Page pages[] = {
    { "Batting", battingColumns, ARRAY_COUNT(battingColumns) },
    { "At Bats", NULL, AT_BAT_NOTES },
    { "Pitching", pitchingColumns, ARRAY_COUNT(pitchingColumns) },
    { "Fielding", fieldingColumns, ARRAY_COUNT(fieldingColumns) },
};
#define PAGE_AT_BATS 1 // how each one ended
#define PAGE_PITCHING 2

static char* writeNumber(int value, char* text) {
    if (value >= 10) {
        text = writeNumber(value / 10, text);
    }
    *text++ = '0' + value % 10;
    *text = '\0';
    return text;
}

static void writeValue(int value, int format, char* text) {
    if (value == NO_VALUE) {
        text[0] = '-';
        text[1] = '\0';
        return;
    }
    switch (format) {
        case VALUE_AVERAGE:
            if (value >= 1000) {
                text = writeNumber(value / 1000, text);
            }
            *text++ = '.';
            text = writeNumber(value / 100 % 10, text);
            text = writeNumber(value / 10 % 10, text);
            writeNumber(value % 10, text);
            break;
        case VALUE_TENTHS:
            text = writeNumber(value / 10, text);
            *text++ = '.';
            writeNumber(value % 10, text);
            break;
        case VALUE_INNINGS:
            text = writeNumber(value / 3, text);
            *text++ = '.';
            writeNumber(value % 3, text);
            break;
        case VALUE_RUN_AVERAGE:
            text = writeNumber(value / 100, text);
            *text++ = '.';
            text = writeNumber(value / 10 % 10, text);
            writeNumber(value % 10, text);
            break;
        default:
            writeNumber(value, text);
            break;
    }
}

// ---- The page ----

static int getRosterTeam(void) {
    return shownTeam ^ g_GameLogic.team0IsHome;
}

// The players in batting order, or the pitchers in the order they came in.
static void listPlayers(void) {
    int team = getRosterTeam();
    int i;
    int j;

    rowCount = 0;
    if (shownPage == PAGE_PITCHING) {
        for (i = 0; i < ARRAY_COUNT(StatsScreenScores.pitcherLog[0]) && rowCount < PLAYERS_PER_TEAM; i++) {
            int player = StatsScreenScores.pitcherLog[team][i].pitcher;
            BOOL isListed = player < 0 || player >= PLAYERS_PER_TEAM; // who can come back after a while

            for (j = 0; j < rowCount && !isListed; j++) {
                isListed = rows[j] == player;
            }
            if (!isListed) {
                rows[rowCount++] = player;
            }
        }
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            if (lineUpInfoStruct[team][j].battingOrder == i) {
                rows[rowCount++] = j;
                break;
            }
        }
    }
}

static const char* getDecision(const StatisticsPitcher* pitching) {
    return pitching->wins != 0 ? "W" : pitching->losses != 0 ? "L" : pitching->saves != 0 ? "S" : "";
}

// `player` is NO_VALUE for the whole team.
static void drawValues(int team, int player, f32 y) {
    const Page* page = &pages[shownPage];
    f32 width = COLUMNS_WIDTH / page->columnCount;
    int i;

    for (i = 0; i < page->columnCount; i++) {
        const Column* column = &page->columns[i];
        char text[VALUE_SIZE];
        int value;

        if (player != NO_VALUE || column->getValue == getAverage || column->getValue == getRunAverage) {
            value = column->getValue(team, player);
        } else if (column->hasNoTotal) {
            continue;
        } else {
            value = addUp(column->getValue, team);
        }
        writeValue(value, column->format, text);
        menuDraw_text(text, COLUMNS_X + width * (i + 0.5f), y, TEXT_SIZE,
                      value > 0 || player == NO_VALUE ? &nameText : &zeroText, MENU_TEXT_CENTER, width - 4.0f);
    }
}

// The first time at bat that the page has: the last ones of whoever came up most often.
static int getFirstAtBat(int team) {
    int most = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (BatterStats_P1_P2[team][i].plateAppearances > most) {
            most = BatterStats_P1_P2[team][i].plateAppearances;
        }
    }
    return most > AT_BAT_NOTES ? most - AT_BAT_NOTES : 0;
}

static void drawAtBats(int team, int player, f32 y) {
    f32 width = COLUMNS_WIDTH / AT_BAT_NOTES;
    int first = getFirstAtBat(team);
    int count = BatterStats_P1_P2[team][player].plateAppearances;
    int i;

    for (i = first; i < count; i++) {
        char text[AT_BAT_NOTE_LENGTH];
        int kind = atBatNotes[team][player][i % AT_BAT_NOTES].kind;
        BOOL isHit = kind >= AT_BAT_RESULT_SINGLE && kind <= AT_BAT_RESULT_HOME_RUN;

        hitLog_writeAtBat(team, player, i, text);
        menuDraw_text(text, COLUMNS_X + width * (i - first + 0.5f), y, TEXT_SIZE, isHit ? &hitText : &nameText,
                      MENU_TEXT_CENTER, width - 4.0f);
    }
}

static void drawAtBatTitles(void) {
    f32 width = COLUMNS_WIDTH / AT_BAT_NOTES;
    int first = getFirstAtBat(getRosterTeam());
    int i;

    for (i = 0; i < AT_BAT_NOTES; i++) {
        char text[VALUE_SIZE];

        writeValue(first + i + 1, VALUE_NUMBER, text);
        menuDraw_text(text, COLUMNS_X + width * (i + 0.5f), PANEL_Y + 14.0f, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    }
}

static void drawRow(int row) {
    int team = getRosterTeam();
    int player = rows[row];
    int character = inMemRoster[team][player].stats.CharID;
    int position = lineUpInfoStruct[team][player].fieldingPosition;
    f32 y = ROWS_Y + ROW_HEIGHT * (row + 0.5f);

    if (character >= 0 && character < NUM_CHOOSABLE_CHARACTERS) {
        bookDraw_face(character, FACE_X, y, 25.0f);
        menuDraw_text(characterNames[character], NAME_X, y, TEXT_SIZE, &nameText, MENU_TEXT_LEFT, NAME_WIDTH);
    }
    if (shownPage == PAGE_PITCHING) {
        menuDraw_text(getDecision(&PitcherStats_P1_P2[team][player]), POSITION_X, y, TEXT_SIZE, &nameText,
                      MENU_TEXT_CENTER, 0.0f);
    } else if (position >= 0 && position < PLAYERS_PER_TEAM) {
        menuDraw_text(positionNames[position], POSITION_X, y, TEXT_SIZE, &zeroText, MENU_TEXT_CENTER, 0.0f);
    }
    if (shownPage == PAGE_AT_BATS) {
        drawAtBats(team, player, y);
    } else {
        drawValues(team, player, y);
    }
}

static void drawPanel(void) {
    const Page* page = &pages[shownPage];
    f32 width = COLUMNS_WIDTH / page->columnCount;
    f32 insideX = PANEL_X + PANEL_EDGE;
    f32 insideWidth = PANEL_WIDTH - 2.0f * PANEL_EDGE;
    f32 totalY = ROWS_Y + ROW_HEIGHT * PLAYERS_PER_TEAM;
    int i;

    bookDraw_frame(PANEL_X, PANEL_Y, PANEL_WIDTH, PANEL_HEIGHT);
    screenDraw_rect(insideX, ROWS_Y, insideWidth, ROW_HEIGHT * PLAYERS_PER_TEAM, BOOK_PAPER);
    screenDraw_rect(insideX, totalY, insideWidth, TOTAL_HEIGHT, 0x8CC3C1FF);
    for (i = 1; i <= PLAYERS_PER_TEAM; i++) {
        screenDraw_rect(insideX, ROWS_Y + ROW_HEIGHT * i, insideWidth, 1.0f, 0xE1E6E1FF);
    }
    if (shownPage == PAGE_AT_BATS) {
        drawAtBatTitles();
    }
    for (i = 0; i < page->columnCount && page->columns != NULL; i++) {
        menuDraw_text(page->columns[i].title, COLUMNS_X + width * (i + 0.5f), PANEL_Y + 14.0f, 9.0f, &titleText,
                      MENU_TEXT_CENTER, width - 5.0f);
    }
    for (i = 0; i < rowCount; i++) {
        drawRow(i);
    }
    if (shownPage == PAGE_AT_BATS) {
        menuDraw_text(NOTES_KEY, NAME_X, totalY + 0.5f * TOTAL_HEIGHT, 9.0f, &nameText, MENU_TEXT_LEFT, 540.0f);
        return;
    }
    menuDraw_text("Team Total", NAME_X, totalY + 0.5f * TOTAL_HEIGHT, TEXT_SIZE, &nameText, MENU_TEXT_LEFT, 0.0f);
    drawValues(getRosterTeam(), NO_VALUE, totalY + 0.5f * TOTAL_HEIGHT);
}

static void drawHeader(void) {
    const LogoInfoStruct* logo = &g_GameLogic.logo[shownTeam];
    int i;

    screenDraw_element(shownTeam == 0 ? MATCH_UI_TAG_LOGO_TEAM_0 : MATCH_UI_TAG_LOGO_TEAM_1,
                       teamLogoElements[logo->captain][0], logo->variationID, 146.0f, HEADER_Y - 4.0f, 0.65f, 0.65f, COLOR_WHITE);
    bookDraw_port(getRosterTeam(), 236.0f, HEADER_Y, 20.0f);
    for (i = 0; i < ARRAY_COUNT(pages); i++) {
        f32 x = TABS_X + TAB_WIDTH * i;
        BOOL isChosen = i == g_GameLogic.scoreBook_batter_pitcherStatsDisplayed;

        if (isChosen) {
            menuDraw_orangePill(x, HEADER_Y, TAB_WIDTH, 22.0f);
        }
        menuDraw_text(pages[i].name, x + 0.5f * TAB_WIDTH, HEADER_Y, 11.0f, isChosen ? &chosenTabText : &quietTitleText,
                      MENU_TEXT_CENTER, TAB_WIDTH - 14.0f);
    }
}

static BOOL isLeft(void) {
    return g_GameLogic.gameStatusStep != MVP_END_GAME_STEP_SCOREBOARD;
}

static void updateTask(void) {
    BOOL isRight = !isLeft() && shownTeam == g_GameLogic.scoreBook_teamDisplayed &&
                   shownPage == g_GameLogic.scoreBook_batter_pitcherStatsDisplayed;

    // The page fades out, changes, and fades in again.
    if (isRight) {
        shownAlpha += shownAlpha < FADE_FRAMES;
    } else if (shownAlpha > 0) {
        shownAlpha--;
    } else if (isLeft()) {
        g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = 0;
        removeCurrentDrawingItem();
        return;
    } else {
        shownTeam = g_GameLogic.scoreBook_teamDisplayed;
        shownPage = g_GameLogic.scoreBook_batter_pitcherStatsDisplayed;
        listPlayers();
    }
    g_MatchHudState[MATCH_HUD_STAT_BOOK_BUSY] = !isRight;

    screenDraw_begin(MENU_DRAW_LAYER);
    screenDraw_setAlpha(255 * shownAlpha / FADE_FRAMES);
    drawHeader();
    screenDraw_icon(MATCH_UI_TAG_STAT_BOOK, BOOK_PICTURE_L, 40.0f, HEADER_Y, 26.0f, 0, COLOR_WHITE);
    screenDraw_icon(MATCH_UI_TAG_STAT_BOOK, BOOK_PICTURE_R, 600.0f, HEADER_Y, 26.0f, 0, COLOR_WHITE);
    drawPanel();
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_B, 40.0f, 400.0f, 19.0f, 0, COLOR_WHITE);
    menuDraw_text("Back", 54.0f, 400.0f, 10.0f, &chosenTabText, MENU_TEXT_LEFT, 0.0f);
}

BOOL boxScore_isUsed(void) {
    return mods_isMatch();
}

int boxScore_getLastPage(void) {
    return boxScore_isUsed() ? ARRAY_COUNT(pages) - 1 : 1;
}

void boxScore_open(void) {
    menuDraw_init();
    shownTeam = g_GameLogic.scoreBook_teamDisplayed;
    shownPage = g_GameLogic.scoreBook_batter_pitcherStatsDisplayed;
    shownAlpha = 0;
    listPlayers();
    insertSceneTask(updateTask, SCREEN_DRAW_PRIORITY);
}
