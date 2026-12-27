#include "menus/mods_menu/start_point_menu.h"
#include "main/frontend/game_set_up_step.h"
#include "main/frontend/game_settings_screen.h"
#include "main/frontend/menu_numbers.h"
#include "main/mods/character_names.h"
#include "main/mods/mod_settings.h"
#include "main/mods/start_point.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/team_management.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/menu_frame.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/system/menu_screen.h"
#include "static/menu_control.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define PAGE_LAYER 3 // in front of the match settings
#define FADE_STEP 32

// Pictures and layout elements of GLYPHS
enum {
    ICON_INNINGS = 31,
    PICTURE_FACES = 153, // + CHAR_ID
    ICON_ARROW_UP = 346,
    ELEMENT_BACKGROUND = 301,
    ELEMENT_BACKGROUND_EDGE = 302,
};

#define ROW_PITCH 32.0f
#define FIRST_ROW_Y (MENU_PANEL_Y + 22.0f)
#define VALUE_X 370.0f
#define ARROW_DISTANCE 130.0f
#define FACE_DISTANCE 98.0f
#define HINT_SIZE 9.5f
#define HINT_SPACE 6.0f
#define HINT_Y 426.0f

typedef enum _ROW {
    // Score
    ROW_INNING,
    ROW_HALF,
    ROW_RUNS_1,
    ROW_RUNS_2,
    ROW_BATTER_1,
    ROW_BATTER_2,
    // Count and Runners
    ROW_OUTS,
    ROW_BALLS,
    ROW_STRIKES,
    ROW_FIRST,
    ROW_SECOND,
    ROW_THIRD,
    ROW_COUNT
} ROW;

#define ROWS_PER_PAGE ROW_OUTS
#define PAGE_COUNT (ROW_COUNT / ROWS_PER_PAGE)

static BOOL isDrawing; // drawTask is running
static BOOL isOpen;
static int row;
static int port;
static int alpha;
static int hintAlpha;

// The team that bats first is on top. `side` 0 is that one.
static int getTeam(int side) {
    return side ^ gameSettings.value[GAME_SETTING_BATTING_ORDER];
}

static int getBattingTeam(void) {
    return getTeam(startPoint.isBottom);
}

static int getInningLimit(void) {
    return mods_getInnings(gameSettings.value[GAME_SETTING_INNINGS]);
}

static int getMostInnings(void) {
    return getInningLimit() + 3; // the extra innings of a normal game
}

// ---- Changing ----

static void changeNumber(u8* number, int lowest, int highest, int direction) {
    int next = *number + direction;

    if (next >= lowest && next <= highest) {
        *number = next;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void changeRow(int direction) {
    switch (row) {
    case ROW_INNING:
        changeNumber(&startPoint.inning, 1, getMostInnings(), direction);
        break;
    case ROW_HALF:
        changeNumber(&startPoint.isBottom, FALSE, TRUE, direction);
        startPoint_checkRunners(getBattingTeam());
        break;
    case ROW_RUNS_1:
    case ROW_RUNS_2:
        changeNumber(&startPoint.runs[getTeam(row - ROW_RUNS_1)], 0, START_POINT_MOST_RUNS, direction);
        break;
    case ROW_BATTER_1:
    case ROW_BATTER_2:
        startPoint_changeBatter(getTeam(row - ROW_BATTER_1), direction, getBattingTeam());
        playModsMenuSound(MENU_SFX_CURSOR);
        break;
    case ROW_OUTS:
        changeNumber(&startPoint.outs, 0, 2, direction);
        break;
    case ROW_BALLS:
        changeNumber(&startPoint.balls, 0, 3, direction);
        break;
    case ROW_STRIKES:
        changeNumber(&startPoint.strikes, 0, 2, direction);
        break;
    default:
        startPoint_changeRunner(row - ROW_FIRST, direction, getBattingTeam());
        playModsMenuSound(MENU_SFX_CURSOR);
        break;
    }
}

static void updatePage(void) {
    u16 pressed = Static_Stats_Tables.controllerInputs[port].newInput;
    u16 repeated = Static_Stats_Tables.controllerInputs[port].processedInput;
    int page = row / ROWS_PER_PAGE;

    if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
        isOpen = FALSE;
        gameSettings.step = GAME_SETTINGS_STEP_SETTINGS_INPUT;
        playModsMenuSound((pressed & INPUT_BUTTON_A) ? MENU_SFX_CONFIRM : MENU_SFX_CANCEL);
    } else if (pressed & INPUT_BUTTON_Y) {
        startPoint_reset();
        playModsMenuSound(MENU_SFX_CONFIRM);
    } else if (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        row = (page ^ 1) * ROWS_PER_PAGE;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        row = page * ROWS_PER_PAGE +
              (row % ROWS_PER_PAGE + ROWS_PER_PAGE + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % ROWS_PER_PAGE;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        changeRow((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
    }
}

static BOOL canOpen(void) {
    return gameSettings.step == GAME_SETTINGS_STEP_SETTINGS_INPUT && gameSettings.page == GAME_SETTINGS_PAGE_SETTINGS &&
           gameSetUpStep.currentCharacterSelectProcess[0] == 0 && gameSetUpStep.currentCharacterSelectProcess[1] == 0;
}

static void openPage(int player) {
    port = player;
    row = 0;
    isOpen = TRUE;
    gameSettings.step = GAME_SETTINGS_STEP_START_POINT;
    if (startPoint.inning > getMostInnings()) {
        startPoint.inning = getMostInnings();
    }
    playModsMenuSound(MENU_SFX_OPEN);
}

// ---- Drawing ----

static const char* getTeamName(int side) {
    return characterNames[Static_Stats_Tables.captainSelectedID[getTeam(side)]];
}

static f32 getRowY(int i) {
    return FIRST_ROW_Y + (i % ROWS_PER_PAGE) * ROW_PITCH;
}

static void drawPlayer(int i, int team, int place) {
    f32 y = getRowY(i);

    if (i == row) {
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, VALUE_X - ARROW_DISTANCE, y, 16.0f, 3, COLOR_WHITE);
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, VALUE_X + ARROW_DISTANCE, y, 16.0f, 1, COLOR_WHITE);
    }
    if (place == START_POINT_NOBODY) {
        menuDraw_text("Nobody", VALUE_X, y, 10.5f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    } else {
        int character = startPoint_getCharacter(team, place);
        char name[40];
        char* end = menuFrame_writeNumber(name, place);

        menuFrame_append(menuFrame_append(end, ". "), characterNames[character]);
        screenDraw_icon(GLYPHS, PICTURE_FACES + character, VALUE_X - FACE_DISTANCE, y, 26.0f, 0, COLOR_WHITE);
        menuDraw_text(name, VALUE_X + 10.0f, y, 10.5f, &menuValueText, MENU_TEXT_CENTER, 170.0f);
    }
}

static void drawNumber(int i, int number, int lowest, int highest) {
    char text[4];
    f32 position = (f32)(number - lowest) / (highest - lowest);

    menuFrame_writeNumber(text, number);
    menuFrame_drawSlider(getRowY(i), position, 0.0f, text, number != lowest);
}

static void drawRow(int i) {
    static const char* const names[ROW_COUNT] = { "Inning", "Half", NULL, NULL, NULL, NULL, "Outs", "Balls", "Strikes",
                                                  "On 1st", "On 2nd", "On 3rd" };
    static const char* const halves[] = { "TOP", "BOTTOM" };
    static const char* const numbers[] = { "0", "1", "2", "3" };
    char teamRow[40];
    const char* name = names[i];
    f32 y = getRowY(i);
    int side = (i - ROW_RUNS_1) & 1;

    if (name == NULL) {
        menuFrame_append(menuFrame_append(teamRow, getTeamName(side)), i < ROW_BATTER_1 ? " Runs" : " Batter");
        name = teamRow;
    }
    menuFrame_drawRow(name, y, i % ROWS_PER_PAGE == 0, i == row);
    switch (i) {
    case ROW_INNING:
        drawNumber(i, startPoint.inning, 1, getMostInnings());
        break;
    case ROW_HALF:
        menuFrame_drawChoices(y, halves, ARRAY_COUNT(halves), startPoint.isBottom, FALSE);
        break;
    case ROW_RUNS_1:
    case ROW_RUNS_2:
        drawNumber(i, startPoint.runs[getTeam(side)], 0, START_POINT_MOST_RUNS);
        break;
    case ROW_BATTER_1:
    case ROW_BATTER_2:
        drawPlayer(i, getTeam(side), startPoint.batters[getTeam(side)]);
        break;
    case ROW_OUTS:
        menuFrame_drawChoices(y, numbers, 3, startPoint.outs, FALSE);
        break;
    case ROW_BALLS:
        menuFrame_drawChoices(y, numbers, 4, startPoint.balls, FALSE);
        break;
    case ROW_STRIKES:
        menuFrame_drawChoices(y, numbers, 3, startPoint.strikes, FALSE);
        break;
    default:
        drawPlayer(i, getBattingTeam(), startPoint.runners[i - ROW_FIRST]);
        break;
    }
}

// Such as a lead for the home team in the bottom of the last inning
static BOOL isAlreadyOver(void) {
    int lead = startPoint.runs[getTeam(1)] - startPoint.runs[getTeam(0)];

    return startPoint.isBottom ? startPoint.inning >= getInningLimit() && lead > 0
                               : startPoint.inning > getInningLimit() && lead != 0;
}

static void drawHelp(void) {
    static const char* const help[ROW_COUNT] = {
        "The inning that the game starts in.",
        "The team that bats first is up in the top half,\nand the other team in the bottom half.",
        "The runs of the team that bats first.\nThe scoreboard shows them in the 1st inning.",
        "The runs of the team that bats second.\nThe scoreboard shows them in the 1st inning.",
        "The next player to bat for the team that bats first,\nwith their number in the batting order.",
        "The next player to bat for the team that bats second,\nwith their number in the batting order.",
        "How many outs the team at bat already has.",
        "How many balls the first batter already has.",
        "How many strikes the first batter already has.",
        "The runner on 1st base.\nOnly players of the team at bat can be there.",
        "The runner on 2nd base.\nOnly players of the team at bat can be there.",
        "The runner on 3rd base.\nOnly players of the team at bat can be there.",
    };

    menuFrame_drawHelpLines(help[row], isAlreadyOver() ? "A game with this inning and score would already be over." : "");
}

static void drawPage(void) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Change" }, { FOOTER_A, "Done" }, { FOOTER_Y, "Normal Start" } };
    int page = row / ROWS_PER_PAGE;
    int i;

    screenDraw_setAlpha(alpha);
    screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, 0x0C1430FF);
    screenDraw_element(GLYPHS, ELEMENT_BACKGROUND, 0, 0.0f, 0.0f, 1.0f, 1.0f, COLOR_WHITE);
    screenDraw_element(GLYPHS, ELEMENT_BACKGROUND_EDGE, 0, 0.0f, 0.0f, 1.0f, 1.0f, COLOR_WHITE);
    menuFrame_drawHeader(page == 0 ? "Start Mid-Game - Score" : "Start Mid-Game - Bases", ICON_INNINGS);
    menuFrame_drawPageArrows();
    menuFrame_drawPanel(ROWS_PER_PAGE * ROW_PITCH + 12.0f);
    for (i = page * ROWS_PER_PAGE; i < (page + 1) * ROWS_PER_PAGE; i++) {
        drawRow(i);
    }
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    drawHelp();
}

static const char* getOrdinal(int number) {
    static const char* const endings[] = { "th", "st", "nd", "rd" };

    return endings[number < (int)ARRAY_COUNT(endings) ? number : 0];
}

// What Y does, or the start that was chosen, such as "Y Starts in the bottom of the 5th, 3-2"
static void drawHint(void) {
    char text[64];
    char* end = text;
    f32 buttonWidth = menuDraw_textWidth("Y", HINT_SIZE, &menuSelectedText) + HINT_SPACE;
    f32 x;

    if (startPoint_isSet()) {
        end = menuFrame_append(end, startPoint.isBottom ? "Starts in the bottom of the " : "Starts in the top of the ");
        end = menuFrame_append(menuFrame_writeNumber(end, startPoint.inning), getOrdinal(startPoint.inning));
        end = menuFrame_writeNumber(menuFrame_append(end, ", "), startPoint.runs[getTeam(0)]);
        menuFrame_writeNumber(menuFrame_append(end, "-"), startPoint.runs[getTeam(1)]);
    } else {
        menuFrame_append(end, "Start Mid-Game");
    }
    x = 320.0f - 0.5f * (buttonWidth + menuDraw_textWidth(text, HINT_SIZE, &menuValueText));
    menuDraw_text("Y", x, HINT_Y, HINT_SIZE, &menuSelectedText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(text, x + buttonWidth, HINT_Y, HINT_SIZE, &menuValueText, MENU_TEXT_LEFT, 0.0f);
}

static int fade(int value, BOOL isShown) {
    value += isShown ? FADE_STEP : -FADE_STEP;
    return value < 0 ? 0 : value > 255 ? 255 : value;
}

static void drawTask(void) {
    if (menuControlVariables->currentScreen != MENU_SCREEN_GAME_SETTINGS) {
        isDrawing = FALSE;
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(PAGE_LAYER);
    hintAlpha = fade(hintAlpha, isOpen || canOpen());
    if (hintAlpha != 0 && alpha != 255) {
        screenDraw_setAlpha(hintAlpha);
        drawHint();
    }
    alpha = fade(alpha, isOpen);
    if (alpha != 0) {
        drawPage();
    }
}

// ---- The screen behind it ----

void startPointMenu_settingsScreen(void) {
    int i;

    gameSettingsScreen();
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_EXHIBITION_GAME) {
        return;
    }
    if (!isDrawing) {
        isDrawing = TRUE;
        isOpen = FALSE;
        alpha = hintAlpha = 0;
        menuDraw_init();
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
    }
    if (isOpen) {
        updatePage();
        return;
    }
    for (i = 0; i < TEAMS_PER_GAME && canOpen(); i++) {
        if (Static_Stats_Tables.controllerInputs[i].newInput & INPUT_BUTTON_Y) {
            openPage(i);
        }
    }
}
