#include "main/mods/card_sector.h"
#include "main/mcard/mcard.h"
#include "main/mcard/mcard_message_box.h"
#include "main/mcard/save.h"
#include "main/mods/extra_save.h"

#define SLOT_A 0

typedef enum CARD_SECTOR_STEP {
    CARD_SECTOR_STEP_NONE,
    CARD_SECTOR_STEP_FIND_CARD,
    CARD_SECTOR_STEP_MOUNT,
    CARD_SECTOR_STEP_CHECK,
    CARD_SECTOR_STEP_WRITE,
} CARD_SECTOR_STEP;

extern const char saveFileName[];
extern u64 cardSerials[4];

static CARD_SECTOR_STEP step;
static u32 sectorOffset;
static CARDFileInfo file;

void cardSector_write(u32 offset) {
    if (step == CARD_SECTOR_STEP_NONE && !cardCheck.cardDeclined) {
        sectorOffset = offset;
        step = CARD_SECTOR_STEP_FIND_CARD;
    }
}

BOOL cardSector_isWriting(void) {
    return step != CARD_SECTOR_STEP_NONE;
}

BOOL cardSector_isBusy(void) {
    return cardSector_isWriting() || extraSave_isBusy();
}

// The card that the save file came from or went to
static BOOL isSameCard(void) {
    u64 serial;

    return CARDGetSerialNo(SLOT_A, &serial) == CARD_RESULT_READY && serial == cardSerials[SLOT_A];
}

static BOOL startWrite(void) {
    CARDStat status;

    if (!isSameCard() || CARDOpen(SLOT_A, (char*)saveFileName, &file) != CARD_RESULT_READY) {
        return FALSE;
    }
    if (CARDGetStatus(SLOT_A, file.fileNo, &status) == CARD_RESULT_READY && status.commentAddr == CARD_SECTOR_FILE_HEADER &&
        CARDWriteAsync(&file, (u8*)&g_SaveImage + sectorOffset, CARD_SECTOR_BYTES, CARD_SECTOR_FILE_HEADER + sectorOffset,
                       NULL) >= 0) {
        return TRUE;
    }
    CARDClose(&file);
    return FALSE;
}

static void end(void) {
    CARDUnmount(SLOT_A);
    step = CARD_SECTOR_STEP_NONE;
}

void cardSector_update(void) {
    s32 result;
    s32 sectorSize;

    if (step == CARD_SECTOR_STEP_NONE) {
        return;
    }
    if (step == CARD_SECTOR_STEP_FIND_CARD) {
        result = CARDProbeEx(SLOT_A, NULL, &sectorSize);
        if (result == CARD_RESULT_READY && sectorSize != CARD_SECTOR_BYTES) {
            result = CARD_RESULT_WRONGDEVICE;
        }
        if (result == CARD_RESULT_READY) {
            result = CARDMountAsync(SLOT_A, (CARDMemoryCard*)mcardGetWorkArea(), NULL, NULL);
            if (result >= 0) {
                step = CARD_SECTOR_STEP_MOUNT;
                return;
            }
        }
        if (result != CARD_RESULT_BUSY) {
            end();
        }
        return;
    }
    result = CARDGetResultCode(SLOT_A);
    if (result == CARD_RESULT_BUSY) {
        return;
    }
    if (step == CARD_SECTOR_STEP_WRITE) {
        CARDClose(&file);
        end();
    } else if (step == CARD_SECTOR_STEP_MOUNT && result == CARD_RESULT_READY && CARDCheckAsync(SLOT_A, NULL) >= 0) {
        step = CARD_SECTOR_STEP_CHECK;
    } else if (step == CARD_SECTOR_STEP_CHECK && result == CARD_RESULT_READY && startWrite()) {
        step = CARD_SECTOR_STEP_WRITE;
    } else {
        end();
    }
}
