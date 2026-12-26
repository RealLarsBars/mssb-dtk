#include "game/mods/career_game.h"
#include "game/mods/homer_distance.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/result_stats.h"
#include "main/mods/career_stats.h"
#include "main/team_management/roster_data.h"

static void add(u16* total, int amount) {
    int sum = *total + amount;

    *total = sum < 0xFFFF ? sum : 0xFFFF;
}

static void addPlayer(int team, int player) {
    int character = inMemRoster[team][player].stats.CharID;
    const StatisticsBatter* batting = &BatterStats_P1_P2[team][player];
    const StatisticsPitcher* pitching = &PitcherStats_P1_P2[team][player];
    int longestHomer = mods_takeLongestHomer(team, player);
    CareerStats* career;

    if (character < 0 || character >= NUM_CHOOSABLE_CHARACTERS) {
        return;
    }
    career = &careerStats[character];
    add(&career->games, 1);
    add(&career->atBats, batting->AtBats);
    add(&career->hits, batting->Hits);
    add(&career->homeRuns, batting->HomeRuns);
    add(&career->runsBattedIn, batting->RBI);
    add(&career->runs, batting->runs);
    add(&career->stolenBases, batting->BasesStolen);
    add(&career->bigPlays, batting->BigPlays);
    add(&career->pitchingWins, pitching->wins);
    add(&career->outsPitched, pitching->outsAsPitcher);
    add(&career->strikeouts, pitching->strikeouts);
    add(&career->earnedRuns, pitching->earnedRunsAllowed);
    if (StatsScreenScores.mvpKind != MVP_KIND_NONE && StatsScreenScores.mvpRosterLoc[team] == player) {
        add(&career->mvps, 1);
    }
    if (longestHomer > career->longestHomer) {
        career->longestHomer = longestHomer;
    }
}

void mods_addGameToCareers(void) {
    int team;
    int player;

    if (!mods_isMatch()) {
        return;
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        if (g_GameLogic.teamIsCPU[team]) {
            continue;
        }
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            addPlayer(team, player);
        }
        careerStats_noteNewGame();
    }
}
