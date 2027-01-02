#include "main/mods/rollback_log.h"

#if ROLLBACK_TEST
#include "main/mcard/mcard.h"
#include "main/mods/card_sector.h"
#include "main/mods/stadium_names.h"
#include "Dolphin/card.h"
#include "Dolphin/os.h"
#include "stdio.h"
#include "stdarg.h"
#include "string.h"

#define SLOT_A 0
#define LOG_FILE "RollbackTestLog"
#define LOG_BYTES CARD_SECTOR_BYTES // one block
#define END_MARK "---- Earlier session ----\n"

// The card's menu shows the first 64 bytes: two lines of 32.
#define TITLE "Mario Superstar Baseball"
#define TITLE_LINE "Rollback test log"

static u8 log[LOG_BYTES] __attribute__((aligned(32)));
static u8 earlier[LOG_BYTES] __attribute__((aligned(32))); // what was on the card when this session started
static BOOL hasEarlier;
static int length;
static int writes;
static char state[40] = "Log: not yet";

static const char* const timeNames[ROLLBACK_TIME_COUNT] = {
    "first run", "one frame", "animations", "save", "fast save", "compare", "put back", "7 frames", "spare",
};

static void add(const char* format, ...) {
    char line[200];
    va_list args;
    int size;

    va_start(args, format);
    vsprintf(line, format, args);
    va_end(args);
    size = strlen(line);
    if (length + size <= LOG_BYTES) {
        memcpy(log + length, line, size);
        length += size;
    }
}

static void writeText(void) {
    int i;
    int j;

    memset(log, 0, sizeof(log));
    strcpy((char*)log, TITLE);
    strcpy((char*)log + CARD_COMMENT_SIZE / 2, TITLE_LINE);
    length = CARD_COMMENT_SIZE;
    add("\nROLLBACK TEST 2, write %d\n", writes + 1);
    add("rewinds %d, different %d, no room %d, loads %d\n", rollback.rewinds, rollback.rewinds - rollback.same,
        rollback.noRoom, rollback.loads);
    add("ticks per picture %.1f, bus %u, cpu %u, console %08x\n", rollback.ticksPerRetrace, OS_BUS_CLOCK,
        OS_CORE_CLOCK, OSGetConsoleType());
    add("regions %d, blocks %d. Times: average / worst ms\n", rollback.regionCount, rollback.blockCount);
    for (i = 0; i < rollback.entryCount; i++) {
        const RollbackEntry* entry = &rollback.entries[i];

        if (entry->rewinds == 0) {
            continue;
        }
        add("\n%s, %s: %d rewinds, %d different\n", stadiumNames_get(entry->stadium),
            entry->isBallInPlay ? "ball in play" : "at bat", entry->rewinds, entry->rewinds - entry->same);
        add("saved %u, changed %u, free %u\n", entry->savedSize, entry->changedSize, entry->freeSize);
        for (j = 0; j < ROLLBACK_TIME_COUNT; j++) {
            add("%s %.2f / %.2f%s", timeNames[j], rollback_getAverage(&entry->times[j]),
                rollback_getWorst(&entry->times[j]), j % 3 == 2 ? "\n" : ", ");
        }
    }
    for (i = 0; i < rollback.differenceCount; i++) {
        const RollbackDifference* difference = &rollback.differences[i];

        add("\nrewind %d: %s %x is %08x, was %08x, %s, status %d", difference->rewind, difference->name,
            difference->offset, difference->now, difference->before, stadiumNames_get(difference->stadium),
            difference->gameStatus);
    }
    add("\n");
    if (hasEarlier) {
        int rest;

        add(END_MARK);
        rest = LOG_BYTES - length;
        if (rest > LOG_BYTES - CARD_COMMENT_SIZE) {
            rest = LOG_BYTES - CARD_COMMENT_SIZE;
        }
        memcpy(log + length, earlier + CARD_COMMENT_SIZE, rest);
    }
}

// The card is mounted. Only ever touches the log's own file.
static s32 writeFile(void) {
    CARDFileInfo file;
    CARDStat status;
    s32 result = CARDCheck(SLOT_A);

    if (result != CARD_RESULT_READY) {
        return result;
    }
    result = CARDOpen(SLOT_A, LOG_FILE, &file);
    if (result == CARD_RESULT_READY && writes == 0) {
        hasEarlier = CARDRead(&file, earlier, LOG_BYTES, 0) == CARD_RESULT_READY;
    } else if (result == CARD_RESULT_NOFILE) {
        result = CARDCreate(SLOT_A, LOG_FILE, LOG_BYTES, &file);
    }
    if (result != CARD_RESULT_READY) {
        return result;
    }
    writeText();
    DCFlushRange(log, LOG_BYTES);
    result = CARDWrite(&file, log, LOG_BYTES, 0);
    if (result == CARD_RESULT_READY && writes == 0 && CARDGetStatus(SLOT_A, file.fileNo, &status) == CARD_RESULT_READY) {
        CARDSetCommentAddress(&status, 0);
        CARDSetStatus(SLOT_A, file.fileNo, &status);
    }
    CARDClose(&file);
    return result;
}

BOOL rollbackLog_write(void) {
    s32 result;
    s32 sectorSize;

    // The game takes the card off after each thing that it does with it.
    if (cardSector_isWriting() || CARDGetResultCode(SLOT_A) != CARD_RESULT_NOCARD) {
        return FALSE;
    }
    result = CARDProbeEx(SLOT_A, NULL, &sectorSize);
    if (result == CARD_RESULT_BUSY) {
        return FALSE;
    }
    if (result == CARD_RESULT_READY && sectorSize != CARD_SECTOR_BYTES) {
        result = CARD_RESULT_WRONGDEVICE;
    }
    if (result == CARD_RESULT_READY) {
        result = CARDMount(SLOT_A, (CARDMemoryCard*)mcardGetWorkArea(), NULL);
        if (result == CARD_RESULT_READY) {
            result = writeFile();
        }
        CARDUnmount(SLOT_A);
    }
    if (result == CARD_RESULT_READY) {
        writes++;
        sprintf(state, "Log saved %d", writes);
    } else {
        sprintf(state, "Log failed %d", result);
    }
    return TRUE;
}

const char* rollbackLog_getState(void) {
    return state;
}
#endif
