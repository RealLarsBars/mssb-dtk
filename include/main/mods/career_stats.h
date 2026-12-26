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

// The rest of the stats. It was added later, so it repeats the totals that its averages need.
typedef struct CareerDetails {
    u32 totalHitSpeed; // the speeds are in tenths of a mile per hour
    u16 topHitSpeed;
    u16 ballsInPlay; // without bunts
    u16 hardHits;
    u16 plateAppearances;
    u16 atBats;
    u16 hits;
    u16 doubles;
    u16 triples;
    u16 homeRuns;
    u16 walks;
    u16 hitByPitch;
    u16 strikeouts;
    u16 sacFlies;
    u16 doublePlays;
    u16 atBatsInScoringPosition; // with a runner on 2nd or 3rd
    u16 hitsInScoringPosition;
    u16 starHits;

    u16 fieldingPlays;
    u16 errors;

    u16 losses;
    u16 saves;
    u16 completeGames;
    u16 shutouts;
    u16 outsPitched;
    u16 pitcherStrikeouts;
    u16 walksAllowed;
    u16 battersHit;
    u16 hitsAllowed;
    u16 homeRunsAllowed;
    u16 battersFaced;
    u16 pitches;
    u16 topPitchSpeed;
    u16 spare[6];
} CareerDetails;

extern CareerStats careerStats[NUM_CHOOSABLE_CHARACTERS];
extern CareerDetails careerDetails[NUM_CHOOSABLE_CHARACTERS];

// Call it after adding a game to the totals.
void careerStats_noteNewGame(void);

// Whether games were added that aren't in the save file yet.
BOOL careerStats_isSaveNeeded(void);

// Hits in 1000 at bats, or -1 before the first at bat.
int careerStats_getAverage(int character);

// Writes thousandths like .312 or 1.000.
void careerStats_writeAverage(int average, char* text);

void careerStats_store(SaveImage* save);
void careerStats_load(const SaveImage* save);

#endif // !__MODS_CAREER_STATS_H_
