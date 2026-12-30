#include "menus/mods_menu/card_problem.h"
#include "Dolphin/card.h"
#include "main/mcard/mcard.h"
#include "main/mcard/mcard_scene.h"
#include "main/mods/card_notice.h"
#include "main/mods/mod_save.h"
#include "main/system/scene_task_list.h"
#include "menus/mods_menu/card_merge_menu.h"

#define SLOT_A 0
#define SLOT_B 1

typedef enum PROBLEM_STEP {
    PROBLEM_STEP_DONE,
    PROBLEM_STEP_LOOK,
    PROBLEM_STEP_ASK,
    PROBLEM_STEP_CONFIRM,
    PROBLEM_STEP_LOAD,
    PROBLEM_STEP_PROBE,
    PROBLEM_STEP_FORMAT,
    PROBLEM_STEP_SAVE,
} PROBLEM_STEP;

#define LEAVE \
    { CARD_NOTICE_LEAVE, "Play Without Saving" }

static const CardNotice wrongCardNotice = {
    "Can't Use This Card",
    "What is in Slot A isn't a memory card that\nthis game can use. Nothing gets saved.",
    { { CARD_NOTICE_TRY_AGAIN, "Try Again" }, LEAVE },
};
static const CardNotice unformattedNotice = {
    "Memory Card Not Formatted",
    "The card in Slot A isn't formatted, or its list of files\nis damaged. The game can't save to it as it is.",
    { { CARD_NOTICE_TRY_AGAIN, "Try Again" }, { CARD_NOTICE_FORMAT, "Format the Card" }, LEAVE },
};
static const CardNotice unreadableNotice = {
    "Couldn't Read Your Save",
    "The card in Slot A had an error. Your save is still on it.\nTake the card out, put it back in and try again.",
    { { CARD_NOTICE_TRY_AGAIN, "Try Again" }, LEAVE },
};
static const CardNotice damagedNotice = {
    "Your Save Is Damaged",
    "The save on the card in Slot A can't be read.\nThe game leaves it alone unless you start a new one.",
    { { CARD_NOTICE_TRY_AGAIN, "Try Again" }, { CARD_NOTICE_SAVE_HERE, "Start a New Save" }, LEAVE },
};
static const CardNotice formatNotice = {
    "Format the Card",
    "This erases everything on the card in Slot A,\nalso the saves of other games.",
    { { CARD_NOTICE_LEAVE, "Go Back" }, { CARD_NOTICE_YES, "Erase and Format" } },
};
static const CardNotice newSaveNotice = {
    "Start a New Save",
    "This replaces the damaged save for good.\nAll profiles, stats and cards start from zero.",
    { { CARD_NOTICE_LEAVE, "Go Back" }, { CARD_NOTICE_YES, "Start a New Save" } },
};

static PROBLEM_STEP step;
static const char* result;
static CARD_NOTICE_ANSWER chosen;
static E(u8, BOOL) isLoaded;

static const CardNotice* getNotice(void) {
    switch (modSave_getProblem()) {
        case SAVE_PROBLEM_WRONG_CARD:
            return &wrongCardNotice;
        case SAVE_PROBLEM_UNFORMATTED:
            return &unformattedNotice;
        case SAVE_PROBLEM_DAMAGED:
            return &damagedNotice;
        default:
            return &unreadableNotice;
    }
}

static void end(const char* newResult) {
    step = PROBLEM_STEP_DONE;
    if (newResult != NULL) {
        result = newResult;
    }
}

static void look(void) {
    s32 sectorSize;

    modSave_isNews();
    if (modSave_getProblem() == SAVE_PROBLEM_NONE) {
        end(modSave_countDamaged() != 0 ? "Part of your save is damaged and didn't load. The rest is fine." : NULL);
    } else if (modSave_getProblem() == SAVE_PROBLEM_NO_CARD) {
        end(CARDProbeEx(SLOT_B, NULL, &sectorSize) != CARD_RESULT_NOCARD
                ? "Nothing gets saved. Put your card in Slot A and press Reset."
                : "No memory card in Slot A, so nothing gets saved.");
    } else {
        cardNotice_open(getNotice());
        step = PROBLEM_STEP_ASK;
    }
}

static void noteLoaded(void) {
    isLoaded = TRUE;
}

static void save(void) {
    modSave_startNew();
    startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 0, MCARD_DIALOG_OPTIONS);
    currentDrawingItem->state = 0;
    step = PROBLEM_STEP_SAVE;
}

static void load(void) {
    isLoaded = FALSE;
    modSave_retryLoad(cardMerge_getRoom(), noteLoaded);
    step = PROBLEM_STEP_LOAD;
}

static void answer(void) {
    chosen = cardNotice_getAnswer();
    switch (chosen) {
        case CARD_NOTICE_TRY_AGAIN:
            load();
            break;
        case CARD_NOTICE_SAVE_HERE:
            cardNotice_open(&newSaveNotice);
            step = PROBLEM_STEP_CONFIRM;
            break;
        case CARD_NOTICE_FORMAT:
            cardNotice_open(&formatNotice);
            step = PROBLEM_STEP_CONFIRM;
            break;
        case CARD_NOTICE_LEAVE:
            end("Nothing gets saved this time.");
            break;
        default:
            break;
    }
}

static void confirm(void) {
    switch (cardNotice_getAnswer()) {
        case CARD_NOTICE_YES:
            if (chosen == CARD_NOTICE_SAVE_HERE) {
                save();
            } else {
                mcardStartProbe();
                step = PROBLEM_STEP_PROBE;
            }
            break;
        case CARD_NOTICE_LEAVE:
            cardNotice_open(getNotice());
            step = PROBLEM_STEP_ASK;
            break;
        default:
            break;
    }
}

void cardProblem_start(void) {
    step = PROBLEM_STEP_LOOK;
}

BOOL cardProblem_update(void) {
    switch (step) {
        case PROBLEM_STEP_DONE:
            break;
        case PROBLEM_STEP_LOOK:
            look();
            break;
        case PROBLEM_STEP_ASK:
            answer();
            break;
        case PROBLEM_STEP_CONFIRM:
            confirm();
            break;
        case PROBLEM_STEP_LOAD:
            if (isLoaded) {
                step = PROBLEM_STEP_LOOK;
                if (modSave_getProblem() == SAVE_PROBLEM_NONE && modSave_countDamaged() == 0) {
                    end("Your save is loaded.");
                }
            }
            break;
        case PROBLEM_STEP_PROBE:
            if (mcardState.chan[SLOT_A].probeResult != CARD_RESULT_BUSY) {
                mcardFormat(SLOT_A, TRUE, 0);
                step = PROBLEM_STEP_FORMAT;
            }
            break;
        case PROBLEM_STEP_FORMAT:
            if (currentDrawingItem->state != 0) {
                mcardStopProbe();
                // The load finds an empty card now, or says again what is wrong with it.
                load();
            }
            break;
        case PROBLEM_STEP_SAVE:
            if (currentDrawingItem->state != 0) {
                end(NULL);
            }
            break;
    }
    return step != PROBLEM_STEP_DONE;
}

const char* cardProblem_takeResult(void) {
    const char* taken = result;

    result = NULL;
    return taken;
}
