#ifndef __GAME_MODS_HOT_STREAKS_H_
#define __GAME_MODS_HOT_STREAKS_H_

#include "mssbTypes.h"

// A player with hits in 3 at bats in a row is hot, and with 4 or more they are on fire, until they make an out.
#define HOT_LEVEL_HOT 1
#define HOT_LEVEL_ON_FIRE 2

extern u8 hotStreakHits[TEAMS_PER_GAME][PLAYERS_PER_TEAM]; // hits in a row

void mods_resetHotStreaks(void);

// Counts a finished at bat of the current batter. `result` is an AT_BAT_RESULT_*.
void mods_recordAtBat(int result);

// How hot the current batter is, 0 to HOT_LEVEL_ON_FIRE. g_Batter.hotLevel keeps it for the pitch and its replay.
int mods_getHotLevel(void);

// What the power of a charged swing is multiplied by.
f32 mods_getHotPower(void);

// Turns a solid hit of a hot batter a little towards the nearest gap between two outfielders.
void mods_aimHotHit(void);

#endif // !__GAME_MODS_HOT_STREAKS_H_
