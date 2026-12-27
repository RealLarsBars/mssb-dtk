#ifndef __MODS_START_POINT_H_
#define __MODS_START_POINT_H_

#include "main/team_management/roster_data.h"

// Where the next Exhibition game starts: any inning, score, count and runners, such as those of a game that crashed. The
// players set it from the match settings (menus/mods_menu/start_point_menu.h). It counts for one game.

#define START_POINT_BASES 3 // first, second and third
#define START_POINT_NOBODY 0
#define START_POINT_MOST_RUNS 30

typedef struct StartPoint {
    u8 inning; // from 1
    u8 isBottom;
    u8 runs[TEAMS_PER_GAME];
    u8 batters[TEAMS_PER_GAME]; // who is up next, by their place in the batting order, from 1
    u8 runners[START_POINT_BASES]; // their places in the batting order, or START_POINT_NOBODY
    u8 outs;
    u8 balls;
    u8 strikes;
} StartPoint;

extern StartPoint startPoint;

// The team whose models are loaded at the start of a match. The game always takes the one that bats second.
extern u8 startPoint_fieldingTeam;

void startPoint_reset(void); // to the start of a normal game
BOOL startPoint_isSet(void); // it isn't a normal start

// The next or previous player for a base or for a team's turn at bat. Nobody is in two places at once.
void startPoint_changeRunner(int base, int direction, int battingTeam);
void startPoint_changeBatter(int team, int direction, int battingTeam);

// Call it when the other team is at bat, as the runners are on that team now.
void startPoint_checkRunners(int battingTeam);

// The CHAR_ID of a team's player, by their place in the batting order.
int startPoint_getCharacter(int team, int place);

#endif // !__MODS_START_POINT_H_
