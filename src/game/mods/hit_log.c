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
#include "main/team_management/roster_data.h"
#include "string.h"

// From the ball's speed in a frame: 60 frames a second, 90 feet for 26.9 units, and 15 mph for 22 feet a second.
#define TENTHS_OF_MPH (10.0f * 60.0f * (90.0f / 26.9f) * (15.0f / 22.0f))
#define HARD_HIT_SPEED 950
#define GRAND_SLAM_RUNS 4

HitLog hitLog[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
AtBatNote atBatNotes[TEAMS_PER_GAME][PLAYERS_PER_TEAM][AT_BAT_NOTES];
static int lastSpeed;
static int lastAngle;

void hitLog_reset(void) {
    memset(hitLog, 0, sizeof(hitLog));
    memset(atBatNotes, 0, sizeof(atBatNotes));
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

// ---- How the at bats ended ----

static void addFielder(AtBatNote* note, int fielder) {
    if (note->count < AT_BAT_NOTE_FIELDERS && fielder >= 0 && fielder < PLAYERS_PER_TEAM) {
        note->fielders[note->count / 2] |= (fielder + 1) << (4 * (note->count % 2));
        note->count++;
    }
}

static int getFielder(const AtBatNote* note, int i) {
    return note->fielders[i / 2] >> (4 * (i % 2)) & 0xF;
}

// Everyone who had the ball, up to the one who made out number `outs` of the play. Someone who drops it and picks it up
// again counts once.
static void addThrows(AtBatNote* note, int outs) {
    int last = -1;
    int i;

    for (i = 0; i < ARRAY_COUNT(storedInningInfo.catches); i++) {
        const PlayCatchRecord* held = &storedInningInfo.catches[i];

        if (held->fielderIndex < 0) {
            break;
        }
        if (held->fielderIndex != last) {
            addFielder(note, held->fielderIndex);
        }
        last = held->fielderIndex;
        if (held->outsDuringPossession >= outs) {
            break;
        }
    }
}

static void noteAtBat(int rosterID, int result, int fielder) {
    int atBat = BatterStats_P1_P2[g_GameLogic.teamBatting][rosterID].plateAppearances - 1; // with this one
    int outs = g_BallsStrikesOuts.outs - g_BallsStrikesOuts.storedOuts;
    AtBatNote* note;

    if (atBat < 0) {
        return;
    }
    note = &atBatNotes[g_GameLogic.teamBatting][rosterID][atBat % AT_BAT_NOTES];
    memset(note, 0, sizeof(*note));
    note->kind = result;
    switch (result) {
        case AT_BAT_RESULT_CAUGHT:
        case AT_BAT_RESULT_CAUGHT_LINE_DRIVE:
        case AT_BAT_RESULT_CAUGHT_FOUL:
        case AT_BAT_RESULT_ERROR:
            addFielder(note, fielder);
            break;
        case AT_BAT_RESULT_SAC_FLY:
            addFielder(note, storedInningInfo.catches[0].fielderIndex);
            break;
        case AT_BAT_RESULT_OUT:
        case AT_BAT_RESULT_BUNT:
        case AT_BAT_RESULT_FIELDERS_CHOICE:
        case AT_BAT_RESULT_DOUBLE_PLAY:
            if (outs > 0) {
                addThrows(note, outs);
            }
            break;
    }
}

static char* write(char* text, const char* more) {
    strcpy(text, more);
    return text + strlen(more);
}

static const char* const kindNames[] = {
    "-", "K", "BB", "HBP", "", "L", "F", "1B", "2B", "3B", "HR", "E", "FC", "SAC", "SF", "DP", "F",
};

char* hitLog_writeAtBat(int team, int player, int atBat, char* text) {
    const AtBatNote* note = &atBatNotes[team][player][atBat % AT_BAT_NOTES];
    int i;

    text = write(text, kindNames[note->kind]);
    if (note->count == 0) {
        return note->kind == AT_BAT_RESULT_OUT ? write(text, "Out") : text;
    }
    if (note->kind == AT_BAT_RESULT_OUT && note->count == 1) {
        *text++ = getFielder(note, 0) + '0';
        return write(text, "U"); // unassisted
    }
    // Letters that stand for a word get a space before a throw: "DP 6-4-3", but "F8" and "SF9".
    if (note->kind == AT_BAT_RESULT_DOUBLE_PLAY || note->kind == AT_BAT_RESULT_FIELDERS_CHOICE ||
        note->kind == AT_BAT_RESULT_BUNT) {
        *text++ = ' ';
    }
    for (i = 0; i < note->count; i++) {
        if (i > 0) {
            *text++ = '-';
        }
        *text++ = getFielder(note, i) + '0';
    }
    *text = '\0';
    return text;
}

void hitLog_endAtBat(int rosterID, int result, int fielder) {
    HitLog* log = &hitLog[g_GameLogic.teamBatting][rosterID];

#if AUTO_TEST
    OSReport("AUTO TEST inning %d half %d score %d-%d result %d\n", g_Scores.Inning, g_Scores.halfInning,
             g_Scores.scores[0].total, g_Scores.scores[1].total, result);
#endif

    if (mods_isMatch()) {
        noteAtBat(rosterID, result, fielder);
    }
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
