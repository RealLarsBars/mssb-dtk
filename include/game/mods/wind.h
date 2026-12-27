#ifndef __GAME_MODS_WIND_H_
#define __GAME_MODS_WIND_H_

#include "mssbTypes.h"

typedef struct Wind {
    int mph;     // 0: no wind
    f32 towardsX; // the way it blows, as a vector of length 1: x to first base's side, z to center field
    f32 towardsZ;
} Wind;

extern u16 windSeed; // all of the game's wind comes from it

// Picks new wind for the game. Each inning of it has its own.
void mods_startWind(void);

// The wind of the current inning.
void mods_getWind(Wind* wind);

// Adds the wind to a ball that was just hit.
void mods_blowBall(void);

#endif // !__GAME_MODS_WIND_H_
