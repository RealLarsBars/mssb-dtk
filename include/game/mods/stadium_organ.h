#ifndef __GAME_MODS_STADIUM_ORGAN_H_
#define __GAME_MODS_STADIUM_ORGAN_H_

#include "mssbTypes.h"

// The organist (MOD_STADIUM_ORGAN). With a runner on 2nd or 3rd, rally tunes take the place of the stadium's music between
// pitches. A new batter gets a short tune in some of the at bats that have no music, and so do some strikeouts.

// Call it every frame of a match.
void stadiumOrgan_update(void);

// TRUE while the organist has this at bat, so that the stadium's music stays off.
BOOL stadiumOrgan_hasAtBat(void);

// Call it when an at bat ends. TRUE if a tune starts for a strikeout.
BOOL stadiumOrgan_endAtBat(void);

#endif // !__GAME_MODS_STADIUM_ORGAN_H_
