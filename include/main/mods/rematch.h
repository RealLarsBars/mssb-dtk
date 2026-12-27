#ifndef __MODS_REMATCH_H_
#define __MODS_REMATCH_H_

#include "mssbTypes.h"

// Another Exhibition game right after one, with the same rules, stadium and controllers. The game goes back through the
// menu code to get there, as only that clears what the last match has loaded.
typedef enum _REMATCH {
    REMATCH_NONE,
    REMATCH_SAME_TEAMS,
    REMATCH_RANDOM_TEAMS,
    REMATCH_NEXT_GAME // of a series (series.h)
} REMATCH;

// Asks for a rematch once the match has closed.
void rematch_request(REMATCH kind);
BOOL rematch_isRequested(void);

// The kind of rematch that was asked for, which is then taken care of.
REMATCH rematch_take(void);

// Keeps the teams as they were picked, before the match and its mods change them.
void rematch_rememberTeams(void);
void rematch_restoreTeams(void);

#endif // !__MODS_REMATCH_H_
