#ifndef __MODS_CAREER_STATS_H_
#define __MODS_CAREER_STATS_H_

#include "main/mcard/save.h"

// What every character has done in all finished games, for the teams that people played. It is kept in the save file.

typedef struct CareerStats {
    u16 games;
    u16 atBats;
    u16 hits;
    u16 homeRuns;
    u16 longestHomer; // in feet
    u16 runsBattedIn;
    u16 runs;
    u16 stolenBases;
    u16 bigPlays;
    u16 mvps;
    u16 pitchingWins;
    u16 outsPitched;
    u16 strikeouts; // as the pitcher
    u16 earnedRuns;
    u16 spare[2];
} CareerStats;

extern CareerStats careerStats[NUM_CHOOSABLE_CHARACTERS];

// Call it after adding a game to the totals.
void careerStats_noteNewGame(void);

// Whether games were added that aren't in the save file yet.
BOOL careerStats_isSaveNeeded(void);

// Hits in 1000 at bats, or -1 before the first at bat.
int careerStats_getAverage(int character);

// Writes an average like .312. A perfect one is 1.000.
void careerStats_writeAverage(int average, char* text);

void careerStats_store(SaveImage* save);
void careerStats_load(const SaveImage* save);

#endif // !__MODS_CAREER_STATS_H_
