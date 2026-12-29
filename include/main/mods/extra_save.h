#ifndef __MODS_EXTRA_SAVE_H_
#define __MODS_EXTRA_SAVE_H_

#include "main/mods/card_stats.h"

// A second file on the memory card, for what doesn't fit in the save file. The game's file keeps everything that a game
// can't go on without, so a card without room for this one still works.
//
// The file has two places for ExtraSave. Each write takes the older one, so a write that breaks off loses nothing.

#define EXTRA_SAVE_BYTES 0x8000  // what is read and written at once, in whole blocks of the card
#define EXTRA_SAVE_PITCH 0x10000 // between the two places, with room to grow
#define EXTRA_SAVE_PLACES 2
#define EXTRA_FILE_BYTES (EXTRA_SAVE_PITCH * EXTRA_SAVE_PLACES)

typedef struct ExtraSave {
    char comment[64]; // what the memory card screen shows
    u32 magic;
    u16 crc; // of what follows
    u16 version;
    u32 number;               // goes up with each write
    u32 saveID;               // of the save file that it belongs to
    u8 resets[PROFILE_COUNT]; // how often each profile was erased, as the save file may be newer
    u8 spare[3];
    CardStats cardStats[PROFILE_COUNT][ALL_CARDS]; // by CARD_KIND, then by number
} ExtraSave;

typedef union ExtraSaveBlock {
    ExtraSave save;
    u8 bytes[EXTRA_SAVE_BYTES];
} ExtraSaveBlock;

// It is written right from here.
extern ExtraSaveBlock extraSave;

void extraSave_startLoad(void); // calls cardStats_finishLoad at its end
void extraSave_write(void);     // in the background, after the save file was written
BOOL extraSave_isBusy(void);
void extraSave_update(void); // every frame

#endif // !__MODS_EXTRA_SAVE_H_
