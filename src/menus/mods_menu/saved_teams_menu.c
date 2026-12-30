#include "menus/mods_menu/saved_teams_menu.h"
#include "main/frontend/character_select.h"
#include "main/frontend/game_set_up_step.h"
#include "main/frontend/menu_numbers.h"
#include "main/frontend/process_code.h"
#include "main/frontend/process_code_update.h"
#include "main/mcard/mcard_scene.h"
#include "main/mods/character_names.h"
#include "main/mods/duplicates.h"
#include "main/mods/mod_save.h"
#include "main/mods/saved_teams.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/create_team_management_pregame.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"
#include "main/team_management/team_state.h"
#include "main/text/text.h"
#include "main/ui/scene_transition.h"
#include "main/ui/ui_records.h"
#include "menus/captain_select/captain_model_load.h"
#include "menus/captain_select/captain_select.h"
#include "menus/character_select/css_work.h"
#include "menus/character_select/menu_cursors.h"
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/system/menu_screen.h"
#include "static/menu_control.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define PAGE_LAYER 3 // in front of both screens, and behind the memory card's messages
#define HINT_FADE_STEP 32

// Pictures and layout elements of GLYPHS
enum {
    ICON_TEAMS = 30,
    PICTURE_FACES = 153, // + CHAR_ID
};

#define WINDOW_Y 44.0f
#define WINDOW_HEIGHT 300.0f
#define ROWS_Y (WINDOW_Y + MENU_WINDOW_TOP)
#define ROWS_HEIGHT (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM)
#define TITLE_Y (WINDOW_Y + 15.0f)
#define TITLE_SIZE 11.0f
#define TEXT_SIZE 10.5f

#define LIST_X 14.0f
#define LIST_WIDTH 256.0f
#define LIST_ROW (ROWS_HEIGHT / SAVED_TEAM_COUNT)
#define LIST_FACE_X 40.0f
#define LIST_NAME_X 62.0f

#define LINEUP_X 280.0f
#define LINEUP_WIDTH 346.0f
#define LINEUP_ROW (ROWS_HEIGHT / PLAYERS_PER_TEAM)
#define NUMBER_X 30.0f
#define FACE_X 60.0f
#define NAME_X 84.0f
#define NAME_WIDTH 190.0f
#define POSITION_X 306.0f
#define FACE_SIZE 25.0f

#define HINT_SIZE 9.0f
#define HINT_SPACE 6.0f
// Select Team Captain: at the top, left of the game's own words
#define PICK_HINT_RIGHT 444.0f
#define PICK_HINT_Y 24.0f
// Select Batting Order: below the team's name, as the top has no room
#define SAVE_HINT_X 160.0f // the middle
#define SAVE_HINT_TEAM_WIDTH 315.0f
#define SAVE_HINT_Y 72.5f

#define MOST_PICK_FRAMES 300 // the captain's model takes a moment to load

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle numberText = { 0xFFE9A0FF, 0xF2A02CFF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

typedef enum _TEAMS_STEP {
    TEAMS_STEP_CLOSED,
    TEAMS_STEP_LIST,
    TEAMS_STEP_KEYBOARD,
    TEAMS_STEP_SAVE,
    TEAMS_STEP_WAIT_SAVE,
    TEAMS_STEP_PICK,    // chooses the team's captain for the player
    TEAMS_STEP_CLOSING, // for one frame, so that the screen behind doesn't get the same button
} TEAMS_STEP;

typedef struct SavedTeamsMenu {
    TEAMS_STEP step;
    BOOL isSaving; // or else picking
    int port;
    int team;
    int row;
    PageFade fade;
    int pickFrames;
    const char* note; // below the help, in orange
} SavedTeamsMenu;

static SavedTeamsMenu menu;
static BOOL isDrawing; // drawTask is running
static int hintAlpha[TEAMS_PER_GAME];
static ScreenText keptText[TEXT_BLOCK_COUNT];
static TextChannel keptChannels[TEXT_BLOCK_COUNT];

static BOOL isExhibition(void) {
    return g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME;
}

static int getPortCount(void) {
    return g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME ? TEAMS_PER_GAME : 1;
}

// On Select Batting Order, one player sets up both teams.
static int getEditedTeam(void) {
    return g_TeamManagement.onePlayerEditingTeam != 0;
}

static BOOL isPageShown(void) {
    return menu.step == TEAMS_STEP_LIST || menu.step == TEAMS_STEP_KEYBOARD || menu.step == TEAMS_STEP_SAVE ||
           menu.step == TEAMS_STEP_WAIT_SAVE;
}

// ---- Drawing ----

static f32 getHintWidth(const char* words) {
    return menuDraw_textWidth("START", HINT_SIZE, &menuSelectedText) + HINT_SPACE +
           menuDraw_textWidth(words, HINT_SIZE, &menuValueText);
}

static void drawHint(const char* words, f32 x, f32 y) {
    menuDraw_text("START", x, y, HINT_SIZE, &menuSelectedText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(words, x + getHintWidth(words), y, HINT_SIZE, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

// What START does: for both teams at once on Select Team Captain, and in each team's panel on Select Batting Order.
static void drawHints(void) {
    BOOL isLineup = menuControlVariables->currentScreen == MENU_SCREEN_TEAM_MANAGEMENT;
    BOOL isHeaderReady =
        menuNumber.screen == (isLineup ? MENU_HEADER_BATTING_ORDER_SUPERSTARS : MENU_HEADER_CAPTAIN_SELECT) &&
        menuNumber.headerAnimState == MENU_HEADER_ANIM_IDLE && !menuNumber.closing;
    int team;

    for (team = 0; team < (isLineup ? TEAMS_PER_GAME : 1); team++) {
        BOOL isShown = isHeaderReady && (!isLineup || getPortCount() == TEAMS_PER_GAME || team == getEditedTeam());

        hintAlpha[team] += isShown ? HINT_FADE_STEP : -HINT_FADE_STEP;
        hintAlpha[team] = hintAlpha[team] < 0 ? 0 : hintAlpha[team] > 255 ? 255 : hintAlpha[team];
        if (hintAlpha[team] == 0) {
            continue;
        }
        screenDraw_setAlpha(hintAlpha[team]);
        if (isLineup) {
            drawHint("Save Team", SAVE_HINT_X + team * SAVE_HINT_TEAM_WIDTH - 0.5f * getHintWidth("Save Team"), SAVE_HINT_Y);
        } else {
            drawHint("Saved Teams", PICK_HINT_RIGHT - getHintWidth("Saved Teams"), PICK_HINT_Y);
        }
    }
}

void savedTeamsMenu_drawList(const char* title, int row) {
    f32 y = ROWS_Y;
    int i;

    menuDraw_window(LIST_X, WINDOW_Y, LIST_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(title, LIST_X + 22.0f, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < SAVED_TEAM_COUNT; i++, y += LIST_ROW) {
        f32 centerY = y + 0.5f * LIST_ROW;
        BOOL isSelected = i == row;

        if (isSelected) {
            menuDraw_orangePill(LIST_X + MENU_WINDOW_SIDE + 3.0f, centerY, LIST_WIDTH - 2.0f * MENU_WINDOW_SIDE - 6.0f, LIST_ROW - 3.0f);
        }
        if (savedTeams_isSaved(i)) {
            screenDraw_icon(GLYPHS, PICTURE_FACES + savedTeams_getCaptain(i), LIST_X + LIST_FACE_X, centerY, FACE_SIZE, 0, COLOR_WHITE);
            menuDraw_text(savedTeams[i].name, LIST_X + LIST_NAME_X, centerY, TEXT_SIZE, &menuValueText, MENU_TEXT_LEFT, 170.0f);
        } else {
            menuDraw_text("Empty", LIST_X + LIST_NAME_X, centerY, TEXT_SIZE, isSelected ? &menuValueText : &quietText,
                          MENU_TEXT_LEFT, 0.0f);
        }
    }
}

static void drawPlayer(int place, int character, int position, f32 y) {
    char number[2];

    number[0] = '1' + place;
    number[1] = '\0';
    menuDraw_text(number, LINEUP_X + NUMBER_X, y, TEXT_SIZE + 1.0f, &numberText, MENU_TEXT_CENTER, 0.0f);
    screenDraw_icon(GLYPHS, PICTURE_FACES + character, LINEUP_X + FACE_X, y, FACE_SIZE, 0, COLOR_WHITE);
    menuDraw_text(characterNames[character], LINEUP_X + NAME_X, y, TEXT_SIZE, &menuValueText, MENU_TEXT_LEFT, NAME_WIDTH);
    menuDraw_text(positionNames[position], LINEUP_X + POSITION_X, y, TEXT_SIZE, &numberText, MENU_TEXT_CENTER, 0.0f);
}

void savedTeamsMenu_drawWindow(const char* title) {
    menuDraw_window(LINEUP_X, WINDOW_Y, LINEUP_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(title, LINEUP_X + 22.0f, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_LEFT, 0.0f);
}

static void drawStripes(void) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i += 2) {
        screenDraw_rect(LINEUP_X + MENU_WINDOW_SIDE, ROWS_Y + i * LINEUP_ROW, LINEUP_WIDTH - 2.0f * MENU_WINDOW_SIDE, LINEUP_ROW,
                        MENU_WINDOW_STRIPE);
    }
}

void savedTeamsMenu_drawTeam(const SavedTeam* team) {
    int i;

    savedTeamsMenu_drawWindow(team->name);
    drawStripes();
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        drawPlayer(i, team->players[i].character, team->players[i].position, ROWS_Y + (i + 0.5f) * LINEUP_ROW);
    }
}

void savedTeamsMenu_drawNoTeam(void) {
    savedTeamsMenu_drawWindow("");
    drawStripes();
}

static void drawLineup(void) {
    int i;

    savedTeamsMenu_drawWindow("This Team");
    drawStripes();
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        drawPlayer(i, inMemRoster[menu.team][i].stats.CharID, lineUpInfoStruct[menu.team][i].fieldingPosition,
                   ROWS_Y + (i + 0.5f) * LINEUP_ROW);
    }
}

// The team that A would save or pick
static void drawChosenTeam(void) {
    if (menu.isSaving) {
        drawLineup();
    } else if (savedTeams_isSaved(menu.row)) {
        savedTeamsMenu_drawTeam(&savedTeams[menu.row]);
    } else {
        savedTeamsMenu_drawNoTeam();
    }
}

static void drawListHelp(void) {
    char replaces[32 + SAVED_TEAM_NAME_LENGTH];
    const char* help;
    const char* note = "";

    if (menu.isSaving) {
        help = "Saves these nine with their positions, batting order,\nbatting and throwing hands, and superstars.";
        if (savedTeams_isSaved(menu.row)) {
            strcpy(replaces, "This replaces ");
            strcat(replaces, savedTeams[menu.row].name);
            strcat(replaces, ".");
            note = replaces;
        }
    } else if (savedTeams_isSaved(menu.row)) {
        help = "Picks this captain and fills in the whole team.\nYou can still make changes before the game.";
        if (savedTeams_isCaptainAdded(&savedTeams[menu.row])) {
            note = "Captains have to play in these rules. This one replaces the ninth batter.";
        } else if (!mods_areDuplicatesAllowed() && savedTeams_hasRepeats(&savedTeams[menu.row])) {
            note = "Duplicates are off, so a random character replaces each repeated one.";
        } else if (!mods_areDuplicatesAllowed()) {
            note = "If the other team has one of them, a random character takes that spot.";
        }
    } else {
        help = "No team is saved here. To save one,\npress START on the Select Batting Order screen.";
    }
    menuFrame_drawHelpLines(help, menu.note != NULL ? menu.note : note);
}

static void drawPage(void) {
    static const FooterItem listFooter[2][2] = {
        { { FOOTER_A, "Pick Team" }, { FOOTER_B, "Back" } },
        { { FOOTER_A, "Save Here" }, { FOOTER_B, "Back" } },
    };
    static const FooterItem keyboardFooter[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    if (menu.step == TEAMS_STEP_KEYBOARD) {
        menuFrame_drawHeader("Name Your Team", ICON_TEAMS);
        menuKeyboard_draw();
        menuFrame_drawFooter(keyboardFooter, ARRAY_COUNT(keyboardFooter));
        menuFrame_drawHelp("Name", "Your team is saved under this name.\nWithout one, it is called TEAM and its number.", "");
    } else {
        menuFrame_drawHeader(menu.isSaving ? "Save Team" : "Saved Teams", ICON_TEAMS);
        savedTeamsMenu_drawList(menu.isSaving ? "Save As" : "Your Teams", menu.row);
        drawChosenTeam();
        menuFrame_drawFooter(listFooter[menu.isSaving], ARRAY_COUNT(listFooter[0]));
        drawListHelp();
    }
}

static void drawTask(void) {
    u16 screen = menuControlVariables->currentScreen;

    if (screen != MENU_SCREEN_CAPTAIN_SELECT && screen != MENU_SCREEN_TEAM_MANAGEMENT) {
        isDrawing = FALSE;
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(PAGE_LAYER);
    drawHints();
    if (menuFrame_drawPage(&menu.fade, isPageShown(), PAGE_LAYER)) {
        drawPage();
    }
}

// Call it every frame of both screens.
static void keepDrawing(void) {
    if (!isDrawing) {
        isDrawing = TRUE;
        memset(hintAlpha, 0, sizeof(hintAlpha));
        memset(&menu, 0, sizeof(menu));
        menuDraw_init();
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
    }
}

// ---- The page ----

static void openPage(BOOL isSaving, int port, int team) {
    int picked = savedTeams_getPicked(team);
    int i;

    menu.step = TEAMS_STEP_LIST;
    menu.isSaving = isSaving;
    menu.port = port;
    menu.team = team;
    menu.note = NULL;
    menu.row = 0;
    if (picked != SAVED_TEAM_NONE) {
        menu.row = picked;
    } else if (isSaving) {
        for (i = SAVED_TEAM_COUNT - 1; i >= 0; i--) {
            if (!savedTeams_isSaved(i)) {
                menu.row = i;
            }
        }
    }
    playModsMenuSound(MENU_SFX_OPEN);
}

static void refuse(const char* note) {
    menu.note = note;
    playModsMenuSound(MENU_SFX_DENIED);
}

static int findCaptainCursor(int captain) {
    int i;

    for (i = 0; i < NUM_CAPTAINS; i++) {
        if (mapCaptainCursorPositionToCharID[i] == captain) {
            return i;
        }
    }
    return -1;
}

static void moveCaptainCursor(int team, int cursor) {
    static controllerInputStruct noInput;

    if (menuCursors.captain[team] == cursor) {
        return;
    }
    menuCursors.captain[team] = cursor;
    captainSelect_handleCursor(team, &noInput);
    captainSelect_requestModelLoadWhenCursorRests(cursor, -1, team, TRUE);
    updateCharacterSelectProcessCode(team, CHAR_SELECT_PROCESS_CAP_CURSOR_MOVE);
}

static void pickRow(void) {
    int other = menu.team ^ 1;
    BOOL isTwoPlayers = g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_2_PLAYER_GAME;
    int cursor;

    if (!savedTeams_isSaved(menu.row)) {
        refuse(NULL);
        return;
    }
    cursor = findCaptainCursor(savedTeams_getCaptain(menu.row));
    if (cursor < 0) {
        refuse(NULL);
        return;
    }
    if (menuCursors.captain[other] == cursor && !mods_areDuplicatesAllowed()) {
        if (capSelectState.captainLocked[other]) {
            refuse("The other team already has this captain.");
            return;
        }
        if (isTwoPlayers) {
            moveCaptainCursor(other, menuCursors.captain[menu.team]);
        }
    }
    moveCaptainCursor(menu.team, cursor);
    menu.pickFrames = 0;
    menu.step = TEAMS_STEP_PICK;
}

// The same as A on the captain, once the game is ready for it.
static void updatePick(void) {
    captainSelect_requestModelLoadWhenCursorRests(menuCursors.captain[menu.team], menuCursors.captain[menu.team], menu.team, TRUE);
    captainSelect_APress(menu.team);
    if (capSelectState.captainLocked[menu.team]) {
        savedTeams_pick(menu.team, menu.row);
        menu.step = TEAMS_STEP_CLOSING;
    } else if (++menu.pickFrames == MOST_PICK_FRAMES) {
        menu.step = TEAMS_STEP_CLOSING;
    }
}

static void updateList(const controllerInputStruct* input) {
    if (input->newInput & (INPUT_BUTTON_B | INPUT_BUTTON_START)) {
        playModsMenuSound(MENU_SFX_CANCEL);
        menu.step = TEAMS_STEP_CLOSING;
    } else if (input->newInput & INPUT_BUTTON_A) {
        if (menu.isSaving) {
            menuKeyboard_open(MENU_KEYBOARD_NAME, savedTeams[menu.row].name);
            menu.step = TEAMS_STEP_KEYBOARD;
            playModsMenuSound(MENU_SFX_OPEN);
        } else {
            pickRow();
        }
    } else if (input->processedInput & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        menu.row = (menu.row + SAVED_TEAM_COUNT + ((input->processedInput & INPUT_BUTTON_UP) ? -1 : 1)) % SAVED_TEAM_COUNT;
        menu.note = NULL;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateName(void) {
    char unnamed[] = "TEAM 1";
    const char* name = menuKeyboard_getText();

    switch (menuKeyboard_update(menu.port)) {
    case MENU_KEYBOARD_OPEN:
        break;
    case MENU_KEYBOARD_CANCELLED:
        menu.step = TEAMS_STEP_LIST;
        break;
    case MENU_KEYBOARD_DONE:
        unnamed[sizeof(unnamed) - 2] += menu.row;
        savedTeams_keep(menu.row, menu.team, name[0] != '\0' ? name : unnamed);
        if (modSave_isPossible()) {
            menu.step = TEAMS_STEP_SAVE;
        } else {
            menu.step = TEAMS_STEP_LIST;
            menu.note = "No memory card. This team is kept until you turn the console off.";
        }
        playModsMenuSound(MENU_SFX_CONFIRM);
        break;
    }
}

// The memory card's messages free all text, so the help line of the screen behind is put away and brought back.
static void startCardSave(void) {
    memcpy(keptText, screenTextArray.blocks, sizeof(keptText));
    memcpy(keptChannels, screenTextArray.channels, sizeof(keptChannels));
    memset(screenTextArray.channels, 0, sizeof(screenTextArray.channels));
    text_freeAllBlocks();
    startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 0, MCARD_DIALOG_OPTIONS);
    currentDrawingItem->state = 0;
}

static void updateCardSave(void) {
    if (currentDrawingItem->state == 0) {
        return;
    }
    memcpy(screenTextArray.blocks, keptText, sizeof(keptText));
    memcpy(screenTextArray.channels, keptChannels, sizeof(keptChannels));
    switch (currentDrawingItem->state) {
    case MCARD_RESULT_OK:
    case MCARD_RESULT_DECLINED: // the player chose to go on without saving
        menu.step = TEAMS_STEP_CLOSING;
        break;
    default:
        menu.step = TEAMS_STEP_SAVE;
        break;
    }
}

static BOOL updatePage(void) {
    switch (menu.step) {
    case TEAMS_STEP_CLOSED:
        return FALSE;
    case TEAMS_STEP_LIST:
        updateList(&Static_Stats_Tables.controllerInputs[menu.port]);
        break;
    case TEAMS_STEP_KEYBOARD:
        updateName();
        break;
    case TEAMS_STEP_SAVE:
        startCardSave();
        menu.step = TEAMS_STEP_WAIT_SAVE;
        break;
    case TEAMS_STEP_WAIT_SAVE:
        updateCardSave();
        break;
    case TEAMS_STEP_PICK:
        updatePick();
        break;
    case TEAMS_STEP_CLOSING:
        menu.step = TEAMS_STEP_CLOSED;
        return FALSE;
    }
    return TRUE;
}

// ---- The screens behind it ----

static BOOL isStartPressed(int port) {
    return (Static_Stats_Tables.controllerInputs[port].newInput & INPUT_BUTTON_START) != 0;
}

static BOOL canPickCaptain(int team) {
    return capSelectState.initialModelsLoaded && !capSelectState.captainLocked[team] && !cssWork.zMenuOpen[team] &&
           !g_TeamManagement.capSS_isRandomizingCursor[team] && !gameSetUpStep.preventCursorMovement[team] &&
           !gameSetUpStep.currentCharacterSelectProcess[team];
}

BOOL savedTeamsMenu_updateCaptainSelect(void) {
    int port;

    if (!isExhibition()) {
        return FALSE;
    }
    keepDrawing();
    if (updatePage()) {
        return TRUE;
    }
    for (port = 0; port < getPortCount(); port++) {
        int team = gameSetUpStep.portCaptainSlot[port];

        if (isStartPressed(port) && canPickCaptain(team)) {
            openPage(FALSE, port, team);
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL canSave(int team) {
    return g_TeamManagement.teamManagementProcessID == TEAM_MANAGEMENT_PROCESS_ON_SCREEN && !g_TeamManagement.zMenuOpen[team] &&
           !g_TeamManagement.charSelectedToBeSwapped[team] && !gameSetUpStep.preventCursorMovement[team] &&
           !gameSetUpStep.currentCharacterSelectProcess[team];
}

void savedTeamsMenu_lineupScreen(void) {
    int port;

    createTeamManagementScreen_preGame();
    if (!isExhibition()) {
        return;
    }
    keepDrawing();
    savedTeams_isMenuOpen = updatePage();
    for (port = 0; port < getPortCount() && !savedTeams_isMenuOpen; port++) {
        int team = getPortCount() == TEAMS_PER_GAME ? port : getEditedTeam();

        if (isStartPressed(port) && canSave(team)) {
            openPage(TRUE, port, team);
            savedTeams_isMenuOpen = TRUE;
        }
    }
}
