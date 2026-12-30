#ifndef __MODS_SEASON_H_
#define __MODS_SEASON_H_

#include "main/mods/tournament.h"

// A season of 2 to 12 teams, on the main menu's Tournament page. Everyone in a group plays everyone else a number of times,
// and the best teams go on to the playoffs. Each person has a team and plays its games in any order. The games between CPU
// teams get a result by themselves. The teams are fixed, or everybody opens card packs during the season and builds a new
// team for each game. The screens are in menus/mods_menu/season_menu.h.

#define SEASON_MOST_TEAMS 12
#define SEASON_MOST_GROUPS 4
#define SEASON_FEWEST_IN_GROUP 3 // if there are more groups than one
#define SEASON_MOST_DAYS 33
#define SEASON_MOST_GAMES_PER_DAY 8 // with those in which somebody rests: two in each of four groups of three
#define SEASON_MOST_PLAYOFF_GAMES 14
#define SEASON_MOST_PACKS 28 // of a team
#define SEASON_PACK_CARDS 5
#define SEASON_TEAM_CARDS 15 // from which a team picks its nine
#define SEASON_NOT_PLAYED 0xFF

typedef enum _SEASON_PLAYOFFS {
    SEASON_PLAYOFFS_NONE, // the best record wins
    SEASON_PLAYOFFS_KNOCKOUT,
    SEASON_PLAYOFFS_LADDER, // the last two play, and each winner plays the next better team
    SEASON_PLAYOFFS_DOUBLE, // each team is only out after two losses
    SEASON_PLAYOFFS_COUNT
} SEASON_PLAYOFFS;

typedef struct SeasonRules {
    u8 teamCount; // 0: there is no season
    u8 groups;
    u8 rounds;       // how often everyone plays everyone in their group
    u8 playoffs;     // SEASON_PLAYOFFS
    u8 playoffTeams; // one of season_getPlayoffSizes
    u8 winsNeeded;   // in each round of the playoffs
    u8 hasCards;
    u8 firstPacks; // before the first game
    u8 packGames;  // a team gets a pack each time after so many of its games. 0: never
    u8 spare[3];
} SeasonRules;

typedef struct SeasonGame {
    u8 runs[2]; // of the team that bats first and the one at home, or SEASON_NOT_PLAYED
} SeasonGame;

typedef struct SeasonPlayoffGame {
    u8 wins[2]; // of the lower and the better team
    u8 runs[2]; // in the last game between them
} SeasonPlayoffGame;

// What a player of a team has done this season
typedef struct SeasonStats {
    u16 atBats;
    u16 hits;
    u16 homeRuns;
    u16 runsBattedIn;
    u16 outsPitched;
    u16 earnedRuns;
    u16 strikeouts; // as the pitcher
} SeasonStats;

typedef struct SeasonPack {
    u8 numbers[SEASON_PACK_CARDS];
    u8 kinds[2]; // three bits for each card
} SeasonPack;

// The cards that a team has pulled in this season. They aren't those of the profile.
typedef struct SeasonCards {
    SeasonPack packs[SEASON_MOST_PACKS];
    u8 players[SEASON_TEAM_CARDS]; // the team of the last game: places in all of its cards
    s8 order[PLAYERS_PER_TEAM];    // places in `players`
    u8 hasTeam;
} SeasonCards;

typedef struct SeasonTeam {
    char name[SAVED_TEAM_NAME_LENGTH + 1];
    u8 player;   // TOURNAMENT_PLAYER
    u8 owner;    // the profile plus 1, or 0 for a guest
    u8 packs;    // that it has opened
    u8 newPacks; // that wait to be opened
    u8 spare[3];
    union {
        struct {
            SavedTeam team;
            SeasonStats stats[PLAYERS_PER_TEAM]; // in the order of the team's players
        } fixed;
        SeasonCards cards;
    } u;
} SeasonTeam;

typedef struct Season {
    SeasonRules rules;
    u8 day; // the chosen game: its day, which doesn't matter in the playoffs, and its number there
    u8 game;
    u8 firstSide;    // the side of it that is the match's first team
    u8 isInPlayoffs; // or they are over
    u8 isRewarded;   // the profiles have what they won
    u8 spare[3];
    u8 seeds[SEASON_MOST_TEAMS]; // the teams from the best down, once the playoffs begin
    SeasonGame games[SEASON_MOST_DAYS][SEASON_MOST_GAMES_PER_DAY];
    SeasonPlayoffGame playoffs[SEASON_MOST_PLAYOFF_GAMES];
    SeasonTeam teams[SEASON_MOST_TEAMS]; // the first group's, then the next one's
} Season;

typedef struct SeasonRecord {
    int wins;
    int losses;
    int runsFor;
    int runsAgainst;
} SeasonRecord;

typedef enum _SEASON_PHASE {
    SEASON_PHASE_NONE,
    SEASON_PHASE_GAMES,
    SEASON_PHASE_PLAYOFFS,
    SEASON_PHASE_OVER
} SEASON_PHASE;

extern Season season;

// Starts one with the rules and teams that are in `season`.
void season_start(void);
SEASON_PHASE season_getPhase(void);

// ---- The rules, also of a season that hasn't started ----

int season_getGroupSize(const SeasonRules* rules, int group);
int season_getFirstTeam(const SeasonRules* rules, int group);
int season_getGroup(const SeasonRules* rules, int team);
int season_getDays(const SeasonRules* rules); // with an odd number of teams, somebody rests every day
const u8* season_getPlayoffSizes(int playoffs, int* count); // how many teams it can have, from the fewest up

// ---- Who plays whom ----

// The team that bats first (0) or is at home (1) in a game of a day, or TOURNAMENT_NOBODY if there is no such game
int season_getTeam(int day, int game, int side);

int season_getPlayoffGames(void);
int season_getPlayoffSource(int game, int side); // one of the below
int season_getPlayoffTeam(int game, int side); // or TOURNAMENT_NOBODY while an earlier game decides that. 1 is the better one
int season_getPlayoffWinner(int game);         // a side, or TOURNAMENT_NOBODY

#define SEASON_WINNER_OF 0x10 // + a game. A lower number is a place in `seeds`
#define SEASON_LOSER_OF 0x20

// ---- The table ----

void season_getSeeds(u8* teams); // all teams, as they would go to the playoffs now
void season_getRecord(int team, SeasonRecord* record);
void season_getGroupOrder(int group, u8* teams); // the best first
void season_getPlaces(u8* teams);                // all teams, at the end

// ---- The chosen game ----

// Goes on to the next (1) or the last (-1) game that a person has to play. FALSE: there is no other one
BOOL season_moveChoice(int direction);
BOOL season_chooseGame(int day, int game); // FALSE: it has its result already

// Its teams as the match has them. A person is always the match's first team.
int season_getMatchTeam(int matchTeam);
BOOL season_isAtHome(int matchTeam);
int season_getHomeStadium(void);

// By the match's teams
void season_endGame(int winner, int runs0, int runs1);
void season_addStats(int matchTeam, int character, const SeasonStats* stats);

// ---- The save file ----

void season_noteChange(void); // call it after changing `season`
BOOL season_isSaveNeeded(void);
void season_noteSaved(void);
int season_write(u8* bytes, int size); // returns how much it wrote, or 0 if there is no season
void season_read(const u8* bytes, int size);

#endif // !__MODS_SEASON_H_
