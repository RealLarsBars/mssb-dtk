#include "main/mods/career_stats.h"
#include "main/mcard/mcard.h"
#include "string.h"

#define SAVE_MAGIC 'CARS'
#define SAVE_OFFSET 0x800 // in SaveImage.padding, after the part that mod_save.c uses

typedef struct CareerSave {
    u32 magic;
    u16 crc; // of what follows
    u16 characterCount;
    CareerStats characters[NUM_CHOOSABLE_CHARACTERS];
} CareerSave;

CareerStats careerStats[NUM_CHOOSABLE_CHARACTERS];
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
        *text++ = '1';
    }
    *text++ = '.';
    for (divisor = 100; divisor > 0; divisor /= 10) {
        *text++ = '0' + average / divisor % 10;
    }
    *text = '\0';
}

// ---- The part of the save file ----

static u16 getCrc(CareerSave* save) {
    return mcardCrc16((u8*)&save->characterCount, sizeof(*save) - ((u8*)&save->characterCount - (u8*)save));
}

void careerStats_store(SaveImage* image) {
    CareerSave* save = (CareerSave*)&image->padding[SAVE_OFFSET];

    save->magic = SAVE_MAGIC;
    save->characterCount = NUM_CHOOSABLE_CHARACTERS;
    memcpy(save->characters, careerStats, sizeof(careerStats));
    save->crc = getCrc(save);
    hasNewGame = FALSE;
}

void careerStats_load(const SaveImage* image) {
    CareerSave* save = (CareerSave*)&image->padding[SAVE_OFFSET];

    if (save->magic == SAVE_MAGIC && save->crc == getCrc(save)) {
        memcpy(careerStats, save->characters, sizeof(careerStats));
    }
}
