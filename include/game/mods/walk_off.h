#ifndef __GAME_MODS_WALK_OFF_H_
#define __GAME_MODS_WALK_OFF_H_

#include "mssbTypes.h"

// When the home team wins with its last hit: fireworks over the park, and a title with who did it and how. They show in
// the game's own celebration of the batter, and in the flight over the park that ends the game.

// The winning run has scored, and the results of the play are known.
void walkOff_start(void);

// Once a frame.
void walkOff_update(void);

#endif // !__GAME_MODS_WALK_OFF_H_
