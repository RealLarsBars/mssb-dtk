#include "main/mods/sound_replay.h"

#define MAX_CALLS 1024

typedef struct SoundCall {
    u32 id;
    u32 result;
} SoundCall;

E(u8, SOUND_REPLAY_MODE) soundReplayMode;
u32 soundReplayMisses;
static SoundCall calls[MAX_CALLS];
static int callCount;
static int nextCall;

void soundReplay_clear(void) {
    callCount = 0;
}

void soundReplay_rewind(void) {
    nextCall = 0;
}

u32 soundReplay_record(u32 id, u32 result) {
    if (callCount < MAX_CALLS) {
        calls[callCount].id = id;
        calls[callCount].result = result;
        callCount++;
    }
    return result;
}

u32 soundReplay_repeat(u32 id) {
    if (nextCall >= callCount || calls[nextCall].id != id) {
        soundReplayMisses++;
        return 0xFFFFFFFF;
    }
    return calls[nextCall++].result;
}
