#ifndef __GAME_MODS_DUGOUT_PLAYERS_H_
#define __GAME_MODS_DUGOUT_PLAYERS_H_

#include "Dolphin/mtx.h"
#include "Dolphin/vec.h"
#include "mssbTypes.h"

// The players of both teams as paper cutouts in the dugouts: the home team's on the side of first base. They hop when
// their team hits a home run or wins. tools/mods/dugouts/dugout_players.py makes the pictures.

// Called when a stadium starts to load.
void dugoutPlayers_startLoading(void);

// Called every frame after that. TRUE once the pictures are there.
BOOL dugoutPlayers_load(void);

// Whether there is anything to draw.
BOOL dugoutPlayers_isUsed(void);

// Called once a frame.
void dugoutPlayers_update(void);

// Draws them, after the stadium.
void dugoutPlayers_draw(MtxPtr view, const Vec* eye);

#endif // !__GAME_MODS_DUGOUT_PLAYERS_H_
