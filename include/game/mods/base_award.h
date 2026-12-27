#ifndef __GAME_MODS_BASE_AWARD_H_
#define __GAME_MODS_BASE_AWARD_H_

#include "mssbTypes.h"

// A throw to a base that nobody covers ends the play, and each runner gets one base more than the last one they reached.

// FALSE if there is nothing to give: nobody is on the bases, the side is out, or a walk still has to be settled.
BOOL baseAward_give(void);

// Whether the dead ball is such a throw, and not one that left the field.
BOOL baseAward_isGiven(void);

// The runner slot of who gets the base, or -1.
int baseAward_getRunner(int base);

#endif // !__GAME_MODS_BASE_AWARD_H_
