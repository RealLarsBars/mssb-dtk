#ifndef __GAME_MODS_LUIGIS_MANSION_H_
#define __GAME_MODS_LUIGIS_MANSION_H_

#include "mssbTypes.h"

// What moves in Luigi's Mansion (main/mods/new_parks.h). tools/mods/stadiums/luigis_mansion.py builds the park, and the places
// here are the ones in it. luigis_mansion_config.h has the numbers to tune.

// What the load function of a stadium does.
void mansion_load(void);

// Every frame of the ball, before the ball moves.
void mansion_updateBall(void);

// Every frame of the fielders, after they have moved.
void mansion_moveFielders(void);

// Whether the ball is somewhere in the house.
BOOL mansion_isBallHidden(void);

// Called when the bat has hit the ball. Does something only in a test build.
void mansion_aimTestHit(void);

#endif // !__GAME_MODS_LUIGIS_MANSION_H_
