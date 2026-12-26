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

#define BAR_STEPS 9

// The scores of the worst and the best character
#define BATTING_WORST 0.435f
#define BATTING_BEST 1.3525f
#define PITCHING_WORST 6.65f
#define PITCHING_BEST 11.7f
#define FIELDING_WORST 1.62f
#define FIELDING_BEST 3.69f
#define SPEED_WORST 10.0f
#define SPEED_BEST 90.0f

static s32 toBar(f32 score, f32 worst, f32 best) {
    s32 bar = 1 + (s32)(BAR_STEPS * (score - worst) / (best - worst) + 0.5f);

    return score <= worst ? 1 : bar > 1 + BAR_STEPS ? 1 + BAR_STEPS : bar;
}

// Contact decides how often a normal swing is a hit. For a charged swing power counts most, and more than evenly: the
// distance of a hit goes with the square of its speed.
static f32 rateBatting(const StatTable* stats) {
    f32 charge = stats->ChargeHitPower / 100.0f;

    return (0.6f * stats->SlapContactSize + 0.3f * stats->SlapHitPower + 0.2f * stats->ChargeContactSize) / 100.0f +
           charge * charge;
}

// Curve counts most: the best has three times the worst one's. Pitch speeds are within 20% of each other.
static f32 ratePitching(const StatTable* stats) {
    return 5.0f * stats->Curve / 60.0f + 1.5f * stats->cursedBall / 50.0f + 1.5f * stats->curveControl / 50.0f +
           (stats->CurveBallSpeed - 110) / 20.0f + (stats->FastBallSpeed - 150) / 25.0f;
}

// The throwing arm, the reach, and the special plays like Laser Beam or Wall Jump. Speed has its own bar.
static f32 rateFielding(const StatTable* stats) {
    const FielderReach* reach = &fielderReaches[stats->CharID];
    u32 plays = stats->FieldingStats & (FIELDING_ABILITIES_WALL_JUMP | FIELDING_ABILITIES_CLAMBER |
                                        FIELDING_ABILITIES_SLIDING_CATCH | FIELDING_ABILITIES_LASER |
                                        FIELDING_ABILITIES_QUICK_THROW | FIELDING_ABILITIES_SUPER_JUMP |
                                        FIELDING_ABILITIES_MAGICAL_CATCH | FIELDING_ABILITIES_TONGUE_CATCH |
                                        FIELDING_ABILITIES_SUCTION | FIELDING_ABILITIES_SUPER_CATCH |
                                        FIELDING_ABILITIES_BALL_DASH);
    f32 score = stats->ThrowingArm / 70.0f + reach->dive / 454.0f + 0.5f * reach->height / 215.0f;

    for (; plays != 0; plays &= plays - 1) {
        score += 0.35f;
    }
    return score;
}

void statBars_get(const StatTable* stats, StatBars* bars) {
    s32 speed = stats->Speed;

    if (stats->CharID == CHAR_ID_MONTY && MOD_ON(MOD_MONTY_SPEED)) {
        speed += MONTY_EXTRA_SPEED;
    }
    bars->batting = toBar(rateBatting(stats), BATTING_WORST, BATTING_BEST);
    bars->pitching = toBar(ratePitching(stats), PITCHING_WORST, PITCHING_BEST);
    bars->fielding = toBar(rateFielding(stats), FIELDING_WORST, FIELDING_BEST);
    bars->running = toBar(speed, SPEED_WORST, SPEED_BEST);
}
