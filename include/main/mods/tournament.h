#ifndef __MODS_TOURNAMENT_H_
#define __MODS_TOURNAMENT_H_

#include "main/mods/saved_teams.h"

// A knockout tournament of 4 or 8 teams, which has its own button on the main menu. The players play their own games, and the ones
// between two CPU teams get a result right away. The screens are in menus/mods_menu/tournament_menu.h.

#define TOURNAMENT_MOST_TEAMS 8
#define TOURNAMENT_MOST_GAMES (TOURNAMENT_MOST_TEAMS - 1)
#define TOURNAMENT_NOBODY (-1)

// Who plays a team
typedef enum _TOURNAMENT_PLAYER {
    TOURNAMENT_PLAYER_HUMAN,
    TOURNAMENT_PLAYER_CPU_WEAK,
    TOURNAMENT_PLAYER_CPU_NORMAL,
    TOURNAMENT_PLAYER_CPU_STRONG,
    TOURNAMENT_PLAYER_COUNT
} TOURNAMENT_PLAYER;

typedef struct TournamentTeam {
    u8 player; // TOURNAMENT_PLAYER
    u8 owner; // the profile plus 1, or 0 for a guest
    u32 kinds; // with card packs, as cardPacks_getTeam gives them
    SavedTeam team;
} TournamentTeam;

// The games go by round: the first round from the top down, and so on. The last one is the final.
typedef struct TournamentGame {
    s8 winner;   // 0 or 1 for the upper or lower team, or TOURNAMENT_NOBODY before the game
    u8 score[2]; // of the upper and lower team: runs, or wins in a series
    u8 spare;
} TournamentGame;

typedef struct Tournament {
    u8 teamCount;   // 0: there is none
    u8 hasCardPacks; // the teams are from card packs
    u8 isRewarded; // the profiles have what they won
    u8 spare;
    TournamentTeam teams[TOURNAMENT_MOST_TEAMS];
    TournamentGame games[TOURNAMENT_MOST_GAMES];
} Tournament;

extern Tournament tournament;

// Whether the players came in by the tournament's button or by Play Ball's.
void tournament_setChosen(BOOL isChosen);

// How many teams the players want. 0: none, they came in by Play Ball.
int tournament_getWantedTeams(void);
void tournament_changeWantedTeams(void); // 4 to 8 and back

// Whether the players want a season (season.h) instead. A game of it is a tournament game for everything below that has no
// number of a game.
BOOL tournament_isSeason(void);
void tournament_setSeason(BOOL isIt);

BOOL tournament_areCardPacksWanted(void);
void tournament_changeCardPacks(void);

// Whether a tournament like that is going on or over.
BOOL tournament_isOpen(void);

// Starts one with the teams that are in tournament.teams.
void tournament_start(int teamCount);

int tournament_getGameCount(void);

// The team at the upper or lower side (0 or 1) of a game, or TOURNAMENT_NOBODY while an earlier game decides that.
int tournament_getTeam(int game, int side);

// The next game that somebody has to play, or TOURNAMENT_NOBODY once it's over. Gives the CPU games before it a result.
int tournament_getNextGame(void);

// The team that has won it, or TOURNAMENT_NOBODY.
int tournament_getChampion(void);

// The next game between two sides, as the match has them. A player is always the match's first team.
int tournament_getMatchTeam(int matchTeam);
void tournament_noteChange(void);
void tournament_startGame(void);
BOOL tournament_isPlaying(void); // from then on until the players are back in the menus
void tournament_endGame(int winner, int runs0, int runs1); // by the match's teams
void tournament_stopGame(void);

// `padding` is the one of the SaveImage.
BOOL tournament_isSaveNeeded(void);
void tournament_store(u8* padding);
void tournament_load(u8* padding);

#endif // !__MODS_TOURNAMENT_H_
