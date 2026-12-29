#include "main/mods/stat_bars.h"
#include "main/mods/mod_settings.h"

// In cm, from the match's FielderHitboxConsts at each character's size
typedef struct FielderReach {
    u16 dive; // how far to the side a dive gets the ball
    u16 height;
} FielderReach;

static const FielderReach fielderReaches[NUM_CHOOSABLE_CHARACTERS] = {
    { 303, 218 }, { 307, 218 }, { 610, 278 }, { 366, 177 }, { 256, 286 }, { 256, 286 },
    { 673, 218 }, { 218, 156 }, { 218, 156 }, { 426, 269 }, { 401, 236 }, { 430, 320 },
    { 241, 183 }, { 224, 182 }, { 264, 222 }, { 280, 259 }, { 252, 222 }, { 555, 218 },
    { 220, 185 }, { 324, 222 }, { 288, 222 }, { 408, 222 }, { 408, 222 }, { 408, 222 },
    { 300, 222 }, { 300, 222 }, { 300, 222 }, { 324, 222 }, { 280, 259 }, { 294, 259 },
    { 294, 259 }, { 294, 259 }, { 294, 259 }, { 420, 360 }, { 420, 360 }, { 420, 360 },
    { 420, 360 }, { 264, 222 }, { 385, 204 }, { 307, 218 }, { 276, 222 }, { 288, 222 },
    { 283, 218 }, { 288, 222 }, { 252, 222 }, { 252, 222 }, { 252, 222 }, { 252, 222 },
    { 288, 222 }, { 288, 222 }, { 288, 222 }, { 288, 222 }, { 324, 222 }, { 324, 222 },
};

// What a special play adds to each fielding job, by how many hits it stops there
typedef struct PlayValue {
    u32 ability;
    f32 middleInfield;
    f32 cornerBase;
    f32 outfield;
} PlayValue;

static const PlayValue playValues[] = {
    { FIELDING_ABILITIES_SUCTION, 2.4f, 0.0f, 0.0f },     { FIELDING_ABILITIES_TONGUE_CATCH, 1.2f, 1.0f, 2.2f },
    { FIELDING_ABILITIES_QUICK_THROW, 1.8f, 0.0f, 0.0f }, { FIELDING_ABILITIES_LASER, 1.3f, 0.7f, 0.0f },
    { FIELDING_ABILITIES_MAGICAL_CATCH, 0.0f, 2.9f, 0.0f }, { FIELDING_ABILITIES_SUPER_JUMP, 0.0f, 2.0f, 0.9f },
    { FIELDING_ABILITIES_WALL_JUMP, 0.0f, 0.0f, 2.0f },   { FIELDING_ABILITIES_CLAMBER, 0.0f, 0.0f, 0.7f },
    { FIELDING_ABILITIES_SUPER_CATCH, 0.4f, 0.4f, 0.7f }, { FIELDING_ABILITIES_SLIDING_CATCH, 0.4f, 0.0f, 0.4f },
    { FIELDING_ABILITIES_BALL_DASH, 0.2f, 0.2f, 0.0f },
};

#define BAR_STEPS 9

// The scores of the worst and the best character
#define BATTING_WORST 0.307f
#define BATTING_BEST 1.519f
#define PITCHING_WORST 6.4f
#define PITCHING_BEST 13.3f
#define FIELDING_WORST 4.92f
#define FIELDING_BEST 13.25f
#define SPEED_WORST 10.0f
#define SPEED_BEST 90.0f

#define OTHER_JOBS_SHARE 0.15f
#define POSITION_BEST 10.0f

typedef enum _FIELDING_JOB { JOB_MIDDLE_INFIELD, JOB_CORNER_BASE, JOB_OUTFIELD, JOB_CATCHER, JOB_COUNT } FIELDING_JOB;

static s32 toBar(f32 score, f32 worst, f32 best) {
    s32 bar = 1 + (s32)(BAR_STEPS * (score - worst) / (best - worst) + 0.5f);

    return score <= worst ? 1 : bar > 1 + BAR_STEPS ? 1 + BAR_STEPS : bar;
}

f32 statBars_rateStarSwing(const StatTable* stats) {
    if (stats->Captain) {
        switch (stats->CaptainStarHitPitch) {
            case CAPTAIN_STAR_TYPE_DK:
            case CAPTAIN_STAR_TYPE_BIRDO:
                return 0.17f;
            case CAPTAIN_STAR_TYPE_MARIO:
            case CAPTAIN_STAR_TYPE_YOSHI:
                return 0.08f;
        }
    }
    return stats->NonCaptainStarSwing == REGULAR_STAR_SWING_LINEDRIVE ? 0.12f : 0.0f;
}

// Contact decides how often a normal swing is a hit. Charge power is cubed, because it is worth little until it is
// enough for home runs. Hits that curve are hard to field, and low ones are easy.
f32 statBars_rateBatting(const StatTable* stats) {
    f32 charge = stats->ChargeHitPower / 100.0f;
    f32 score = (0.7f * stats->SlapContactSize + 0.3f * stats->SlapHitPower + 0.2f * stats->ChargeContactSize) / 100.0f +
                1.2f * charge * charge * charge + statBars_rateStarSwing(stats);

    if (stats->FieldingStats & FIELDING_ABILITIES_SUPER_CURVE) {
        score += 0.17f;
    }
    if (stats->HitTrajectoryHighLow == TRAJ_HIGH_LOW_LOW) {
        score -= 0.1f;
    }
    return score;
}

// Curve counts most by far. Pitch speeds are within 20% of each other.
f32 statBars_ratePitching(const StatTable* stats) {
    return 7.0f * stats->Curve / 60.0f + stats->cursedBall / 50.0f + 0.75f * stats->curveControl / 50.0f +
           (stats->CurveBallSpeed - 110) / 20.0f + (stats->FastBallSpeed - 150) / 25.0f;
}

// Each job needs something else: the middle infield long dives, the corner bases height, the outfield speed. Catchers
// only need the arm.
static void rateJobs(const StatTable* stats, f32* jobs) {
    f32 dive = fielderReaches[stats->CharID].dive / 100.0f;
    f32 height = fielderReaches[stats->CharID].height / 100.0f;
    f32 arm = stats->ThrowingArm / 100.0f;
    f32 body = 0.2f * stats->Weight; // the heavier, the wider they block the ball
    f32 middleInfield = dive + 2.0f * arm + body;
    f32 cornerBase = 0.5f * dive + 1.1f * height + 2.0f * arm + body - 0.6f;
    f32 outfield = 0.6f * dive + 2.5f * stats->Speed / 100.0f + 2.0f * arm + body;
    s32 i;

    for (i = 0; i < ARRAY_COUNT(playValues); i++) {
        if (stats->FieldingStats & playValues[i].ability) {
            middleInfield += playValues[i].middleInfield;
            cornerBase += playValues[i].cornerBase;
            outfield += playValues[i].outfield;
        }
    }
    jobs[JOB_MIDDLE_INFIELD] = middleInfield;
    jobs[JOB_CORNER_BASE] = cornerBase;
    jobs[JOB_OUTFIELD] = outfield;
    jobs[JOB_CATCHER] = 6.5f * arm;
}

// Mostly how good a character is in the job that suits them best, as nobody plays the others.
f32 statBars_rateFielding(const StatTable* stats) {
    f32 jobs[JOB_COUNT];
    f32 best = 0.0f;
    f32 total = 0.0f;
    s32 i;

    rateJobs(stats, jobs);
    for (i = 0; i < JOB_COUNT; i++) {
        total += jobs[i];
        if (jobs[i] > best) {
            best = jobs[i];
        }
    }
    return best + OTHER_JOBS_SHARE * (total - best);
}

f32 statBars_ratePosition(const StatTable* stats, s32 position) {
    static const u8 positionJobs[PLAYERS_PER_TEAM] = {
        JOB_COUNT,           JOB_CATCHER,  JOB_CORNER_BASE, JOB_MIDDLE_INFIELD, JOB_CORNER_BASE,
        JOB_MIDDLE_INFIELD, JOB_OUTFIELD, JOB_OUTFIELD,    JOB_OUTFIELD,
    };
    f32 jobs[JOB_COUNT];

    if (position == FIELDING_POSITION_PITCHER) {
        return POSITION_BEST * (statBars_ratePitching(stats) - PITCHING_WORST) / (PITCHING_BEST - PITCHING_WORST);
    }
    rateJobs(stats, jobs);
    return POSITION_BEST * (jobs[positionJobs[position]] - FIELDING_WORST) / (FIELDING_BEST - FIELDING_WORST);
}

void statBars_get(const StatTable* stats, StatBars* bars) {
    s32 speed = stats->Speed;

    if (stats->CharID == CHAR_ID_MONTY && MOD_ON(MOD_MONTY_SPEED)) {
        speed += MONTY_EXTRA_SPEED;
    }
    bars->batting = toBar(statBars_rateBatting(stats), BATTING_WORST, BATTING_BEST);
    bars->pitching = toBar(statBars_ratePitching(stats), PITCHING_WORST, PITCHING_BEST);
    bars->fielding = toBar(statBars_rateFielding(stats), FIELDING_WORST, FIELDING_BEST);
    bars->running = toBar(speed, SPEED_WORST, SPEED_BEST);
}
