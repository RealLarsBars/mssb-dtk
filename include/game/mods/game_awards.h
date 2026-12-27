#ifndef __GAME_MODS_GAME_AWARDS_H_
#define __GAME_MODS_GAME_AWARDS_H_

#include "mssbTypes.h"

// The awards of the game: its best hitter, pitcher and glove, on three cards under the MVP banner.

// Call it every frame of the banner. `newButtons` are this frame's buttons. TRUE once the player has read them, or if
// nobody earned any.
BOOL gameAwards_show(u32 newButtons);

typedef enum _GAME_AWARD { AWARD_HITTER, AWARD_PITCHER, AWARD_GLOVE, AWARD_COUNT } GAME_AWARD;

typedef struct AwardWinner {
    s8 team; // -1: nobody earned it
    s8 player;
} AwardWinner;

void gameAwards_find(GAME_AWARD award, AwardWinner* winner);

#endif // !__GAME_MODS_GAME_AWARDS_H_
