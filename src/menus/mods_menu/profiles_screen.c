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
#include "string.h"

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
#define ROW_X 64.0f
#define ROW_WIDTH 512.0f
#define NAME_X 74.0f
#define NAME_WIDTH 116.0f

// The list, and the card in Slot B below it
#define LIST_Y 48.0f
#define LIST_HEIGHT 158.0f
#define LIST_FIRST_ROW_Y 92.0f
#define LIST_ROW_PITCH 26.0f
#define LIST_ROW_X (WINDOW_X + MENU_WINDOW_SIDE)
#define LIST_ROW_WIDTH (WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE)
#define LIST_NAME_X 86.0f
#define PLAYERS_X 330.0f
#define PLAYER_PITCH 30.0f
#define RECORD_X 496.0f
#define SHARE_Y 208.0f
#define SHARE_HEIGHT 102.0f
#define SHARE_ROW_Y 251.0f
#define SEASON_ROW_Y (SHARE_ROW_Y + LIST_ROW_PITCH)
#define SHARE_ROW PROFILE_COUNT // in `profile`: the rows below the others
#define SEASON_ROW (SHARE_ROW + 1)
#define SHOWN_ROWS 4
#define MORE_X 564.0f

// The window with what to do with a profile
#define CHOICES_WIDTH 240.0f
#define CHOICES_X (320.0f - 0.5f * CHOICES_WIDTH)
#define CHOICES_CENTER_Y 185.0f
#define CHOICES_PITCH 31.0f

#define RECORDS_FIRST_X 238.0f
#define RECORDS_PITCH 88.0f
#define SHOWN_RECORDS 5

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
    PROFILES_STEP_CHOICES,
    PROFILES_STEP_ERASE, // waits for an answer
    PROFILES_STEP_NAME,
    PROFILES_STEP_PAGES,
    PROFILES_STEP_SHARE,
    PROFILES_STEP_CLOSE,
    PROFILES_STEP_SAVE,
    PROFILES_STEP_WAIT_SAVE,
    PROFILES_STEP_SHARE_SAVE,
    PROFILES_STEP_WAIT_SHARE_SAVE,
    PROFILES_STEP_LEAVE,
} PROFILES_STEP;

typedef enum _PROFILE_CHOICE {
    PROFILE_CHOICE_PLAY,
    PROFILE_CHOICE_STATS,
    PROFILE_CHOICE_RENAME,
    PROFILE_CHOICE_ERASE,
    PROFILE_CHOICE_COUNT,
} PROFILE_CHOICE;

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
static int profile;    // the chosen one, SHARE_ROW or SEASON_ROW
static int firstRow;   // that the list shows
static int firstRecord;
static int choice;     // of the window that is open
static int page;
static int achievement;

static BOOL isPluggedIn(int port) {
    return g_RealPads[port].err != PAD_ERR_NO_CONTROLLER;
}

// ---- The list ----

// The profiles, then a place for a new one, then the card in Slot B and the season. Returns how many rows there are.
static int listRows(s8* rows) {
    int count = 0;
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (profiles_isMade(i)) {
            rows[count++] = i;
        }
    }
    if (profiles_getFree() != PROFILE_NONE) {
        rows[count++] = profiles_getFree();
    }
    rows[count++] = SHARE_ROW;
    rows[count++] = SEASON_ROW;
    return count;
}

static int findRow(const s8* rows) {
    int row = 0;

    while (rows[row] != profile && rows[row] != SEASON_ROW) {
        row++;
    }
    return row;
}

static void moveInList(int direction) {
    s8 rows[PROFILE_COUNT + 3];
    int count = listRows(rows);

    profile = rows[(findRow(rows) + count + direction) % count];
}

static void leaveScreen(void) {
    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
    step = PROFILES_STEP_LEAVE;
}

// A makes the controller that presses it play as the profile, or as a guest if it does already.
static BOOL pickForControllers(void) {
    BOOL isPressed = FALSE;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (isPluggedIn(port) && (g_RealPads[port].trg & INPUT_BUTTON_A)) {
            profiles_pick(port, profiles_getPicked(port) == profile ? PROFILE_NONE : profile);
            isPressed = TRUE;
        }
    }
    return isPressed;
}

static void openPage(int newPage) {
    page = newPage;
    achievement = 0;
    firstRecord = 0;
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
    if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        step = PROFILES_STEP_CLOSE;
    } else if (input->newInput & INPUT_BUTTON_A) {
        if (profile >= SHARE_ROW) {
            if (profile == SHARE_ROW ? cardMerge_open() : cardMerge_openSeason()) {
                step = PROFILES_STEP_SHARE;
                playModsMenuSound(MENU_SFX_OPEN);
            } else {
                playModsMenuSound(MENU_SFX_DENIED);
            }
        } else if (profiles_isMade(profile)) {
            choice = PROFILE_CHOICE_PLAY;
            step = PROFILES_STEP_CHOICES;
            playModsMenuSound(MENU_SFX_OPEN);
        } else {
            openName();
        }
    } else if (input->processedInput & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        moveInList((input->processedInput & INPUT_BUTTON_UP) ? -1 : 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

// TRUE: the choice changed, or the window closed.
static BOOL updateWindow(const controllerInputStruct* input, int count) {
    if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        step = PROFILES_STEP_LIST;
        return TRUE;
    }
    if (input->processedInput & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        choice = (choice + ((input->processedInput & INPUT_BUTTON_UP) ? count - 1 : 1)) % count;
        playModsMenuSound(MENU_SFX_CURSOR);
        return TRUE;
    }
    return FALSE;
}

static void updateChoices(const controllerInputStruct* input) {
    if (updateWindow(input, PROFILE_CHOICE_COUNT)) {
        return;
    }
    if (choice == PROFILE_CHOICE_PLAY) {
        // The others press A on their own controllers.
        if (pickForControllers()) {
            playModsMenuSound(MENU_SFX_CONFIRM);
            step = PROFILES_STEP_LIST;
        }
        return;
    }
    if (!(input->newInput & INPUT_BUTTON_A)) {
        return;
    }
    switch (choice) {
        case PROFILE_CHOICE_STATS:
            openPage(PROFILE_PAGE_RECORDS);
            step = PROFILES_STEP_PAGES;
            playModsMenuSound(MENU_SFX_OPEN);
            break;
        case PROFILE_CHOICE_RENAME:
            openName();
            break;
        case PROFILE_CHOICE_ERASE:
            choice = 0;
            step = PROFILES_STEP_ERASE;
            playModsMenuSound(MENU_SFX_OPEN);
            break;
    }
}

static void updateErase(const controllerInputStruct* input) {
    if (!updateWindow(input, 2) && (input->newInput & INPUT_BUTTON_A)) {
        if (choice != 0) {
            profiles_erase(profile);
            cardMerge_noteChange();
            profile = profiles_getFree();
        }
        playModsMenuSound(MENU_SFX_CONFIRM);
        step = PROFILES_STEP_LIST;
    }
}

static void updateName(void) {
    switch (menuKeyboard_update(0)) {
        case MENU_KEYBOARD_OPEN:
            break;
        case MENU_KEYBOARD_DONE:
            profiles_rename(profile, menuKeyboard_getText());
            cardMerge_noteChange();
            playModsMenuSound(MENU_SFX_CONFIRM);
            /* fall through */
        case MENU_KEYBOARD_CANCELLED:
            step = PROFILES_STEP_LIST;
            break;
    }
}

// ---- The pages ----

// The other profiles, and the guests
static int countRecords(void) {
    int count = 0;
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        count += profiles_isMade(i);
    }
    return count;
}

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
    } else if (page == PROFILE_PAGE_RECORDS) {
        int more = countRecords() - SHOWN_RECORDS;

        if ((input->processedInput & INPUT_BUTTON_UP) && firstRecord > 0) {
            firstRecord--;
            playModsMenuSound(MENU_SFX_CURSOR);
        } else if ((input->processedInput & INPUT_BUTTON_DOWN) && firstRecord < more) {
            firstRecord++;
            playModsMenuSound(MENU_SFX_CURSOR);
        }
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
    int count = 0;
    int shown = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        count += isPluggedIn(port) && profiles_getPicked(port) == row;
    }
    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (isPluggedIn(port) && profiles_getPicked(port) == row) {
            screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, PLAYERS_X + PLAYER_PITCH * (shown - 0.5f * (count - 1)), y,
                            24.0f, 0, COLOR_WHITE);
            shown++;
        }
    }
}

static void drawSelection(f32 y) {
    screenDraw_rect(LIST_ROW_X, y - 0.5f * LIST_ROW_PITCH, LIST_ROW_WIDTH, LIST_ROW_PITCH, 0xFFFFFF6B);
}

static void drawList(void) {
    s8 rows[PROFILE_COUNT + 3];
    char text[TEXT_LENGTH];
    int count;
    int row;

    menuDraw_window(WINDOW_X, LIST_Y, WINDOW_WIDTH, LIST_HEIGHT);
    menuDraw_text("CARD IN SLOT A", WINDOW_X + 22.0f, LIST_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("PLAYED BY", PLAYERS_X, LIST_Y + 15.0f, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("WON-LOST", RECORD_X, LIST_Y + 15.0f, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    count = listRows(rows) - 2;
    if (profile < SHARE_ROW) {
        firstRow = menuFrame_scroll(firstRow, findRow(rows), SHOWN_ROWS);
    }
    if (firstRow + SHOWN_ROWS > count) {
        firstRow = count > SHOWN_ROWS ? count - SHOWN_ROWS : 0;
    }
    for (row = firstRow; row < count && row < firstRow + SHOWN_ROWS; row++) {
        int i = rows[row];
        BOOL isMade = profiles_isMade(i);
        f32 y = LIST_FIRST_ROW_Y + LIST_ROW_PITCH * (row - firstRow);

        if (i == profile) {
            drawSelection(y);
        }
        menuDraw_text(profiles_getName(i), LIST_NAME_X, y, 12.0f,
                      i == profile ? &menuSelectedText
                      : isMade     ? &menuValueText
                                   : &quietText,
                      MENU_TEXT_LEFT, 0.0f);
        if (isMade) {
            drawPlayers(i, y);
            writeWinsAndLosses(text, profiles[i].wins, profiles[i].losses);
            menuDraw_text(text, RECORD_X, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        }
    }
    menuFrame_drawMore(MORE_X, LIST_FIRST_ROW_Y - 4.0f, LIST_FIRST_ROW_Y + LIST_ROW_PITCH * (SHOWN_ROWS - 1) + 4.0f, firstRow > 0,
                       firstRow + SHOWN_ROWS < count);

    menuDraw_window(WINDOW_X, SHARE_Y, WINDOW_WIDTH, SHARE_HEIGHT);
    menuDraw_text("SHARE WITH SLOT B", WINDOW_X + 22.0f, SHARE_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    if (profile == SHARE_ROW) {
        drawSelection(SHARE_ROW_Y);
    }
    cardMerge_drawStatus(LIST_NAME_X, 552.0f, SHARE_ROW_Y, profile == SHARE_ROW);
    if (profile == SEASON_ROW) {
        drawSelection(SEASON_ROW_Y);
    }
    cardMerge_drawSeason(LIST_NAME_X, 552.0f, SEASON_ROW_Y, profile == SEASON_ROW);
}

static void drawListHelp(void) {
    char text[TEXT_LENGTH];

    if (profile == SHARE_ROW) {
        cardMerge_drawStatusHelp();
    } else if (profile == SEASON_ROW) {
        cardMerge_drawSeasonHelp();
    } else if (!profiles_isMade(profile)) {
        menuFrame_drawHelp("New Profile",
                           "Press A to name it. Your stats, wins and achievements\nare kept in your profile.", "");
    } else {
        menuFrame_append(menuFrame_append(menuFrame_append(text, "Press A to play as "), profiles_getName(profile)),
                         ", see the stats,\nrename or erase.");
        menuFrame_drawHelp(profiles_getName(profile), text, "");
    }
}

static void drawWindow(const char* title, const char* const* names, int count) {
    f32 height = MENU_WINDOW_TOP + MENU_WINDOW_BOTTOM + CHOICES_PITCH * count + 4.0f;
    f32 top = CHOICES_CENTER_Y - 0.5f * height;
    int i;

    screenDraw_rect(0.0f, 38.0f, 640.0f, 376.0f, 0x000A1E90);
    menuDraw_window(CHOICES_X, top, CHOICES_WIDTH, height);
    menuDraw_text(title, CHOICES_X + 22.0f, top + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < count; i++) {
        f32 y = top + MENU_WINDOW_TOP + 2.0f + CHOICES_PITCH * (i + 0.5f);

        if (i == choice) {
            menuDraw_orangePill(CHOICES_X + 22.0f, y, CHOICES_WIDTH - 44.0f, 25.0f);
        }
        menuDraw_text(names[i], 320.0f, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, CHOICES_WIDTH - 60.0f);
    }
}

static void drawChoices(void) {
    const char* names[] = { "", "Stats and Records", "Rename", "Erase" };
    const char* name = profiles_getName(profile);
    BOOL isMine = profiles_getPicked(0) == profile;
    char text[TEXT_LENGTH];
    char play[32];

    menuFrame_append(menuFrame_append(play, "Play as "), isMine ? "a Guest" : name);
    names[PROFILE_CHOICE_PLAY] = play;
    drawWindow(name, names, PROFILE_CHOICE_COUNT);
    switch (choice) {
        case PROFILE_CHOICE_PLAY:
            if (isMine) {
                menuFrame_append(text, "Your games won't count for any profile.");
            } else {
                menuFrame_append(menuFrame_append(menuFrame_append(text, "Your games count for "), name),
                                 " until you choose someone else.");
            }
            menuFrame_append(text + strlen(text), "\nTo pick for controller 2, 3 or 4, press A on that one.");
            menuFrame_drawHelp(play, text, "");
            break;
        case PROFILE_CHOICE_STATS:
            menuFrame_drawHelp("Stats and Records",
                               "Head to head records, achievements\nand lifetime stats of every character.", "");
            break;
        case PROFILE_CHOICE_RENAME:
            menuFrame_drawHelp("Rename", "Only the name changes. All stats stay.", "");
            break;
        case PROFILE_CHOICE_ERASE:
            menuFrame_drawHelp("Erase", "Deletes this profile from the card in Slot A.\nYou get asked first.", "");
            break;
    }
}

static void drawErase(void) {
    static const char* const names[] = { "Keep", "Erase" };
    char text[TEXT_LENGTH];

    menuFrame_append(menuFrame_append(text, "Erase "), profiles_getName(profile));
    drawWindow(text, names, ARRAY_COUNT(names));
    if (choice == 0) {
        menuFrame_drawHelp("Keep", "Nothing gets deleted.", "");
    } else {
        menuFrame_drawHelp(
            "Erase",
            "Deletes the name, stats, records, achievements and\nUltimate Team cards of this profile for good.", "");
    }
}

static void drawRecords(void) {
    static const char* const titles[] = { "WINS", "LOSSES", "RUNS", "ALLOWED" };
    int row = 0;
    int i;
    int j;

    for (i = 0; i < ARRAY_COUNT(titles); i++) {
        menuDraw_text(titles[i], RECORDS_FIRST_X + RECORDS_PITCH * i, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER,
                      0.0f);
    }
    for (i = 0; i <= PROFILE_COUNT; i++) {
        // The other profiles first, then the place that isn't theirs
        int opponent = i == PROFILE_COUNT ? profile : i;
        const ProfileRecord* record = &profiles[profile].records[opponent];
        f32 y = FIRST_ROW_Y + ROW_PITCH * (row - firstRecord);
        u16 numbers[ARRAY_COUNT(titles)];

        if (i == profile || !profiles_isMade(opponent)) {
            continue;
        }
        if (row < firstRecord || row >= firstRecord + SHOWN_RECORDS) {
            row++;
            continue;
        }
        drawRowLine(row - firstRecord, FIRST_ROW_Y, ROW_PITCH);
        menuDraw_text(i == PROFILE_COUNT ? "Guests" : profiles_getName(i), NAME_X, y, 12.0f, &menuValueText,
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
    menuFrame_drawMore(MORE_X, FIRST_ROW_Y - 14.0f, FIRST_ROW_Y + ROW_PITCH * (SHOWN_RECORDS - 1) + 14.0f, firstRecord > 0,
                       firstRecord + SHOWN_RECORDS < row);
    menuFrame_drawHelp(
        "Head to Head",
        "All finished games against each of the other profiles.\nGames against the computer don't count.", "");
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
    menuFrame_drawHeader(title,
                         page < PROFILE_PAGE_STATS ? ICON_TEAMS : lifetimeStats_getIcon(page - PROFILE_PAGE_STATS));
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
    static const FooterItem listFooter[] = { { FOOTER_A, "Choose" }, { FOOTER_B, "Back" } };

    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    if (step == PROFILES_STEP_SHARE || step == PROFILES_STEP_SHARE_SAVE || step == PROFILES_STEP_WAIT_SHARE_SAVE) {
        cardMerge_draw();
    } else if (step == PROFILES_STEP_PAGES) {
        drawPages();
    } else if (step == PROFILES_STEP_NAME) {
        drawKeyboard();
    } else {
        menuFrame_drawHeader("Profiles", ICON_TEAMS);
        drawList();
        if (step == PROFILES_STEP_CHOICES) {
            drawChoices();
        } else if (step == PROFILES_STEP_ERASE) {
            drawErase();
        } else {
            drawListHelp();
        }
        menuFrame_drawFooter(listFooter, ARRAY_COUNT(listFooter));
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

    if (step >= PROFILES_STEP_LIST && step <= PROFILES_STEP_SHARE && sceneTransition.state != SCENE_TRANSITION_NONE) {
        return;
    }
    if (step >= PROFILES_STEP_LIST && step <= PROFILES_STEP_PAGES) {
        cardMerge_watch();
    }
    switch (step) {
        case PROFILES_STEP_ENTER:
            if (sceneTransition.covered) {
                step = PROFILES_STEP_OPEN;
            }
            break;
        case PROFILES_STEP_OPEN:
            isClosing = FALSE;
            profile = profiles_getPicked(0);
            if (profile == PROFILE_NONE || !profiles_isMade(profile)) {
                profile = profiles_isMade(0) ? 0 : profiles_getFree();
            }
            cardMerge_start();
            menuDraw_init();
            insertSceneTask(openBackgroundTask, 0x3000);
            insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            step = PROFILES_STEP_LIST;
            break;
        case PROFILES_STEP_LIST:
            updateList(input);
            break;
        case PROFILES_STEP_CHOICES:
            updateChoices(input);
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
        case PROFILES_STEP_SHARE:
            switch (cardMerge_update(input)) {
                case CARD_MERGE_SAVE:
                    step = PROFILES_STEP_SHARE_SAVE;
                    break;
                case CARD_MERGE_CLOSED:
                    step = PROFILES_STEP_LIST;
                    break;
            }
            break;
        case PROFILES_STEP_SHARE_SAVE:
            startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 0, MCARD_DIALOG_OPTIONS);
            currentDrawingItem->state = 0;
            step = PROFILES_STEP_WAIT_SHARE_SAVE;
            break;
        case PROFILES_STEP_WAIT_SHARE_SAVE:
            if (currentDrawingItem->state != 0) {
                cardMerge_noteSaved(currentDrawingItem->state == MCARD_RESULT_OK);
                step = PROFILES_STEP_SHARE;
            }
            break;
        case PROFILES_STEP_CLOSE:
            if (cardMerge_finish()) {
                if (modSave_isNeeded()) {
                    step = PROFILES_STEP_SAVE;
                } else {
                    leaveScreen();
                }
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
