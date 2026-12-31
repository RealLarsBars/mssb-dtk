#ifndef __GAME_MODS_BONEYARD_H_
#define __GAME_MODS_BONEYARD_H_

#include "game/ball/collision_primitives.h"
#include "mssbTypes.h"

// What moves in the Dry Bones Boneyard (main/mods/new_parks.h). tools/mods/stadiums/boneyard.py builds the park, and prints the
// tables that are here when it runs. boneyard_config.h has the numbers to tune.

// What the load function of a stadium does.
void boneyard_load(void);

// Every frame of the ball, before the ball moves.
void boneyard_updateBall(void);

// Called when the ball has bounced off a wall of any kind, with the speed that a wall leaves it.
void boneyard_hitWall(BALL_COLLISION_TYPE collType);

// Every frame of the fielders, after they have moved. Slows down who has run into a tumbleweed.
void boneyard_moveFielders(void);

// Called when the bat has hit the ball. Does something only in a test build.
void boneyard_aimTestHit(void);

#endif // !__GAME_MODS_BONEYARD_H_
