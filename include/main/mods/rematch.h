#ifndef __MODS_REMATCH_H_
#define __MODS_REMATCH_H_

#include "main/team_management/roster_data.h"

// Another Exhibition game right after one, with the same rules, stadium and controllers. The game goes back through the
// menu code to get there, as only that clears what the last match has loaded.
typedef enum _REMATCH {
    REMATCH_NONE,
    REMATCH_SAME_TEAMS,
    REMATCH_RANDOM_TEAMS,
    REMATCH_NEXT_GAME, // of a series (series.h)
    REMATCH_BRACKET    // no game yet: back to the bracket of the tournament (tournament.h)
} REMATCH;

// Asks for a rematch once the match has closed.
void rematch_request(REMATCH kind);

// Where the next game of a series is played: a STADIUM_ID, a new park or STADIUM_RANDOM (stadium_names.h).
void rematch_setStadium(int stadium);
int rematch_getStadium(void);

BOOL rematch_isRequested(void); // not for the bracket

// The kind of rematch that was asked for, which is then taken care of.
REMATCH rematch_take(void);

// Keeps the teams as they were picked, before the match and its mods change them.
void rematch_rememberTeams(void);
void rematch_restoreTeams(void);

// The teams that it keeps, by roster slot
const StatTable* rematch_getStats(int team, int slot);
const LineUpInfo* rematch_getLineup(void); // like lineUpInfoStruct

#endif // !__MODS_REMATCH_H_
