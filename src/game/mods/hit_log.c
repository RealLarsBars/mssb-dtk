#include "game/mods/hit_log.h"
#include "Dolphin/os.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner.h"
#include "game/batting/batter_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/auto_test.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/at_bat_types.h"
#include "string.h"

// From the ball's speed in a frame: 60 frames a second, 90 feet for 26.9 units, and 15 mph for 22 feet a second.
#define TENTHS_OF_MPH (10.0f * 60.0f * (90.0f / 26.9f) * (15.0f / 22.0f))
#define HARD_HIT_SPEED 950
#define GRAND_SLAM_RUNS 4

HitLog hitLog[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
static int lastSpeed;
static int lastAngle;

void hitLog_reset(void) {
    memset(hitLog, 0, sizeof(hitLog));
}

void hitLog_measure(void) {
    VecXYZ* velocity = &g_Ball.physicsSubstruct.velocity;

    lastSpeed = TENTHS_OF_MPH * VEC_LENGTH(velocity);
    lastAngle = game_atan2(VEC_LENGTH_XZ(velocity), velocity->y) * (180.0f / PI);
}

int hitLog_getSpeed(void) {
    return lastSpeed;
}

int hitLog_getAngle(void) {
    return lastAngle;
}

void hitLog_endAtBat(int rosterID, int result) {
    HitLog* log = &hitLog[g_GameLogic.teamBatting][rosterID];

#if AUTO_TEST
    OSReport("AUTO TEST inning %d half %d score %d-%d result %d\n", g_Scores.Inning, g_Scores.halfInning,
             g_Scores.scores[0].total, g_Scores.scores[1].total, result);
#endif

    if (!mods_isMatch() || g_Batter.isBunting || result == AT_BAT_RESULT_NONE || result == AT_BAT_RESULT_STRIKEOUT ||
        result == AT_BAT_RESULT_WALK || result == AT_BAT_RESULT_HIT_BY_PITCH || result == AT_BAT_RESULT_BUNT) {
        return;
    }
    if (result == AT_BAT_RESULT_HOME_RUN && storedInningInfo.rbisWaitingToBeAddedToScoreStored == GRAND_SLAM_RUNS) {
        log->grandSlams++;
    }
    log->count++;
    log->totalSpeed += lastSpeed;
    if (lastSpeed >= HARD_HIT_SPEED) {
        log->hardCount++;
    }
    if (lastSpeed > log->topSpeed) {
        log->topSpeed = lastSpeed;
    }
}

void hitLog_addHomer(int feet) {
    HitLog* log = &hitLog[g_GameLogic.teamBatting][g_Batter.rosterID];

    if (feet > log->longestHomer) {
        log->longestHomer = feet;
    }
}
