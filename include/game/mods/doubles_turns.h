#ifndef __GAME_MODS_DOUBLES_TURNS_H_
#define __GAME_MODS_DOUBLES_TURNS_H_

#include "mssbTypes.h"

// Whose turn it is in Doubles (main/mods/doubles.h).
// At bat, teammates take turns every batter, and the batter also runs the bases.
// In the field, the jobs move to the next player every inning. With two players, one pitches and the other has every
// fielder once the ball is live. With three, the infield and the outfield have a player each. A fourth player rests.

typedef struct BattingTurn {
    int batterCount; // of the team so far, without the one who is up
    int batter;      // who is up, or was last: roster ID
} BattingTurn;

extern BattingTurn doublesBattingTurns[TEAMS_PER_GAME];

void doubles_resetTurns(void);

// Called when a batter comes up.
void doubles_countBatter(void);

// Hands each team's controls to the player whose turn it is. Called every frame, before the match reads them.
void doubles_takeTurns(void);

// The controller to show for a team at bat or in the field: its batter or its pitcher.
int doubles_getTurnPort(int team);

#endif // !__GAME_MODS_DOUBLES_TURNS_H_
