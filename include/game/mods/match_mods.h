#ifndef __GAME_MODS_MATCH_MODS_H_
#define __GAME_MODS_MATCH_MODS_H_

#include "mssbTypes.h"

#define EEPHUS_PITCH_SPEED 65

// Whether this is a baseball game, and not a minigame, practice or Toy Field.
BOOL mods_isMatch(void);

// Changes the tables that some mods work through. This file is loaded again for each match, so they start out normal.
void mods_changeMatchTables(void);

void mods_changeRosterStats(void);
void mods_setStartingStars(void);

// Puts a runner on second base when a half of an extra inning starts, if that rule is on.
void mods_placeExtraInningRunner(void);

// Whether this player is on base only because the rule put them there. They have no chemistry with the batter.
extern s8 placedRunner; // the roster ID of the extra innings' runner, or -1
BOOL mods_isPlacedRunner(int rosterID);

// Called when the next batter is up. A placed runner who bats is a normal player again.
void mods_startAtBat(void);

// Called before every pitch.
void mods_startPitch(void);

// Counts the time the pitcher waits. TRUE once the pitch clock runs out.
BOOL mods_isPitchClockUp(void);

// Whether the pitcher may start a pitch. Not while the batter is still in an early swing, when
// they could do nothing about it.
BOOL mods_canPitch(void);

// Whether the pitch that was just thrown is an eephus: a very slow pitch, thrown with Up held.
BOOL mods_isEephus(void);

BOOL mods_canBatterPause(void);

// Whether the corner infielders should run in for a bunt.
BOOL mods_isBuntDefenseCalled(void);

#endif // !__GAME_MODS_MATCH_MODS_H_
