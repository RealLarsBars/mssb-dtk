#ifndef __GAME_MODS_HIT_LOG_H_
#define __GAME_MODS_HIT_LOG_H_

#include "mssbTypes.h"

// What the game's own stats leave out about the balls that each player of this match put in play. Speeds are in tenths of
// a mile per hour, and distances in feet.
typedef struct HitLog {
    int count;
    int hardCount; // at 95 mph or more
    int totalSpeed;
    int topSpeed;
    int longestHomer;
    int grandSlams;
} HitLog;

extern HitLog hitLog[TEAMS_PER_GAME][PLAYERS_PER_TEAM];

void hitLog_reset(void);

// Remembers the ball's speed off the bat, until it is known what came of the hit.
void hitLog_measure(void);

// Of the last ball that was hit: its speed off the bat, in tenths of a mile per hour, and how steeply it went up, in degrees.
int hitLog_getSpeed(void);
int hitLog_getAngle(void);

// Adds that hit to the batter's log if it ended the at bat. Bunts don't count.
void hitLog_endAtBat(int rosterID, int result);

void hitLog_addHomer(int feet);

#endif // !__GAME_MODS_HIT_LOG_H_
