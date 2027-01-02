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

// Manual fielder select, always on, with the rules of the Gecko code by PeacockSlayer and LittleCoaks: R picks the fielder
// who is closest to the ball at that moment, Y the pitcher and X the catcher. The pick holds until somebody has the ball.
// L or Z lets the game choose again (the code's notes say Z, but it reads L). Returns the picked fielder, or
// FIELDING_POSITION_NONE while the game chooses. Call it once per frame.
int mods_getPickedFielder(void);

#endif // !__GAME_MODS_FIELDING_MODS_H_
