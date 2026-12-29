#ifndef __GAME_MODS_STARTING_LINEUPS_H_
#define __GAME_MODS_STARTING_LINEUPS_H_

#include "mssbTypes.h"

// The flight over the park that opens a game: first a tour of the park alone, then both teams' batting orders side by
// side. They take the place of the two large team logos. A button ends the tour, and the next one starts the match.

BOOL startingLineups_isUsed(void);
void startingLineups_show(void);
BOOL startingLineups_updateTour(void);

#endif // !__GAME_MODS_STARTING_LINEUPS_H_
