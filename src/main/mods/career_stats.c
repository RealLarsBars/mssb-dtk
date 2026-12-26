#include "main/mods/career_stats.h"
#include "main/mcard/mcard.h"
#include "string.h"

// The two tables in SaveImage.padding, after the part that mod_save.c uses
#define STATS_MAGIC 'CARS'
#define STATS_OFFSET 0x800
#define DETAILS_MAGIC 'CARD'
#define DETAILS_OFFSET 0x1000

typedef struct TableHeader {
    u32 magic;
    u16 crc; // of what follows
    u16 characterCount;
} TableHeader;

CareerStats careerStats[NUM_CHOOSABLE_CHARACTERS];
CareerDetails careerDetails[NUM_CHOOSABLE_CHARACTERS];
static BOOL hasNewGame;

void careerStats_noteNewGame(void) {
    hasNewGame = TRUE;
}

BOOL careerStats_isSaveNeeded(void) {
    return hasNewGame;
}

int careerStats_getAverage(int character) {
    const CareerStats* career = &careerStats[character];

    if (career->atBats == 0) {
        return -1;
    }
    return (career->hits * 1000 + career->atBats / 2) / career->atBats;
}

void careerStats_writeAverage(int average, char* text) {
    int divisor;

    if (average >= 1000) {
        *text++ = '0' + average / 1000;
    }
    *text++ = '.';
    for (divisor = 100; divisor > 0; divisor /= 10) {
        *text++ = '0' + average / divisor % 10;
    }
    *text = '\0';
}

// ---- The part of the save file ----

static u16 getCrc(TableHeader* table, u32 size) {
    return mcardCrc16((u8*)&table->characterCount, sizeof(table->characterCount) + size);
}

static void storeTable(SaveImage* image, u32 offset, u32 magic, const void* stats, u32 size) {
    TableHeader* table = (TableHeader*)&image->padding[offset];

    table->magic = magic;
    table->characterCount = NUM_CHOOSABLE_CHARACTERS;
    memcpy(table + 1, stats, size);
    table->crc = getCrc(table, size);
}

static void loadTable(const SaveImage* image, u32 offset, u32 magic, void* stats, u32 size) {
    TableHeader* table = (TableHeader*)&image->padding[offset];

    if (table->magic == magic && table->crc == getCrc(table, size)) {
        memcpy(stats, table + 1, size);
    }
}

void careerStats_store(SaveImage* image) {
    storeTable(image, STATS_OFFSET, STATS_MAGIC, careerStats, sizeof(careerStats));
    storeTable(image, DETAILS_OFFSET, DETAILS_MAGIC, careerDetails, sizeof(careerDetails));
    hasNewGame = FALSE;
}

void careerStats_load(const SaveImage* image) {
    loadTable(image, STATS_OFFSET, STATS_MAGIC, careerStats, sizeof(careerStats));
    loadTable(image, DETAILS_OFFSET, DETAILS_MAGIC, careerDetails, sizeof(careerDetails));
}
