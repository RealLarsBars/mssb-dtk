#ifndef __GAME_MODS_PINTHOUSE_H_
#define __GAME_MODS_PINTHOUSE_H_

#include "Dolphin/vec.h"
#include "mssbTypes.h"

// What moves in the Pianta Pinthouse (main/mods/new_parks.h). tools/mods/stadiums/pinthouse.py builds the park, and the
// places here are the ones in it.

// What the load function of a stadium does.
void pinthouse_load(void);

// The two coasters in the outfield gaps turn while the ball is live, and carry the fielders on them along: who runs with
// the turn is faster, who runs against it is slower, and the edge is faster than the middle.
void pinthouse_moveFielders(void);

// Whether a point is on the Green Monster, which is too high for a wall jump. Kongs can still climb it.
BOOL pinthouse_isMonster(const Vec* point);

// Asked in place of calling a home run, every frame until it is called. TRUE: one of the rowdy Piantas behind the
// bullpens is about to catch the ball and throw it back.
BOOL pinthouse_keepsHomeRun(BOOL hasLanded);

// Called when the bat has hit the ball. Does something only in a build with ROWDY_TEST.
void pinthouse_aimTestHit(void);

// The Pianta with the ball waits for somebody to be on first base, and then throws it there. The coasters turn a ball that
// rolls or bounces on them. Every frame of the ball.
void pinthouse_updateBall(void);

#endif // !__GAME_MODS_PINTHOUSE_H_
