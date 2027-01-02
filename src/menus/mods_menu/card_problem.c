#include "menus/mods_menu/card_problem.h"
#include "Dolphin/card.h"
#include "main/mcard/mcard.h"
#include "main/mcard/mcard_scene.h"
#include "main/mods/card_notice.h"
#include "main/mods/mod_save.h"
#include "main/mods/online.h"
#include "main/system/scene_task_list.h"
#include "menus/mods_menu/card_merge_menu.h"

#define SLOT_A 0
#define SLOT_B 1
#define WATCH_FRAMES 30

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
    { { CARD_NOTICE_TRY_AGAIN, "Try Again" }, { CARD_NOTICE_SAVE_HERE, "Start a New Save" }, LEAVE },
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
    "This replaces the save on the card in Slot A for good.\nIts profiles, stats and cards can't come back.",
    { { CARD_NOTICE_LEAVE, "Go Back" }, { CARD_NOTICE_YES, "Start a New Save" } },
};

static const CardNotice foundNotice = {
    "Memory Card Found",
    "There is a card in Slot A now. You can load its save,\nor save what you have done since the start on it.",
    { { CARD_NOTICE_TRY_AGAIN, "Load This Card" },
      { CARD_NOTICE_SAVE_HERE, "Save on This Card" },
      { CARD_NOTICE_LEAVE, "Not Now" } },
};

static PROBLEM_STEP step;
static const CardNotice* asked;
static E(u8, BOOL) wasAsked; // since the menus were loaded, so since the last match
static E(u8, BOOL) isLeftIn; // the card that was found, after "Not Now"
static int watchFrames;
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

static void ask(const CardNotice* notice) {
    asked = notice;
    cardNotice_open(notice);
    step = PROBLEM_STEP_ASK;
}

static void look(void) {
    s32 sectorSize;

    modSave_isNews();
    if (modSave_getProblem() == SAVE_PROBLEM_NONE) {
        end(modSave_countDamaged() != 0 ? "Part of your save is damaged and didn't load. The rest is fine." : NULL);
    } else if (modSave_getProblem() == SAVE_PROBLEM_NO_CARD) {
        end(CARDProbeEx(SLOT_A, NULL, &sectorSize) != CARD_RESULT_NOCARD ? NULL // cardProblem_watch asks
            : CARDProbeEx(SLOT_B, NULL, &sectorSize) != CARD_RESULT_NOCARD
                ? "Nothing gets saved. Put your card in Slot A."
                : "No memory card in Slot A, so nothing gets saved.");
    } else {
        ask(getNotice());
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
            if (asked == &foundNotice) {
                save(); // it asks by itself if there is another save on it
                break;
            }
            cardNotice_open(&newSaveNotice);
            step = PROBLEM_STEP_CONFIRM;
            break;
        case CARD_NOTICE_FORMAT:
            cardNotice_open(&formatNotice);
            step = PROBLEM_STEP_CONFIRM;
            break;
        case CARD_NOTICE_LEAVE:
            isLeftIn = asked == &foundNotice;
            end("Nothing gets saved for now. You get asked again later.");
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
            ask(asked);
            break;
        default:
            break;
    }
}

BOOL cardProblem_startAgain(void) {
#if ONLINE_TEST
    if (online_isTogether()) {
        return FALSE;
    }
#endif
    if (wasAsked || modSave_getProblem() == SAVE_PROBLEM_NONE) {
        return FALSE;
    }
    cardProblem_start();
    return TRUE;
}

BOOL cardProblem_watch(void) {
    s32 sectorSize;
    s32 probe;

#if ONLINE_TEST
    if (online_isTogether()) {
        return FALSE;
    }
#endif
    if (modSave_getProblem() != SAVE_PROBLEM_NO_CARD || --watchFrames > 0) {
        return FALSE;
    }
    watchFrames = WATCH_FRAMES;
    probe = CARDProbeEx(SLOT_A, NULL, &sectorSize);
    if (probe == CARD_RESULT_NOCARD) {
        isLeftIn = FALSE;
    }
    if (probe != CARD_RESULT_READY || isLeftIn) {
        return FALSE;
    }
    ask(&foundNotice);
    return TRUE;
}

void cardProblem_start(void) {
    wasAsked = TRUE;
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
