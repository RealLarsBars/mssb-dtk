#include "menus/mods_menu/auto_share.h"
#include "main/mods/ultimate_team.h"
#include "main/mcard/mcard_scene.h"
#include "main/mods/card_sharing.h"
#include "main/mods/menu_draw.h"
#include "main/mods/mod_save.h"
#include "main/system/scene_task_list.h"
#include "menus/mods_menu/card_club_menu.h"
#include "menus/mods_menu/card_merge_menu.h"
#include "menus/mods_menu/card_problem.h"

#define QUIET_FRAMES 20  // a check that is over sooner doesn't show
#define RESULT_FRAMES 150 // that the result shows
#define NEWS_FRAMES 420   // that it shows what the last game earned

#define PILL_WIDTH 400.0f
#define PILL_HEIGHT 34.0f
#define PILL_BORDER 2.0f
#define PILL_Y 224.0f
#define RESULT_X 242.0f // left of the page's name
#define RESULT_Y 40.0f

typedef enum AUTO_SHARE_STEP {
    AUTO_SHARE_STEP_START, // the menus get loaded anew after a match, and start here again
    AUTO_SHARE_STEP_PROBLEM,
    AUTO_SHARE_STEP_MOVE,  // the save file of an old version (main/mods/old_save.h)
    AUTO_SHARE_STEP_WAIT_MOVE,
    AUTO_SHARE_STEP_READ,
    AUTO_SHARE_STEP_SHARE,
    AUTO_SHARE_STEP_WAIT_SAVE,
    AUTO_SHARE_STEP_DONE,
    AUTO_SHARE_STEP_WAIT_KEEP, // the save of what changed on the pages behind the main menu
} AUTO_SHARE_STEP;

static const MenuTextStyle whiteText = { 0xFFFFFFFF, 0xE8ECF4FF, FALSE, TRUE };

static AUTO_SHARE_STEP step;
static int frames;       // since the start
static int resultFrames; // that are left
static const char* result;
static E(u8, BOOL) isOpened; // the main menu, and nothing has been saved since

static void save(void) {
    modSave_beQuiet();
    startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 0, MCARD_DIALOG_OPTIONS);
    currentDrawingItem->state = 0;
}

static void end(const char* newResult) {
    step = AUTO_SHARE_STEP_DONE;
    result = newResult;
    resultFrames = newResult != NULL ? RESULT_FRAMES : 0;
}

void autoShare_noteOpened(void) {
    isOpened = TRUE;
}

BOOL autoShare_update(void) {
    static const controllerInputStruct noInput;

    frames++;
    switch (step) {
    case AUTO_SHARE_STEP_START:
        if (modSave_isNews()) {
            cardProblem_start();
            step = AUTO_SHARE_STEP_PROBLEM;
            break;
        }
        if (cardProblem_startAgain()) {
            step = AUTO_SHARE_STEP_PROBLEM;
            break;
        }
        if (modSave_isMoveNeeded()) {
            step = AUTO_SHARE_STEP_MOVE;
            break;
        }
        if (!cardSharing_isUsed()) {
            step = AUTO_SHARE_STEP_DONE;
            break;
        }
        frames = 0;
        cardMerge_start();
        step = AUTO_SHARE_STEP_READ;
        break;
    case AUTO_SHARE_STEP_PROBLEM:
        if (!cardProblem_update()) {
            step = AUTO_SHARE_STEP_START;
        }
        break;
    case AUTO_SHARE_STEP_MOVE:
        save();
        step = AUTO_SHARE_STEP_WAIT_MOVE;
        break;
    case AUTO_SHARE_STEP_WAIT_MOVE:
        if (currentDrawingItem->state != 0) {
            end(modSave_isMoveNeeded() ? "Your old save is still there. It moves with the next save."
                                       : "Your save has moved to its new file.");
        }
        break;
    case AUTO_SHARE_STEP_READ:
        cardMerge_watch();
        if (cardMerge_isReading()) {
            break;
        }
        if (cardMerge_openAlone()) {
            step = AUTO_SHARE_STEP_SHARE;
        } else {
            end(NULL);
        }
        break;
    case AUTO_SHARE_STEP_SHARE:
        if (cardMerge_update(&noInput) == CARD_MERGE_SAVE) {
            save();
            step = AUTO_SHARE_STEP_WAIT_SAVE;
        } else if (cardMerge_isOver()) {
            isOpened = FALSE; // it has saved, or there was a message about the card already
            end(cardMerge_isDone() ? "The new games are on both memory cards."
                                   : "Couldn't share the new games. See Profiles.");
        }
        break;
    case AUTO_SHARE_STEP_WAIT_SAVE:
        if (currentDrawingItem->state != 0) {
            cardMerge_noteSaved(currentDrawingItem->state == MCARD_RESULT_OK);
            step = AUTO_SHARE_STEP_SHARE;
        }
        break;
    case AUTO_SHARE_STEP_DONE:
        if (cardProblem_watch()) {
            step = AUTO_SHARE_STEP_PROBLEM;
            break;
        }
        // Once each time, so that a card that can't be written doesn't hold up the menu.
        if (isOpened) {
            isOpened = FALSE;
            if (modSave_isNeeded()) {
                save();
                step = AUTO_SHARE_STEP_WAIT_KEEP;
                break; // what there is to tell comes after it
            }
        }
        if (resultFrames > 0) {
            resultFrames--;
        } else if ((result = cardProblem_takeResult()) != NULL) {
            resultFrames = NEWS_FRAMES;
        } else if (ultimateTeam_takeNews()) {
            result = cardClubMenu_getNews();
            resultFrames = NEWS_FRAMES;
        }
        break;
    case AUTO_SHARE_STEP_WAIT_KEEP:
        if (currentDrawingItem->state != 0) {
            step = AUTO_SHARE_STEP_DONE;
            if (modSave_isCardDeclined()) {
                end("Not saved to the card in Slot A.");
            }
        }
        break;
    }
    return step != AUTO_SHARE_STEP_DONE;
}

static void drawPill(const char* text, f32 centerX, f32 y) {
    f32 x = centerX - 0.5f * PILL_WIDTH;

    menuDraw_pill(x, y, PILL_WIDTH, PILL_HEIGHT, 0xD2E1E1FF);
    menuDraw_pill(x + PILL_BORDER, y, PILL_WIDTH - 2.0f * PILL_BORDER, PILL_HEIGHT - 2.0f * PILL_BORDER, 0x0A2250FF);
    menuDraw_text(text, centerX, y, 11.0f, &whiteText, MENU_TEXT_CENTER, PILL_WIDTH - 30.0f);
}

void autoShare_draw(void) {
    switch (step) {
    case AUTO_SHARE_STEP_READ:
        if (frames > QUIET_FRAMES) {
            drawPill("Looking for new games in Slot B", 320.0f, PILL_Y);
        }
        break;
    case AUTO_SHARE_STEP_SHARE:
        drawPill("Sharing new games. Leave both cards in.", 320.0f, PILL_Y);
        break;
    case AUTO_SHARE_STEP_DONE:
        if (resultFrames > 0) {
            drawPill(result, RESULT_X, RESULT_Y);
        }
        break;
    default:
        break;
    }
}
