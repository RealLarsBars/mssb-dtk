#include "menus/mods_menu/season.h"
#include "main/frontend/mb_subfunc.h"
#include "main/team_management/orderchange.h"
#include "main/mods/card_sharing.h"
#include "main/mods/mod_settings.h"
#include "main/mods/profiles.h"
#include "main/mods/resume_game.h"
#include "main/mods/stadium_names.h"
#include "string.h"

#define MOST_NEW_PACKS 99
#define MOST_SIMULATED_RUNS 6

Season season ATTRIBUTE_ALIGN(32);
SeasonExtras seasonExtras ATTRIBUTE_ALIGN(32);
static int loadedVersion;

// ---- The rules ----

int season_getGroupSize(const SeasonRules* rules, int group) {
    return rules->teamCount / rules->groups + (group < rules->teamCount % rules->groups);
}

int season_getFirstTeam(const SeasonRules* rules, int group) {
    int team = 0;

    while (group-- > 0) {
        team += season_getGroupSize(rules, group);
    }
    return team;
}

int season_getGroup(const SeasonRules* rules, int team) {
    int group = 0;

    while (group + 1 < rules->groups && team >= season_getFirstTeam(rules, group + 1)) {
        group++;
    }
    return group;
}

static int getDaysPerRound(const SeasonRules* rules, int group) {
    return (season_getGroupSize(rules, group) - 1) | 1;
}

// The first group is the largest.
int season_getDays(const SeasonRules* rules) {
    return rules->rounds * getDaysPerRound(rules, 0);
}

const u8* season_getPlayoffSizes(int playoffs, int* count) {
    static const u8 knockoutSizes[] = { 2, 4, 6, 8, 12 };
    static const u8 ladderSizes[] = { 3, 4, 5, 6, 8 };
    static const u8 doubleSizes[] = { 4, 8 };

    switch (playoffs) {
        case SEASON_PLAYOFFS_KNOCKOUT:
            *count = ARRAY_COUNT(knockoutSizes);
            return knockoutSizes;
        case SEASON_PLAYOFFS_LADDER:
            *count = ARRAY_COUNT(ladderSizes);
            return ladderSizes;
        case SEASON_PLAYOFFS_DOUBLE:
            *count = ARRAY_COUNT(doubleSizes);
            return doubleSizes;
    }
    *count = 0;
    return NULL;
}

// ---- Who plays whom ----

// The last team of a group stays where it is, and each day the others move on by one around it.
static int getGroupTeam(int group, int day, int game, int side) {
    int last = getDaysPerRound(&season.rules, group);
    int turn = day % last;
    BOOL isSwapped = ((day / last) ^ (game == 0 ? turn : game)) & 1;

    if (day >= season.rules.rounds * last) {
        return TOURNAMENT_NOBODY;
    }
    if (game == 0) {
        return side ^ isSwapped ? last : turn;
    }
    return (side ^ isSwapped ? turn + last - game : turn + game) % last;
}

int season_getTeam(int day, int game, int side) {
    int group;

    for (group = 0; group < season.rules.groups; group++) {
        int size = season_getGroupSize(&season.rules, group);
        int games = (size + 1) / 2;

        if (game < games) {
            int team = getGroupTeam(group, day, game, side);
            int other = getGroupTeam(group, day, game, side ^ 1);

            // Whoever would play a team that doesn't exist rests.
            return team == TOURNAMENT_NOBODY || team >= size || other >= size
                       ? TOURNAMENT_NOBODY
                       : season_getFirstTeam(&season.rules, group) + team;
        }
        game -= games;
    }
    return TOURNAMENT_NOBODY;
}

static BOOL isPlayed(const SeasonGame* game) {
    return game->runs[0] != SEASON_NOT_PLAYED;
}

static int getWinner(const SeasonGame* game) {
    return game->runs[1] > game->runs[0];
}

static BOOL isHuman(int team) {
    return season.teams[team].player == TOURNAMENT_PLAYER_HUMAN;
}

// ---- The playoffs ----

#define W(game) (SEASON_WINNER_OF + (game))
#define L(game) (SEASON_LOSER_OF + (game))

// Where the two teams of each game come from. The last game is the final.
typedef u8 PlayoffSources[2];

static const PlayoffSources knockout2[] = { { 1, 0 } };
static const PlayoffSources knockout4[] = { { 3, 0 }, { 2, 1 }, { W(1), W(0) } };
static const PlayoffSources knockout6[] = { { 4, 3 }, { 5, 2 }, { W(0), 0 }, { W(1), 1 }, { W(3), W(2) } };
static const PlayoffSources knockout8[] = {
    { 7, 0 }, { 4, 3 }, { 5, 2 }, { 6, 1 }, { W(1), W(0) }, { W(2), W(3) }, { W(5), W(4) },
};
static const PlayoffSources knockout12[] = {
    { 8, 7 },    { 11, 4 },   { 10, 5 },      { 9, 6 },       { W(0), 0 },    { W(1), 3 },
    { W(2), 2 }, { W(3), 1 }, { W(5), W(4) }, { W(6), W(7) }, { W(9), W(8) },
};
static const PlayoffSources double4[] = {
    { 3, 0 }, { 2, 1 }, { L(1), L(0) }, { W(1), W(0) }, { W(2), L(3) }, { W(4), W(3) },
};
static const PlayoffSources double8[] = {
    { 7, 0 },       { 4, 3 },       { 5, 2 },       { 6, 1 },       { L(1), L(0) }, { L(3), L(2) },   { W(1), W(0) },
    { W(2), W(3) }, { W(4), L(7) }, { W(5), L(6) }, { W(7), W(6) }, { W(8), W(9) }, { W(11), L(10) }, { W(12), W(10) },
};

// Of a ladder there is none, as it is simple enough.
static const PlayoffSources* getSources(void) {
    if (season.rules.playoffs == SEASON_PLAYOFFS_DOUBLE) {
        return season.rules.playoffTeams == 4 ? double4 : double8;
    }
    switch (season.rules.playoffTeams) {
        case 2:
            return knockout2;
        case 4:
            return knockout4;
        case 6:
            return knockout6;
        case 8:
            return knockout8;
        default:
            return knockout12;
    }
}

int season_getPlayoffGames(void) {
    switch (season.rules.playoffs) {
        case SEASON_PLAYOFFS_NONE:
            return 0;
        case SEASON_PLAYOFFS_DOUBLE:
            return 2 * season.rules.playoffTeams - 2;
        default:
            return season.rules.playoffTeams - 1;
    }
}

int season_getPlayoffSource(int game, int side) {
    if (season.rules.playoffs != SEASON_PLAYOFFS_LADDER) {
        return getSources()[game][side];
    }
    if (side == 1) {
        return season.rules.playoffTeams - 2 - game;
    }
    return game == 0 ? season.rules.playoffTeams - 1 : W(game - 1);
}

SEASON_ROUND season_getRound(int game) {
    int final = season_getPlayoffGames() - 1;
    int side;

    if (game == final) {
        return SEASON_ROUND_FINAL;
    }
    for (side = 0; side < 2; side++) {
        if (season_getPlayoffSource(final, side) == W(game)) {
            return SEASON_ROUND_SEMIFINAL;
        }
    }
    return SEASON_ROUND_FIRST;
}

int season_getWinsNeeded(int game) {
    int wins = season.matchRules.winsNeeded[season_getRound(game)];

    return wins == 0 ? season.rules.winsNeeded : wins;
}

int season_getPlayoffWinner(int game) {
    const u8* wins = season.playoffs[game].wins;
    int side;

    for (side = 0; side < 2; side++) {
        if (wins[side] >= season_getWinsNeeded(game) && wins[side] > wins[side ^ 1]) {
            return side;
        }
    }
    return TOURNAMENT_NOBODY;
}

int season_getPlayoffWins(int game, int side) {
    int wins = season.playoffs[game].wins[side];

    return season_getPlayoffWinner(game) == side ? season_getWinsNeeded(game) : wins;
}

int season_countPlayoffGames(int game) {
    return season_getPlayoffWins(game, 0) + season_getPlayoffWins(game, 1);
}

// v1.3.0 and older read this save file too, and to them each round takes SeasonRules.winsNeeded. If the winner of a shorter
// one had fewer wins than that, they would search forever for the teams of the next round. So each winner has that many.
static void fillWins(void) {
    int needed = 1;
    int i;

    for (i = 0; i < season_getPlayoffGames(); i++) {
        if (season_getWinsNeeded(i) > needed) {
            needed = season_getWinsNeeded(i);
        }
    }
    season.rules.winsNeeded = needed;
    for (i = 0; i < season_getPlayoffGames(); i++) {
        int winner = season_getPlayoffWinner(i);

        if (winner != TOURNAMENT_NOBODY) {
            season.playoffs[i].wins[winner] = needed;
        }
    }
}

int season_getPlayoffTeam(int game, int side) {
    int source = season_getPlayoffSource(game, side);
    int earlier = source % SEASON_WINNER_OF;
    int winner;

    if (!season.isInPlayoffs) {
        return TOURNAMENT_NOBODY;
    }
    if (source < SEASON_WINNER_OF) {
        return season.seeds[source];
    }
    winner = season_getPlayoffWinner(earlier);
    if (winner == TOURNAMENT_NOBODY) {
        return TOURNAMENT_NOBODY;
    }
    return season_getPlayoffTeam(earlier, source < SEASON_LOSER_OF ? winner : winner ^ 1);
}

// ---- Where they play ----

#define MOST_STADIUMS 16
#define FIRST_STADIUMS 8 // in the seasons from before there were schedules

static int countStadiums(void) {
    int stadium = stadiumNames_getNext(STADIUM_RANDOM, 1);
    int count = 0;

    for (; stadium != STADIUM_RANDOM; stadium = stadiumNames_getNext(stadium, 1)) {
        count++;
    }
    return count;
}

// The id of the season is the seed, so that every memory card with it has the same schedule.
static void shuffleStadiums(u8* places, int count) {
    u32 seed = season.id;
    int i;

    for (i = 0; i < count; i++) {
        int other;

        seed = seed * 0x41C64E6D + 0x3039;
        other = (seed >> 16) % (i + 1);
        places[i] = places[other];
        places[other] = i;
    }
}

int season_getStadium(BOOL isPlayoff, int day, int game) {
    int count = season.rules.stadiums == 0 ? FIRST_STADIUMS : season.rules.stadiums;
    u8 places[MOST_STADIUMS];
    int stadium = STADIUM_RANDOM;
    int place;

    if (isPlayoff) {
        // The next game of the round, or the last one if it is over
        day = season_getDays(&season.rules) + season_countPlayoffGames(game) - (season_getPlayoffWinner(game) != TOURNAMENT_NOBODY);
    }
    shuffleStadiums(places, count);
    // With these steps, no two games of a day are in the same stadium, and no team stays in one for two days.
    for (place = places[(day + 5 * game) % count]; place >= 0; place--) {
        stadium = stadiumNames_getNext(stadium, 1);
    }
    return stadium;
}

// ---- The chosen game ----

static int getSideTeam(int day, int game, int side) {
    return season.isInPlayoffs ? season_getPlayoffTeam(game, side) : season_getTeam(day, game, side);
}

// Whether a game is known and hasn't got its result
static BOOL isWaiting(int day, int game) {
    if (getSideTeam(day, game, 0) == TOURNAMENT_NOBODY || getSideTeam(day, game, 1) == TOURNAMENT_NOBODY) {
        return FALSE;
    }
    return season.isInPlayoffs ? season_getPlayoffWinner(game) == TOURNAMENT_NOBODY : !isPlayed(&season.games[day][game]);
}

static BOOL isForPeople(int day, int game) {
    return isHuman(getSideTeam(day, game, 0)) || isHuman(getSideTeam(day, game, 1));
}

// Whether a team's owner holds a controller
static BOOL holds(int team, int port) {
    return season.teams[team].owner != 0 && season.teams[team].owner - 1 == profiles_getPicked(port);
}

static void choose(int day, int game) {
    int first = getSideTeam(day, game, 0);
    int second = getSideTeam(day, game, 1);

    season.day = day;
    season.game = game;
    season.firstSide = !isHuman(first) || (isHuman(second) && (holds(second, 0) || holds(first, 1)));
}

BOOL season_chooseGame(int day, int game) {
    int games = season.isInPlayoffs ? season_getPlayoffGames() : SEASON_MOST_GAMES_PER_DAY;

    if (season.rules.teamCount == 0 || day >= SEASON_MOST_DAYS || game >= games || !isWaiting(day, game) || !isForPeople(day, game)) {
        return FALSE;
    }
    choose(day, game);
    return TRUE;
}

static int countPlaces(void) {
    return season.isInPlayoffs ? season_getPlayoffGames() : season_getDays(&season.rules) * SEASON_MOST_GAMES_PER_DAY;
}

// The first one from a place on, in either direction
static BOOL findGame(int place, int direction) {
    int count = countPlaces();
    int i;

    for (i = 0; i < count; i++) {
        int day = season.isInPlayoffs ? 0 : place / SEASON_MOST_GAMES_PER_DAY;
        int game = season.isInPlayoffs ? place : place % SEASON_MOST_GAMES_PER_DAY;

        if (isWaiting(day, game) && isForPeople(day, game)) {
            choose(day, game);
            return TRUE;
        }
        place = (place + direction + count) % count;
    }
    return FALSE;
}

BOOL season_moveChoice(int direction) {
    int count = countPlaces();
    int place = season.isInPlayoffs ? season.game : season.day * SEASON_MOST_GAMES_PER_DAY + season.game;

    return count != 0 && findGame((place + direction + count) % count, direction) &&
           (season.isInPlayoffs ? season.game : season.day * SEASON_MOST_GAMES_PER_DAY + season.game) != place;
}

SEASON_PHASE season_getPhase(void) {
    if (season.rules.teamCount == 0) {
        return SEASON_PHASE_NONE;
    }
    if (!season.isInPlayoffs) {
        return SEASON_PHASE_GAMES;
    }
    return season_getPlayoffGames() == 0 || season_getPlayoffWinner(season_getPlayoffGames() - 1) != TOURNAMENT_NOBODY
               ? SEASON_PHASE_OVER
               : SEASON_PHASE_PLAYOFFS;
}

int season_getMatchTeam(int matchTeam) {
    return getSideTeam(season.day, season.game, season.firstSide ^ matchTeam);
}

// In the playoffs they take turns, and the better team begins.
BOOL season_isAtHome(int matchTeam) {
    int side = season.firstSide ^ matchTeam;

    if (season.isInPlayoffs) {
        side ^= season_countPlayoffGames(season.game) & 1;
    }
    return side;
}

int season_getMatchStadium(void) {
    return season_getStadium(season.isInPlayoffs, season.day, season.game);
}

// ---- Trades ----

SEASON_TRADES season_getTrades(const SeasonRules* rules) {
    if (!rules->hasCards) {
        return SEASON_TRADES_NONE;
    }
    return rules->trades == 0 ? SEASON_TRADES_LATE : (SEASON_TRADES)(rules->trades - 1);
}

int season_getTradeDays(const SeasonRules* rules) {
    int days = season_getDays(rules);

    switch (season_getTrades(rules)) {
        case SEASON_TRADES_NONE:
            return 0;
        case SEASON_TRADES_HALF:
            return (days + 1) / 2;
        case SEASON_TRADES_LATE:
            return (2 * days + 2) / 3;
    }
    return days;
}

BOOL season_canTrade(void) {
    int last = season_getTradeDays(&season.rules);
    BOOL isOpen = FALSE;
    int people = 0;
    int day;
    int i;

    for (i = 0; i < season.rules.teamCount; i++) {
        people += isHuman(i);
    }
    if (last == 0 || people < 2 || season.isInPlayoffs) {
        return FALSE;
    }
    for (day = 0; day < season_getDays(&season.rules); day++) {
        for (i = 0; i < SEASON_MOST_GAMES_PER_DAY; i++) {
            if (day < last) {
                isOpen |= isWaiting(day, i);
            } else if (isForPeople(day, i) && isPlayed(&season.games[day][i])) {
                return FALSE;
            }
        }
    }
    return isOpen;
}

// ---- The table ----

static void addToRecord(const SeasonGame* game, int side, SeasonRecord* record) {
    record->wins += getWinner(game) == side;
    record->losses += getWinner(game) != side;
    record->runsFor += game->runs[side];
    record->runsAgainst += game->runs[side ^ 1];
}

void season_getRecord(int team, SeasonRecord* record) {
    int day;
    int i;
    int side;

    memset(record, 0, sizeof(*record));
    for (day = 0; day < season_getDays(&season.rules); day++) {
        for (i = 0; i < SEASON_MOST_GAMES_PER_DAY; i++) {
            for (side = 0; side < 2 && isPlayed(&season.games[day][i]); side++) {
                if (season_getTeam(day, i, side) == team) {
                    addToRecord(&season.games[day][i], side, record);
                }
            }
        }
    }
}

// A higher share of wins, then more runs than the others got
static BOOL isBetter(const SeasonRecord* a, const SeasonRecord* b) {
    int shareA = a->wins * (b->wins + b->losses);
    int shareB = b->wins * (a->wins + a->losses);

    if (shareA != shareB) {
        return shareA > shareB;
    }
    if (a->wins != b->wins) {
        return a->wins > b->wins;
    }
    return a->runsFor - a->runsAgainst > b->runsFor - b->runsAgainst;
}

// Puts a team in its place behind those from `first` on that are better.
static void sortIn(u8* teams, int first, int count, int team) {
    SeasonRecord record;
    SeasonRecord other;
    int place;

    season_getRecord(team, &record);
    for (place = count; place > first; place--) {
        season_getRecord(teams[place - 1], &other);
        if (!isBetter(&record, &other)) {
            break;
        }
        teams[place] = teams[place - 1];
    }
    teams[place] = team;
}

void season_getGroupOrder(int group, u8* teams) {
    int first = season_getFirstTeam(&season.rules, group);
    int i;

    for (i = 0; i < season_getGroupSize(&season.rules, group); i++) {
        sortIn(teams, 0, i, first + i);
    }
}

// The winners of the groups, then the second ones, and so on
void season_getSeeds(u8* teams) {
    int count = 0;
    int place;
    int group;

    for (place = 0; count < season.rules.teamCount; place++) {
        int first = count;

        for (group = 0; group < season.rules.groups; group++) {
            u8 order[SEASON_MOST_TEAMS];

            if (place < season_getGroupSize(&season.rules, group)) {
                season_getGroupOrder(group, order);
                sortIn(teams, first, count, order[place]);
                count++;
            }
        }
    }
}

static void moveToTop(u8* teams, int team) {
    int i = 0;

    while (teams[i] != team) {
        i++;
    }
    for (; i > 0; i--) {
        teams[i] = teams[i - 1];
    }
    teams[0] = team;
}

// Whoever got further in the playoffs is better.
void season_getPlaces(u8* teams) {
    int i;

    memcpy(teams, season.seeds, sizeof(season.seeds));
    for (i = 0; i < season_getPlayoffGames(); i++) {
        int winner = season_getPlayoffWinner(i);

        if (winner != TOURNAMENT_NOBODY) {
            moveToTop(teams, season_getPlayoffTeam(i, winner ^ 1));
            moveToTop(teams, season_getPlayoffTeam(i, winner));
        }
    }
}

// ---- Playing ----

static void givePacks(int number, int count) {
    SeasonTeam* team = &season.teams[number];

    team->newPacks = team->newPacks + count > MOST_NEW_PACKS ? MOST_NEW_PACKS : team->newPacks + count;
}

// Both teams may have earned a pack.
static void finishGame(int day, int game) {
    int side;

    for (side = 0; side < 2 && season.rules.hasCards; side++) {
        givePacks(season_getTeam(day, game, side), season.rules.gamePacks);
    }
}

// People are as good as a normal CPU team.
static int getStrength(int team) {
    return isHuman(team) ? TOURNAMENT_PLAYER_CPU_NORMAL : season.teams[team].player;
}

// A stronger team scores more.
static void simulate(u8* runs, int team0, int team1) {
    runs[0] = randRangeInclusive(0, MOST_SIMULATED_RUNS) + getStrength(team0);
    runs[1] = randRangeInclusive(0, MOST_SIMULATED_RUNS) + getStrength(team1);
    if (runs[0] == runs[1]) {
        runs[randRangeInclusive(0, 1)]++;
    }
}

static void addPlayoffGame(SeasonPlayoffGame* game) {
    game->wins[game->runs[1] > game->runs[0]]++;
}

// The CPU teams play up to the first day with a game that people haven't played. TRUE: everything is played
static BOOL simulateDays(void) {
    BOOL isOver = TRUE;
    int day;
    int i;

    for (day = 0; day < season_getDays(&season.rules) && isOver; day++) {
        for (i = 0; i < SEASON_MOST_GAMES_PER_DAY; i++) {
            if (!isWaiting(day, i)) {
                continue;
            }
            if (isForPeople(day, i)) {
                isOver = FALSE;
            } else {
                simulate(season.games[day][i].runs, season_getTeam(day, i, 0), season_getTeam(day, i, 1));
                finishGame(day, i);
            }
        }
    }
    return isOver;
}

static void simulatePlayoffs(void) {
    int i;

    for (i = 0; i < season_getPlayoffGames(); i++) {
        while (isWaiting(0, i) && !isForPeople(0, i)) {
            simulate(season.playoffs[i].runs, season_getPlayoffTeam(i, 0), season_getPlayoffTeam(i, 1));
            addPlayoffGame(&season.playoffs[i]);
        }
    }
}

static void goOn(void) {
    if (!season.isInPlayoffs && simulateDays()) {
        season_getSeeds(season.seeds);
        season.isInPlayoffs = TRUE;
    }
    if (season.isInPlayoffs) {
        simulatePlayoffs();
    }
    findGame(0, 1);
    season_keep();
}

void season_start(void) {
    int i;

    season.isInPlayoffs = season.isRewarded = FALSE;
    season.moves = season.skipped = 0;
    season.id = cardSharing_makeID() | 1;
    season.rules.stadiums = countStadiums();
    memset(season.games, SEASON_NOT_PLAYED, sizeof(season.games));
    memset(season.playoffs, 0, sizeof(season.playoffs));
    memset(season.stats, 0, sizeof(season.stats));
    memset(seasonExtras.finals, 0, sizeof(seasonExtras.finals));
    for (i = 0; i < season.rules.teamCount && season.rules.hasCards; i++) {
        givePacks(i, season.rules.firstPacks);
    }
    goOn();
}

static void endGame(int winner, int runs0, int runs1) {
    SEASON_PHASE phase = season_getPhase();
    u8* runs;

    if ((winner != 0 && winner != 1) || runs0 == runs1 || phase == SEASON_PHASE_NONE || phase == SEASON_PHASE_OVER) {
        return;
    }
    runs = phase == SEASON_PHASE_GAMES ? season.games[season.day][season.game].runs : season.playoffs[season.game].runs;
    runs[season.firstSide] = runs0;
    runs[season.firstSide ^ 1] = runs1;
    if (phase == SEASON_PHASE_GAMES) {
        finishGame(season.day, season.game);
    } else {
        addPlayoffGame(&season.playoffs[season.game]);
    }
    goOn();
}

void season_simulateGame(u8* runs) {
    simulate(runs, season_getMatchTeam(0), season_getMatchTeam(1));
}

void season_endByHand(int runs0, int runs1, BOOL isSkipped) {
    if (isSkipped && season.skipped < U8_MAX) {
        season.skipped++;
    }
    endGame(runs1 > runs0, runs0, runs1);
}

int season_getPlayedShare(void) {
    int count = 0;
    int day;
    int i;

    for (day = 0; day < season_getDays(&season.rules); day++) {
        for (i = 0; i < SEASON_MOST_GAMES_PER_DAY; i++) {
            int team = season_getTeam(day, i, 0);

            count += team != TOURNAMENT_NOBODY && (isHuman(team) || isHuman(season_getTeam(day, i, 1)));
        }
    }
    for (i = 0; i < season_getPlayoffGames(); i++) {
        if (season_getPlayoffTeam(i, 0) != TOURNAMENT_NOBODY && season_getPlayoffTeam(i, 1) != TOURNAMENT_NOBODY &&
            (isHuman(season_getPlayoffTeam(i, 0)) || isHuman(season_getPlayoffTeam(i, 1)))) {
            count += season_countPlayoffGames(i);
        }
    }
    return count == 0 ? 100 : ((count - season.skipped) * 100 + count - 1) / count;
}

static u32 add(u32 total, u32 amount, int bits) {
    u32 most = (1 << bits) - 1;

    return total + amount > most ? most : total + amount;
}

// The room of a player, or that of whoever has played the fewest games if there is none left. A person's players stay as
// long as there are others.
static SeasonStats* findStats(SeasonStats* all, int count, int team, int player) {
    SeasonStats* found = NULL;
    int fewest = 0;
    int i;

    for (i = 0; i < count; i++) {
        SeasonStats* stats = &all[i];
        int games = stats->player == 0 ? -1 : stats->games + (isHuman(stats->team) ? SEASON_MOST_DAYS : 0);

        if (stats->player == player && stats->team == team) {
            return stats;
        }
        if (found == NULL || games < fewest) {
            found = stats;
            fewest = games;
        }
    }
    memset(found, 0, sizeof(*found));
    found->player = player;
    found->team = team;
    return found;
}

// With the same character twice on the team, the first one gets the stats of both.
static void addStats(int matchTeam, const SeasonStats* game) {
    SeasonStats* total;

    if (game->player == 0) {
        return;
    }
    if (season_getPhase() == SEASON_PHASE_GAMES) {
        total = findStats(season.stats, SEASON_MOST_STATS, season_getMatchTeam(matchTeam), game->player);
    } else if (season_getPhase() == SEASON_PHASE_PLAYOFFS && season_getRound(season.game) == SEASON_ROUND_FINAL) {
        total = findStats(seasonExtras.finals, SEASON_MOST_FINAL_STATS, season_getMatchTeam(matchTeam), game->player);
    } else {
        return;
    }
    total->games = add(total->games, game->games, 6);
    total->pitchingWins = add(total->pitchingWins, game->pitchingWins, 6);
    total->steals = add(total->steals, game->steals, 7);
    total->atBats = add(total->atBats, game->atBats, 10);
    total->hits = add(total->hits, game->hits, 9);
    total->homeRuns = add(total->homeRuns, game->homeRuns, 8);
    total->runsBattedIn = add(total->runsBattedIn, game->runsBattedIn, 9);
    total->runs = add(total->runs, game->runs, 9);
    total->outsPitched = add(total->outsPitched, game->outsPitched, 11);
    total->earnedRuns = add(total->earnedRuns, game->earnedRuns, 9);
    total->strikeouts = add(total->strikeouts, game->strikeouts, 10);
}

// ---- A game from outside ----

BOOL season_isImported(u32 id) {
    int i;

    for (i = 0; i < SEASON_MOST_IMPORTED; i++) {
        if (seasonExtras.imported[i] == id) {
            return TRUE;
        }
    }
    return FALSE;
}

// The cards of a season have other numbers than characters. A character without a card is the first one of its cards.
static int convertPlayer(int player, BOOL isCard) {
    if (isCard == season.rules.hasCards) {
        return player;
    }
    return 1 + (isCard ? cardBox_getCharacter((player - 1) % CARD_COUNT) : SEASON_CARD(cardBox_getFirst(player - 1), CARD_NORMAL));
}

void season_importGame(const RecentGame* game, BOOL isSwapped) {
    int team;
    int i;

    for (i = SEASON_MOST_IMPORTED - 1; i > 0; i--) {
        seasonExtras.imported[i] = seasonExtras.imported[i - 1];
    }
    seasonExtras.imported[0] = game->id;
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            SeasonStats stats = game->stats[team][i];

            if (stats.player != 0) {
                stats.player = convertPlayer(stats.player, game->hasCards);
                addStats(team ^ isSwapped, &stats);
            }
        }
    }
    season_endByHand(game->runs[isSwapped], game->runs[!isSwapped], FALSE);
}

// ---- Between the menus and a match ----

void season_keep(void) {
    fillWins();
    seasonStore_put(&season);
    seasonStore_putExtras(&seasonExtras);
    loadedVersion = seasonStore_getVersion();
    season_noteChange();
}

void season_dropProfile(int profile) {
    BOOL isOwner = FALSE;
    int i;

    if (!seasonStore_exists()) {
        return;
    }
    season_load();
    for (i = 0; i < season.rules.teamCount; i++) {
        if (season.teams[i].owner == profile + 1) {
            season.teams[i].owner = 0;
            isOwner = TRUE;
        }
    }
    if (isOwner) {
        season_keep();
    }
}

void season_useRules(void) {
    const SeasonMatchRules* rules = &season.matchRules;
    BOOL hasRunner = season.isInPlayoffs ? rules->hasPlayoffRunner : rules->hasRunner;

    if (rules->innings == 0) {
        return;
    }
    resumeGame_keepOwnSettings();
    modSettings[MOD_INNINGS] = (season.isInPlayoffs ? rules->playoffInnings : rules->innings) - 1;
    modSettings[MOD_MERCY] = rules->mercyRuns;
    modSettings[MOD_EXTRA_INNINGS] = hasRunner ? MOD_EXTRA_INNINGS_RUNNER : MOD_EXTRA_INNINGS_NO_LIMIT;
}

void season_startMatch(void) {
    seasonStore_put(&season);
    loadedVersion = seasonStore_getVersion();
    memset(&seasonMatch, 0, sizeof(seasonMatch));
    seasonMatch.day = season.day;
    seasonMatch.game = season.game;
    seasonMatch.hasCards = season.rules.hasCards;
}

void season_load(void) {
    int team;
    int i;

    if (loadedVersion != seasonStore_getVersion()) {
        seasonStore_take(&season);
        seasonStore_takeExtras(&seasonExtras);
        loadedVersion = seasonStore_getVersion();
    }
    if (!seasonMatch.isOver) {
        return;
    }
    seasonMatch.isOver = FALSE;
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            addStats(team, &seasonMatch.stats[team][i]);
        }
    }
    endGame(seasonMatch.winner, seasonMatch.runs[0], seasonMatch.runs[1]);
}
