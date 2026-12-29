#include "game/mods/match_start.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/result_stats.h"
#include "main/frontend/game_settings_types.h"
#include "main/mods/start_point.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"

// The first batter of a match that starts later than usual
static int firstInning; // 0: none
static int firstHalf;
static int firstBatter;

void matchStart_noteBatter(void) {
    firstInning = g_Scores.Inning;
    firstHalf = g_Scores.halfInning;
    firstBatter = g_GameLogic.currentBatterPerTeam[firstHalf];
}

BOOL matchStart_isFirstBatterUp(void) {
    return firstInning == g_Scores.Inning && firstHalf == g_Scores.halfInning &&
           firstBatter == g_GameLogic.currentBatterPerTeam[firstHalf];
}

static BOOL isOn(void) {
    return g_d_GameSettings.exhibitionMatchInd && g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME &&
           startPoint_isSet();
}

// The sides: 0 bats first. StartPoint has the teams.
static int getTeam(int side) {
    return side ^ g_GameLogic.team0IsHome;
}

// The runs from before count as the first inning's.
static void setScore(int side) {
    g_Scores.scores[side].total = g_Scores.scores[side].byInning[0] = startPoint.runs[getTeam(side)];
}

// The starters get the win and the loss if the lead never changes.
static void setDecisions(void) {
    int lead = g_Scores.scores[0].total - g_Scores.scores[1].total;
    int leader = lead > 0 ? 0 : 1;

    if (lead != 0) {
        g_Scores.winPitcherCandidate[leader] = g_Scores.startingPitcher[leader];
        g_Scores.lossPitcherCandidate[leader ^ 1] = g_Scores.startingPitcher[leader ^ 1];
        g_Scores.starterLeadState[leader] = STARTER_LEAD_STATE_STARTER;
        g_Scores.lastLeadChangeInning = 1;
    }
}

void matchStart_setInning(void) {
    int side;

    if (!isOn()) {
        return;
    }
    g_Scores.Inning = startPoint.inning;
    for (side = 0; side < TEAMS_PER_GAME; side++) {
        setScore(side);
        g_GameLogic.currentBatterPerTeam[side] = startPoint.batters[getTeam(side)];
    }
    setDecisions();
    if (startPoint.isBottom) {
        g_Scores.halfInning = 1;
        g_GameLogic.battingTeamIsHome ^= 1;
        g_GameLogic.fieldingTeamIsHome ^= 1;
        g_GameLogic.teamBatting ^= 1;
        g_GameLogic.teamFielding ^= 1;
    }
    g_Scores.battingTeamScoreAtStartOfPlay = g_Scores.scores[g_Scores.halfInning].total;
}

void matchStart_setBases(void) {
    int side = g_GameLogic.battingTeamIsHome;
    int i;

    firstInning = 0;
    if (!isOn()) {
        return;
    }
    for (i = 0; i < START_POINT_BASES; i++) {
        if (startPoint.runners[i] != START_POINT_NOBODY) {
            InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_FROM_FIRST + i];

            running_setRunnerRoster(RUNNER_SLOT_FROM_FIRST + i,
                                    g_GameLogic.battingOrderAndPositionMapping[side][startPoint.runners[i]][0]);
            runner->runIsEarned = 1;
            runner->pitcherWhoLetRunnerOnBase =
                g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0];
        }
    }
    running_initRunner();
    g_BallsStrikesOuts.outs = g_BallsStrikesOuts.storedOuts = startPoint.outs;
    g_BallsStrikesOuts.balls = startPoint.balls;
    g_BallsStrikesOuts.strikes = startPoint.strikes;
    matchStart_noteBatter();
    startPoint_reset();
}
