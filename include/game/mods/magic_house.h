#ifndef __GAME_MODS_MAGIC_HOUSE_H_
#define __GAME_MODS_MAGIC_HOUSE_H_

#include "C3/actor.h"
#include "mssbTypes.h"

// What moves in the Magikoopa Magic House (main/mods/new_parks.h). tools/mods/stadiums/magic_house.py builds the park, and
// the places here are the ones in it.

// What the load function of a stadium does.
void magicHouse_load(void);

// The hazards, all of which a hit has to find. Three spots in the outfield wall take the ball in for about a second, count
// as a hit off the wall, and give it back in their own way:
// - the pipe organ: short pipes drop the ball at the wall, middle ones blow it back to the infield, tall ones up in the air
// - the fireplace: out of the chimney, to a random place in left field
// - the wizard's hat: with two fakes, which are gone when a fielder touches them
// The fourth is the chandelier: when a ball hits it, the room is dark until the play is over.
// Every frame of the ball.
void magicHouse_updateBall(void);

// Around the drawing of each model of a park: what doesn't glow is hard to see in the dark.
void magicHouse_shadeModel(const ActorLayoutFile* layout, int model);
void magicHouse_endShade(void);

// Called when the bat has hit the ball. Does something only in a test build.
void magicHouse_aimTestHit(void);

#endif // !__GAME_MODS_MAGIC_HOUSE_H_
