#ifndef __GAME_MODS_STARTING_LINEUPS_H_
#define __GAME_MODS_STARTING_LINEUPS_H_

#include "mssbTypes.h"

// The flight over the park that opens a game: first a tour of the park alone, then both teams' batting orders side by
// side. They take the place of the two large team logos. A button ends the tour, and the next one starts the match.

BOOL startingLineups_isUsed(void);
void startingLineups_show(void);
BOOL startingLineups_updateTour(void);

// The batting order of a side (0 is the visitors) in its window, with everybody's position. `chosen` is the place in the
// order that is lit up, or 0.
#define LINEUP_LEFT_X 14.0f
#define LINEUP_RIGHT_X 326.0f
void startingLineups_drawSide(int side, f32 x, f32 y, int chosen);

void startingLineups_drawLogo(int side, f32 centerX, f32 centerY, f32 scale);

#endif // !__GAME_MODS_STARTING_LINEUPS_H_
