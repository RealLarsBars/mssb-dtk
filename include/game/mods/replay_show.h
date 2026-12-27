#ifndef __GAME_MODS_REPLAY_SHOW_H_
#define __GAME_MODS_REPLAY_SHOW_H_

#include "mssbTypes.h"

// What the replays have more than the game's own: the team's logo in the wipe, slow motion at the big moments, the
// numbers of the hit, and a second angle of long and walk-off home runs.

// Shows the logo and the numbers. Called when the game's replay banner opens, with the wipe.
void replayShow_open(void);

// TRUE once when the banner has to start over, for the wipe to the second angle.
BOOL replayShow_takesBannerRestart(void);

// Call it for each frame of a replay, before the frame's inputs. TRUE if it has just started the play over.
BOOL replayShow_startsSecondAngle(void);

// TRUE if the match has to stand still in this frame, for slow motion.
BOOL replayShow_holdsFrame(void);

#endif // !__GAME_MODS_REPLAY_SHOW_H_
