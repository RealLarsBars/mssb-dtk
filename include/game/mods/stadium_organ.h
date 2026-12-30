#ifndef __GAME_MODS_STADIUM_ORGAN_H_
#define __GAME_MODS_STADIUM_ORGAN_H_

#include "mssbTypes.h"

// The organist (MOD_STADIUM_ORGAN). With a runner on 2nd or 3rd, rally tunes take the place of the stadium's music between
// pitches. A new batter gets a short tune in some of the at bats that have no music, and so do some strikeouts. The game's
// own organ jingles stay off, and the organist plays in their place. A tune ends by itself or when the ball is hit.

// Call it every frame of a match.
void stadiumOrgan_update(void);

// TRUE while the organist has this at bat, so that the stadium's music stays off.
BOOL stadiumOrgan_hasAtBat(void);

BOOL stadiumOrgan_isPlaying(void);

// TRUE if the organist plays now or is about to, so that the stadium's music doesn't fade in first.
BOOL stadiumOrgan_isNext(void);

// Call it before one of the game's jingles (a MUSIC_TRACK). TRUE if it has to stay off.
BOOL stadiumOrgan_takeJingle(int track);

// TRUE for a sound effect (SFX_) that would play its own notes over the organist.
BOOL stadiumOrgan_mutes(int sound);

// Call it when an at bat ends. TRUE if a tune starts for a strikeout or still plays, so that there is no other sound.
BOOL stadiumOrgan_endAtBat(void);

#endif // !__GAME_MODS_STADIUM_ORGAN_H_
