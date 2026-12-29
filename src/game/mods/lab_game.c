#include "game/mods/lab_game.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/batter_ai.h"
#include "game/batting/batter_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/ai_tables.h"
#include "game/match_setup/ai_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/math/game_math.h"
#include "game/mods/lab_menu.h"
#include "game/pitching/ai_pitch_type.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "main/frontend/game_settings_types.h"
#include "main/mods/practice_lab.h"
#include "main/system/controller.h"
#include "main/team_management/character_tables.h"

#define MOST_STARS 5
#define ANGLE(degrees) ((degrees) * 0x1000 / 360)
#define ANGLE_CENTER 0x400 // 0x200 is the right foul line and 0x600 the left one
#define POWER_OF_MPH(mph) ((int)((mph) * 200.0f / 136.87f))

typedef struct Range {
    s16 lowest;
    s16 highest;
} Range;

// By LAB_HIT_*, LAB_SIDE_* and LAB_POWER_*
static const Range hitAngles[] = {
    { 0, 0 }, { ANGLE(-8), ANGLE(2) }, { ANGLE(10), ANGLE(17) }, { ANGLE(25), ANGLE(38) }, { ANGLE(58), ANGLE(68) },
};
static const Range hitSides[] = { { 0, 0 }, { 0x4B0, 0x5D0 }, { 0x380, 0x480 }, { 0x230, 0x350 } };
static const Range hitSpeeds[] = { { 0, 0 }, { 50, 65 }, { 75, 90 }, { 100, 115 } }; // mph

static BOOL isRestarting; // even if the game would go on
static BOOL isSceneBack;  // since lab_clearScene
static int swingTiming;

// ---- Who plays ----

static int getFreePort(void) {
    int port = 0;

    while (port < PAD_MAX_CONTROLLERS - 1 &&
           (port + 1 == practiceLab.batting || port + 1 == practiceLab.pitching || port + 1 == practiceLab.fielding)) {
        port++;
    }
    return port;
}

static void setPlayer(int team, int player) {
    g_GameLogic.teamIsCPU[team] = player == LAB_CPU;
    g_GameLogic.teamPort[team] = player == LAB_CPU ? getFreePort() : player - 1;
}

void lab_takeControls(void) {
    static const u8 levels[] = { 3, 2, 1 }; // InningSettings.aiDifficulty
    int batting = g_GameLogic.battingTeamIsHome;
    int fielding = g_GameLogic.fieldingTeamIsHome;
    int fielder;

    if (!practiceLab_isOn()) {
        return;
    }
    fielder = g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL ? practiceLab.fielding : practiceLab.pitching;
    setPlayer(g_GameLogic.teamBatting, practiceLab.batting);
    setPlayer(g_GameLogic.teamFielding, fielder);
    g_GameLogic.batterAIInd[batting] = g_GameLogic.autoRunningInd[batting] = practiceLab.batting == LAB_CPU;
    g_GameLogic.pitcherAIInd[fielding] = practiceLab.pitching == LAB_CPU;
    g_GameLogic.fieldingAIInd[fielding] = g_GameLogic.autoFielding[fielding] = practiceLab.fielding == LAB_CPU;
    g_GameLogic.AIDifficulty0Special3Weak[0] = g_GameLogic.AIDifficulty0Special3Weak[1] = levels[practiceLab.level];
    if (g_GameLogic.gameStatus == GAME_STATUS_DEFAULT && inningSetting.starSkillsSetting != 0) {
        g_GameLogic.TeamStars[0] = g_GameLogic.TeamStars[1] = MOST_STARS;
    }
    labMenu_start();
}

// ---- The scene ----

void lab_restartScene(void) {
    isRestarting = TRUE;
}

void lab_clearScene(void) {
    if (!practiceLab_isOn()) {
        return;
    }
    isSceneBack = isRestarting || !practiceLab.goesOn || g_BallsStrikesOuts.outs >= OUTS_PER_HALF_INNING;
    isRestarting = FALSE;
    if (isSceneBack) {
        g_BallsStrikesOuts.outs = OUTS_PER_HALF_INNING; // so that all runners are taken off the field
    }
}

void lab_setScene(void) {
    int side = g_GameLogic.battingTeamIsHome;
    int i;

    if (!practiceLab_isOn() || !isSceneBack) {
        return;
    }
    g_BallsStrikesOuts.outs = g_BallsStrikesOuts.storedOuts = practiceLab.outs;
    g_Scores.sideRetiredBannerQueued = 0;
    g_GameLogic.currentBatterPerTeam[side] = practiceLab.batter;
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        g_Scores.scores[i].total = g_Scores.scores[i].byInning[0] = 0;
    }
    g_Scores.battingTeamScoreAtStartOfPlay = 0;
    running_resetRunners();
    for (i = 0; i < START_POINT_BASES; i++) {
        if (practiceLab.hasRunner[i]) {
            InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_FROM_FIRST + i];

            running_setRunnerRoster(RUNNER_SLOT_FROM_FIRST + i,
                                    g_GameLogic.battingOrderAndPositionMapping[side][practiceLab_getRunner(i)][0]);
            runner->runIsEarned = 1;
            runner->pitcherWhoLetRunnerOnBase =
                g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0];
        }
    }
}

void lab_setCount(void) {
    if (practiceLab_isOn() && isSceneBack) {
        g_BallsStrikesOuts.balls = practiceLab.balls;
        g_BallsStrikesOuts.strikes = practiceLab.strikes;
        isSceneBack = FALSE;
    }
}

// ---- The pitch ----

void lab_pickMoundSpot(void) {
    f32 left = pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MIN_X];
    f32 right = pitcherMoundMoveLimitsAndSteps[MOUND_MOVE_MAX_X];

    if (practiceLab_isOn() && practiceLab.pitchFrom != LAB_SPOT_ANY) {
        g_AiLogic.aIDesiredMoundX = left + (right - left) * 0.5f * (practiceLab.pitchFrom - LAB_SPOT_LEFT);
    }
}

void lab_pickPitch(void) {
    static const f32 ends[] = { 0.0f, -0.5f, 0.0f, 0.5f };

    if (!practiceLab_isOn()) {
        return;
    }
    if (practiceLab.pitch != LAB_PITCH_ANY) {
        g_Pitcher.starPitchInd =
            practiceLab.pitch == LAB_PITCH_STAR && g_GameLogic.TeamStars[g_GameLogic.teamFielding] != 0;
        g_Pitcher.TypeOfPitch = practiceLab.pitch == LAB_PITCH_CHANGE_UP ? PITCH_TYPE_CHANGE_UP : PITCH_TYPE_CURVE;
        g_AiLogic.aIPerfectCharge = practiceLab.pitch == LAB_PITCH_FAST;
        g_AiLogic.aIPitchType = practiceLab.pitch == LAB_PITCH_FAST        ? AI_PITCH_TYPE_CHARGE
                                : practiceLab.pitch == LAB_PITCH_CHANGE_UP ? AI_PITCH_TYPE_CHANGE_UP
                                : g_Pitcher.starPitchInd                   ? AI_PITCH_TYPE_STAR
                                                                           : AI_PITCH_TYPE_NONE;
    }
    if (practiceLab.pitchTo != LAB_SPOT_ANY) {
        g_AiLogic.aiPitchCurveEndingX = ends[practiceLab.pitchTo];
        g_AiLogic.pitchAIDelayCurveStart = 0;
    }
}

// ---- The swing ----

BOOL lab_isHitSet(void) {
    return practiceLab_isOn() && practiceLab.swing == LAB_SWING_HITS && g_Batter.aiControlledInd != 0;
}

void lab_planSwing(void) {
    if (!practiceLab_isOn() || g_Batter.aiControlledInd == 0 || practiceLab.swing == LAB_SWING_ANY) {
        return;
    }
    g_AiLogic.batterAIPotentialSwingTypeForCurrentPitch =
        practiceLab.swing == LAB_SWING_NEVER ? BATTER_AI_SWING_TAKE : BATTER_AI_SWING_SLAP;
    g_AiLogic.batterAIBuntInd = FALSE;
    g_AiLogic.batterAIStealIndicator = FALSE;
    g_Batter.isStarSwing = FALSE;
}

void lab_timeSwing(void) {
    if (lab_isHitSet()) {
        g_AiLogic.frameToStartSwing = g_AiLogic.aIDesiredFrameToSwing;
    }
}

static int pick(const Range* ranges, int choice) {
    return RandomInt_Game_Range(ranges[choice].lowest, ranges[choice].highest);
}

void lab_aimHit(void) {
    if (!practiceLab_isOn()) {
        return;
    }
    swingTiming = g_Batter.framesSinceStartOfSwing -
                  swingTimingFrames[VIDEO_RATE][g_Batter.hitGeneralType != BAT_CONTACT_TYPE_SLAP][1];
    if (!lab_isHitSet()) {
        return;
    }
    if (practiceLab.hit != LAB_HIT_ANY) {
        g_Ball.Hit_VerticalAngle = pick(hitAngles, practiceLab.hit) & 0xFFF;
    }
    if (practiceLab.hitSide != LAB_SIDE_ANY) {
        g_Ball.Hit_HorizontalAngle = pick(hitSides, practiceLab.hitSide);
    }
    if (practiceLab.hitPower != LAB_POWER_ANY) {
        g_Ball.Hit_HorizontalPower = POWER_OF_MPH(pick(hitSpeeds, practiceLab.hitPower));
    }
}

int lab_getSwingTiming(void) {
    return swingTiming;
}
