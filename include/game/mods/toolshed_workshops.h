#ifndef __GAME_MODS_TOOLSHED_WORKSHOPS_H_
#define __GAME_MODS_TOOLSHED_WORKSHOPS_H_

#include "game/mods/park_show.h"
#include "mssbTypes.h"

// The three Bro Workshops in the outfield wall of the Hammer Bros. Toolshed, and the planks on its foul lines. All that can be
// tuned is in game/mods/toolshed_config.h.
//
// Left field: a hit into one of the Fire Bros' furnaces shoots out of the chimney, down to the nearest outfielder, who
// bobbles the hot ball once or twice. Center field: on a hit in front of an outfielder, a tape measure yanks them back to the wall.
// Right field: every panel of the Boomerang Bros' wall sends the ball its own way. Over the edge of the roofs is a home run.

// Whether the workshops do anything but look good. The whole park asks here.
BOOL toolshed_hasHazards(void);

// Part of what the load function of the park does.
void workshops_load(void);

// Every frame, to move the tape and the fire around a hot ball.
void workshops_moveModels(int time);

// Fire or sparks that fly apart from a place (y up). least and most: how large they are.
void workshops_burst(const Vec* place, int count, int least, int most);

// Every frame of the ball, before it moves.
void workshops_updateBall(void);

// Whether a furnace has the ball.
BOOL workshops_hasBall(void);

// Every frame, after the fielders have moved.
void toolshed_moveFielders(void);

#if PARK_TEST
// Sends a test hit to one of the workshops.
void workshops_aimTestHit(int number);
#endif

#endif // !__GAME_MODS_TOOLSHED_WORKSHOPS_H_
