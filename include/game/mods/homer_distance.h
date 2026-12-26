#ifndef __GAME_MODS_HOMER_DISTANCE_H_
#define __GAME_MODS_HOMER_DISTANCE_H_

// Works out where a ball that was just hit would come down with no walls or stands in the way.
void mods_measureHit(void);

// The longest home run of a player in this match, in feet. It is 0 without one, and afterwards.
int mods_takeLongestHomer(int team, int player);

// Remembers that distance, and shows it under the home run banner. Called when the banner opens.
void mods_showHomerDistance(void);

#endif // !__GAME_MODS_HOMER_DISTANCE_H_
