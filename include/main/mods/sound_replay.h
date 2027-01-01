#ifndef __MAIN_MODS_SOUND_REPLAY_H_
#define __MAIN_MODS_SOUND_REPLAY_H_

#include "mssbTypes.h"

// Frames that run a second time must not make their sounds again, but the game keeps the number of every sound it
// starts. So the answers of the sound library are written down, and given again when the frames are repeated.

typedef enum _SOUND_REPLAY_MODE {
    SOUND_REPLAY_OFF,
    SOUND_REPLAY_RECORD,
    SOUND_REPLAY_REPEAT // nothing reaches the sound library
} SOUND_REPLAY_MODE;

extern E(u8, SOUND_REPLAY_MODE) soundReplayMode;
extern u32 soundReplayMisses; // calls that differed from the first time

void soundReplay_clear(void);  // before the first recorded frame
void soundReplay_rewind(void); // before the first repeated frame
u32 soundReplay_record(u32 id, u32 result);
u32 soundReplay_repeat(u32 id);

#endif // !__MAIN_MODS_SOUND_REPLAY_H_
