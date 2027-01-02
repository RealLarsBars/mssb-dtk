#include "main/mods/mod_save.h"
#include "Dolphin/card.h"
#include "Dolphin/os.h"
#include "main/mcard/mcard.h"
#include "main/mcard/mcard_message_box.h"
#include "main/mods/always_on.h"
#include "main/mods/card_sharing.h"
#include "main/mods/mod_settings.h"
#include "main/mods/old_save.h"
#include "main/mods/online.h"
#include "main/mods/profile_pack.h"
#include "main/mods/profiles.h"
#include "main/mods/recent_games.h"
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
#define LOAD_TRIES 3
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
static u8* givenRoom; // for the next load, or NULL
static int loadTries;
static SAVE_PROBLEM problem;
static E(u8, BOOL) isNews;
static E(u8, BOOL) isQuiet;
static u32 damagedObjects; // a bit for each. The next saves leave them on the card, until there is a new one
static u64 damagedSerial;  // of the card that they are on
static u64 ownSerial;      // of the card of this session
static u64 allowedSerial;  // of a card that the player wants to have this session's save
static u64 declinedSerial; // of one that the player doesn't want to save to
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
    recentGames_load(padding);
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
    recentGames_store(save->padding);
    statEdits_store(save->padding);
    resumeGame_store(save->padding);
}

static BOOL isDamaged(int object) {
    return (damagedObjects >> object & 1) != 0;
}

// FALSE on a card that gets this session's save in place of its own: nothing of the old one stays.
static BOOL isKept(int object) {
    return isDamaged(object) && cardSerials[SLOT_A] == damagedSerial;
}

int modSave_giveObject(int object, u8** bytes, int size) {
    if (object >= STORE_FIRST_SNAPSHOT) {
        *bytes = (u8*)snapshots[object - STORE_FIRST_SNAPSHOT];
        return snapshotSizes[object - STORE_FIRST_SNAPSHOT];
    }
    if (object == STORE_SEASON) {
        size = season_write(*bytes, STORE_BLOCK_BYTES);
        return size == 0 && isKept(object) ? STORE_KEEP : size;
    }
    if (!profiles_isMade(object)) {
        return isKept(object) ? STORE_KEEP : 0;
    }
    size = profilePack_write(object, *bytes, size < PROFILE_PACK_BYTES ? size : PROFILE_PACK_BYTES);
    return size != 0 ? size : STORE_KEEP;
}

static void takeObject(int object, const u8* bytes, int size) {
    BOOL isRead = TRUE;

    if (object == STORE_SEASON) {
        season_read(bytes, size);
        isRead = size != 0;
    } else if (object < STORE_SEASON) {
        isRead = profilePack_read(object, bytes, size);
    }
    if (!isRead) {
        damagedObjects |= 1 << object;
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
    ownSerial = cardSerials[SLOT_A];
    declinedSerial = 0;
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

// ---- Which card ----

// A good file is known by its main part, and any other card by its serial number.
SAVE_OWNER modSave_findOwner(BOOL hasFile) {
    u64 serial = cardSerials[SLOT_A];

    if (hasFile && saveStore_getLastRead()->number != 0) {
        return saveStore_isKnown(saveStore_getLastRead()) ? SAVE_OWNER_OURS : SAVE_OWNER_OTHER;
    }
    if (serial == allowedSerial || serial == ownSerial) {
        return SAVE_OWNER_OURS;
    }
    if (hasFile) {
        return SAVE_OWNER_DAMAGED;
    }
    return saveStore_canBuildGame() || oldSave_isWaiting() ? SAVE_OWNER_NONE : SAVE_OWNER_OURS;
}

void modSave_allowCard(void) {
    int i;

    allowedSerial = cardSerials[SLOT_A];
    declinedSerial = 0;
    for (i = 0; i < STORE_SNAPSHOTS; i++) {
        if (snapshotSizes[i] == STORE_KEEP) {
            snapshotSizes[i] = 0; // those of the other save
        }
    }
}

BOOL modSave_isCardAllowed(void) {
    return allowedSerial != 0 && allowedSerial == cardSerials[SLOT_A];
}

void modSave_declineCard(void) {
    declinedSerial = cardSerials[SLOT_A];
}

BOOL modSave_isCardDeclined(void) {
    return declinedSerial != 0 && declinedSerial == cardSerials[SLOT_A];
}

void modSave_beQuiet(void) {
    isQuiet = TRUE;
}

BOOL modSave_takeQuiet(void) {
    BOOL wasQuiet = isQuiet;

    isQuiet = FALSE;
    return wasQuiet;
}

BOOL modSave_isOwnCard(u64 serial) {
    return serial == ownSerial && serial != declinedSerial; // a copy of a card can have the same number
}

SAVE_PROBLEM modSave_getProblem(void) {
    return problem;
}

int modSave_countDamaged(void) {
    int count = 0;
    int i;

    for (i = 0; i <= STORE_SEASON; i++) {
        count += isDamaged(i);
    }
    return count;
}

BOOL modSave_isNews(void) {
    BOOL wasNews = isNews;

    isNews = FALSE;
    return wasNews;
}

void modSave_startNew(void) {
    problem = SAVE_PROBLEM_NONE;
    cardCheck.cardDeclined = FALSE;
    allowedSerial = cardSerials[SLOT_A];
}

// ---- Reading the card ----

static SAVE_PROBLEM findProblem(void) {
    switch (mcardState.status) {
        case MCARD_STATUS_NO_CARD:
            return SAVE_PROBLEM_NO_CARD;
        case MCARD_STATUS_WRONG_DEVICE:
        case MCARD_STATUS_WRONG_SECTOR_SIZE:
            return SAVE_PROBLEM_WRONG_CARD;
        case MCARD_STATUS_BROKEN:
        case MCARD_STATUS_WRONG_ENCODING:
            return SAVE_PROBLEM_UNFORMATTED;
        case MCARD_STATUS_READY: // but not with what it should have
        case MCARD_STATUS_BAD_DATA:
            return SAVE_PROBLEM_DAMAGED;
        default:
            return SAVE_PROBLEM_UNREADABLE;
    }
}

static u8* getRoom(int size) {
    return givenRoom != NULL ? givenRoom : _OSAllocFromHeap(0x20, size);
}

// Those of the session, or whatever the last try has read. An empty card leaves them, so the next save puts them on it.
static void forgetProfiles(void) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        profilePack_read(i, NULL, 0);
    }
}

static void freeRoom(void) {
    if (givenRoom == NULL) {
        freeMemoryBlock(loadRoom);
    }
}

// Dirty contacts can give an error that is gone the next time.
static BOOL tryAgain(void) {
    if (++loadTries >= LOAD_TRIES) {
        return FALSE;
    }
    damagedObjects = 0;
    loadStep = LOAD_STEP_FIND;
    return TRUE;
}

static void finishLoad(SAVE_PROBLEM newProblem) {
    problem = newProblem;
    isNews = TRUE;
    if (problem == SAVE_PROBLEM_NONE) {
        ownSerial = damagedSerial = cardSerials[SLOT_A];
    } else {
        saveStore_forget();
        damagedObjects = 0;
    }
    mcardStopProbe();
    cardCheck.startupCheckDone = TRUE;
    cardCheck.boxDone = TRUE; // a save that ends without a message waits for it, and no message has come up yet
    cardCheck.cardDeclined = problem != SAVE_PROBLEM_NONE;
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
                loadRoom = getRoom(PROFILE_PACK_BYTES);
                forgetProfiles();
                mcardTakeObjects(loadRoom, PROFILE_PACK_BYTES, takeObject);
                startRead(saveFileName, &g_SaveImage, sizeof(g_SaveImage), 0);
                loadStep = LOAD_STEP_WAIT_READ;
            } else if (mcardState.status == MCARD_STATUS_READY) {
                mcardCheckFile(SLOT_A, TRUE, OLD_SAVE_FILE, ANY_CARD, TRUE);
                loadStep = LOAD_STEP_WAIT_FIND_OLD;
            } else if (findProblem() == SAVE_PROBLEM_NO_CARD || !tryAgain()) {
                finishLoad(findProblem());
            }
            break;
        case LOAD_STEP_WAIT_READ:
            if (currentDrawingItem->state == 0) {
                break;
            }
            freeRoom();
            if (mcardState.status == MCARD_STATUS_READY && areBlocksWhole(&g_SaveImage)) {
                if (damagedObjects != 0 && tryAgain()) {
                    break;
                }
                profiles_loadPicks(g_SaveImage.padding);
                loadFrom(g_SaveImage.padding);
                applyLoadedSaveData(SAVE_BLOCK_ALL, SAVE_SLOT_ALL);
                profiles_noteSaved();
                season_noteSaved();
                finishLoad(SAVE_PROBLEM_NONE);
            } else if (!tryAgain()) {
                finishLoad(findProblem()); // a save now would write over a file that may only have been read badly
            }
            break;
        case LOAD_STEP_WAIT_FIND_OLD:
            if (currentDrawingItem->state == 0) {
                break;
            }
            if (mcardState.status == MCARD_STATUS_FILE_EXISTS) {
                loadRoom = getRoom(OLD_SAVE_BYTES);
                startRead(OLD_SAVE_FILE, loadRoom, OLD_SAVE_BYTES, MCARD_REQUEST_RAW);
                loadStep = LOAD_STEP_WAIT_READ_OLD;
            } else {
                if (mcardState.status != MCARD_STATUS_READY && tryAgain()) {
                    break;
                }
                // With a good card and no file, the first save makes the file.
                cardSerials[SLOT_A] = mcardState.chan[SLOT_A].serialNo;
                finishLoad(mcardState.status == MCARD_STATUS_READY ? SAVE_PROBLEM_NONE : findProblem());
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
            freeRoom();
            if (isRead || !tryAgain()) {
                finishLoad(isRead ? SAVE_PROBLEM_NONE : findProblem());
            }
            break;
        }
    }
}

#if ONLINE_TEST
static void startWithoutCard(void) {
    finishLoad(SAVE_PROBLEM_NO_CARD);
    isNews = FALSE;
}
#endif

void modSave_startLoad(void (*whenDone)(void)) {
    mods_init();
    g_System.rumbleOn = TRUE;
    setSoundOutputMode((u8)OSGetSoundMode());
    packAll(&onCard);
#if ONLINE_TEST
    if (online_isTogether()) { // without looking at the card: both consoles have to have the same
        loadCallback = whenDone;
        insertSceneTask(startWithoutCard, 0x8000);
        return;
    }
    if (online_isStart()) {
        online_openLobby();
        return;
    }
#endif
    modSave_retryLoad(NULL, whenDone);
}

void modSave_retryLoad(u8* room, void (*whenDone)(void)) {
    givenRoom = room;
    loadTries = 0;
    damagedObjects = 0;
    loadCallback = whenDone;
    loadStep = LOAD_STEP_START;
    insertSceneTask(loadTask, 0x8000);
}
