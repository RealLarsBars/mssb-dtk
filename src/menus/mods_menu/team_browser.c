#include "menus/mods_menu/team_browser.h"
#include "main/mcard/mcard_scene.h"
#include "main/mods/menu_frame.h"
#include "main/mods/mod_save.h"
#include "main/mods/saved_teams.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/saved_teams_menu.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"

#define ICON_TEAMS 30 // of UI_TAG_GLYPH_SHEETS

typedef enum _STEP {
    STEP_ENTER,
    STEP_OPEN,
    STEP_LIST,
    STEP_DELETE, // waits for an answer
    STEP_NAME,
    STEP_SAVE,
    STEP_WAIT_SAVE,
    STEP_LEAVE,
} STEP;

static STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static int row;

static void updateList(const controllerInputStruct* input) {
    if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        if (modSave_isNeeded()) {
            step = STEP_SAVE;
        } else {
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            step = STEP_LEAVE;
        }
    } else if (input->newInput & (INPUT_BUTTON_A | INPUT_BUTTON_X)) {
        if (!savedTeams_isSaved(row)) {
            playModsMenuSound(MENU_SFX_DENIED);
        } else {
            if (input->newInput & INPUT_BUTTON_A) {
                menuKeyboard_open(MENU_KEYBOARD_NAME, savedTeams[row].name);
                step = STEP_NAME;
            } else {
                step = STEP_DELETE;
            }
            playModsMenuSound(MENU_SFX_OPEN);
        }
    } else if (input->processedInput & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        row = (row + SAVED_TEAM_COUNT + ((input->processedInput & INPUT_BUTTON_UP) ? -1 : 1)) % SAVED_TEAM_COUNT;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateDelete(const controllerInputStruct* input) {
    if (input->newInput & INPUT_BUTTON_A) {
        savedTeams_erase(row);
        playModsMenuSound(MENU_SFX_CONFIRM);
        step = STEP_LIST;
    } else if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        step = STEP_LIST;
    }
}

static void updateName(void) {
    switch (menuKeyboard_update(0)) {
        case MENU_KEYBOARD_OPEN:
            break;
        case MENU_KEYBOARD_DONE:
            if (menuKeyboard_getText()[0] != '\0') {
                savedTeams_rename(row, menuKeyboard_getText());
            }
            playModsMenuSound(MENU_SFX_CONFIRM);
            /* fall through */
        case MENU_KEYBOARD_CANCELLED:
            step = STEP_LIST;
            break;
    }
}

// ---- Drawing ----

static void drawHelp(void) {
    char text[64];

    if (step == STEP_DELETE) {
        menuFrame_append(menuFrame_append(menuFrame_append(text, "Delete "), savedTeams[row].name), " for good");
        menuFrame_drawHelpLines("Press A to delete this team, or B to keep it.", text);
    } else if (savedTeams_isSaved(row)) {
        menuFrame_drawHelpLines(
            "To play with this team, press START on the\nSelect Team Captain screen before a game.", "");
    } else {
        menuFrame_drawHelpLines("No team is saved here. To save one,\npress START on the Select Batting Order screen.",
                                "");
    }
}

static void drawTask(void) {
    static const FooterItem listFooter[] = {
        { FOOTER_UP_DOWN, "Move" }, { FOOTER_A, "Rename" }, { FOOTER_X, "Delete" }, { FOOTER_B, "Back" }
    };
    static const FooterItem emptyFooter[] = { { FOOTER_UP_DOWN, "Move" }, { FOOTER_B, "Back" } };
    static const FooterItem deleteFooter[] = { { FOOTER_A, "Delete" }, { FOOTER_B, "Keep" } };
    static const FooterItem keyboardFooter[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    if (step == STEP_NAME) {
        menuFrame_drawHeader("Rename This Team", ICON_TEAMS);
        menuKeyboard_draw();
        menuFrame_drawFooter(keyboardFooter, ARRAY_COUNT(keyboardFooter));
        menuFrame_drawHelp("Name", "The team is listed under this name.", "");
        return;
    }
    menuFrame_drawHeader("Saved Teams", ICON_TEAMS);
    savedTeamsMenu_drawList("Your Teams", row);
    if (savedTeams_isSaved(row)) {
        savedTeamsMenu_drawTeam(&savedTeams[row]);
    } else {
        savedTeamsMenu_drawNoTeam();
    }
    if (step == STEP_DELETE) {
        menuFrame_drawFooter(deleteFooter, ARRAY_COUNT(deleteFooter));
    } else if (!savedTeams_isSaved(row)) {
        menuFrame_drawFooter(emptyFooter, ARRAY_COUNT(emptyFooter));
    } else {
        menuFrame_drawFooter(listFooter, ARRAY_COUNT(listFooter));
    }
    drawHelp();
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

void savedTeamsScreen(void) {
    const controllerInputStruct* input = &Static_Stats_Tables.controllerInputs[0];

    if (step >= STEP_LIST && step <= STEP_NAME && sceneTransition.state != SCENE_TRANSITION_NONE) {
        return;
    }
    switch (step) {
        case STEP_ENTER:
            if (sceneTransition.covered) {
                step = STEP_OPEN;
            }
            break;
        case STEP_OPEN:
            isClosing = FALSE;
            row = 0;
            menuDraw_init();
            insertSceneTask(openBackgroundTask, 0x3000);
            insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            step = STEP_LIST;
            break;
        case STEP_LIST:
            updateList(input);
            break;
        case STEP_DELETE:
            updateDelete(input);
            break;
        case STEP_NAME:
            updateName();
            break;
        case STEP_SAVE:
            startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 0, MCARD_DIALOG_OPTIONS);
            currentDrawingItem->state = 0;
            step = STEP_WAIT_SAVE;
            break;
        case STEP_WAIT_SAVE:
            switch (currentDrawingItem->state) {
                case 0:
                    break;
                case MCARD_RESULT_DECLINED: // the player chose to go on without saving
                case MCARD_RESULT_OK:
                    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
                    step = STEP_LEAVE;
                    break;
                default:
                    step = STEP_SAVE;
                    break;
            }
            break;
        case STEP_LEAVE:
            if (sceneTransition.covered) {
                isClosing = TRUE;
                step = STEP_ENTER;
                changeScreenVariables(MENU_SCREEN_MAIN_MENU);
            }
            break;
    }
}
