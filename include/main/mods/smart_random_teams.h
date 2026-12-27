#ifndef __MODS_SMART_RANDOM_TEAMS_H_
#define __MODS_SMART_RANDOM_TEAMS_H_

#include "mssbTypes.h"

// Gives a randomly filled team the fielding positions that suit it best as a whole, then gives each character the
// colour with the best star swing. picked[slot] is TRUE for characters the player chose, which keep their colour.
void mods_arrangeRandomTeam(u8 team, const u8* picked);

// Fills players with the team, its random players changed so that it is about as good as the other team, or as a usual
// random team without an opponent to go by. It gets a strong pitcher if it had none. With Copies on, characters can come
// up more than once. picked is the same as above. The roster itself stays as it is.
void mods_chooseFairTeam(u8 team, const u8* picked, BOOL hasOpponent, s8* players);

// How well a character plays each FIELDING_POSITION, 0 to 10.
const u8* mods_getPositionRatings(s32 charID);

// What makes a team good, next to those ratings
#define PITCHER_WEIGHT 4 // a strong pitcher is worth more than their fielding elsewhere
#define BATTING_WEIGHT 12.0f // nine good batters are worth about as much as a good defense with a strong pitcher

// Random picks whose colour has a pop fly star swing bat right-handed. This returns the side a character bats from on
// this team (BATTING_HAND), which is defaultSide for everyone else.
s32 mods_getBattingSide(u8 team, s32 charID, s32 defaultSide);

// A character the player picks bats from its usual side.
void mods_clearBattingSide(u8 team, s32 charID);
void mods_resetBattingSides(u8 team);

#endif // !__MODS_SMART_RANDOM_TEAMS_H_
