#include "game/mods/match_mods.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/baserunning/runner_tables.h"
#include "game/batting/batter_types.h"
#include "game/match_setup/character_constants.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/star_power_costs.h"
#include "game/math/game_math.h"
#include "game/mods/doubles_turns.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "main/frontend/game_settings_types.h"
#include "main/mods/mod_settings.h"
#include "main/mods/practice_lab.h"
#include "main/mods/stat_bars.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"

#define MOST_TEAM_STARS 5
#define PITCH_CLOCK_FRAMES (10 * 60)

// BattingAngleRanges: which way the stick is held, and the swing frames that hit straight up the middle.
// A ball that is hit few frames into the swing is hit late.
#define LATE_SLICE_FRAME 2
#define EARLY_SLICE_FRAME 10

static s16 framesOnPitchClock;
#define NO_PLACED_RUNNER -1
s8 placedRunner = NO_PLACED_RUNNER;

BOOL mods_isMatch(void) {
    return !g_d_GameSettings.minigamesEnabled && g_d_GameSettings.GameModeSelected != GAME_TYPE_PRACTICE &&
           g_d_GameSettings.GameModeSelected != GAME_TYPE_TOY_FIELD;
}

static void setBattingAngle(int side, int charge, int frame, int angle) {
    int rate;

    for (rate = 0; rate < VIDEO_RATES; rate++) {
        BattingAngleRanges[rate][side][charge][frame][0] = angle;
        BattingAngleRanges[rate][side][charge][frame][1] = angle;
    }
}

// Red Toad has the longest bat reach of the Toads, but the smallest hitbox in the field.
static void giveToadsTheSameReach(void) {
    int i;

    for (i = CHAR_ID_TOAD_BLUE; i <= CHAR_ID_TOAD_PURPLE; i++) {
        BatterHitbox[i] = BatterHitbox[CHAR_ID_TOAD_RED];
    }
    FielderHitboxConsts[CHAR_ID_TOAD_RED] = FielderHitboxConsts[CHAR_ID_TOAD_BLUE];
}

// Always on. Slice hits come from star swings at the edge of the timing window. Their angles become foul.
static void removeSliceHits(void) {
    setBattingAngle(0, 1, LATE_SLICE_FRAME, -600);
    setBattingAngle(1, 1, LATE_SLICE_FRAME, -600);
    setBattingAngle(2, 1, LATE_SLICE_FRAME, -550);
    setBattingAngle(2, 0, EARLY_SLICE_FRAME, 700);
    setBattingAngle(0, 1, EARLY_SLICE_FRAME, 600);
    setBattingAngle(1, 1, EARLY_SLICE_FRAME, 700);
    setBattingAngle(2, 1, EARLY_SLICE_FRAME, 650);
}

void mods_changeMatchTables(void) {
    int i;
    int j;

    if (!mods_isMatch()) {
        return;
    }
    ultimateTeam_startMatch();
    removeSliceHits();
    if (MOD_ON(MOD_CAPTAIN_COST)) {
        starPowerCosts.nonCaptain_CaptainStarCost = 1;
    }
    if (MOD_ON(MOD_STAR_CHANCES)) {
        starChanceProb[0] = 75;
    }
    if (MOD_IS(MOD_BOBBLES, MOD_BOBBLES_LESS)) {
        for (i = 0; i < 4; i++) {
            for (j = 0; j < 3; j++) { // the ordinary catches, not the ones off a hard hit
                bobbleChances_ByClass[0][i][j] = 0;
            }
        }
    }
    if (!MOD_IS(MOD_BAD_THROWS, MOD_BAD_THROWS_NORMAL)) {
        badChemistryThrowProb[0] = badChemistryThrowProb[1] = MOD_IS(MOD_BAD_THROWS, MOD_BAD_THROWS_HALF) ? 50 : 100;
    }
    if (MOD_ON(MOD_TOADS)) {
        giveToadsTheSameReach();
    }
    // After a turn, runners ignored the player for half a second.
    for (i = 0; i < VIDEO_RATES; i++) {
        runnerTimingConsts[i].directionChangeCooldown = 1;
    }
}

static void speedUpMonty(void) {
    int team;
    int i;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (inMemRoster[team][i].stats.CharID == CHAR_ID_MONTY) {
                inMemRoster[team][i].stats.Speed += MONTY_EXTRA_SPEED;
            }
        }
    }
}

static void randomizeStats(void) {
    int team;
    int i;

    // The ranges are the ones that the game's own characters cover.
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            StatTable* stats = &inMemRoster[team][i].stats;

            stats->SlapContactSize = RandomInt_Game_Range(30, 90);
            stats->ChargeContactSize = RandomInt_Game_Range(10, 45);
            stats->SlapHitPower = RandomInt_Game_Range(40, 60);
            stats->ChargeHitPower = RandomInt_Game_Range(20, 95);
            stats->BuntingContactSize = RandomInt_Game_Range(20, 80);
            stats->Speed = RandomInt_Game_Range(10, 90);
            stats->ThrowingArm = RandomInt_Game_Range(30, 90);
            stats->CurveBallSpeed = RandomInt_Game_Range(110, 140);
            stats->FastBallSpeed = RandomInt_Game_Range(150, 180);
            stats->Curve = RandomInt_Game_Range(30, 80);
            stats->cursedBall = RandomInt_Game_Range(30, 80);
        }
    }
}

void mods_changeRosterStats(void) {
    if (!mods_isMatch()) {
        return;
    }
    if (MOD_ON(MOD_MONTY_SPEED)) {
        speedUpMonty();
    }
    if (MOD_IS(MOD_STATS, MOD_STATS_RANDOM) && g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE) {
        randomizeStats();
    }
}

void mods_setStartingStars(void) {
    if (!mods_isMatch()) {
        return;
    }
    if (MOD_IS(MOD_STAR_SKILLS, MOD_STAR_SKILLS_UNLIMITED)) {
        g_GameLogic.TeamStars[0] = g_GameLogic.TeamStars[1] = MOST_TEAM_STARS;
    } else if (MOD_ON(MOD_STARTING_STARS)) {
        g_GameLogic.TeamStars[0] = g_GameLogic.TeamStars[1] = modSettings[MOD_STARTING_STARS] - 1;
    }
}

void mods_startPitch(void) {
    framesOnPitchClock = 0;
    if (mods_isMatch() && MOD_IS(MOD_STAR_SKILLS, MOD_STAR_SKILLS_UNLIMITED) && inningSetting.starSkillsSetting != 0) {
        g_GameLogic.TeamStars[0] = g_GameLogic.TeamStars[1] = MOST_TEAM_STARS;
    }
}

BOOL mods_isPitchClockUp(void) {
    if (!MOD_ON(MOD_PITCH_CLOCK) || !mods_isMatch() || practiceLab_isOn()) {
        return FALSE;
    }
    if (framesOnPitchClock < PITCH_CLOCK_FRAMES) {
        framesOnPitchClock++;
        return FALSE;
    }
    framesOnPitchClock = 0;
    return TRUE;
}

BOOL mods_canPitch(void) {
    return !mods_isMatch() || g_Batter.swingInd == 0;
}

BOOL mods_isEephus(void) {
    return MOD_ON(MOD_EEPHUS) && mods_isMatch() && g_Pitcher.AIInd == 0 && g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_NONE &&
           g_Pitcher.nonCaptainStarPitchTriggeredType == 0 &&
           (g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]].buttonInput & INPUT_BUTTON_UP);
}

BOOL mods_canBatterPause(void) {
    if (MOD_IS(MOD_BATTER_PAUSING, MOD_BATTER_PAUSING_OFF)) {
        return FALSE;
    }
    if (MOD_IS(MOD_BATTER_PAUSING, MOD_BATTER_PAUSING_LIMITED)) {
        return g_Batter.swingInd == 0 && !(g_Batter.chargeUp > 0.0f) && g_Batter.buntStatus == 0;
    }
    return TRUE;
}

BOOL mods_isBuntDefenseCalled(void) {
    if (!mods_isMatch() || g_GameLogic.teamIsCPU[g_GameLogic.teamFielding]) {
        return TRUE;
    }
    return (g_Controls[g_GameLogic.teamPort[g_GameLogic.teamFielding]].buttonInput & INPUT_TRIGGER_Z) != 0;
}

void mods_placeExtraInningRunner(void) {
    int team = g_GameLogic.battingTeamIsHome;
    int slot;

    placedRunner = NO_PLACED_RUNNER;
    if (!MOD_IS(MOD_EXTRA_INNINGS, MOD_EXTRA_INNINGS_RUNNER) || !mods_isMatch() || g_Scores.Inning <= g_Scores.inningLimit) {
        return;
    }
    // The player who bats before the first batter of the inning, so that they aren't needed at bat soon.
    slot = g_GameLogic.currentBatterPerTeam[team] - 1;
    if (slot == 0) {
        slot = PLAYERS_PER_TEAM;
    }
    placedRunner = g_GameLogic.battingOrderAndPositionMapping[team][slot][0];
    running_setRunnerRoster(RUNNER_SLOT_FROM_SECOND, placedRunner);
    g_Runners[RUNNER_SLOT_FROM_SECOND].runIsEarned = 0;
    g_Runners[RUNNER_SLOT_FROM_SECOND].pitcherWhoLetRunnerOnBase =
        g_GameLogic.battingOrderAndPositionMapping[g_GameLogic.fieldingTeamIsHome][0][0];
}

BOOL mods_isPlacedRunner(int rosterID) {
    return placedRunner != NO_PLACED_RUNNER && rosterID == placedRunner;
}

void mods_startAtBat(void) {
    doubles_countBatter();
    if (mods_isPlacedRunner(g_Runners[RUNNER_SLOT_BATTER].rosterID)) {
        placedRunner = NO_PLACED_RUNNER;
    }
}
