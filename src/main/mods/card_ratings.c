#include "main/mods/card_ratings.h"
#include "main/mods/stat_bars.h"

#define LOWEST 40 // of the worst character
#define STEPS 52  // from there to the best one
#define HIGHEST 99

const char* const cardRatingNames[CARD_RATING_COUNT] = { "POW", "CON", "PIT", "FLD", "ARM", "RUN" };

static int toRating(f32 score, f32 worst, f32 best) {
    int rating = LOWEST + (int)(STEPS * (score - worst) / (best - worst) + 0.5f);

    return rating < LOWEST ? LOWEST : rating > HIGHEST ? HIGHEST : rating;
}

// Everybody bats, so that counts most. After it comes the job that suits the player best, and a bit of the rest.
static int rateOverall(const StatTable* stats, const CardRatings* ratings) {
    int batting = toRating(statBars_rateBatting(stats), 0.3f, 1.45f);
    int pitching = ratings->values[RATING_PITCHING];
    int fielding = ratings->values[RATING_FIELDING];
    int best = pitching > fielding ? pitching : fielding;
    int other = pitching + fielding - best;

    return (int)(0.4f * batting + 0.4f * best + 0.12f * ratings->values[RATING_SPEED] + 0.08f * other + 6.5f);
}

void cardRatings_get(const StatTable* stats, CardRatings* ratings) {
    int overall;

    ratings->values[RATING_POWER] = toRating(0.65f * stats->ChargeHitPower + 0.35f * stats->SlapHitPower, 15.0f, 92.0f);
    ratings->values[RATING_CONTACT] = toRating(0.7f * stats->SlapContactSize + 0.3f * stats->ChargeContactSize, 25.0f, 85.0f);
    ratings->values[RATING_PITCHING] = toRating(statBars_ratePitching(stats), 6.4f, 13.3f);
    ratings->values[RATING_FIELDING] = toRating(statBars_rateFielding(stats), 4.9f, 13.3f);
    ratings->values[RATING_ARM] = toRating(stats->ThrowingArm, 30.0f, 100.0f);
    ratings->values[RATING_SPEED] = toRating(stats->Speed, 10.0f, 90.0f);
    overall = rateOverall(stats, ratings);
    ratings->overall = overall > HIGHEST ? HIGHEST : overall;
}
