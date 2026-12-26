#include "game/mods/career_game.h"
#include "game/mods/hit_log.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/result_stats.h"
#include "main/mods/career_stats.h"
#include "main/team_management/roster_data.h"

// A pitch covers a 240th of its speed in a frame. See hit_log.c for the rest.
#define TENTHS_OF_MPH_PER_PITCH_SPEED (10.0f * 60.0f * (90.0f / 26.9f) * (15.0f / 22.0f) / 240.0f)

static void add(u16* total, int amount) {
    int sum = *total + amount;

    *total = sum < 0xFFFF ? sum : 0xFFFF;
}

static void raise(u16* best, int value) {
    if (value > *best) {
        *best = value;
    }
}

static void addDetails(CareerDetails* career, const StatisticsBatter* batting, const StatisticsPitcher* pitching,
                       const HitLog* log) {
    career->totalHitSpeed += log->totalSpeed;
    raise(&career->topHitSpeed, log->topSpeed);
    add(&career->ballsInPlay, log->count);
    add(&career->hardHits, log->hardCount);
    add(&career->plateAppearances, batting->plateAppearances);
    add(&career->atBats, batting->AtBats);
    add(&career->hits, batting->Hits);
    add(&career->doubles, batting->Doubles);
    add(&career->triples, batting->Triples);
    add(&career->homeRuns, batting->HomeRuns);
    add(&career->walks, batting->Walks_4Balls);
    add(&career->hitByPitch, batting->Walks_Hit);
    add(&career->strikeouts, batting->Strikeouts);
    add(&career->sacFlies, batting->SacFlies);
    add(&career->doublePlays, batting->GIDP);
    add(&career->atBatsInScoringPosition, batting->AB_W_RISP);
    add(&career->hitsInScoringPosition, batting->hits_W_RISP);
    add(&career->starHits, batting->StarHitsActivated);

    add(&career->fieldingPlays, batting->fielder_playsInvolvedIn);
    add(&career->errors, batting->runnersAdvancedAgainst); // it goes up with every error

    add(&career->losses, pitching->losses);
    add(&career->saves, pitching->saves);
    add(&career->completeGames, pitching->completeGames);
    add(&career->shutouts, pitching->shutouts);
    add(&career->outsPitched, pitching->outsAsPitcher);
    add(&career->pitcherStrikeouts, pitching->strikeouts);
    add(&career->walksAllowed, pitching->walks);
    add(&career->battersHit, pitching->battersHit);
    add(&career->hitsAllowed, pitching->hitsAllowed);
    add(&career->homeRunsAllowed, pitching->homeRunsAllowed);
    add(&career->battersFaced, pitching->battersFaced);
    add(&career->pitches, pitching->pitchesThrown);
    raise(&career->topPitchSpeed, pitching->maxPitchSpeed * TENTHS_OF_MPH_PER_PITCH_SPEED);
}

static void addPlayer(int team, int player) {
    int character = inMemRoster[team][player].stats.CharID;
    const StatisticsBatter* batting = &BatterStats_P1_P2[team][player];
    const StatisticsPitcher* pitching = &PitcherStats_P1_P2[team][player];
    const HitLog* log = &hitLog[team][player];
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
    raise(&career->longestHomer, log->longestHomer);
    addDetails(&careerDetails[character], batting, pitching, log);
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
