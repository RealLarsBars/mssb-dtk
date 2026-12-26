#include "menus/mods_menu/lifetime_stats.h"
#include "main/mods/career_stats.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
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
    ICON_R = 149,
    ICON_L = 150,
    ICON_FACES = 153, // + the character
    ICON_BATTING = 226,
    ICON_FIELDING = 227,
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
#define VALUE_SIZE 8

typedef enum _STAT_FORMAT { STAT_FORMAT_NUMBER, STAT_FORMAT_AVERAGE, STAT_FORMAT_ERA, STAT_FORMAT_INNINGS } STAT_FORMAT;

typedef struct StatColumn {
    const char* title;
    const char* name;
    const char* help;
    int (*getValue)(int character);
    STAT_FORMAT format;
} StatColumn;

typedef struct StatPage {
    const char* name;
    int icon;
    const StatColumn* columns;
    int columnCount;
    int firstColumn; // the one it opens with
} StatPage;

typedef enum _LIFETIME_STEP {
    LIFETIME_STEP_ENTER,
    LIFETIME_STEP_OPEN,
    LIFETIME_STEP_INPUT,
    LIFETIME_STEP_LEAVE,
} LIFETIME_STEP;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static const char* const characterNames[NUM_CHOOSABLE_CHARACTERS] = {
    "Mario",          "Luigi",          "DK",             "Diddy",        "Peach",         "Daisy",
    "Yoshi",          "Baby Mario",     "Baby Luigi",     "Bowser",       "Wario",         "Waluigi",
    "Green Koopa",    "Red Toad",       "Boo",            "Toadette",     "Red Shy Guy",   "Birdo",
    "Monty Mole",     "Bowser Jr.",     "Red Paratroopa", "Blue Pianta",  "Red Pianta",    "Yellow Pianta",
    "Blue Noki",      "Red Noki",       "Green Noki",     "Hammer Bro",   "Toadsworth",    "Blue Toad",
    "Yellow Toad",    "Green Toad",     "Purple Toad",    "Blue Magikoopa", "Red Magikoopa", "Green Magikoopa",
    "Yellow Magikoopa", "King Boo",     "Petey",          "Dixie",        "Goomba",        "Paragoomba",
    "Red Koopa",      "Green Paratroopa", "Blue Shy Guy", "Yellow Shy Guy", "Green Shy Guy", "Black Shy Guy",
    "Gray Dry Bones", "Green Dry Bones", "Red Dry Bones", "Blue Dry Bones", "Fire Bro",    "Boomerang Bro",
};

// ---- The stats ----

static int getGames(int character) { return careerStats[character].games; }
static int getHomeRuns(int character) { return careerStats[character].homeRuns; }
static int getHits(int character) { return careerStats[character].hits; }
static int getRunsBattedIn(int character) { return careerStats[character].runsBattedIn; }
static int getStolenBases(int character) { return careerStats[character].stolenBases; }
static int getMvps(int character) { return careerStats[character].mvps; }
static int getBigPlays(int character) { return careerStats[character].bigPlays; }
static int getWins(int character) { return careerStats[character].pitchingWins; }
static int getStrikeouts(int character) { return careerStats[character].strikeouts; }

static int getLongestHomer(int character) {
    return careerStats[character].longestHomer != 0 ? careerStats[character].longestHomer : NO_VALUE;
}

static int getOutsPitched(int character) {
    return careerStats[character].outsPitched != 0 ? careerStats[character].outsPitched : NO_VALUE;
}

// In hundredths
static int getEarnedRunAverage(int character) {
    const CareerStats* career = &careerStats[character];

    return career->outsPitched != 0 ? career->earnedRuns * 2700 / career->outsPitched : NO_VALUE;
}

static const StatColumn battingColumns[] = {
    { "G", "Games", "Games played.\nMost first.", getGames, STAT_FORMAT_NUMBER },
    { "AVG", "Batting Average", "Hits divided by at bats.\nHighest first.", careerStats_getAverage, STAT_FORMAT_AVERAGE },
    { "H", "Hits", "Every hit, home runs too.\nMost first.", getHits, STAT_FORMAT_NUMBER },
    { "HR", "Home Runs", "Home runs hit.\nMost first.", getHomeRuns, STAT_FORMAT_NUMBER },
    { "FEET", "Longest Homer", "The longest home run, in feet.\nLongest first.", getLongestHomer, STAT_FORMAT_NUMBER },
    { "RBI", "Runs Batted In", "Runs that scored because of this batter.\nMost first.", getRunsBattedIn, STAT_FORMAT_NUMBER },
    { "SB", "Stolen Bases", "Bases stolen.\nMost first.", getStolenBases, STAT_FORMAT_NUMBER },
    { "MVP", "MVP Awards", "Games where this character was the MVP.\nMost first.", getMvps, STAT_FORMAT_NUMBER },
};

static const StatColumn pitchingColumns[] = {
    { "W", "Pitching Wins", "Wins as the pitcher.\nMost first.", getWins, STAT_FORMAT_NUMBER },
    { "K", "Strikeouts", "Batters struck out as the pitcher.\nMost first.", getStrikeouts, STAT_FORMAT_NUMBER },
    { "ERA", "Earned Run Average", "Earned runs allowed for every 9 innings pitched.\nLowest first.", getEarnedRunAverage,
      STAT_FORMAT_ERA },
    { "IP", "Innings Pitched", "Innings as the pitcher. One out is .1 and two outs are .2.\nMost first.", getOutsPitched,
      STAT_FORMAT_INNINGS },
    { "PLAYS", "Big Plays", "Big plays made in the field, at any position.\nMost first.", getBigPlays, STAT_FORMAT_NUMBER },
};

static const StatPage pages[] = {
    { "Lifetime Batting", ICON_BATTING, battingColumns, ARRAY_COUNT(battingColumns), 3 },
    { "Lifetime Pitching and Fielding", ICON_FIELDING, pitchingColumns, ARRAY_COUNT(pitchingColumns), 0 },
};

// ---- What is shown ----

static LIFETIME_STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static int page;
static int column;
static int firstRow;
static int rowCount;
static u8 ranking[NUM_CHOOSABLE_CHARACTERS]; // the characters who have played, the best first

static BOOL isBetter(int value, int other) {
    if (value == NO_VALUE || other == NO_VALUE) {
        return value != NO_VALUE && other == NO_VALUE;
    }
    return pages[page].columns[column].format == STAT_FORMAT_ERA ? value < other : value > other;
}

// Characters who are even stay in the order of the character list.
static void rank(void) {
    int character;

    firstRow = 0;
    rowCount = 0;
    for (character = 0; character < NUM_CHOOSABLE_CHARACTERS; character++) {
        int value = pages[page].columns[column].getValue(character);
        int row;

        if (careerStats[character].games == 0) {
            continue;
        }
        for (row = rowCount++; row > 0 && isBetter(value, pages[page].columns[column].getValue(ranking[row - 1])); row--) {
            ranking[row] = ranking[row - 1];
        }
        ranking[row] = character;
    }
}

static void openPage(int newPage) {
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

static void updateInput(void) {
    controllerInputStruct* input = &Static_Stats_Tables.controllerInputs[0];
    int columns = pages[page].columnCount;

    if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
        step = LIFETIME_STEP_LEAVE;
    } else if (input->newInput & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        openPage(!page);
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (input->processedInput & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        column = (column + (input->processedInput & INPUT_BUTTON_LEFT ? columns - 1 : 1)) % columns;
        rank();
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (input->processedInput & INPUT_BUTTON_UP) {
        scroll(-1);
    } else if (input->processedInput & INPUT_BUTTON_DOWN) {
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
        case STAT_FORMAT_ERA:
            text = writeNumber(value / 100, text);
            *text++ = '.';
            text = writeNumber(value / 10 % 10, text);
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

static void drawTask(void) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Sort by" }, { FOOTER_B, "Back" } };

    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    menuFrame_drawHeader(pages[page].name, pages[page].icon);
    screenDraw_icon(GLYPHS, ICON_L, 40.0f, 15.0f, 24.0f, 0, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_R, 600.0f, 15.0f, 24.0f, 0, COLOR_WHITE);
    drawTable();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    if (rowCount != 0) {
        menuFrame_drawHelp(pages[page].columns[column].name, pages[page].columns[column].help, "");
    } else {
        menuFrame_drawHelp("No Games Yet", "Finish a game, and your team's stats are added here.", "");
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

void lifetimeStatsScreen(void) {
    switch (step) {
        case LIFETIME_STEP_ENTER:
            if (sceneTransition.covered) {
                step = LIFETIME_STEP_OPEN;
            }
            break;
        case LIFETIME_STEP_OPEN:
            isClosing = FALSE;
            openPage(0);
            menuDraw_init();
            insertSceneTask(openBackgroundTask, 0x3000);
            insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            step = LIFETIME_STEP_INPUT;
            break;
        case LIFETIME_STEP_INPUT:
            if (sceneTransition.state == SCENE_TRANSITION_NONE) {
                updateInput();
            }
            break;
        case LIFETIME_STEP_LEAVE:
            if (sceneTransition.covered) {
                isClosing = TRUE;
                step = LIFETIME_STEP_ENTER;
                changeScreenVariables(MENU_SCREEN_RECORDS);
            }
            break;
    }
}
