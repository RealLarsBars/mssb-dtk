#include "main/mods/tournament.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mcard/mcard.h"
#include "main/mods/save_layout.h"
#include "main/mods/season_store.h"
#include "main/mods/series.h"
#include "string.h"

#define TOURNAMENT_MAGIC 'CUP2'

#define FEWEST_TEAMS 4
#define MOST_SIMULATED_RUNS 6

typedef struct TournamentBlock {
    u32 magic;
    u16 crc; // of the tournament
    u16 spare;
    Tournament tournament;
} TournamentBlock;

SAVE_CHECK_ROOM(TournamentBlock, SAVE_TOURNAMENT_ROOM);

Tournament tournament;
static BOOL isPlaying;
static BOOL hasChanged; // since it was saved
static BOOL isChosen;
static BOOL isSeasonWanted;
static u8 wantedTeams = FEWEST_TEAMS;
static BOOL areCardPacksWanted;

void tournament_setChosen(BOOL isIt) {
    isChosen = isIt;
}

int tournament_getWantedTeams(void) {
    return isChosen ? wantedTeams : 0;
}

void tournament_changeWantedTeams(void) {
    wantedTeams = FEWEST_TEAMS + TOURNAMENT_MOST_TEAMS - wantedTeams;
}

BOOL tournament_isSeason(void) {
    return isChosen && isSeasonWanted;
}

void tournament_setSeason(BOOL isIt) {
    isSeasonWanted = isIt;
}

BOOL tournament_areCardPacksWanted(void) {
    return areCardPacksWanted;
}

void tournament_changeCardPacks(void) {
    areCardPacksWanted = !areCardPacksWanted;
}

BOOL tournament_isOpen(void) {
    if (tournament_isSeason()) {
        return seasonStore_exists();
    }
    return tournament.teamCount != 0 && tournament.teamCount == tournament_getWantedTeams() &&
           tournament.hasCardPacks == areCardPacksWanted;
}

void tournament_start(int teamCount) {
    int i;

    tournament.teamCount = teamCount;
    tournament.hasCardPacks = areCardPacksWanted;
    tournament.isRewarded = FALSE;
    memset(tournament.games, 0, sizeof(tournament.games));
    for (i = 0; i < TOURNAMENT_MOST_GAMES; i++) {
        tournament.games[i].winner = TOURNAMENT_NOBODY;
    }
}

int tournament_getGameCount(void) {
    return tournament.teamCount - 1;
}

int tournament_getTeam(int game, int side) {
    int firstRoundGames = tournament.teamCount / 2;
    int earlier;

    if (game < firstRoundGames) {
        return 2 * game + side;
    }
    earlier = 2 * (game - firstRoundGames) + side;
    if (tournament.games[earlier].winner == TOURNAMENT_NOBODY) {
        return TOURNAMENT_NOBODY;
    }
    return tournament_getTeam(earlier, tournament.games[earlier].winner);
}

static BOOL isHuman(int team) {
    return tournament.teams[team].player == TOURNAMENT_PLAYER_HUMAN;
}

static void setResult(int game, int winner, int upperScore, int lowerScore) {
    TournamentGame* result = &tournament.games[game];

    result->winner = winner;
    result->score[0] = upperScore;
    result->score[1] = lowerScore;
    hasChanged = TRUE;
}

// A stronger CPU team scores more.
static void simulateGame(int game) {
    int runs[2];
    int side;

    for (side = 0; side < 2; side++) {
        runs[side] =
            randRangeInclusive(0, MOST_SIMULATED_RUNS) + tournament.teams[tournament_getTeam(game, side)].player;
    }
    if (runs[0] == runs[1]) {
        runs[randRangeInclusive(0, 1)]++;
    }
    setResult(game, runs[1] > runs[0], runs[0], runs[1]);
}

int tournament_getNextGame(void) {
    int game;

    for (game = 0; game < tournament_getGameCount(); game++) {
        if (tournament.games[game].winner != TOURNAMENT_NOBODY) {
            continue;
        }
        if (isHuman(tournament_getTeam(game, 0)) || isHuman(tournament_getTeam(game, 1))) {
            return game;
        }
        simulateGame(game);
    }
    return TOURNAMENT_NOBODY;
}

int tournament_getChampion(void) {
    int final = tournament_getGameCount() - 1;
    int winner = tournament.games[final].winner;

    return winner == TOURNAMENT_NOBODY ? TOURNAMENT_NOBODY : tournament_getTeam(final, winner);
}

// The side of the game that is the match's first team
static int getFirstSide(int game) {
    return isHuman(tournament_getTeam(game, 0)) ? 0 : 1;
}

int tournament_getMatchTeam(int matchTeam) {
    int game = tournament_getNextGame();

    return tournament_getTeam(game, getFirstSide(game) ^ matchTeam);
}

void tournament_noteChange(void) {
    hasChanged = TRUE;
}

void tournament_startGame(void) {
    isPlaying = TRUE;
}

BOOL tournament_isPlaying(void) {
    return isPlaying;
}

void tournament_endGame(int winner, int runs0, int runs1) {
    int scores[2];
    int game;
    int first;

    if (!isPlaying || (winner != 0 && winner != 1)) {
        return;
    }
    if (tournament_isSeason()) {
        seasonStore_endMatch(winner, runs0, runs1);
        return;
    }
    scores[0] = runs0;
    scores[1] = runs1;
    if (series_isOn()) {
        winner = series_getWinner();
        if (winner < 0) {
            return; // it goes on
        }
        scores[0] = series_getWins(0);
        scores[1] = series_getWins(1);
    }
    game = tournament_getNextGame();
    if (game == TOURNAMENT_NOBODY) {
        return;
    }
    first = getFirstSide(game);
    setResult(game, winner ^ first, scores[first], scores[first ^ 1]);
}

void tournament_stopGame(void) {
    isPlaying = FALSE;
}

// ---- The part of the save file ----

static u16 getCrc(TournamentBlock* block) {
    return mcardCrc16((u8*)&block->tournament, sizeof(block->tournament));
}

BOOL tournament_isSaveNeeded(void) {
    return hasChanged;
}

void tournament_store(u8* padding) {
    TournamentBlock* block = (TournamentBlock*)&padding[SAVE_TOURNAMENT_OFFSET];

    block->magic = TOURNAMENT_MAGIC;
    block->tournament = tournament;
    block->crc = getCrc(block);
    hasChanged = FALSE;
}

void tournament_load(u8* padding) {
    TournamentBlock* block = (TournamentBlock*)&padding[SAVE_TOURNAMENT_OFFSET];

    if (block->magic == TOURNAMENT_MAGIC && block->crc == getCrc(block)) {
        tournament = block->tournament;
        if (tournament.teamCount != 0) {
            wantedTeams = tournament.teamCount;
            areCardPacksWanted = tournament.hasCardPacks;
        }
    }
}
