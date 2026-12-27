#ifndef __GAME_MODS_PINTHOUSE_H_
#define __GAME_MODS_PINTHOUSE_H_

#include "Dolphin/vec.h"
#include "mssbTypes.h"

// What moves in the Pianta Pinthouse (main/mods/new_parks.h). tools/mods/stadiums/pinthouse.py builds the park, and the
// places here are the ones in it.

// What the load function of a stadium does.
void pinthouse_load(void);

// The coaster in center field turns. It makes a fielder who runs on it faster or slower, more so near its edge, and
// leaves one who stands on it alone.
void pinthouse_moveFielders(void);

// Whether a point is on the Green Monster, which is too high for a wall jump. Kongs can still climb it.
BOOL pinthouse_isMonster(const Vec* point);

#endif // !__GAME_MODS_PINTHOUSE_H_
