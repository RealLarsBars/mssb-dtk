// Where the game wrote since the start. The GameCube's graphics chip doesn't see what the processor still holds back, so the
// game says each time that it has changed a shape or a picture: those calls count here.
#include "draw.h"

u16 pageChanges[0x04000000 >> PAGE_SHIFT];

void gfx_wrote(const void* start, u32 size) {
    u32 page = ((u32)start & 0x03FFFFFF) >> PAGE_SHIFT;
    u32 last = (((u32)start & 0x03FFFFFF) + size - 1) >> PAGE_SHIFT;

    if (size != 0) {
        for (; page <= last; page++) {
            pageChanges[page]++;
        }
    }
}
u32 changesOf(const void* start, u32 size) {
    u32 page = ((u32)start & 0x03FFFFFF) >> PAGE_SHIFT;
    u32 last = (((u32)start & 0x03FFFFFF) + size - 1) >> PAGE_SHIFT;
    u32 sum = 0;

    for (; page <= last; page++) {
        sum += pageChanges[page];
    }
    return sum;
}

void DCFlushRange(void* start, u32 size) { gfx_wrote(start, size); }
void DCFlushRangeNoSync(void* start, u32 size) { gfx_wrote(start, size); }
void DCStoreRange(void* start, u32 size) { gfx_wrote(start, size); }
void DCStoreRangeNoSync(void* start, u32 size) { gfx_wrote(start, size); }
void DCInvalidateRange(void* start, u32 size) { gfx_wrote(start, size); }

// To tell a change from one of something else on the same page
u32 checksum(const void* data, u32 size) {
    const u32* word = (const u32*)((u32)data & ~3);
    const u32* end = (const u32*)(((u32)data + size + 3) & ~3);
    u32 sum = size;

    for (; word < end; word++) sum = (sum << 5 | sum >> 27) + *word;
    return sum;
}
