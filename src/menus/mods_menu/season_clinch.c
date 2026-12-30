#include "menus/mods_menu/season_clinch.h"
#include "main/mods/menu_frame.h"
#include "string.h"

// With this many games left, it goes through all ways in which they can end. Before that, it takes the worst case for each
// team, in which all others win all of their games. That finds most of it, and never too much.
#define MOST_TRIED_GAMES 10

typedef struct Finish {
    int place; // in the group, from 0 on
    int seed;  // of all teams
} Finish;

static u8 clinches[SEASON_MOST_TEAMS];
static int wins[SEASON_MOST_TEAMS];
static int gamesLeft[SEASON_MOST_TEAMS];
static u8 openGames[MOST_TRIED_GAMES][2]; // their teams
static int openCount;

static BOOL isOpen(int day, int game) {
    return season_getTeam(day, game, 0) != TOURNAMENT_NOBODY && season_getTeam(day, game, 1) != TOURNAMENT_NOBODY &&
           season.games[day][game].runs[0] == SEASON_NOT_PLAYED;
}

static void findOpenGames(void) {
    int day;
    int game;
    int side;

    openCount = 0;
    memset(gamesLeft, 0, sizeof(gamesLeft));
    for (day = 0; day < season_getDays(&season.rules); day++) {
        for (game = 0; game < SEASON_MOST_GAMES_PER_DAY; game++) {
            if (!isOpen(day, game)) {
                continue;
            }
            for (side = 0; side < 2; side++) {
                int team = season_getTeam(day, game, side);

                gamesLeft[team]++;
                if (openCount < MOST_TRIED_GAMES) {
                    openGames[openCount][side] = team;
                }
            }
            openCount++;
        }
    }
}

// Teams of groups with another size have played another number of games. A tie goes to the other team in the worst case, as
// the runs decide it.
static BOOL isAhead(int wins0, int size0, int wins1, int size1, BOOL isWorstCase) {
    int difference = wins0 * (size1 - 1) - wins1 * (size0 - 1);

    return isWorstCase ? difference >= 0 : difference > 0;
}

// The wins of whoever is in a place of a group
static int getWinsOfPlace(const int* finalWins, int group, int place) {
    int first = season_getFirstTeam(&season.rules, group);
    int size = season_getGroupSize(&season.rules, group);
    int i;
    int k;

    for (i = first; i < first + size; i++) {
        int more = 0;
        int same = 0;

        for (k = first; k < first + size; k++) {
            more += finalWins[k] > finalWins[i];
            same += finalWins[k] == finalWins[i];
        }
        if (place >= more && place < more + same) {
            return finalWins[i];
        }
    }
    return 0;
}

// As in season_getSeeds: the winners of the groups, then the second ones, and so on
static void finish(const int* finalWins, int team, BOOL isWorstCase, Finish* result) {
    int group = season_getGroup(&season.rules, team);
    int first = season_getFirstTeam(&season.rules, group);
    int size = season_getGroupSize(&season.rules, group);
    int i;

    result->place = 0;
    for (i = first; i < first + size; i++) {
        result->place += i != team && isAhead(finalWins[i], size, finalWins[team], size, isWorstCase);
    }
    result->seed = result->place;
    for (i = 0; i < season.rules.groups; i++) {
        int otherSize = season_getGroupSize(&season.rules, i);

        if (i == group) {
            continue;
        }
        result->seed += result->place < otherSize ? result->place : otherSize;
        if (result->place < otherSize) {
            result->seed +=
                isAhead(getWinsOfPlace(finalWins, i, result->place), otherSize, finalWins[team], size, isWorstCase);
        }
    }
}

static void tryAll(int team, Finish* worst, Finish* best) {
    int ending;
    int i;

    worst->place = worst->seed = 0;
    best->place = best->seed = SEASON_MOST_TEAMS;
    for (ending = 0; ending < 1 << openCount; ending++) {
        int finalWins[SEASON_MOST_TEAMS];
        Finish result;

        memcpy(finalWins, wins, sizeof(finalWins));
        for (i = 0; i < openCount; i++) {
            finalWins[openGames[i][ending >> i & 1]]++;
        }
        finish(finalWins, team, TRUE, &result);
        worst->place = result.place > worst->place ? result.place : worst->place;
        worst->seed = result.seed > worst->seed ? result.seed : worst->seed;
        finish(finalWins, team, FALSE, &result);
        best->seed = result.seed < best->seed ? result.seed : best->seed;
    }
}

static void tryExtremes(int team, Finish* worst, Finish* best) {
    int finalWins[SEASON_MOST_TEAMS];
    int i;

    for (i = 0; i < season.rules.teamCount; i++) {
        finalWins[i] = wins[i] + (i != team ? gamesLeft[i] : 0);
    }
    finish(finalWins, team, TRUE, worst);
    for (i = 0; i < season.rules.teamCount; i++) {
        finalWins[i] = wins[i] + (i == team ? gamesLeft[i] : 0);
    }
    finish(finalWins, team, FALSE, best);
}

// Once the playoffs begin, the order of the teams is there.
static void readSeeds(int team, Finish* worst, Finish* best) {
    u8 order[SEASON_MOST_TEAMS];

    season_getGroupOrder(season_getGroup(&season.rules, team), order);
    for (worst->place = 0; order[worst->place] != team; worst->place++) {
    }
    for (worst->seed = 0; season.seeds[worst->seed] != team; worst->seed++) {
    }
    *best = *worst;
}

static CLINCH judge(const Finish* worst, const Finish* best) {
    int spots = season.rules.playoffs == SEASON_PLAYOFFS_NONE ? 1 : season.rules.playoffTeams;

    if (worst->seed == 0) {
        return CLINCH_FIRST;
    }
    if (best->seed >= spots) {
        return CLINCH_OUT; // also the winner of a group, if there are more groups than places in the playoffs
    }
    if (worst->seed >= spots) {
        return CLINCH_NOTHING;
    }
    if (season.rules.groups > 1 && worst->place == 0) {
        return CLINCH_GROUP;
    }
    return spots < season.rules.teamCount ? CLINCH_PLAYOFFS : CLINCH_NOTHING; // or everybody is in
}

void seasonClinch_open(void) {
    int team;

    findOpenGames();
    for (team = 0; team < season.rules.teamCount; team++) {
        SeasonRecord record;

        season_getRecord(team, &record);
        wins[team] = record.wins;
    }
    for (team = 0; team < season.rules.teamCount; team++) {
        Finish worst;
        Finish best;

        if (season.isInPlayoffs) {
            readSeeds(team, &worst, &best);
        } else if (openCount <= MOST_TRIED_GAMES) {
            tryAll(team, &worst, &best);
        } else {
            tryExtremes(team, &worst, &best);
        }
        clinches[team] = judge(&worst, &best);
    }
}

CLINCH seasonClinch_get(int team) {
    return (CLINCH)clinches[team];
}

const char* seasonClinch_getLetter(CLINCH clinch) {
    static const char* const letters[CLINCH_COUNT] = { "", "e", "x", "y", "z" };

    return letters[clinch];
}

BOOL seasonClinch_writeHelp(char* text) {
    static const char* const meanings[CLINCH_COUNT] = { "", "eliminated", "in the playoffs", "won the group", "top seed" };
    static const u8 order[] = { CLINCH_PLAYOFFS, CLINCH_GROUP, CLINCH_FIRST, CLINCH_OUT };
    BOOL hasAny = FALSE;
    int i;
    int team;

    for (i = 0; i < ARRAY_COUNT(order); i++) {
        for (team = 0; team < season.rules.teamCount && clinches[team] != order[i]; team++) {
        }
        if (team == season.rules.teamCount) {
            continue;
        }
        text = menuFrame_append(menuFrame_append(text, hasAny ? ",  " : ""), seasonClinch_getLetter((CLINCH)order[i]));
        text = menuFrame_append(text, " - ");
        text = menuFrame_append(text, order[i] == CLINCH_FIRST && season.rules.playoffs == SEASON_PLAYOFFS_NONE ? "first place"
                                                                                                                 : meanings[order[i]]);
        hasAny = TRUE;
    }
    return hasAny;
}
