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

// How a time at bat ended, the way a scorer writes it: the kind, and the numbers of the fielders who had the ball on the
// way to the out (1 is the pitcher, 9 is right field).
#define AT_BAT_NOTES 8 // of each player: the last ones
#define AT_BAT_NOTE_FIELDERS 4
#define AT_BAT_NOTE_LENGTH 16 // "DP 1-6-4-3"

typedef struct AtBatNote {
    u8 kind; // AT_BAT_RESULT
    u8 count;
    u8 fielders[2]; // two in each
} AtBatNote;

// The note of time at bat n is at n % AT_BAT_NOTES.
extern AtBatNote atBatNotes[TEAMS_PER_GAME][PLAYERS_PER_TEAM][AT_BAT_NOTES];

extern HitLog hitLog[TEAMS_PER_GAME][PLAYERS_PER_TEAM];

void hitLog_reset(void);

// Remembers the ball's speed off the bat, until it is known what came of the hit.
void hitLog_measure(void);

// Of the last ball that was hit: its speed off the bat, in tenths of a mile per hour, and how steeply it went up, in degrees.
int hitLog_getSpeed(void);
int hitLog_getAngle(void);

// Notes how the at bat ended, and adds that hit to the batter's log if it did so. Bunts don't count as hits here.
// `fielder` is who fielded or caught the ball.
void hitLog_endAtBat(int rosterID, int result, int fielder);

void hitLog_addHomer(int feet);

// Writes how time at bat `atBat` (from 0) of a player of this match ended: "6-3", "F8", "K", "2B". Returns its end.
char* hitLog_writeAtBat(int team, int player, int atBat, char* text);

#endif // !__GAME_MODS_HIT_LOG_H_
