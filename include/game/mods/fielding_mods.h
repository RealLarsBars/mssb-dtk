#ifndef __GAME_MODS_FIELDING_MODS_H_
#define __GAME_MODS_FIELDING_MODS_H_

#include "mssbTypes.h"

// Always on, fixes a bug of the game: only the fielder that a throw is meant for can catch it, and only that fielder
// notices when it gets away. With nobody at the base the ball counted as thrown for the rest of the play, so no fielder
// could pick it up. Now a fielder who has started to cover the base gets the throw, and without one
// each runner gets a base (base_award.h). A throw to a cutoff man who isn't there is a loose ball.
void mods_followThrow(void);

// Always on, fixes a bug of the game: a dash belongs to the fielder who started it, so after a switch the new one
// couldn't dash until it had run out.
void mods_handOverDash(void);

#define MODS_FIELDER_KEPT (-1)

// Manual fielder select, always on: R picks who gets to the ball first and then the next one, Y the pitcher, X the
// catcher, and Z lets the game pick again. Until one of them is pressed, the game picks as it always did. Whether the
// player has picked a fielder, so that the game shouldn't.
// `fielder` becomes the one to switch to now, or MODS_FIELDER_KEPT.
BOOL mods_pickFielder(int* fielder);

#endif // !__GAME_MODS_FIELDING_MODS_H_
