#include "menus/mods_menu/profiles_screen.h"
#include "main/mcard/mcard_scene.h"
#include "main/mods/achievements.h"
#include "main/mods/mod_save.h"
#include "main/mods/profiles.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/card_merge_menu.h"
#include "menus/mods_menu/lifetime_stats.h"
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    ICON_PLAYER_1 = 208, // P1, then P2 to P4
};

#define PANEL_HEIGHT 256.0f
#define TITLES_Y 68.0f
#define FIRST_ROW_Y 100.0f
#define ROW_PITCH 42.0f
#define LIST_FIRST_ROW_Y 95.0f
#define LIST_ROW_PITCH 36.0f
#define MERGE_ROW PROFILE_COUNT // the last row of the list
#define LIST_ROWS (PROFILE_COUNT + 1)
#define ROW_X 64.0f
#define ROW_WIDTH 512.0f
#define NAME_X 74.0f
#define NAME_WIDTH 116.0f
#define PLAYERS_X 225.0f
#define PLAYER_PITCH 30.0f
#define RECORD_X 396.0f
#define COUNT_X 496.0f

#define RECORDS_FIRST_X 238.0f
#define RECORDS_PITCH 88.0f

#define ACHIEVEMENT_ROWS 8
#define ACHIEVEMENT_PITCH ((PANEL_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / ACHIEVEMENT_ROWS)
#define ACHIEVEMENT_X (WINDOW_X + MENU_WINDOW_SIDE)
#define ACHIEVEMENT_WIDTH (0.5f * WINDOW_WIDTH - MENU_WINDOW_SIDE)
#define ACHIEVEMENT_FIRST_Y (MENU_PANEL_Y + MENU_WINDOW_TOP + 0.5f * ACHIEVEMENT_PITCH)
#define WINDOW_X 60.0f
#define WINDOW_WIDTH 520.0f

#define TEXT_LENGTH 128

typedef enum _PROFILES_STEP {
    PROFILES_STEP_ENTER,
    PROFILES_STEP_OPEN,
    PROFILES_STEP_LIST,
    PROFILES_STEP_ERASE, // waits for an answer
    PROFILES_STEP_NAME,
    PROFILES_STEP_PAGES,
    PROFILES_STEP_MERGE,
    PROFILES_STEP_SAVE,
    PROFILES_STEP_WAIT_SAVE,
    PROFILES_STEP_MERGE_SAVE,
    PROFILES_STEP_WAIT_MERGE_SAVE,
    PROFILES_STEP_LEAVE,
} PROFILES_STEP;

// The pages of a profile. Those of lifetime_stats.h come after these.
typedef enum _PROFILE_PAGE {
    PROFILE_PAGE_RECORDS,
    PROFILE_PAGE_ACHIEVEMENTS,
    PROFILE_PAGE_STATS,
} PROFILE_PAGE;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

static PROFILES_STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static int profile;    // the chosen row of the list
static int page;
static int achievement;

static BOOL isPluggedIn(int port) {
    return g_RealPads[port].err != PAD_ERR_NO_CONTROLLER;
}

// ---- The list ----

static void leaveScreen(void) {
    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
    step = PROFILES_STEP_LEAVE;
}

// START picks the profile for the controller that pressed it.
static BOOL pickForControllers(void) {
    BOOL isPressed = FALSE;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (isPluggedIn(port) && (g_RealPads[port].trg & INPUT_BUTTON_START)) {
            profiles_pick(port, profiles_getPicked(port) == profile ? PROFILE_NONE : profile);
            playModsMenuSound(MENU_SFX_CONFIRM);
            isPressed = TRUE;
        }
    }
    return isPressed;
}

static void openPage(int newPage) {
    page = newPage;
    achievement = 0;
    if (page >= PROFILE_PAGE_STATS) {
        lifetimeStats_open(profile, page - PROFILE_PAGE_STATS);
    }
}

static void openName(void) {
    menuKeyboard_open(MENU_KEYBOARD_NAME, profiles[profile].name);
    step = PROFILES_STEP_NAME;
    playModsMenuSound(MENU_SFX_OPEN);
}

static void updateList(const controllerInputStruct* input) {
    BOOL isProfile = profile != MERGE_ROW;
    BOOL isMade = isProfile && profiles_isMade(profile);

    if (isMade && pickForControllers()) {
        return;
    }
    if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        if (modSave_isNeeded()) {
            step = PROFILES_STEP_SAVE;
        } else {
            leaveScreen();
        }
    } else if (!isProfile && (input->newInput & INPUT_BUTTON_A)) {
        cardMerge_open();
        step = PROFILES_STEP_MERGE;
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (isProfile && (input->newInput & (isMade ? INPUT_BUTTON_Y : INPUT_BUTTON_Y | INPUT_BUTTON_A | INPUT_BUTTON_START))) {
        openName();
    } else if (isMade && (input->newInput & INPUT_BUTTON_A)) {
        openPage(PROFILE_PAGE_RECORDS);
        step = PROFILES_STEP_PAGES;
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (isMade && (input->newInput & INPUT_BUTTON_X)) {
        step = PROFILES_STEP_ERASE;
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (input->processedInput & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        profile = (profile + ((input->processedInput & INPUT_BUTTON_UP) ? LIST_ROWS - 1 : 1)) % LIST_ROWS;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateErase(const controllerInputStruct* input) {
    if (input->newInput & INPUT_BUTTON_X) {
        profiles_erase(profile);
        playModsMenuSound(MENU_SFX_CONFIRM);
        step = PROFILES_STEP_LIST;
    } else if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        step = PROFILES_STEP_LIST;
    }
}

static void updateName(void) {
    switch (menuKeyboard_update(0)) {
    case MENU_KEYBOARD_OPEN:
        break;
    case MENU_KEYBOARD_DONE:
        profiles_rename(profile, menuKeyboard_getText());
        playModsMenuSound(MENU_SFX_CONFIRM);
        /* fall through */
    case MENU_KEYBOARD_CANCELLED:
        step = PROFILES_STEP_LIST;
        break;
    }
}

// ---- The pages ----

static void updatePages(const controllerInputStruct* input) {
    int pageCount = PROFILE_PAGE_STATS + lifetimeStats_getPageCount();

    if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        step = PROFILES_STEP_LIST;
    } else if (input->newInput & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        openPage((page + (input->newInput & INPUT_TRIGGER_L ? pageCount - 1 : 1)) % pageCount);
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (page >= PROFILE_PAGE_STATS) {
        lifetimeStats_update(input->processedInput);
    } else if (page == PROFILE_PAGE_ACHIEVEMENTS) {
        int moved = 0;

        if (input->processedInput & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
            moved = ACHIEVEMENT_ROWS;
        } else if (input->processedInput & INPUT_BUTTON_UP) {
            moved = ACHIEVEMENT_COUNT - 1;
        } else if (input->processedInput & INPUT_BUTTON_DOWN) {
            moved = 1;
        }
        if (moved != 0) {
            achievement = (achievement + moved) % ACHIEVEMENT_COUNT;
            playModsMenuSound(MENU_SFX_CURSOR);
        }
    }
}

// ---- Drawing ----

static void drawRowLine(int row, f32 firstY, f32 pitch) {
    if (row != 0) {
        screenDraw_rect(ROW_X, firstY + pitch * (row - 0.5f), ROW_WIDTH, 1.0f, 0x14285A59);
    }
}

static char* writeWinsAndLosses(char* text, int wins, int losses) {
    text = menuFrame_append(menuFrame_writeNumber(text, wins), "-");
    return menuFrame_writeNumber(text, losses);
}

static void drawPlayers(int row, f32 y) {
    int shown = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (isPluggedIn(port) && profiles_getPicked(port) == row) {
            screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, PLAYERS_X + PLAYER_PITCH * shown, y, 24.0f, 0, COLOR_WHITE);
            shown++;
        }
    }
}

static void drawList(void) {
    char text[TEXT_LENGTH];
    int i;

    menuDraw_text("PLAYED BY", PLAYERS_X - 14.0f, TITLES_Y, 9.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("WON-LOST", RECORD_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("ACHIEVED", COUNT_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    for (i = 0; i < LIST_ROWS; i++) {
        f32 y = LIST_FIRST_ROW_Y + LIST_ROW_PITCH * i;

        if (i == profile) {
            screenDraw_rect(ROW_X, y - 0.5f * LIST_ROW_PITCH + 1.0f, ROW_WIDTH, LIST_ROW_PITCH - 1.0f, 0xFFFFFF6B);
        }
        drawRowLine(i, LIST_FIRST_ROW_Y, LIST_ROW_PITCH);
        if (i == MERGE_ROW) {
            menuDraw_text("MERGE WITH THE CARD IN SLOT B", NAME_X, y, 12.0f, i == profile ? &menuSelectedText : &menuValueText,
                          MENU_TEXT_LEFT, 0.0f);
            continue;
        }
        menuDraw_text(profiles_getName(i), NAME_X, y, 12.0f, i == profile ? &menuSelectedText : &menuValueText, MENU_TEXT_LEFT,
                      NAME_WIDTH);
        if (!profiles_isMade(i)) {
            continue;
        }
        drawPlayers(i, y);
        writeWinsAndLosses(text, profiles[i].wins, profiles[i].losses);
        menuDraw_text(text, RECORD_X, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, achievements_count(i)), " of "), ACHIEVEMENT_COUNT);
        menuDraw_text(text, COUNT_X, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
}

static void drawListHelp(void) {
    char text[TEXT_LENGTH];
    const char* name;

    if (profile == MERGE_ROW) {
        menuFrame_drawHelp("Merge",
                           "Adds the games of the profiles on the memory card in Slot B,\nand gives that card the new totals. Teams come along too.",
                           "");
        return;
    }
    name = profiles_getName(profile);
    if (step == PROFILES_STEP_ERASE) {
        menuFrame_append(menuFrame_append(text, "Erase "), name);
        menuFrame_drawHelp(text, "X erases the name, stats, records and achievements of this\nprofile for good. B keeps them.", "");
    } else if (!profiles_isMade(profile)) {
        menuFrame_drawHelp("New Profile", "Press A to name it. Your stats, wins and achievements\nare kept in your profile.", "");
    } else {
        menuFrame_drawHelp(name,
                           "Games count for the profile that your controller plays as.\nSTART picks this one. START again makes you a guest.",
                           "");
    }
}

static void drawRecords(void) {
    static const char* const titles[] = { "WINS", "LOSSES", "RUNS", "ALLOWED" };
    int row = 0;
    int i;
    int j;

    for (i = 0; i < ARRAY_COUNT(titles); i++) {
        menuDraw_text(titles[i], RECORDS_FIRST_X + RECORDS_PITCH * i, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    }
    for (i = 0; i <= PROFILE_COUNT; i++) {
        // The other profiles first, then the place that isn't theirs
        int opponent = i == PROFILE_COUNT ? profile : i;
        const ProfileRecord* record = &profiles[profile].records[opponent];
        f32 y = FIRST_ROW_Y + ROW_PITCH * row;
        u16 numbers[ARRAY_COUNT(titles)];

        if (i == profile || !profiles_isMade(opponent)) {
            continue;
        }
        drawRowLine(row, FIRST_ROW_Y, ROW_PITCH);
        menuDraw_text(i == PROFILE_COUNT ? "Computer, Guests" : profiles_getName(i), NAME_X, y, 12.0f, &menuValueText,
                      MENU_TEXT_LEFT, NAME_WIDTH);
        numbers[0] = record->wins;
        numbers[1] = record->losses;
        numbers[2] = record->runsFor;
        numbers[3] = record->runsAgainst;
        for (j = 0; j < ARRAY_COUNT(titles); j++) {
            char text[8];

            menuFrame_writeNumber(text, numbers[j]);
            menuDraw_text(text, RECORDS_FIRST_X + RECORDS_PITCH * j, y, 13.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        }
        row++;
    }
    menuFrame_drawHelp("Head to Head", "All finished games against each of the other profiles.\nAllowed is the runs that they scored.",
                       "");
}

static void drawAchievements(void) {
    char text[TEXT_LENGTH];
    int i;

    menuDraw_window(WINDOW_X, MENU_PANEL_Y, WINDOW_WIDTH, PANEL_HEIGHT);
    menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, achievements_count(profile)), " of "),
                          ACHIEVEMENT_COUNT);
    menuDraw_text(text, WINDOW_X + 22.0f, MENU_PANEL_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);

    for (i = 0; i < ACHIEVEMENT_COUNT; i++) {
        BOOL isDone = achievements_has(profile, (ACHIEVEMENT)i);
        f32 x = ACHIEVEMENT_X + ACHIEVEMENT_WIDTH * (i / ACHIEVEMENT_ROWS);
        f32 y = ACHIEVEMENT_FIRST_Y + ACHIEVEMENT_PITCH * (i % ACHIEVEMENT_ROWS);

        if (i == achievement) {
            screenDraw_rect(x, y - 0.5f * ACHIEVEMENT_PITCH, ACHIEVEMENT_WIDTH, ACHIEVEMENT_PITCH, 0xFFFFFF6B);
        }
        if (isDone) {
            menuDraw_orangePill(x + 12.0f, y, 17.0f, 17.0f);
        } else {
            menuDraw_pill(x + 12.0f, y, 17.0f, 17.0f, 0x0A2250A0);
        }
        menuDraw_text(achievementNames[i], x + 39.0f, y, 11.5f, isDone ? &menuValueText : &quietText, MENU_TEXT_LEFT,
                      ACHIEVEMENT_WIDTH - 50.0f);
    }
    menuFrame_drawHelp(achievementNames[achievement], achievementHelp[achievement],
                       achievements_has(profile, (ACHIEVEMENT)achievement) ? "Achieved." : "");
}

static void drawPages(void) {
    static const FooterItem footers[][2] = {
        { { FOOTER_B, "Back" } },
        { { FOOTER_ARROWS, "Move" }, { FOOTER_B, "Back" } },
        { { FOOTER_ARROWS, "Sort by" }, { FOOTER_B, "Back" } },
    };
    char title[TEXT_LENGTH];
    char* end = menuFrame_append(menuFrame_append(title, profiles_getName(profile)), " - ");
    int kind = page < PROFILE_PAGE_STATS ? page : PROFILE_PAGE_STATS;

    if (page == PROFILE_PAGE_RECORDS) {
        menuFrame_append(end, "Head to Head");
    } else if (page == PROFILE_PAGE_ACHIEVEMENTS) {
        menuFrame_append(end, "Achievements");
    } else {
        menuFrame_append(end, lifetimeStats_getName(page - PROFILE_PAGE_STATS));
    }
    menuFrame_drawHeader(title, page < PROFILE_PAGE_STATS ? ICON_TEAMS : lifetimeStats_getIcon(page - PROFILE_PAGE_STATS));
    menuFrame_drawPageArrows();
    if (page == PROFILE_PAGE_RECORDS) {
        menuFrame_drawPanel(PANEL_HEIGHT);
        drawRecords();
    } else if (page == PROFILE_PAGE_ACHIEVEMENTS) {
        drawAchievements();
    } else {
        lifetimeStats_draw();
    }
    menuFrame_drawFooter(footers[kind], kind == PROFILE_PAGE_RECORDS ? 1 : 2);
}

static void drawKeyboard(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    menuFrame_drawHeader("Name This Profile", ICON_TEAMS);
    menuKeyboard_draw();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_drawHelp("Name", "Your stats, records and achievements are kept under\nthis name.", "");
}

static void drawTask(void) {
    static const FooterItem listFooter[] = {
        { FOOTER_A, "Open" }, { FOOTER_START, "Play As" }, { FOOTER_Y, "Rename" }, { FOOTER_X, "Erase" }, { FOOTER_B, "Back" },
    };
    static const FooterItem mergeFooter[] = { { FOOTER_A, "Open" }, { FOOTER_B, "Back" } };
    static const FooterItem eraseFooter[] = { { FOOTER_X, "Erase" }, { FOOTER_B, "Keep" } };

    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    if (step == PROFILES_STEP_MERGE || step == PROFILES_STEP_MERGE_SAVE || step == PROFILES_STEP_WAIT_MERGE_SAVE) {
        cardMerge_draw();
    } else if (step == PROFILES_STEP_PAGES) {
        drawPages();
    } else if (step == PROFILES_STEP_NAME) {
        drawKeyboard();
    } else {
        menuFrame_drawHeader("Profiles", ICON_TEAMS);
        menuFrame_drawPanel(PANEL_HEIGHT);
        drawList();
        if (step == PROFILES_STEP_ERASE) {
            menuFrame_drawFooter(eraseFooter, ARRAY_COUNT(eraseFooter));
        } else if (profile == MERGE_ROW) {
            menuFrame_drawFooter(mergeFooter, ARRAY_COUNT(mergeFooter));
        } else {
            menuFrame_drawFooter(listFooter, ARRAY_COUNT(listFooter));
        }
        drawListHelp();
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

void profilesScreen(void) {
    const controllerInputStruct* input = &Static_Stats_Tables.controllerInputs[0];

    if (step >= PROFILES_STEP_LIST && step <= PROFILES_STEP_MERGE && sceneTransition.state != SCENE_TRANSITION_NONE) {
        return;
    }
    switch (step) {
    case PROFILES_STEP_ENTER:
        if (sceneTransition.covered) {
            step = PROFILES_STEP_OPEN;
        }
        break;
    case PROFILES_STEP_OPEN:
        isClosing = FALSE;
        profile = profiles_getPicked(0) != PROFILE_NONE ? profiles_getPicked(0) : 0;
        menuDraw_init();
        insertSceneTask(openBackgroundTask, 0x3000);
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        step = PROFILES_STEP_LIST;
        break;
    case PROFILES_STEP_LIST:
        updateList(input);
        break;
    case PROFILES_STEP_ERASE:
        updateErase(input);
        break;
    case PROFILES_STEP_NAME:
        updateName();
        break;
    case PROFILES_STEP_PAGES:
        updatePages(input);
        break;
    case PROFILES_STEP_MERGE:
        switch (cardMerge_update(input)) {
        case CARD_MERGE_SAVE:
            step = PROFILES_STEP_MERGE_SAVE;
            break;
        case CARD_MERGE_CLOSED:
            step = PROFILES_STEP_LIST;
            break;
        }
        break;
    case PROFILES_STEP_MERGE_SAVE:
        startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 0, MCARD_DIALOG_OPTIONS);
        currentDrawingItem->state = 0;
        step = PROFILES_STEP_WAIT_MERGE_SAVE;
        break;
    case PROFILES_STEP_WAIT_MERGE_SAVE:
        if (currentDrawingItem->state != 0) {
            cardMerge_noteSaved(currentDrawingItem->state == MCARD_RESULT_OK);
            step = PROFILES_STEP_MERGE;
        }
        break;
    case PROFILES_STEP_SAVE:
        startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 0, MCARD_DIALOG_OPTIONS);
        currentDrawingItem->state = 0;
        step = PROFILES_STEP_WAIT_SAVE;
        break;
    case PROFILES_STEP_WAIT_SAVE:
        switch (currentDrawingItem->state) {
        case 0:
            break;
        case MCARD_RESULT_DECLINED: // the player chose to go on without saving
        case MCARD_RESULT_OK:
            leaveScreen();
            break;
        default:
            step = PROFILES_STEP_SAVE;
            break;
        }
        break;
    case PROFILES_STEP_LEAVE:
        if (sceneTransition.covered) {
            isClosing = TRUE;
            step = PROFILES_STEP_ENTER;
            changeScreenVariables(MENU_SCREEN_RECORDS);
        }
        break;
    }
}
