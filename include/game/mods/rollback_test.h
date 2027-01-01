#ifndef __GAME_MODS_ROLLBACK_TEST_H_
#define __GAME_MODS_ROLLBACK_TEST_H_

#include "main/mods/rollback_state.h"

#if ROLLBACK_TEST

typedef void (*GameFrameFunc)(void);

// Runs one frame of the game with `runFrame`, and from time to time rewinds the last frames and runs them again. The
// results are on the screen.
void rollbackTest_runFrame(GameFrameFunc runFrame);

// A frame that runs again leaves out everything that is only seen or heard. Call these at each part of a frame.
void rollbackTest_startGraphics(void);
BOOL rollbackTest_skipsGraphics(void);
void rollbackTest_startCamera(void);
BOOL rollbackTest_skipsSound(void);

#endif

#endif // !__GAME_MODS_ROLLBACK_TEST_H_
