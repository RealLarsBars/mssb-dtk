#ifndef __GAME_MODS_HOMER_DISTANCE_H_
#define __GAME_MODS_HOMER_DISTANCE_H_

// Works out where a ball that was just hit would come down with no walls or stands in the way.
void mods_measureHit(void);

// That distance, in feet.
int mods_getHitFeet(void);

// Remembers that distance, and shows it under the home run banner. Called when the banner opens.
void mods_showHomerDistance(void);

#endif // !__GAME_MODS_HOMER_DISTANCE_H_
