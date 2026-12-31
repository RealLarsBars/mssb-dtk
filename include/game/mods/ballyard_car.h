#ifndef __GAME_MODS_BALLYARD_CAR_H_
#define __GAME_MODS_BALLYARD_CAR_H_

#include "mssbTypes.h"
#include "dolphin/mtx.h"

// Toadsworth's old car in his Ballyard. It drives along the outfield wall, back and forth. Now and then he misses the bend of the
// wall and ends up on the grass. tools/mods/stadiums/ballyard_car.py builds it, ballyard_config.h has the numbers to tune.

void ballyardCar_load(void);

// Every frame of a hit ball, before it moves. isNewHit: the first frame of a hit, or of its replay.
void ballyardCar_updateBall(BOOL isNewHit);

// Every frame of the park. isNewReplay: the replay started or ended.
void ballyardCar_move(BOOL isNewReplay);

void ballyardCar_moveFielders(void);

// Where the car will be in so many frames, for the test build.
void ballyardCar_getTestGoal(int frames, Vec* goal);

#endif // !__GAME_MODS_BALLYARD_CAR_H_
