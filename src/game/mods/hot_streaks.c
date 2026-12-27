#include "game/mods/hot_streaks.h"
#include "game/ball/ball_types.h"
#include "game/batting/batter_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/game_math.h"
#include "game/mods/match_mods.h"
#include "game/stats/at_bat_types.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/mod_settings.h"
#include "main/team_management/character_tables.h"
#include "string.h"

#define HITS_TO_BE_HOT 3
#define POWER_PER_LEVEL 0.1f
#define TURN_PER_LEVEL ANGLE4K(4)

// The foul lines: 90 degrees apart, around center field at 90
#define RIGHT_FOUL_LINE ANGLE4K(45)
#define LEFT_FOUL_LINE ANGLE4K(135)

u8 hotStreakHits[TEAMS_PER_GAME][PLAYERS_PER_TEAM];

void mods_resetHotStreaks(void) {
    memset(hotStreakHits, 0, sizeof(hotStreakHits));
}

void mods_recordAtBat(int result) {
    u8* hits = &hotStreakHits[g_GameLogic.teamBatting][g_Batter.rosterID];

    switch (result) {
    case AT_BAT_RESULT_SINGLE:
    case AT_BAT_RESULT_DOUBLE:
    case AT_BAT_RESULT_TRIPLE:
    case AT_BAT_RESULT_HOME_RUN:
        if (*hits < HITS_TO_BE_HOT + HOT_LEVEL_ON_FIRE) {
            (*hits)++;
        }
        break;
    case AT_BAT_RESULT_WALK:
    case AT_BAT_RESULT_HIT_BY_PITCH:
    case AT_BAT_RESULT_ERROR:
        break;
    default:
        *hits = 0;
        break;
    }
}

int mods_getHotLevel(void) {
    int hits;

    if (!MOD_ON(MOD_HOT_STREAKS) || !mods_isMatch()) {
        return 0;
    }
    hits = hotStreakHits[g_GameLogic.teamBatting][g_Batter.rosterID];
    if (hits < HITS_TO_BE_HOT) {
        return 0;
    }
    return hits == HITS_TO_BE_HOT ? HOT_LEVEL_HOT : HOT_LEVEL_ON_FIRE;
}

f32 mods_getHotPower(void) {
    return 1.0f + POWER_PER_LEVEL * g_Batter.hotLevel;
}

static int getFielderAngle(int position) {
    return calculateAngleFromCoordinates(g_Fielders[position].pos.x, g_Fielders[position].pos.z);
}

void mods_aimHotHit(void) {
    int angle = g_Ball.Hit_HorizontalAngle;
    int mostTurn = g_Batter.hotLevel * TURN_PER_LEVEL;
    int center;
    int rightGap;
    int leftGap;
    int turn;

    if (mostTurn == 0 || angle <= RIGHT_FOUL_LINE || angle >= LEFT_FOUL_LINE ||
        g_Batter.contactType < HIT_CONTACT_TYPE_LEFT_NICE || g_Batter.contactType > HIT_CONTACT_TYPE_RIGHT_NICE) {
        return;
    }
    if (g_Batter.chargeUp > 0.0f && !g_Batter.isStarSwing) {
        return; // charged swings get power instead
    }
    center = getFielderAngle(FIELDING_POSITION_CENTER_FIELD);
    rightGap = (getFielderAngle(FIELDING_POSITION_RIGHT_FIELD) + center) / 2;
    leftGap = (getFielderAngle(FIELDING_POSITION_LEFT_FIELD) + center) / 2;
    turn = (angle < center ? rightGap : leftGap) - angle;
    if (turn > mostTurn) {
        turn = mostTurn;
    } else if (turn < -mostTurn) {
        turn = -mostTurn;
    }
    g_Ball.Hit_HorizontalAngle = angle + turn;
}
