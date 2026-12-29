#ifndef __MODS_STAT_BARS_H_
#define __MODS_STAT_BARS_H_

#include "game/character_stats.h"

#define MONTY_EXTRA_SPEED 10 // of Monty 70 Speed; his usual speed is 60

typedef struct StatBars {
    s32 batting;
    s32 pitching;
    s32 fielding;
    s32 running;
} StatBars;

// The four bars of a character's stat card, 1 to 10, worked out from the stats that the match uses. The game's own
// bars are typed in by hand and often don't agree with them. 10 is the best character of the game, and 1 the worst.
void statBars_get(const StatTable* stats, StatBars* bars);

// How good a batter is, from about 0.3 to 1.5.
f32 statBars_rateBatting(const StatTable* stats);

f32 statBars_ratePitching(const StatTable* stats); // from about 6.4 to 13.3
f32 statBars_rateFielding(const StatTable* stats); // from about 4.9 to 13.3

// How good the stats are for a FIELDING_POSITION: 10 is the best pitcher or fielder of the game.
f32 statBars_ratePosition(const StatTable* stats, s32 position);

// How much a star swing adds to how good a batter is, 0 to 0.17.
f32 statBars_rateStarSwing(const StatTable* stats);

#endif // !__MODS_STAT_BARS_H_
