#ifndef __GAME_MODS_REPLAY_CONTACT_H_
#define __GAME_MODS_REPLAY_CONTACT_H_

#include "mssbTypes.h"
#include "game/math/vectors.h"

// Shows the bat meeting the ball in replays. The game hits the ball a little before the bat gets there.

// Looks for the frame when the bat is closest to the ball. For every frame of the live play.
void replayContact_watch(void);

// When the bat meets the ball in a replay, in frames of the play.
int replayContact_getFrame(void);

// Where the ball is drawn: on the bat around the contact, or else where it is.
void replayContact_getBall(VecXYZ* place);

#endif // !__GAME_MODS_REPLAY_CONTACT_H_
