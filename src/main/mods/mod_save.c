#include "main/mods/mod_save.h"
#include "Dolphin/card.h"
#include "Dolphin/os.h"
#include "main/mcard/mcard.h"
#include "main/mcard/mcard_message_box.h"
#include "main/mods/always_on.h"
#include "main/mods/card_binder.h"
#include "main/mods/card_sharing.h"
#include "main/mods/card_stats.h"
#include "main/mods/extra_save.h"
#include "main/mods/mod_settings.h"
#include "main/mods/profiles.h"
#include "main/mods/resume_game.h"
#include "main/mods/save_layout.h"
#include "main/mods/saved_teams.h"
#include "main/mods/stat_edits.h"
#include "main/mods/season.h"
#include "main/mods/tournament.h"
#include "main/sound/sound_setup.h"
#include "main/system/scene_task_list.h"
#include "main/system/main.h"
#include "main/system/system_state.h"
#include "main/mods/ultimate_team.h"
#include "string.h"

#define SLOT_A 0
#define ANY_CARD 0 // in place of a serial number
#define SAVE_MAGIC 'MODS'
#define SAVED_PRESETS (MOD_PRESET_COUNT - MOD_PRESET_SLOT_1)

// The choices are in the order of modsByAge.
typedef struct SavedSetup {
    char name[MODS_PRESET_NAME_LENGTH + 1]; // empty: nothing saved. The first setup has none.
    u8 choices[SAVED_MODS];
} SavedSetup;

typedef struct ModSave {
    u32 magic;
    u16 crc; // of what follows
    u8 rules; // NORMAL_RULES. A save from before they changed gets the new ones once
    u8 modCount;
    SavedSetup setups[1 + SAVED_PRESETS]; // the current one, then the presets
} ModSave;

SAVE_CHECK_ROOM(ModSave, SAVE_SETUP_ROOM);

typedef enum LOAD_STEP {
    LOAD_STEP_START,
    LOAD_STEP_FIND,
    LOAD_STEP_WAIT_FIND,
    LOAD_STEP_WAIT_READ,
    LOAD_STEP_WAIT_EXTRA,
} LOAD_STEP;

extern const char saveFileName[];
extern u64 cardSerials[4];

static LOAD_STEP loadStep;
static void (*loadCallback)(void);
static ModSave onCard;
static ModSave current;

// ---- The part of the save file ----

static u16 getCrc(ModSave* save) {
    return mcardCrc16(&save->rules, sizeof(*save) - (&save->rules - (u8*)save));
}

void modSave_packChoices(u8* choices, const u8* settings) {
    int i;

    for (i = 0; i < MODS_EVER_MADE; i++) {
        choices[i] = modsByAge[i] == MOD_BUILT_IN ? 0 : settings[modsByAge[i]];
    }
}

void modSave_unpackChoices(const u8* choices, int count, u8* settings) {
    int i;

    for (i = 0; i < MODS_EVER_MADE; i++) {
        MOD mod = (MOD)modsByAge[i];
        u8 choice;

        if (mod == MOD_BUILT_IN) {
            continue;
        }
        choice = i < count ? choices[i] : mods_getNormalChoice(mod);
        settings[mod] = choice < mods_getChoiceCount(mod) ? choice : mods_getNormalChoice(mod);
    }
}

static void packAll(ModSave* save) {
    int i;

    memset(save, 0, sizeof(*save));
    save->magic = SAVE_MAGIC;
    save->rules = NORMAL_RULES;
    save->modCount = MODS_EVER_MADE;
    modSave_packChoices(save->setups[0].choices, resumeGame_getOwnSettings());
    for (i = 1; i <= SAVED_PRESETS; i++) {
        MOD_PRESET preset = (MOD_PRESET)(MOD_PRESET_SLOT_1 + i - 1);

        if (mods_isPresetSaved(preset)) {
            strcpy(save->setups[i].name, mods_getPresetName(preset));
            modSave_packChoices(save->setups[i].choices, mods_getPreset(preset));
        }
    }
    save->crc = getCrc(save);
}

static void unpackAll(ModSave* save) {
    u8 settings[MOD_COUNT];
    int i;

    for (i = 1; i <= SAVED_PRESETS; i++) {
        if (save->setups[i].name[0] != '\0') {
            modSave_unpackChoices(save->setups[i].choices, save->modCount, settings);
            mods_storePreset((MOD_PRESET)(MOD_PRESET_SLOT_1 + i - 1), save->setups[i].name, settings);
        }
    }
    modSave_unpackChoices(save->setups[0].choices, save->modCount, settings);
    mods_useNormalChanges(settings, save->rules);
    mods_loadSettings(settings);
}

static BOOL loadSetups(const u8* place) {
    memcpy(&onCard, place, sizeof(onCard));
    if (onCard.magic != SAVE_MAGIC || onCard.crc != getCrc(&onCard)) {
        return FALSE;
    }
    unpackAll(&onCard);
    return TRUE;
}

// If the first Challenge file is empty, a used one of the two that are gone takes its place.
static void keepOldChallengeFile(SaveImage* image) {
    u8* isUsed = image->options.challengeSlotUsed;
    int i;

    for (i = 1; i < SAVE_CHALLENGE_SLOTS_IN_GAME; i++) {
        if (isUsed[i] && !isUsed[0]) {
            memcpy(&image->challenge[0].state, &image->challenge[i].state, sizeof(ChallengeState));
            isUsed[0] = TRUE;
        }
        isUsed[i] = FALSE;
    }
}

// Before applyLoadedSaveData, which takes the Challenge file.
static void loadFrom(SaveImage* image) {
    if (loadSetups(&image->padding[SAVE_SETUP_OFFSET])) {
        profiles_load(image->padding);
        cardBinder_load(image->padding);
        ultimateTeam_load(image->padding);
        cardStats_load(image->padding);
        savedTeams_load(image->padding);
        cardSharing_load(image->padding);
        tournament_load(image->padding);
        season_load(image->padding);
        statEdits_load(image->padding);
        resumeGame_load(image->padding);
    } else { // of the game without mods, or of a version with three Challenge files
        loadSetups(&image->padding[OLD_SAVE_MODS_OFFSET]);
        profiles_loadOldTotals(image->padding);
        keepOldChallengeFile(image);
    }
    packAll(&onCard);
}

void modSave_store(SaveImage* save) {
    packAll(&onCard);
    memcpy(&save->padding[SAVE_SETUP_OFFSET], &onCard, sizeof(onCard));
    profiles_store(save->padding);
    cardBinder_store(save->padding);
    ultimateTeam_store(save->padding);
    cardStats_store(save->padding);
    savedTeams_store(save->padding);
    cardSharing_store(save->padding);
    tournament_store(save->padding);
    season_store(save->padding);
    statEdits_store(save->padding);
    resumeGame_store(save->padding);
}

BOOL modSave_isPossible(void) {
    return !cardCheck.cardDeclined;
}

BOOL modSave_isNeeded(void) {
    packAll(&current);
    if (!modSave_isPossible()) {
        return FALSE;
    }
    return profiles_isSaveNeeded() || savedTeams_isSaveNeeded() || tournament_isSaveNeeded() ||
           season_isSaveNeeded() || statEdits_isSaveNeeded() || memcmp(&current, &onCard, sizeof(current)) != 0;
}

// ---- Reading the card ----

static void finishLoad(BOOL canSave) {
    mcardStopProbe();
    cardCheck.startupCheckDone = TRUE;
    cardCheck.cardDeclined = !canSave;
    mods_unlockEverything();
    // The Reset button and its button combination work from here on. The game switches them on in the logos and the
    // health warning, which don't come up any more. A reset starts the game again, which now goes to the main menu.
    enableReset();
    g_System.resetAllowed = 1;
    removeCurrentDrawingItem();
    loadCallback();
}

static BOOL areBlocksWhole(const SaveImage* save) {
    int i;

    if (save->header.size != sizeof(SaveBlockHeader) + sizeof(SaveOptions)) {
        return FALSE;
    }
    for (i = 0; i < SAVE_CHALLENGE_SLOTS; i++) {
        if (save->challenge[i].header.size != sizeof(SaveChallengeSlot)) {
            return FALSE;
        }
    }
    return TRUE;
}

static void startRead(void) {
    McardRequest request;

    memset(&request, 0, sizeof(request));
    request.fileName = saveFileName;
    request.buffer = &g_SaveImage;
    request.size = sizeof(g_SaveImage);
    request.chan = SLOT_A;
    request.async = TRUE;
    request.callback = checkSaveDataCrc;
    request.callbackArg = SAVE_BLOCK_MASK_ALL;
    request.flags = 1;
    cardSerials[SLOT_A] = mcardState.chan[SLOT_A].serialNo;
    mcardLoad(&request, cardSerials[SLOT_A]);
}

// The tasks of mcard.c set this task's state when they end, and leave their result in mcardState.status.
static void loadTask(void) {
    switch (loadStep) {
    case LOAD_STEP_START:
        mcardStartProbe();
        loadStep = LOAD_STEP_FIND;
        break;
    case LOAD_STEP_FIND:
        if (mcardState.chan[SLOT_A].probeResult != CARD_RESULT_BUSY) {
            mcardCheckFile(SLOT_A, TRUE, saveFileName, ANY_CARD, TRUE);
            loadStep = LOAD_STEP_WAIT_FIND;
        }
        break;
    case LOAD_STEP_WAIT_FIND:
        if (currentDrawingItem->state == 0) {
            break;
        }
        if (mcardState.status == MCARD_STATUS_FILE_EXISTS) {
            startRead();
            loadStep = LOAD_STEP_WAIT_READ;
        } else {
            // With a good card and no file, the first save makes the file.
            finishLoad(mcardState.status == MCARD_STATUS_READY);
        }
        break;
    case LOAD_STEP_WAIT_READ:
        if (currentDrawingItem->state == 0) {
            break;
        }
        if (mcardState.status == MCARD_STATUS_READY && areBlocksWhole(&g_SaveImage)) {
            loadFrom(&g_SaveImage);
            applyLoadedSaveData(SAVE_BLOCK_ALL, SAVE_SLOT_ALL);
            extraSave_startLoad();
            loadStep = LOAD_STEP_WAIT_EXTRA;
        } else {
            finishLoad(FALSE); // a save now would write over a file that may only have been read badly
        }
        break;
    case LOAD_STEP_WAIT_EXTRA:
        if (!extraSave_isBusy()) {
            finishLoad(TRUE);
        }
        break;
    }
}

void modSave_startLoad(void (*whenDone)(void)) {
    mods_init();
    g_System.rumbleOn = TRUE;
    setSoundOutputMode((u8)OSGetSoundMode());
    packAll(&onCard);
    loadCallback = whenDone;
    loadStep = LOAD_STEP_START;
    insertSceneTask(loadTask, 0x8000);
}
