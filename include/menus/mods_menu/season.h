#ifndef __MENUS_MODS_MENU_SEASON_H_
#define __MENUS_MODS_MENU_SEASON_H_

#include "main/mods/recent_games.h"

// The rules and the course of a season.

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
extern SeasonExtras seasonExtras;

// Takes it from the store, with the result of the last match. Everything that starts to use the season calls it first.
void season_load(void);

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
SEASON_ROUND season_getRound(int game);
int season_getWinsNeeded(int game);
int season_getPlayoffWins(int game, int side); // SeasonPlayoffGame can have more for the winner
int season_countPlayoffGames(int game);        // that they have played so far

#define SEASON_WINNER_OF 0x10 // + a game. A lower number is a place in `seeds`
#define SEASON_LOSER_OF 0x20

// Where a game is played. All stadiums take turns, in another order in each season. In a round of the playoffs that takes more
// than one win, each game has another one. `day` doesn't matter there.
int season_getStadium(BOOL isPlayoff, int day, int game);

// ---- Trades ----

SEASON_TRADES season_getTrades(const SeasonRules* rules);
int season_getTradeDays(const SeasonRules* rules); // how many days come before the deadline, or 0 if nobody can trade

// The teams play in any order, so the deadline has passed once all games up to it are over, or anybody plays a later one.
BOOL season_canTrade(void);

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
int season_getMatchStadium(void);

// Puts the season's rules for the chosen game in the mods, until the players are back in the main menu. Call it before the
// match gets its settings.
void season_useRules(void);

// Leaves the season and the chosen game for the match.
void season_startMatch(void);

// Ends the chosen game without a match. The runs are by the match's teams, and not the same.
void season_simulateGame(u8* runs); // only makes them up
void season_endByHand(int runs0, int runs1, BOOL isSkipped); // isSkipped: nobody has played it anywhere

// Ends it with a game from outside of the season. isSwapped: its first team is the match's second one
void season_importGame(const RecentGame* game, BOOL isSwapped);
BOOL season_isImported(u32 id);

// How many of the games of people weren't skipped, out of 100. 0 only if all of them were
int season_getPlayedShare(void);

void season_keep(void); // call it after changing `season` or `seasonExtras`
void season_dropProfile(int profile); // when it gets deleted. A guest has its team from then on

#endif // !__MENUS_MODS_MENU_SEASON_H_
