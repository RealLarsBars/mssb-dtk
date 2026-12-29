#ifndef __GAME_MODS_MATCH_START_H_
#define __GAME_MODS_MATCH_START_H_

#include "mssbTypes.h"

// Starts the game where the players set it to start (main/mods/start_point.h). The first one goes before the game sets up
// the inning, as that needs the team at bat, and the second one after it, as that clears the bases and the count.
void matchStart_setInning(void);
void matchStart_setBases(void);

// A match that starts in a later inning or goes on has music for its first batter, even with outs. In the middle of an
// inning, the game only has some with no outs or after hits in a row.
void matchStart_noteBatter(void);
BOOL matchStart_isFirstBatterUp(void);

#endif // !__GAME_MODS_MATCH_START_H_
