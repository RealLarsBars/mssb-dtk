#include "game/mods/base_award.h"
#include "game/ball/ball_physics.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"

static BOOL isGiven;
static u8 awardedBases[RUNNER_SLOT_COUNT]; // 0: not on the bases

// The home team needs no more runs once it leads in its last inning.
static BOOL isWalkOff(int runs) {
    return g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0 &&
           g_Scores.scores[1].total + g_Scores.runsWaitingToBeAddedToScore + runs > g_Scores.scores[0].total;
}

static void scoreRunners(void) {
    int runs = 0;
    int i;

    for (i = RUNNER_SLOT_COUNT - 1; i >= 0 && !isWalkOff(runs); i--) {
        if (awardedBases[i] >= BASE_HOME_SCORING) {
            g_Runners[i].scoredOnDeadBall = 1;
            runs++;
        }
    }
    // Like in baseball, nobody bats in a run that comes from a bad throw.
    g_Scores.runsWaitingToBeAddedToScore += runs;
    g_Ball.deadBallRBIsAddedInd = 1;
}

BOOL baseAward_give(void) {
    int lastBase = BASE_HOME;
    int i;

    if (g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING ||
        g_Runners[RUNNER_SLOT_BATTER].runnerStatus == RUNNER_STATUS_WALK_WHILE_STEALING) {
        return FALSE;
    }
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        InMemRunnerType* runner = &g_Runners[i];
        int base;

        awardedBases[i] = 0;
        if (runner->runnerStatus != RUNNER_STATUS_ON_FIELD) {
            continue;
        }
        base = runner->tagUpStatus == TAG_UP_TYPE_MUST_RETURN ? runner->startingBase_baseAchieved : runner->currentBase;
        base++;
        if (base <= lastBase) {
            base = lastBase + 1; // the runner behind gets the base that this one was on
        }
        awardedBases[i] = lastBase = base;
    }
    if (lastBase == BASE_HOME) {
        return FALSE;
    }
    if (awardedBases[RUNNER_SLOT_BATTER] == BASE_FIRST && storedInningInfo.nRunnersForcedOut == 0) {
        // The batter would have been out if somebody had been there.
        g_FieldingLogic.processErrorCode = FIELDING_ERROR_CONFIRMED;
        g_FieldingLogic.errorTypeCd = FIELDING_ERROR_TYPE_RUNNER_NOT_THROWN_OUT;
        g_FieldingLogic.throwErrorFielder = g_Ball.throwingFielder;
        g_Runners[RUNNER_SLOT_BATTER].runIsEarned = 0;
    }
    scoreRunners();
    setDeadBall_ballDead();
    isGiven = TRUE;
    return TRUE;
}

BOOL baseAward_isGiven(void) {
    if (g_Ball.deadBallReason != DEAD_BALL_REASON_BALL_DEAD) {
        isGiven = FALSE;
    }
    return isGiven;
}

int baseAward_getRunner(int base) {
    int i;

    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        if (awardedBases[i] == base) {
            return i;
        }
    }
    return -1;
}
