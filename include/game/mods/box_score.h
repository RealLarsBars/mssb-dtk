#ifndef __GAME_MODS_BOX_SCORE_H_
#define __GAME_MODS_BOX_SCORE_H_

#include "mssbTypes.h"

// The full box score, in place of the game's stat book: all nine players of a team at once, on three pages.
// The team and the page are g_GameLogic's scoreBook_teamDisplayed and scoreBook_batter_pitcherStatsDisplayed.

BOOL boxScore_isUsed(void);
int boxScore_getLastPage(void);

// It closes itself when the end of the game leaves it.
void boxScore_open(void);

#endif // !__GAME_MODS_BOX_SCORE_H_
