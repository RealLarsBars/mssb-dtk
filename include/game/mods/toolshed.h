#ifndef __GAME_MODS_TOOLSHED_H_
#define __GAME_MODS_TOOLSHED_H_

#include "mssbTypes.h"

// What moves in the Hammer Bros. Toolshed (main/mods/new_parks.h). tools/mods/stadiums/toolshed.py builds the park, and the
// places here are the ones in it.

// What the load function of a stadium does.
void toolshed_load(void);

// The trick arches in the brick wall: a hit that goes into one of them comes out of another one, where a lamp has been on
// for about a second. A home run that goes straight into the bay is a splash hit, which the sign on that wall counts.
// Every frame of the ball.
void toolshed_updateBall(void);

// Called when the bat has hit the ball. Does something only in a test build.
void toolshed_aimTestHit(void);

#endif // !__GAME_MODS_TOOLSHED_H_
