#ifndef __GAME_MODS_LIVE_STATS_H_
#define __GAME_MODS_LIVE_STATS_H_

#include "mssbTypes.h"

// What the batter and the pitcher have done in this match, in the top right corner of the at bat display.

// Whether the at bat display has them, now that it opens.
BOOL liveStats_open(void);

// Call it every frame while it is open. `alpha` is the one of the display.
void liveStats_draw(int alpha);

#endif // !__GAME_MODS_LIVE_STATS_H_
