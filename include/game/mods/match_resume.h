#ifndef __GAME_MODS_MATCH_RESUME_H_
#define __GAME_MODS_MATCH_RESUME_H_

#include "game/baserunning/runner_types.h"
#include "game/mods/doubles_turns.h"
#include "game/mods/hit_log.h"
#include "game/stats/at_bat_types.h"
#include "game/stats/result_stats.h"
#include "game/stats/score_types.h"
#include "main/team_management/roster_data.h"

// The part of an unfinished game (main/mods/resume_game.h) that the match has: how it stood before the last pitch.

typedef struct ResumeRunner {
    s8 rosterID; // -1: nobody
    s8 pitcher;  // who let them on base
    u8 isEarned;
    u8 spare;
} ResumeRunner;

typedef struct ResumeMatch {
    s8 lineups[TEAMS_PER_GAME][PLAYERS_PER_TEAM + 1][2]; // battingOrderAndPositionMapping
    u8 batters[TEAMS_PER_GAME];
    u8 stars[TEAMS_PER_GAME];
    u8 outs;
    u8 balls;
    u8 strikes;
    s8 placedRunner;
    u16 windSeed;
    u8 hotStreakHits[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    ResumeRunner runners[RUNNER_SLOT_COUNT - 1]; // from first base on
    BattingTurn battingTurns[TEAMS_PER_GAME];
    GameScoresControlsStruct scores;
    StoredInningInfo innings;
    StatsScreenScoresStruct screenScores;
    StatisticsBatter batting[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    StatisticsPitcher pitching[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    PitchingInfo pitchingInfo[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    PlayerAppearance appearances[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    PlateAppearanceRecord atBats[TEAMS_PER_GAME][100];
    HitLog hits[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
    AtBatNote notes[TEAMS_PER_GAME][PLAYERS_PER_TEAM][AT_BAT_NOTES];
} ResumeMatch;

// Keeps the match as it is, with the pitch just set up. The first pitch to a batter saves it too.
void matchResume_keep(void);

void matchResume_end(void); // the game is over

// If the match goes on with an unfinished game, these put it back: the players' stats after the mods have changed them, the
// teams and the inning before the game sets up the inning, and the runners and the count after that.
void matchResume_setStats(void);
void matchResume_setInning(void);
void matchResume_setPlay(void);

#endif // !__GAME_MODS_MATCH_RESUME_H_
