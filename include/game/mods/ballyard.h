#ifndef __GAME_MODS_BALLYARD_H_
#define __GAME_MODS_BALLYARD_H_

#include "mssbTypes.h"

// What moves in Toadsworth's Ballyard (main/mods/new_parks.h). tools/mods/stadiums/ballyard.py builds the park, and prints the
// tables that are here when it runs. ballyard_config.h has the numbers to tune.

// What the load function of a stadium does.
void ballyard_load(void);

// Every frame of the ball, before the ball moves.
void ballyard_updateBall(void);

// Called when the ball has bounced off the outfield wall, with the speed that a wall leaves it.
void ballyard_hitWall(void);

// Every frame of the fielders, after they have moved. Keeps them out of the car.
void ballyard_moveFielders(void);

// Whether something of the park stands between a ball that isn't thrown and a fielder: no catch and no pickup then.
BOOL ballyard_isBallBehindCar(int fielderIndex);

// How much higher than it is the ball has to be drawn.
f32 ballyard_getBallLift(void);

// Called when the bat has hit the ball. Does something only in a test build.
void ballyard_aimTestHit(void);

#endif // !__GAME_MODS_BALLYARD_H_
