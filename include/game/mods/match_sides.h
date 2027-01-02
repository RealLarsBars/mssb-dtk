#ifndef __GAME_MODS_MATCH_SIDES_H_
#define __GAME_MODS_MATCH_SIDES_H_

#include "mssbTypes.h"

// X in the pause menu of an Exhibition match opens the Switch Sides page (main/mods/side_switch.h). The match goes on with
// the new sides from the next pitch.

BOOL matchSides_isUsed(void);
BOOL matchSides_isOpen(void);
void matchSides_startPause(void);  // when the pause menu opens
BOOL matchSides_updatePause(void); // TRUE: the pause menu waits

#endif // !__GAME_MODS_MATCH_SIDES_H_
