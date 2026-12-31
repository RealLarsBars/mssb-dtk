#ifndef __GAME_MODS_BALLYARD_CAR_H_
#define __GAME_MODS_BALLYARD_CAR_H_

#include "mssbTypes.h"
#include "dolphin/mtx.h"

// Toadsworth's old car in his Ballyard. It drives around the outfield all the time, and keeps away from the players.
// tools/mods/stadiums/ballyard_car.py builds it, ballyard_config.h has the numbers to tune.

void ballyardCar_load(void);

// Every frame of a hit ball, before it moves. isNewHit: the first frame of a hit, or of its replay.
void ballyardCar_updateBall(BOOL isNewHit);

// Every frame of the park. isNewReplay: the replay started or ended.
void ballyardCar_move(BOOL isNewReplay);

void ballyardCar_moveFielders(void);

// Whether the car stands between the ball and a fielder, so that the fielder can't reach it.
BOOL ballyardCar_isBetween(int fielderIndex);

// How much higher a throw is drawn, so that it goes over the car.
f32 ballyardCar_getThrowLift(void);

// Where the car will be in so many frames, for the test build.
void ballyardCar_getTestGoal(int frames, Vec* goal);

#endif // !__GAME_MODS_BALLYARD_CAR_H_
