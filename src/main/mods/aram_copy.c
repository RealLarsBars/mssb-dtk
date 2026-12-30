#include "main/mods/aram_copy.h"
#include "Dolphin/ar.h"
#include "Dolphin/os.h"

static ARQRequest request;
static volatile BOOL isBusy;

static void noteDone(u32 task) {
    isBusy = FALSE;
}

static void copy(u32 type, u32 from, u32 to, u32 size) {
    isBusy = TRUE;
    ARQPostRequest(&request, 0, type, ARQ_PRIORITY_HIGH, from, to, size, noteDone);
    while (isBusy) {}
}

void aramCopy_put(u32 aram, const void* from, u32 size) {
    DCFlushRange((void*)from, size);
    copy(ARQ_TYPE_MRAM_TO_ARAM, (u32)from, aram, size);
}

void aramCopy_take(void* to, u32 aram, u32 size) {
    DCInvalidateRange(to, size);
    copy(ARQ_TYPE_ARAM_TO_MRAM, aram, (u32)to, size);
}
