#include "main/mods/rollback_state.h"

#if ROLLBACK_TEST
#include "Dolphin/os.h"
#include "Dolphin/vi.h"

#define CLOCK_RETRACES 600
#define MAX_BLOCK 0x8000 // larger ones are pictures

RollbackState rollback;

static void addTo(RollbackTime* time, u32 ticks) {
    time->count++;
    time->total += ticks;
    if (ticks > time->worst) {
        time->worst = ticks;
    }
}

void rollback_addTime(ROLLBACK_TIME time, u32 ticks) {
    addTo(&rollback.times[time], ticks);
    if (rollback.entry != NULL) {
        addTo(&rollback.entry->times[time], ticks);
    }
}

static f32 getMilliseconds(f32 ticks) {
    return rollback.ticksPerRetrace == 0.0f ? 0.0f : ticks / rollback.ticksPerRetrace * (1001.0f / 60.0f);
}

f32 rollback_getAverage(const RollbackTime* time) {
    return time->count == 0 ? 0.0f : getMilliseconds(time->total / (f32)time->count);
}

f32 rollback_getWorst(const RollbackTime* time) {
    return getMilliseconds(time->worst);
}

void rollback_chooseEntry(int stadium, BOOL isBallInPlay) {
    RollbackEntry* entry;
    int i;

    for (i = 0; i < rollback.entryCount; i++) {
        entry = &rollback.entries[i];
        if (entry->stadium == stadium && entry->isBallInPlay == isBallInPlay) {
            rollback.entry = entry;
            return;
        }
    }
    rollback.entry = NULL;
    if (i < ROLLBACK_MAX_ENTRIES) {
        rollback.entry = &rollback.entries[rollback.entryCount++];
        rollback.entry->stadium = stadium;
        rollback.entry->isBallInPlay = isBallInPlay;
    }
}

// Files are loaded by the main program, so what game.rel takes itself are its own variables: hazards, particles and such.
void rollback_noteBlock(void* start, u32 size, u32 caller) {
    const OSModuleInfo* module = FIRST_MODULE;
    const OSSectionInfo* code;

    rollback_forgetBlocks(start);
    if (module == NULL || module->id != GAME_MODULE || rollback.blockCount == ROLLBACK_MAX_BLOCKS ||
        size >= MAX_BLOCK) {
        return;
    }
    code = (const OSSectionInfo*)module->sectionInfoOffset + 1;
    if (caller - (code->offset & ~1) < code->size) {
        rollback.blocks[rollback.blockCount].start = start;
        rollback.blocks[rollback.blockCount].size = size;
        rollback.blockCount++;
    }
}

void rollback_forgetBlocks(void* end) {
    while (rollback.blockCount > 0 && rollback.blocks[rollback.blockCount - 1].start >= (u8*)end) {
        rollback.blockCount--;
    }
}

void rollback_startWait(void) {
    rollback.waitStart = OSGetTick();
}

void rollback_endWait(void) {
    u32 now = OSGetTick();
    u32 retraces = VIGetRetraceCount() - rollback.clockRetrace;

    if (rollback.isMatchFrame && !rollback.isTestFrame) {
        rollback_addTime(ROLLBACK_TIME_SPARE, now - rollback.waitStart);
    }
    rollback.isMatchFrame = FALSE;
    rollback.isTestFrame = FALSE;
    if (retraces >= CLOCK_RETRACES || rollback.clockRetrace == 0) {
        if (rollback.clockRetrace != 0 && retraces < 2 * CLOCK_RETRACES) {
            rollback.ticksPerRetrace = (f32)(now - rollback.clockStart) / (f32)retraces;
        }
        rollback.clockRetrace = VIGetRetraceCount();
        rollback.clockStart = now;
    }
}
#endif
