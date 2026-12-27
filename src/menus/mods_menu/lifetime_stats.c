#include "menus/mods_menu/lifetime_stats.h"
#include "main/mods/character_names.h"
#include "main/mods/profiles.h"
#include "main/system/input_types.h"
#include "main/team_management/roster_data.h"
#include "menus/mods_menu/menu_frame.h"
#include "menus/mods_menu/mods_menu.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define LAST_FRAME 9999 // of a layout element: its final state

// Pictures and layout elements of GLYPHS
enum {
    ICON_FACES = 153, // + the character
    ICON_BATTING = 226,
    ICON_FIELDING = 227,
    ICON_PITCHING = 397,
    ICON_ARROW_UP = 346,
    ELEMENT_RULES_PANEL = 0x10D,
};

#define PANEL_X 60.0f
#define PANEL_Y 50.0f
#define PANEL_HEIGHT 256.0f
#define PANEL_ELEMENT_HEIGHT 130.0f
#define TITLES_Y 66.0f
#define ROW_FIRST_Y 91.0f
#define ROW_PITCH 27.0f
#define ROWS_SHOWN 8
#define FACE_X 80.0f
#define NAME_X 95.0f
#define NAME_WIDTH 96.0f
#define COLUMNS_X 197.0f
#define COLUMNS_WIDTH 346.0f
#define SCROLL_ARROW_X 570.0f

#define NO_VALUE -1 // like the average of a character who never batted
#define VALUE_SIZE 12
#define OUTS_PER_GAME 27

typedef enum _STAT_FORMAT {
    STAT_FORMAT_NUMBER,
    STAT_FORMAT_AVERAGE, // in thousandths
    STAT_FORMAT_HUNDREDTHS,
    STAT_FORMAT_TENTHS,
    STAT_FORMAT_INNINGS, // in outs
} STAT_FORMAT;

typedef struct StatColumn {
    const char* title;
    const char* name;
    const char* help;
    int (*getValue)(int character);
    STAT_FORMAT format;
    BOOL isLowBest;
} StatColumn;

typedef struct StatPage {
    const char* name;
    int icon;
    const StatColumn* columns;
    int columnCount;
    int firstColumn; // the one it opens with
    BOOL isPitching; // lists only the characters who have pitched
} StatPage;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

// ---- The stats ----

static const Profile* shownProfile;

// A stat that is only counted
#define COUNTED_STAT(name, table, field) \
    static int name(int character) { return shownProfile->table[character].field; }

COUNTED_STAT(getGames, stats, games)
COUNTED_STAT(getHits, stats, hits)
COUNTED_STAT(getHomeRuns, stats, homeRuns)
COUNTED_STAT(getRunsBattedIn, stats, runsBattedIn)
COUNTED_STAT(getRuns, stats, runs)
COUNTED_STAT(getStolenBases, stats, stolenBases)
COUNTED_STAT(getMvps, stats, mvps)
COUNTED_STAT(getPlateAppearances, details, plateAppearances)
COUNTED_STAT(getDoubles, details, doubles)
COUNTED_STAT(getTriples, details, triples)
COUNTED_STAT(getWalks, details, walks)
COUNTED_STAT(getHitByPitch, details, hitByPitch)
COUNTED_STAT(getStrikeouts, details, strikeouts)
COUNTED_STAT(getDoublePlays, details, doublePlays)
COUNTED_STAT(getStarHits, details, starHits)
COUNTED_STAT(getWins, stats, pitchingWins)
COUNTED_STAT(getLosses, details, losses)
COUNTED_STAT(getSaves, details, saves)
COUNTED_STAT(getCompleteGames, details, completeGames)
COUNTED_STAT(getShutouts, details, shutouts)
COUNTED_STAT(getPitcherStrikeouts, stats, strikeouts)
COUNTED_STAT(getFieldingPlays, details, fieldingPlays)
COUNTED_STAT(getBigPlays, stats, bigPlays)
COUNTED_STAT(getErrors, details, errors)

static int orNoValue(int value) { return value != 0 ? value : NO_VALUE; }

static int getLongestHomer(int character) { return orNoValue(shownProfile->stats[character].longestHomer); }
static int getTopHitSpeed(int character) { return orNoValue(shownProfile->details[character].topHitSpeed); }
static int getTopPitchSpeed(int character) { return orNoValue(shownProfile->details[character].topPitchSpeed); }
static int getOutsPitched(int character) { return orNoValue(shownProfile->stats[character].outsPitched); }

// `count` for each of `chances`, in 1/scale. Rounded, like an average in the newspaper.
static int getRate(int count, int chances, int scale) {
    return chances > 0 ? (int)((f32)count * scale / chances + 0.5f) : NO_VALUE;
}

static int getTotalBases(int character) {
    const CareerDetails* career = &shownProfile->details[character];

    return career->hits + career->doubles + 2 * career->triples + 3 * career->homeRuns;
}

static int getOnBase(int character) {
    const CareerDetails* career = &shownProfile->details[character];
    int walks = career->walks + career->hitByPitch;

    return getRate(career->hits + walks, career->atBats + walks + career->sacFlies, 1000);
}

static int getSlugging(int character) {
    return getRate(getTotalBases(character), shownProfile->details[character].atBats, 1000);
}

static int getOnBasePlusSlugging(int character) {
    int slugging = getSlugging(character);

    return slugging != NO_VALUE ? getOnBase(character) + slugging : NO_VALUE;
}

static int getIsolatedPower(int character) {
    const CareerDetails* career = &shownProfile->details[character];

    return getRate(getTotalBases(character) - career->hits, career->atBats, 1000);
}

static int getAverageInPlay(int character) {
    const CareerDetails* career = &shownProfile->details[character];

    return getRate(career->hits - career->homeRuns,
                   career->atBats - career->strikeouts - career->homeRuns + career->sacFlies, 1000);
}

static int getAverageInScoringPosition(int character) {
    const CareerDetails* career = &shownProfile->details[character];

    return getRate(career->hitsInScoringPosition, career->atBatsInScoringPosition, 1000);
}

static int getHitSpeed(int character) {
    return getRate(shownProfile->details[character].totalHitSpeed, shownProfile->details[character].ballsInPlay, 1);
}

static int getHardHits(int character) {
    return getRate(shownProfile->details[character].hardHits, shownProfile->details[character].ballsInPlay, 1000);
}

static int getAverage(int character) {
    return careerStats_getAverage(&shownProfile->stats[character]);
}

static int getEarnedRunAverage(int character) {
    return careerStats_getEarnedRunAverage(&shownProfile->stats[character]);
}

static int getBaserunners(int character) {
    const CareerDetails* career = &shownProfile->details[character];

    return getRate((career->walksAllowed + career->hitsAllowed) * 3, career->outsPitched, 100);
}

static int getStrikeoutsPerGame(int character) {
    return getRate(shownProfile->details[character].pitcherStrikeouts * OUTS_PER_GAME, shownProfile->details[character].outsPitched, 100);
}

static int getWalksPerGame(int character) {
    return getRate(shownProfile->details[character].walksAllowed * OUTS_PER_GAME, shownProfile->details[character].outsPitched, 100);
}

static int getHomersPerGame(int character) {
    return getRate(shownProfile->details[character].homeRunsAllowed * OUTS_PER_GAME, shownProfile->details[character].outsPitched, 100);
}

static int getOpponentAverage(int character) {
    const CareerDetails* career = &shownProfile->details[character];

    return getRate(career->hitsAllowed, career->battersFaced - career->walksAllowed - career->battersHit, 1000);
}

// The usual weights, and the constant that puts it on the scale of an ERA.
static int getFieldingIndependentPitching(int character) {
    const CareerDetails* career = &shownProfile->details[character];
    int value;

    if (career->outsPitched == 0) {
        return NO_VALUE;
    }
    value = 310 + 300 *
                      (13 * career->homeRunsAllowed + 3 * (career->walksAllowed + career->battersHit) -
                       2 * career->pitcherStrikeouts) /
                      career->outsPitched;
    return value > 0 ? value : 0;
}

#define MOST "\nMost first."
#define FEWEST "\nFewest first."
#define HIGHEST "\nHighest first."
#define LOWEST "\nLowest first."

static const StatColumn battingColumns[] = {
    { "G", "Games", "Games played." MOST, getGames, STAT_FORMAT_NUMBER },
    { "AVG", "Batting Average", "Hits divided by at bats." HIGHEST, getAverage, STAT_FORMAT_AVERAGE },
    { "H", "Hits", "Every hit, home runs too." MOST, getHits, STAT_FORMAT_NUMBER },
    { "HR", "Home Runs", "Home runs hit." MOST, getHomeRuns, STAT_FORMAT_NUMBER },
    { "RBI", "Runs Batted In", "Runs that scored because of this batter." MOST, getRunsBattedIn, STAT_FORMAT_NUMBER },
    { "R", "Runs", "Runs this character scored." MOST, getRuns, STAT_FORMAT_NUMBER },
    { "SB", "Stolen Bases", "Bases stolen." MOST, getStolenBases, STAT_FORMAT_NUMBER },
    { "MVP", "MVP Awards", "Games where this character was the MVP." MOST, getMvps, STAT_FORMAT_NUMBER },
};

static const StatColumn rateColumns[] = {
    { "OBP", "On-Base Percentage", "How often this batter gets on base with a hit, a walk\nor a hit by pitch. Highest first.",
      getOnBase, STAT_FORMAT_AVERAGE },
    { "SLG", "Slugging", "Bases per at bat. A single is 1, a home run is 4." HIGHEST, getSlugging, STAT_FORMAT_AVERAGE },
    { "OPS", "On-Base Plus Slugging", "OBP and SLG added together." HIGHEST, getOnBasePlusSlugging, STAT_FORMAT_AVERAGE },
    { "ISO", "Isolated Power", "Extra bases per at bat. Singles add nothing." HIGHEST, getIsolatedPower,
      STAT_FORMAT_AVERAGE },
    { "BABIP", "Average on Balls in Play", "Batting average without home runs and strikeouts." HIGHEST, getAverageInPlay,
      STAT_FORMAT_AVERAGE },
    { "RISP", "Scoring Position", "Batting average with a runner on 2nd or 3rd base." HIGHEST, getAverageInScoringPosition,
      STAT_FORMAT_AVERAGE },
};

static const StatColumn detailColumns[] = {
    { "PA", "Plate Appearances", "Every trip to the plate, walks too." MOST, getPlateAppearances, STAT_FORMAT_NUMBER },
    { "2B", "Doubles", "Doubles hit." MOST, getDoubles, STAT_FORMAT_NUMBER },
    { "3B", "Triples", "Triples hit." MOST, getTriples, STAT_FORMAT_NUMBER },
    { "TB", "Total Bases", "A single is 1, a double 2, a triple 3, a home run 4." MOST, getTotalBases, STAT_FORMAT_NUMBER },
    { "BB", "Walks", "Walks on four balls." MOST, getWalks, STAT_FORMAT_NUMBER },
    { "SO", "Strikeouts", "Times this batter struck out." MOST, getStrikeouts, STAT_FORMAT_NUMBER },
    { "HBP", "Hit by Pitch", "Times a pitch hit this batter." MOST, getHitByPitch, STAT_FORMAT_NUMBER },
    { "GDP", "Double Plays", "Times this batter hit into a double play." MOST, getDoublePlays, STAT_FORMAT_NUMBER },
};

static const StatColumn contactColumns[] = {
    { "SPEED", "Average Hit Speed", "How fast the ball leaves the bat, in miles per hour.\nOnly balls in play count. Highest first.",
      getHitSpeed, STAT_FORMAT_TENTHS },
    { "TOP", "Hardest Hit", "The fastest ball hit in play, in miles per hour." HIGHEST, getTopHitSpeed, STAT_FORMAT_TENTHS },
    { "HARD", "Hard Hit Rate", "How many balls in play left the bat at 95 mph or more.\nHalf of them is .500. Highest first.",
      getHardHits, STAT_FORMAT_AVERAGE },
    { "FEET", "Longest Homer", "The longest home run, in feet.\nLongest first.", getLongestHomer, STAT_FORMAT_NUMBER },
    { "STAR", "Star Hits", "Star swings that hit the ball." MOST, getStarHits, STAT_FORMAT_NUMBER },
};

static const StatColumn pitchingColumns[] = {
    { "W", "Pitching Wins", "Wins as the pitcher." MOST, getWins, STAT_FORMAT_NUMBER },
    { "L", "Pitching Losses", "Losses as the pitcher." MOST, getLosses, STAT_FORMAT_NUMBER },
    { "SV", "Saves", "Leads kept to the end by a pitcher who came in late." MOST, getSaves, STAT_FORMAT_NUMBER },
    { "CG", "Complete Games", "Games where one pitcher pitched every inning." MOST, getCompleteGames, STAT_FORMAT_NUMBER },
    { "SHO", "Shutouts", "Wins by one pitcher who allowed no runs." MOST, getShutouts, STAT_FORMAT_NUMBER },
    { "IP", "Innings Pitched", "Innings as the pitcher. One out is .1 and two outs are .2." MOST, getOutsPitched,
      STAT_FORMAT_INNINGS },
    { "K", "Strikeouts", "Batters struck out as the pitcher." MOST, getPitcherStrikeouts, STAT_FORMAT_NUMBER },
    { "ERA", "Earned Run Average", "Earned runs allowed for every 9 innings pitched." LOWEST, getEarnedRunAverage,
      STAT_FORMAT_HUNDREDTHS, TRUE },
};

static const StatColumn pitchingRateColumns[] = {
    { "WHIP", "Walks and Hits per Inning", "Walks and hits allowed for every inning pitched." LOWEST, getBaserunners,
      STAT_FORMAT_HUNDREDTHS, TRUE },
    { "K9", "Strikeouts per 9 Innings", "Batters struck out for every 9 innings pitched." HIGHEST, getStrikeoutsPerGame,
      STAT_FORMAT_HUNDREDTHS },
    { "BB9", "Walks per 9 Innings", "Walks allowed for every 9 innings pitched." LOWEST, getWalksPerGame,
      STAT_FORMAT_HUNDREDTHS, TRUE },
    { "HR9", "Homers per 9 Innings", "Home runs allowed for every 9 innings pitched." LOWEST, getHomersPerGame,
      STAT_FORMAT_HUNDREDTHS, TRUE },
    { "AVG", "Opponents' Average", "Batting average of the batters this pitcher faced." LOWEST, getOpponentAverage,
      STAT_FORMAT_AVERAGE, TRUE },
    { "FIP", "Fielding Independent", "Like an ERA, but from only strikeouts, walks, hit batters\nand home runs. Lowest first.",
      getFieldingIndependentPitching, STAT_FORMAT_HUNDREDTHS, TRUE },
    { "TOP", "Fastest Pitch", "The fastest pitch thrown, in miles per hour." HIGHEST, getTopPitchSpeed, STAT_FORMAT_TENTHS },
};

static const StatColumn fieldingColumns[] = {
    { "PLAYS", "Plays", "Plays that this fielder was part of." MOST, getFieldingPlays, STAT_FORMAT_NUMBER },
    { "BIG", "Big Plays", "Big plays made in the field, at any position." MOST, getBigPlays, STAT_FORMAT_NUMBER },
    { "E", "Errors", "Drops and bad throws that let a runner be safe." FEWEST, getErrors, STAT_FORMAT_NUMBER, TRUE },
};

static const StatPage pages[] = {
    { "Lifetime Batting", ICON_BATTING, battingColumns, ARRAY_COUNT(battingColumns), 3 },
    { "On Base and Power", ICON_BATTING, rateColumns, ARRAY_COUNT(rateColumns), 2 },
    { "More Batting", ICON_BATTING, detailColumns, ARRAY_COUNT(detailColumns), 3 },
    { "Contact", ICON_BATTING, contactColumns, ARRAY_COUNT(contactColumns), 0 },
    { "Lifetime Pitching", ICON_PITCHING, pitchingColumns, ARRAY_COUNT(pitchingColumns), 0, TRUE },
    { "Pitching Rates", ICON_PITCHING, pitchingRateColumns, ARRAY_COUNT(pitchingRateColumns), 0, TRUE },
    { "Lifetime Fielding", ICON_FIELDING, fieldingColumns, ARRAY_COUNT(fieldingColumns), 1 },
};

// ---- What is shown ----

static int page;
static int column;
static int firstRow;
static int rowCount;
static u8 ranking[NUM_CHOOSABLE_CHARACTERS]; // the characters who have played, the best first

static BOOL isBetter(int value, int other) {
    if (value == NO_VALUE || other == NO_VALUE) {
        return value != NO_VALUE && other == NO_VALUE;
    }
    return pages[page].columns[column].isLowBest ? value < other : value > other;
}

// Characters who are even stay in the order of the character list.
static void rank(void) {
    int character;

    firstRow = 0;
    rowCount = 0;
    for (character = 0; character < NUM_CHOOSABLE_CHARACTERS; character++) {
        int value = pages[page].columns[column].getValue(character);
        int row;

        if (shownProfile->stats[character].games == 0 || (pages[page].isPitching && shownProfile->stats[character].outsPitched == 0)) {
            continue;
        }
        for (row = rowCount++; row > 0 && isBetter(value, pages[page].columns[column].getValue(ranking[row - 1])); row--) {
            ranking[row] = ranking[row - 1];
        }
        ranking[row] = character;
    }
}

int lifetimeStats_getPageCount(void) {
    return ARRAY_COUNT(pages);
}

void lifetimeStats_open(int profile, int newPage) {
    shownProfile = &profiles[profile];
    page = newPage;
    column = pages[page].firstColumn;
    rank();
}

static void scroll(int rows) {
    if (firstRow + rows >= 0 && firstRow + rows + ROWS_SHOWN <= rowCount) {
        firstRow += rows;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

void lifetimeStats_update(u16 pressed) {
    int columns = pages[page].columnCount;

    if (pressed & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        column = (column + (pressed & INPUT_BUTTON_LEFT ? columns - 1 : 1)) % columns;
        rank();
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (pressed & INPUT_BUTTON_UP) {
        scroll(-1);
    } else if (pressed & INPUT_BUTTON_DOWN) {
        scroll(1);
    }
}

// ---- Drawing ----

static char* writeNumber(int number, char* text) {
    if (number >= 10) {
        text = writeNumber(number / 10, text);
    }
    *text++ = '0' + number % 10;
    *text = '\0';
    return text;
}

static void writeValue(int value, STAT_FORMAT format, char* text) {
    if (value == NO_VALUE) {
        *text++ = '-';
        *text = '\0';
        return;
    }
    switch (format) {
        case STAT_FORMAT_NUMBER:
            writeNumber(value, text);
            break;
        case STAT_FORMAT_AVERAGE:
            careerStats_writeAverage(value, text);
            break;
        case STAT_FORMAT_HUNDREDTHS:
            careerStats_writeHundredths(value, text);
            break;
        case STAT_FORMAT_TENTHS:
            text = writeNumber(value / 10, text);
            *text++ = '.';
            writeNumber(value % 10, text);
            break;
        case STAT_FORMAT_INNINGS:
            text = writeNumber(value / 3, text);
            *text++ = '.';
            writeNumber(value % 3, text);
            break;
    }
}

static void drawRow(int character, f32 y) {
    const StatPage* shown = &pages[page];
    f32 width = COLUMNS_WIDTH / shown->columnCount;
    int i;

    screenDraw_icon(GLYPHS, ICON_FACES + character, FACE_X, y, 25.0f, 0, COLOR_WHITE);
    menuDraw_text(characterNames[character], NAME_X, y, 10.0f, &titleText, MENU_TEXT_LEFT, NAME_WIDTH);
    for (i = 0; i < shown->columnCount; i++) {
        char value[VALUE_SIZE];

        writeValue(shown->columns[i].getValue(character), shown->columns[i].format, value);
        menuDraw_text(value, COLUMNS_X + width * (i + 0.5f), y, 10.0f, i == column ? &menuSelectedText : &menuValueText,
                      MENU_TEXT_CENTER, width - 4.0f);
    }
}

static void drawTable(void) {
    const StatPage* shown = &pages[page];
    f32 width = COLUMNS_WIDTH / shown->columnCount;
    int i;

    screenDraw_element(GLYPHS, ELEMENT_RULES_PANEL, LAST_FRAME, PANEL_X, PANEL_Y, 1.0f, PANEL_HEIGHT / PANEL_ELEMENT_HEIGHT,
                       COLOR_WHITE);
    if (rowCount == 0) {
        return;
    }
    menuDraw_orangePill(COLUMNS_X + width * column + 1.0f, TITLES_Y, width - 2.0f, 20.0f);
    for (i = 0; i < shown->columnCount; i++) {
        menuDraw_text(shown->columns[i].title, COLUMNS_X + width * (i + 0.5f), TITLES_Y, 9.5f, &menuValueText,
                      MENU_TEXT_CENTER, width - 8.0f);
    }
    for (i = 0; i < ROWS_SHOWN && firstRow + i < rowCount; i++) {
        f32 y = ROW_FIRST_Y + ROW_PITCH * i;

        screenDraw_rect(COLUMNS_X, y - 0.5f * ROW_PITCH, COLUMNS_WIDTH, 1.0f, 0x14285A59);
        drawRow(ranking[firstRow + i], y);
    }
    if (firstRow > 0) {
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, SCROLL_ARROW_X, ROW_FIRST_Y, 16.0f, 0, COLOR_WHITE);
    }
    if (firstRow + ROWS_SHOWN < rowCount) {
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, SCROLL_ARROW_X, ROW_FIRST_Y + ROW_PITCH * (ROWS_SHOWN - 1), 16.0f, 2,
                        COLOR_WHITE);
    }
}

const char* lifetimeStats_getName(int shownPage) {
    return pages[shownPage].name;
}

int lifetimeStats_getIcon(int shownPage) {
    return pages[shownPage].icon;
}

void lifetimeStats_draw(void) {
    drawTable();
    if (rowCount != 0) {
        menuFrame_drawHelp(pages[page].columns[column].name, pages[page].columns[column].help, "");
    } else {
        menuFrame_drawHelp("No Games Yet", "Finish a game with this profile, and the stats of\nyour whole team are added here.", "");
    }
}
