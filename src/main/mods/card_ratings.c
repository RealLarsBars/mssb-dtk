#include "main/mods/card_ratings.h"
#include "main/mods/stat_bars.h"

#define LOWEST 40 // of the worst character
#define STEPS 52  // from there to the best one
#define HIGHEST 99
#define MOST_POWER 100 // that a match counts, of either swing

const char* const cardRatingNames[CARD_RATING_COUNT] = { "POW", "CON", "PIT", "FLD", "ARM", "RUN" };

typedef struct RatingScale {
    f32 worst; // of all characters
    f32 best;
    f32 perPoint; // what a point of a better card adds
} RatingScale;

// A point of pitching goes to the curve, its control and the cursed ball, and half of it to the pitch speeds.
static const RatingScale scales[CARD_RATING_COUNT] = {
    { 15.0f, 90.0f, 1.0f }, { 25.0f, 85.0f, 1.0f }, { 6.4f, 13.3f, 0.1967f }, { 4.9f, 13.3f, 0.0f }, { 30.0f, 100.0f, 1.0f }, { 10.0f, 90.0f, 1.0f },
};

static int toRating(f32 score, f32 worst, f32 best) {
    int rating = LOWEST + (int)(STEPS * (score - worst) / (best - worst) + 0.5f);

    return rating < LOWEST ? LOWEST : rating > HIGHEST ? HIGHEST : rating;
}

static f32 getScore(const StatTable* stats, CARD_RATING rating) {
    switch (rating) {
    case RATING_POWER:
        return 0.65f * stats->ChargeHitPower + 0.35f * stats->SlapHitPower;
    case RATING_CONTACT:
        return 0.7f * stats->SlapContactSize + 0.3f * stats->ChargeContactSize;
    case RATING_PITCHING:
        return statBars_ratePitching(stats);
    case RATING_FIELDING:
        return statBars_rateFielding(stats);
    case RATING_ARM:
        return stats->ThrowingArm;
    default:
        return stats->Speed;
    }
}

int cardRatings_getRoom(const StatTable* stats, CARD_RATING rating) {
    const RatingScale* scale = &scales[rating];
    f32 highest = scale->worst + (scale->best - scale->worst) * (HIGHEST - LOWEST) / STEPS;
    f32 room = (highest - getScore(stats, rating)) / scale->perPoint;

    if (rating == RATING_POWER) {
        // Each point goes to both swings, and one that is full gives the rest to the other.
        room = 0.5f * (MOST_POWER - stats->ChargeHitPower + MOST_POWER - stats->SlapHitPower);
    }
    return room > 0.0f ? (int)room + 1 : 0;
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
    int i;

    for (i = 0; i < CARD_RATING_COUNT; i++) {
        ratings->values[i] = toRating(getScore(stats, (CARD_RATING)i), scales[i].worst, scales[i].best);
    }
    overall = rateOverall(stats, ratings);
    ratings->overall = overall > HIGHEST ? HIGHEST : overall;
}
