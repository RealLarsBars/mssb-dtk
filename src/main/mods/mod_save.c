#include "main/mods/mod_save.h"
#include "Dolphin/card.h"
#include "Dolphin/os.h"
#include "main/mcard/mcard.h"
#include "main/mcard/mcard_message_box.h"
#include "main/mods/always_on.h"
#include "main/mods/card_sharing.h"
#include "main/mods/mod_settings.h"
#include "main/mods/old_save.h"
#include "main/mods/profile_pack.h"
#include "main/mods/profiles.h"
#include "main/mods/resume_game.h"
#include "main/mods/save_store.h"
#include "main/mods/saved_teams.h"
#include "main/mods/stat_edits.h"
#include "main/mods/season_store.h"
#include "main/mods/tournament.h"
#include "main/sound/sound_setup.h"
#include "main/system/scene_task_list.h"
#include "main/system/main.h"
#include "main/system/system_state.h"
#include "main/system/memory_stack.h"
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
    u16 crc;  // of what follows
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
    LOAD_STEP_WAIT_FIND_OLD,
    LOAD_STEP_WAIT_READ_OLD,
} LOAD_STEP;

extern const char saveFileName[];
extern u64 cardSerials[4];

static LOAD_STEP loadStep;
static void (*loadCallback)(void);
static u8* loadRoom;
static const u8* snapshots[STORE_SNAPSHOTS]; // for the next save
static int snapshotSizes[STORE_SNAPSHOTS] = { STORE_KEEP, STORE_KEEP };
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

static void loadSetups(const u8* place) {
    memcpy(&onCard, place, sizeof(onCard));
    if (onCard.magic == SAVE_MAGIC && onCard.crc == getCrc(&onCard)) {
        unpackAll(&onCard);
    }
}

// The profiles have been read before.
static void loadFrom(u8* padding) {
    loadSetups(&padding[SAVE_SETUP_OFFSET]);
    savedTeams_load(padding);
    cardSharing_load(padding);
    tournament_load(padding);
    statEdits_load(padding);
    resumeGame_load(padding);
    packAll(&onCard);
}

void modSave_store(SaveImage* save) {
    packAll(&onCard);
    memcpy(&save->padding[SAVE_SETUP_OFFSET], &onCard, sizeof(onCard));
    profiles_storePicks(save->padding);
    savedTeams_store(save->padding);
    cardSharing_store(save->padding);
    tournament_store(save->padding);
    statEdits_store(save->padding);
    resumeGame_store(save->padding);
}

int modSave_giveObject(int object, u8** bytes, int size) {
    if (object >= STORE_FIRST_SNAPSHOT) {
        *bytes = (u8*)snapshots[object - STORE_FIRST_SNAPSHOT];
        return snapshotSizes[object - STORE_FIRST_SNAPSHOT];
    }
    if (object == STORE_SEASON) {
        return season_write(*bytes, STORE_BLOCK_BYTES);
    }
    if (!profiles_isMade(object)) {
        return 0;
    }
    size = profilePack_write(object, *bytes, size < PROFILE_PACK_BYTES ? size : PROFILE_PACK_BYTES);
    return size != 0 ? size : STORE_KEEP;
}

static void takeObject(int object, const u8* bytes, int size) {
    if (object == STORE_SEASON) {
        season_read(bytes, size);
    } else if (object < STORE_SEASON) {
        profilePack_read(object, bytes, size);
    }
}

void modSave_addObject(int object, const u8* bytes, int size) {
    snapshots[object - STORE_FIRST_SNAPSHOT] = bytes;
    snapshotSizes[object - STORE_FIRST_SNAPSHOT] = size;
}

void modSave_noteSaved(void) {
    int i;

    for (i = 0; i < STORE_SNAPSHOTS; i++) {
        snapshotSizes[i] = STORE_KEEP;
    }
    profiles_noteSaved();
    season_noteSaved();
}

BOOL modSave_isMoveNeeded(void) {
    return oldSave_isWaiting() && modSave_isPossible();
}

BOOL modSave_isPossible(void) {
    return !cardCheck.cardDeclined;
}

BOOL modSave_isNeeded(void) {
    packAll(&current);
    if (!modSave_isPossible()) {
        return FALSE;
    }
    return profiles_isSaveNeeded() || savedTeams_isSaveNeeded() || tournament_isSaveNeeded() || season_isSaveNeeded() ||
           statEdits_isSaveNeeded() || memcmp(&current, &onCard, sizeof(current)) != 0;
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

static void startRead(const char* fileName, void* image, int size, u32 flags) {
    McardRequest request;

    memset(&request, 0, sizeof(request));
    request.fileName = fileName;
    request.buffer = image;
    request.size = size;
    request.chan = SLOT_A;
    request.async = TRUE;
    request.callback = checkSaveDataCrc;
    request.callbackArg = SAVE_BLOCK_MASK_ALL;
    request.flags = flags | 1;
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
                loadRoom = _OSAllocFromHeap(0x20, PROFILE_PACK_BYTES);
                mcardTakeObjects(loadRoom, PROFILE_PACK_BYTES, takeObject);
                startRead(saveFileName, &g_SaveImage, sizeof(g_SaveImage), 0);
                loadStep = LOAD_STEP_WAIT_READ;
            } else if (mcardState.status == MCARD_STATUS_READY) {
                mcardCheckFile(SLOT_A, TRUE, OLD_SAVE_FILE, ANY_CARD, TRUE);
                loadStep = LOAD_STEP_WAIT_FIND_OLD;
            } else {
                finishLoad(FALSE);
            }
            break;
        case LOAD_STEP_WAIT_READ:
            if (currentDrawingItem->state == 0) {
                break;
            }
            freeMemoryBlock(loadRoom);
            if (mcardState.status == MCARD_STATUS_READY && areBlocksWhole(&g_SaveImage)) {
                profiles_loadPicks(g_SaveImage.padding);
                loadFrom(g_SaveImage.padding);
                applyLoadedSaveData(SAVE_BLOCK_ALL, SAVE_SLOT_ALL);
                profiles_noteSaved();
                season_noteSaved();
                finishLoad(TRUE);
            } else {
                finishLoad(FALSE); // a save now would write over a file that may only have been read badly
            }
            break;
        case LOAD_STEP_WAIT_FIND_OLD:
            if (currentDrawingItem->state == 0) {
                break;
            }
            if (mcardState.status == MCARD_STATUS_FILE_EXISTS) {
                loadRoom = _OSAllocFromHeap(0x20, OLD_SAVE_BYTES);
                startRead(OLD_SAVE_FILE, loadRoom, OLD_SAVE_BYTES, MCARD_REQUEST_RAW);
                loadStep = LOAD_STEP_WAIT_READ_OLD;
            } else {
                // With a good card and no file, the first save makes the file.
                finishLoad(mcardState.status == MCARD_STATUS_READY);
            }
            break;
        case LOAD_STEP_WAIT_READ_OLD: {
            const SaveImage* old = (SaveImage*)loadRoom;
            BOOL isRead;

            if (currentDrawingItem->state == 0) {
                break;
            }
            isRead = mcardState.status == MCARD_STATUS_READY && areBlocksWhole(old);
            if (isRead) {
                memcpy(&g_SaveImage, old, OFFSET_OF(SaveImage, padding));
                oldSave_load((u8*)old->padding);
                loadFrom((u8*)old->padding);
                applyLoadedSaveData(SAVE_BLOCK_ALL, SAVE_SLOT_ALL);
                oldSave_noteRead(cardSerials[SLOT_A]);
            }
            freeMemoryBlock(loadRoom);
            finishLoad(isRead);
            break;
        }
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
