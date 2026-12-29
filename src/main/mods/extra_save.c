#include "main/mods/extra_save.h"
#include "Dolphin/card.h"
#include "main/mcard/mcard.h"
#include "main/mcard/mcard_message_box.h"
#include "main/mods/card_sector.h"
#include "string.h"

#define SLOT_A 0
#define EXTRA_MAGIC 'MSXT'
#define EXTRA_VERSION 1
#define FIRST_CRC_BYTE OFFSET_OF(ExtraSave, version)
#define PROBE_FRAMES 60
#define NO_PLACE (-1)

typedef enum EXTRA_STEP {
    EXTRA_STEP_NONE,
    EXTRA_STEP_FIND_CARD,
    EXTRA_STEP_MOUNT,
    EXTRA_STEP_CHECK,
    EXTRA_STEP_CREATE,
    EXTRA_STEP_LABEL,
    EXTRA_STEP_READ_HEADS,
    EXTRA_STEP_READ,
    EXTRA_STEP_WRITE,
} EXTRA_STEP;

typedef char ExtraSaveFitsInItsBlocks[sizeof(ExtraSave) <= EXTRA_SAVE_BYTES ? 1 : -1];

extern u64 cardSerials[4];

static const char extraFileName[] = "MarioBaseballMods";

ExtraSaveBlock extraSave ATTRIBUTE_ALIGN(32);

static u8 head[CARD_READ_SIZE] ATTRIBUTE_ALIGN(32); // the start of a place
static u32 numbers[EXTRA_SAVE_PLACES];              // 0: nothing is there
static u32 brokenNumbers[EXTRA_SAVE_PLACES];        // of a write that broke off, or 0
static EXTRA_STEP step;
static BOOL isLoading;
static BOOL isWriteWaiting;
static BOOL canWrite = TRUE; // FALSE after a file that couldn't be read, as it may be fine the next time
static BOOL isOpen;
static int probeFrames;
static int place;
static CARDFileInfo file;

static u16 getCrc(void) {
    return mcardCrc16((u8*)&extraSave.save + FIRST_CRC_BYTE, sizeof(ExtraSave) - FIRST_CRC_BYTE);
}

static void end(void) {
    if (isOpen) {
        CARDClose(&file);
        isOpen = FALSE;
    }
    CARDUnmount(SLOT_A);
    step = EXTRA_STEP_NONE;
}

static void endLoad(BOOL isRead) {
    end();
    isLoading = FALSE;
    cardStats_finishLoad(isRead);
}

static void fail(void) {
    if (isLoading) {
        canWrite = FALSE;
        endLoad(FALSE);
    } else {
        end();
    }
}

// Each of these returns the result of starting its step.

static s32 readHead(void) {
    step = EXTRA_STEP_READ_HEADS;
    return CARDReadAsync(&file, head, sizeof(head), place * EXTRA_SAVE_PITCH, NULL);
}

static s32 label(void) {
    CARDStat status;
    s32 result = CARDGetStatus(SLOT_A, file.fileNo, &status);

    if (result != CARD_RESULT_READY) {
        return result;
    }
    status.commentAddr = 0;
    status.iconAddr = 0xFFFFFFFF;
    step = EXTRA_STEP_LABEL;
    return CARDSetStatusAsync(SLOT_A, file.fileNo, &status, NULL);
}

static s32 openFile(void) {
    CARDStat status;
    s32 result;

    place = 0;
    result = CARDOpen(SLOT_A, (char*)extraFileName, &file);
    if (result == CARD_RESULT_NOFILE) {
        if (isLoading) {
            endLoad(FALSE);
            return CARD_RESULT_READY;
        }
        step = EXTRA_STEP_CREATE;
        return CARDCreateAsync(SLOT_A, (char*)extraFileName, EXTRA_FILE_BYTES, &file, NULL);
    }
    if (result != CARD_RESULT_READY) {
        return result;
    }
    isOpen = TRUE;
    result = CARDGetStatus(SLOT_A, file.fileNo, &status);
    if (result != CARD_RESULT_READY) {
        return result;
    }
    if (status.length != EXTRA_FILE_BYTES) {
        return CARD_RESULT_NOFILE; // of a later version
    }
    if (!isLoading && status.commentAddr != 0) {
        return label(); // the write before broke off
    }
    return readHead();
}

static s32 readNewest(void) {
    place = numbers[1] > numbers[0];
    if (numbers[place] == 0) {
        endLoad(FALSE);
        return CARD_RESULT_READY;
    }
    step = EXTRA_STEP_READ;
    return CARDReadAsync(&file, &extraSave, sizeof(extraSave), place * EXTRA_SAVE_PITCH, NULL);
}

// The comment has to be in the first place, so a new file starts with that one.
static s32 writeOldest(void) {
    ExtraSave* save = &extraSave.save;
    u32 newest = numbers[0] > numbers[1] ? numbers[0] : numbers[1];

    place = numbers[1] < numbers[0];
    memset(save->comment, 0, sizeof(save->comment));
    strcpy(&save->comment[0], "Mario Superstar Baseball");
    strcpy(&save->comment[32], "Mods: Card Stats");
    save->magic = EXTRA_MAGIC;
    save->version = EXTRA_VERSION;
    save->number = newest + 1;
    cardStats_stampExtra(save);
    save->crc = getCrc();
    step = EXTRA_STEP_WRITE;
    return CARDWriteAsync(&file, &extraSave, sizeof(extraSave), place * EXTRA_SAVE_PITCH, NULL);
}

static s32 startNext(void) {
    const ExtraSave* found = (ExtraSave*)head;
    u64 serial;

    switch (step) {
        case EXTRA_STEP_MOUNT:
            step = EXTRA_STEP_CHECK;
            return CARDCheckAsync(SLOT_A, NULL);
        case EXTRA_STEP_CHECK:
            if (CARDGetSerialNo(SLOT_A, &serial) != CARD_RESULT_READY || serial != cardSerials[SLOT_A]) {
                return CARD_RESULT_WRONGDEVICE; // it was swapped
            }
            return openFile();
        case EXTRA_STEP_CREATE:
            isOpen = TRUE;
            return label();
        case EXTRA_STEP_LABEL:
            return readHead();
        case EXTRA_STEP_READ_HEADS:
            numbers[place] = found->magic == EXTRA_MAGIC && found->version == EXTRA_VERSION ? found->number : 0;
            if (numbers[place] == brokenNumbers[place]) {
                numbers[place] = 0;
            }
            if (++place < EXTRA_SAVE_PLACES) {
                return readHead();
            }
            return isLoading ? readNewest() : writeOldest();
        case EXTRA_STEP_READ:
            if (extraSave.save.crc == getCrc()) {
                endLoad(TRUE);
                return CARD_RESULT_READY;
            }
            brokenNumbers[place] = numbers[place];
            numbers[place] = 0;
            return readNewest();
        default:
            end();
            return CARD_RESULT_READY;
    }
}

static void findCard(void) {
    s32 sectorSize;
    s32 result = CARDProbeEx(SLOT_A, NULL, &sectorSize);

    if (result == CARD_RESULT_BUSY && probeFrames++ < PROBE_FRAMES) {
        return;
    }
    if (result == CARD_RESULT_READY && sectorSize == CARD_SECTOR_BYTES) {
        CARDUnmount(SLOT_A);
        result = CARDMountAsync(SLOT_A, (CARDMemoryCard*)mcardGetWorkArea(), NULL, NULL);
        if (result >= 0) {
            step = EXTRA_STEP_MOUNT;
            return;
        }
    }
    fail();
}

static void start(void) {
    probeFrames = 0;
    step = EXTRA_STEP_FIND_CARD;
}

void extraSave_startLoad(void) {
    canWrite = TRUE;
    isLoading = TRUE;
    memset(brokenNumbers, 0, sizeof(brokenNumbers));
    start();
}

void extraSave_write(void) {
    isWriteWaiting = TRUE;
}

BOOL extraSave_isBusy(void) {
    return step != EXTRA_STEP_NONE || isWriteWaiting;
}

void extraSave_update(void) {
    s32 result;

    if (step == EXTRA_STEP_NONE) {
        if (isWriteWaiting && !cardSector_isWriting()) {
            isWriteWaiting = FALSE;
            if (canWrite && !cardCheck.cardDeclined) {
                start();
            }
        }
        return;
    }
    if (step == EXTRA_STEP_FIND_CARD) {
        findCard();
        return;
    }
    result = CARDGetResultCode(SLOT_A);
    if (result == CARD_RESULT_BUSY) {
        return;
    }
    if (result < 0 || startNext() < 0) {
        fail();
    }
}
