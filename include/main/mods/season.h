#ifndef __MODS_SEASON_H_
#define __MODS_SEASON_H_

#include "main/mods/tournament.h"

// A season for one player, on the main menu's Tournament page: 8 teams play each other once or twice, and the best four
// play for the cup. The player's team is the first one. The games between CPU teams get a result right away. The
// screens are in menus/mods_menu/season_menu.h.

#define SEASON_TEAMS 8
#define SEASON_ROUND (SEASON_TEAMS - 1) // days until everyone has played everyone
#define SEASON_MOST_DAYS (2 * SEASON_ROUND)
#define SEASON_GAMES_PER_DAY (SEASON_TEAMS / 2)
#define SEASON_PLAYOFF_TEAMS 4
#define SEASON_PLAYOFF_GAMES (SEASON_PLAYOFF_TEAMS - 1) // the last one is the final
#define SEASON_NOT_PLAYED 0xFF

typedef struct SeasonGame {
    u8 runs[2]; // of the team that bats first and the one at home, or SEASON_NOT_PLAYED
} SeasonGame;

// What a player of the player's team has done this season
typedef struct SeasonStats {
    u16 atBats;
    u16 hits;
    u16 homeRuns;
    u16 runsBattedIn;
    u16 outsPitched;
    u16 earnedRuns;
    u16 strikeouts; // as the pitcher
} SeasonStats;

typedef struct Season {
    u8 dayCount;                    // SEASON_ROUND or SEASON_MOST_DAYS. 0: there is no season
    u8 day;                         // the next one. dayCount: the playoffs, or everything is over
    u8 seeds[SEASON_PLAYOFF_TEAMS]; // the best teams, once the playoffs begin
    u8 spare[2];
    TournamentTeam teams[SEASON_TEAMS];
    SeasonGame games[SEASON_MOST_DAYS][SEASON_GAMES_PER_DAY];
    SeasonGame playoffs[SEASON_PLAYOFF_GAMES];
    u8 spare2[2];
    SeasonStats stats[PLAYERS_PER_TEAM]; // in the order of the first team's players
} Season;

typedef struct SeasonRecord {
    int wins;
    int losses;
    int runsFor;
    int runsAgainst;
} SeasonRecord;

typedef enum _SEASON_PHASE {
    SEASON_PHASE_NONE,
    SEASON_PHASE_DAYS,
    SEASON_PHASE_SEMIFINAL,
    SEASON_PHASE_FINAL,
    SEASON_PHASE_OVER
} SEASON_PHASE;

extern Season season;

// Starts one with the teams that are in season.teams.
void season_start(int dayCount);
SEASON_PHASE season_getPhase(void); // of the player's next game

// The team that bats first (0) or is at home (1) in a game of a day
int season_getTeam(int day, int game, int side);
int season_getPlayoffTeam(int game, int side); // or TOURNAMENT_NOBODY

void season_getRecord(int team, SeasonRecord* record);
void season_getOrder(u8* teams); // SEASON_TEAMS of them, the best first
int season_getChampion(void);    // or TOURNAMENT_NOBODY

// The player's own game on a day, or the next one of all.
int season_getGame(int day);
int season_getOpponent(void);
BOOL season_isAtHome(void);
int season_getHomeStadium(void); // of the team that is at home in the next game

// By the match's teams, of which the player's is the first.
void season_endGame(int winner, int runs0, int runs1);
void season_addStats(int character, const SeasonStats* stats);

// An object of the save file (save_store.h).
int season_write(u8* bytes, int size);       // returns the size that it took, or 0 if there is no season
void season_read(const u8* bytes, int size); // ignores anything that isn't a whole season
BOOL season_isSaveNeeded(void);
void season_noteSaved(void);

#endif // !__MODS_SEASON_H_
