#ifndef __GAME_MODS_HAZARDS_OFF_H_
#define __GAME_MODS_HAZARDS_OFF_H_

#include "mssbTypes.h"

// Whether this is a baseball game without hazards.
BOOL mods_areHazardsOff(void);

// Takes everything out of the stadium that a ball or a player can run into. Called when the stadium has been set up.
void mods_removeHazards(void);

#endif // !__GAME_MODS_HAZARDS_OFF_H_
