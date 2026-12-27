#ifndef __GAME_MODS_MATCH_START_H_
#define __GAME_MODS_MATCH_START_H_

// Starts the game where the players set it to start (main/mods/start_point.h). The first one goes before the game sets up
// the inning, as that needs the team at bat, and the second one after it, as that clears the bases and the count.
void matchStart_setInning(void);
void matchStart_setBases(void);

#endif // !__GAME_MODS_MATCH_START_H_
