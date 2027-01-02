#ifndef __MAIN_MODS_ROLLBACK_STATE_H_
#define __MAIN_MODS_ROLLBACK_STATE_H_

#include "main/system/controller.h"
#include "mssbTypes.h"

// 1 for a build that tests whether a match can be rewound and played again within a frame, which online play would need.
// Never in a build to play.
#define ROLLBACK_TEST 0

#if ROLLBACK_TEST

#define GAME_MODULE 3
#define FIRST_MODULE (*(OSModuleInfo**)0x800030C8) // the OS keeps its list of loaded RELs there

#define ROLLBACK_FRAMES 7 // that are rewound at once

typedef struct RollbackTime {
    u32 count;
    u32 worst; // in ticks
    f32 total;
} RollbackTime;

typedef struct RollbackRegion {
    u8* start;
    u32 size;
} RollbackRegion;

// What is timed, as it goes in the log
typedef enum ROLLBACK_TIME {
    ROLLBACK_TIME_FIRST_RUN, // the same part of a frame when it runs for the first time
    ROLLBACK_TIME_REPEAT,
    ROLLBACK_TIME_ANIMATION, // the bones of the players, in a repeated frame
    ROLLBACK_TIME_SAVE,
    ROLLBACK_TIME_FAST_SAVE, // the same with cleared cache lines and doubles
    ROLLBACK_TIME_COMPARE,   // to find what changed since the last save, for saving less
    ROLLBACK_TIME_PUT_BACK,
    ROLLBACK_TIME_WHOLE, // of a rewind, as online play would do it
    ROLLBACK_TIME_SPARE, // what a normal frame has left
    ROLLBACK_TIME_COUNT,
} ROLLBACK_TIME;

// The results in one stadium, apart for at bats and balls in play
typedef struct RollbackEntry {
    s16 stadium;
    u8 isBallInPlay;
    int rewinds;
    int same;
    u32 savedSize; // the last one
    u32 changedSize;
    u32 freeSize;
    RollbackTime times[ROLLBACK_TIME_COUNT];
} RollbackEntry;

#define ROLLBACK_MAX_ENTRIES 12

typedef struct RollbackDifference {
    const char* name;
    int offset;
    u32 now;
    u32 before;
    int rewind;
    s16 stadium;
    u8 gameStatus;
} RollbackDifference;

#define ROLLBACK_MAX_DIFFERENCES 12

#define ROLLBACK_MAX_REGIONS 1000
#define ROLLBACK_MAX_BLOCKS 400

// Everything of the test is here in the main program, because the memory of game.rel is what a rewind changes.
typedef struct RollbackState {
    PadInput pads[ROLLBACK_FRAMES][2][PAD_MAX_CONTROLLERS]; // what the players pressed, [0]: g_PadInput, [1]: g_RealPads
    s32 banners[ROLLBACK_FRAMES]; // the banner on the screen. The match waits for some, and the pictures end them
    int frame;                                              // of those that are recorded now
    int wait;                                               // frames until the next test
    BOOL isRecording;
    int loads; // that began since the game started. What they change outside of the saved memory can't be rewound
    u32 loadStamp;
    u32 memoryLo; // the free memory when the recording began
    u32 memoryHi;
    u8* before; // the saved memory at the start of the recording, and at its end
    u8* after;
    RollbackRegion regions[ROLLBACK_MAX_REGIONS]; // what is saved
    int regionCount;
    RollbackRegion blocks[ROLLBACK_MAX_BLOCKS]; // memory that the code of game.rel took for itself
    int blockCount;
    int savedSize;

    u32 notes[2 * ROLLBACK_FRAMES * 12]; // rollback_test.c's
    int rewinds;
    int same;
    int noRoom;
    int nextLog; // the number of rewinds at which the log is written again
    RollbackDifference differences[ROLLBACK_MAX_DIFFERENCES]; // the first ones
    int differenceCount;
    RollbackTime times[ROLLBACK_TIME_COUNT];
    RollbackEntry entries[ROLLBACK_MAX_ENTRIES];
    int entryCount;
    RollbackEntry* entry; // for this frame
    BOOL isTestFrame;
    BOOL isMatchFrame;

    u32 waitStart;
    u32 clockStart; // ticks and frames of the picture, to know how long a tick is
    u32 clockRetrace;
    f32 ticksPerRetrace;
} RollbackState;

extern RollbackState rollback;

void rollback_addTime(ROLLBACK_TIME time, u32 ticks);
f32 rollback_getAverage(const RollbackTime* time); // in milliseconds
f32 rollback_getWorst(const RollbackTime* time);
void rollback_chooseEntry(int stadium, BOOL isBallInPlay);
// What a frame does to the players' animations, without drawing them.
void rollback_advanceAnimations(void);

void rollback_forgetBlocks(void* end); // that were freed: memory is taken and given back in order
void rollback_noteBlock(void* start, u32 size, u32 caller);

void rollback_startWait(void); // around the wait for the next picture
void rollback_endWait(void);

#endif

#endif // !__MAIN_MODS_ROLLBACK_STATE_H_
