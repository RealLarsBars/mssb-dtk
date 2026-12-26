#ifndef __MODS_SMART_RANDOM_TEAMS_H_
#define __MODS_SMART_RANDOM_TEAMS_H_

#include "mssbTypes.h"

// Gives a randomly filled team the fielding positions that suit it best as a whole, then gives each character the
// colour that suits its position. picked[slot] is TRUE for characters the player chose, which keep their colour.
void mods_arrangeRandomTeam(u8 team, const u8* picked);

#endif // !__MODS_SMART_RANDOM_TEAMS_H_
