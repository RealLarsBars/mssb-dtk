#ifndef __MODS_SMART_RANDOM_TEAMS_H_
#define __MODS_SMART_RANDOM_TEAMS_H_

#include "mssbTypes.h"

// Gives a randomly filled team the fielding positions that suit it best as a whole, then gives each character the
// colour with the best star swing. picked[slot] is TRUE for characters the player chose, which keep their colour.
void mods_arrangeRandomTeam(u8 team, const u8* picked);

// A strong pitcher who isn't taken, for a team that has none, or CHAR_ID_NONE.
E(s32, CHAR_ID) mods_chooseMissingPitcher(u8 team);

// Random picks whose colour has a pop fly star swing bat right-handed. This returns the side a character bats from on
// this team (BATTING_HAND), which is defaultSide for everyone else.
s32 mods_getBattingSide(u8 team, s32 charID, s32 defaultSide);

// A character the player picks bats from its usual side.
void mods_clearBattingSide(u8 team, s32 charID);
void mods_resetBattingSides(u8 team);

#endif // !__MODS_SMART_RANDOM_TEAMS_H_
