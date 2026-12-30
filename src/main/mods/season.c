#include "main/mods/season.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mcard/mcard.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define SEASON_MAGIC 'SSN1'
#define MOST_SIMULATED_RUNS 6
#define MOST_RUNS (SEASON_NOT_PLAYED - 1)
#define FINAL (SEASON_PLAYOFF_GAMES - 1)

typedef struct SeasonBlock {
    u32 magic;
    u16 crc; // of the season
    u16 spare;
    Season season;
} SeasonBlock;

SAVE_CHECK_ROOM(SeasonBlock, 0x2000); // a block of the save file

Season season;
static BOOL hasChanged; // since it was saved

// ---- Who plays whom ----

// The last team stays where it is, and each day the others move on by one around it.
int season_getTeam(int day, int game, int side) {
    int turn = day % SEASON_ROUND;
    BOOL isSwapped = ((day / SEASON_ROUND) ^ (game == 0 ? turn : game)) & 1;

    if (game == 0) {
        return side ^ isSwapped ? SEASON_TEAMS - 1 : turn;
    }
    return (side ^ isSwapped ? turn + SEASON_ROUND - game : turn + game) % SEASON_ROUND;
}

static BOOL isPlayed(const SeasonGame* game) {
    return game->runs[0] != SEASON_NOT_PLAYED;
}

static int getWinner(const SeasonGame* game) {
    return game->runs[1] > game->runs[0];
}

// The best team plays the fourth, and the second the third. The better one is at home.
int season_getPlayoffTeam(int game, int side) {
    if (season.day < season.dayCount) {
        return TOURNAMENT_NOBODY;
    }
    if (game == FINAL) {
        // Without looking who was better before: the first semifinal's winner is at home.
        int semifinal = side ^ 1;

        return isPlayed(&season.playoffs[semifinal])
                   ? season_getPlayoffTeam(semifinal, getWinner(&season.playoffs[semifinal]))
                   : TOURNAMENT_NOBODY;
    }
    return season.seeds[side == 1 ? game : SEASON_PLAYOFF_TEAMS - 1 - game];
}

int season_getGame(int day) {
    int game = 0;

    while (game < SEASON_GAMES_PER_DAY - 1 && season_getTeam(day, game, 0) != 0 && season_getTeam(day, game, 1) != 0) {
        game++;
    }
    return game;
}

// The player's next playoff game, or TOURNAMENT_NOBODY.
static int getPlayoffGame(void) {
    int i;

    for (i = 0; i < SEASON_PLAYOFF_GAMES; i++) {
        if (!isPlayed(&season.playoffs[i]) && (season_getPlayoffTeam(i, 0) == 0 || season_getPlayoffTeam(i, 1) == 0)) {
            return i;
        }
    }
    return TOURNAMENT_NOBODY;
}

SEASON_PHASE season_getPhase(void) {
    int game;

    if (season.dayCount == 0) {
        return SEASON_PHASE_NONE;
    }
    if (season.day < season.dayCount) {
        return SEASON_PHASE_DAYS;
    }
    game = getPlayoffGame();
    return game == TOURNAMENT_NOBODY ? SEASON_PHASE_OVER : game == FINAL ? SEASON_PHASE_FINAL : SEASON_PHASE_SEMIFINAL;
}

static int getNextTeam(int side) {
    if (season.day < season.dayCount) {
        return season_getTeam(season.day, season_getGame(season.day), side);
    }
    return season_getPlayoffTeam(getPlayoffGame(), side);
}

BOOL season_isAtHome(void) {
    return getNextTeam(1) == 0;
}

int season_getOpponent(void) {
    return getNextTeam(!season_isAtHome());
}

int season_getHomeStadium(void) {
    switch (SAVED_TEAM_CAPTAIN(&season.teams[getNextTeam(1)].team)) {
        case CHAR_ID_PEACH:
        case CHAR_ID_DAISY:
            return STADIUM_ID_PEACH_GARDEN;
        case CHAR_ID_WARIO:
        case CHAR_ID_WALUIGI:
            return STADIUM_ID_WARIO_PALACE;
        case CHAR_ID_YOSHI:
        case CHAR_ID_BIRDO:
            return STADIUM_ID_YOHSI_PARK;
        case CHAR_ID_DK:
        case CHAR_ID_DIDDY:
            return STADIUM_ID_DK_JUNGLE;
        case CHAR_ID_BOWSER:
        case CHAR_ID_BOWSERJR:
            return STADIUM_ID_BOWSERS_CASTLE;
        default:
            return STADIUM_ID_MARIO_STADIUM;
    }
}

// ---- The table ----

void season_getRecord(int team, SeasonRecord* record) {
    int day;
    int i;
    int side;

    memset(record, 0, sizeof(*record));
    for (day = 0; day < season.dayCount; day++) {
        for (i = 0; i < SEASON_GAMES_PER_DAY; i++) {
            const SeasonGame* game = &season.games[day][i];

            for (side = 0; side < 2; side++) {
                if (isPlayed(game) && season_getTeam(day, i, side) == team) {
                    record->wins += getWinner(game) == side;
                    record->losses += getWinner(game) != side;
                    record->runsFor += game->runs[side];
                    record->runsAgainst += game->runs[side ^ 1];
                }
            }
        }
    }
}

// More wins, then more runs than the others got.
static BOOL isBetter(const SeasonRecord* a, const SeasonRecord* b) {
    if (a->wins != b->wins) {
        return a->wins > b->wins;
    }
    return a->runsFor - a->runsAgainst > b->runsFor - b->runsAgainst;
}

void season_getOrder(u8* teams) {
    SeasonRecord records[SEASON_TEAMS];
    int team;
    int place;

    for (team = 0; team < SEASON_TEAMS; team++) {
        season_getRecord(team, &records[team]);
        for (place = team; place > 0 && isBetter(&records[team], &records[teams[place - 1]]); place--) {
            teams[place] = teams[place - 1];
        }
        teams[place] = team;
    }
}

int season_getChampion(void) {
    if (season.dayCount == 0 || season.day < season.dayCount || !isPlayed(&season.playoffs[FINAL])) {
        return TOURNAMENT_NOBODY;
    }
    return season_getPlayoffTeam(FINAL, getWinner(&season.playoffs[FINAL]));
}

// ---- Playing ----

// A stronger CPU team scores more.
static void simulate(SeasonGame* game, int team0, int team1) {
    int teams[2];
    int side;

    teams[0] = team0;
    teams[1] = team1;
    for (side = 0; side < 2; side++) {
        game->runs[side] = randRangeInclusive(0, MOST_SIMULATED_RUNS) + season.teams[teams[side]].player;
    }
    if (game->runs[0] == game->runs[1]) {
        game->runs[randRangeInclusive(0, 1)]++;
    }
}

// The playoff games before the player's next one, or all of them
static void simulatePlayoffs(void) {
    int i;

    for (i = 0; i < SEASON_PLAYOFF_GAMES; i++) {
        int team0 = season_getPlayoffTeam(i, 0);
        int team1 = season_getPlayoffTeam(i, 1);

        if (!isPlayed(&season.playoffs[i]) && team0 > 0 && team1 > 0) {
            simulate(&season.playoffs[i], team0, team1);
        }
    }
}

static void endDay(void) {
    u8 order[SEASON_TEAMS];
    int i;

    for (i = 0; i < SEASON_GAMES_PER_DAY; i++) {
        if (!isPlayed(&season.games[season.day][i])) {
            simulate(&season.games[season.day][i], season_getTeam(season.day, i, 0), season_getTeam(season.day, i, 1));
        }
    }
    season.day++;
    if (season.day == season.dayCount) {
        season_getOrder(order);
        memcpy(season.seeds, order, sizeof(season.seeds));
        simulatePlayoffs();
    }
}

void season_start(int dayCount) {
    season.dayCount = dayCount;
    season.day = 0;
    memset(season.games, SEASON_NOT_PLAYED, sizeof(season.games));
    memset(season.playoffs, SEASON_NOT_PLAYED, sizeof(season.playoffs));
    memset(season.stats, 0, sizeof(season.stats));
    hasChanged = TRUE;
}

static u8 capRuns(int runs) {
    return runs > MOST_RUNS ? MOST_RUNS : runs;
}

void season_endGame(int winner, int runs0, int runs1) {
    SEASON_PHASE phase = season_getPhase();
    int own; // the player's side
    SeasonGame* game;

    if ((winner != 0 && winner != 1) || runs0 == runs1 || phase == SEASON_PHASE_NONE || phase == SEASON_PHASE_OVER) {
        return;
    }
    own = season_isAtHome();
    game = phase == SEASON_PHASE_DAYS ? &season.games[season.day][season_getGame(season.day)]
                                      : &season.playoffs[getPlayoffGame()];
    game->runs[own] = capRuns(runs0);
    game->runs[own ^ 1] = capRuns(runs1);
    if (phase == SEASON_PHASE_DAYS) {
        endDay();
    } else {
        simulatePlayoffs();
    }
    hasChanged = TRUE;
}

static void add(u16* total, int amount) {
    int sum = *total + amount;

    *total = sum < 0xFFFF ? sum : 0xFFFF;
}

// With the same character twice on the team, the first one gets the stats of both.
void season_addStats(int character, const SeasonStats* stats) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (season.teams[0].team.players[i].character == character) {
            SeasonStats* total = &season.stats[i];

            add(&total->atBats, stats->atBats);
            add(&total->hits, stats->hits);
            add(&total->homeRuns, stats->homeRuns);
            add(&total->runsBattedIn, stats->runsBattedIn);
            add(&total->outsPitched, stats->outsPitched);
            add(&total->earnedRuns, stats->earnedRuns);
            add(&total->strikeouts, stats->strikeouts);
            return;
        }
    }
}

// ---- The part of the save file ----

static u16 getCrc(SeasonBlock* block) {
    return mcardCrc16((u8*)&block->season, sizeof(block->season));
}

BOOL season_isSaveNeeded(void) {
    return hasChanged;
}

void season_noteSaved(void) {
    hasChanged = FALSE;
}

int season_write(u8* bytes, int size) {
    SeasonBlock* block = (SeasonBlock*)bytes;

    if (season.dayCount == 0 || size < sizeof(*block)) {
        return 0;
    }
    memset(block, 0, sizeof(*block));
    block->magic = SEASON_MAGIC;
    block->season = season;
    block->crc = getCrc(block);
    return sizeof(*block);
}

void season_read(const u8* bytes, int size) {
    SeasonBlock* block = (SeasonBlock*)bytes;

    if (size == sizeof(*block) && block->magic == SEASON_MAGIC && block->crc == getCrc(block)) {
        season = block->season;
    }
}
