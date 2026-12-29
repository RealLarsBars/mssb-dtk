#ifndef __MODS_CARD_RATINGS_H_
#define __MODS_CARD_RATINGS_H_

#include "game/character_stats.h"

// The numbers on a card, up to 99. The best character of the game has 92 in each, which leaves room for the better cards.

typedef enum _CARD_RATING {
    RATING_POWER,
    RATING_CONTACT,
    RATING_PITCHING,
    RATING_FIELDING,
    RATING_ARM,
    RATING_SPEED,
    CARD_RATING_COUNT
} CARD_RATING;

typedef struct CardRatings {
    u8 values[CARD_RATING_COUNT];
    u8 overall;
} CardRatings;

extern const char* const cardRatingNames[CARD_RATING_COUNT]; // three letters each

void cardRatings_get(const StatTable* stats, CardRatings* ratings);

// How many points of a better card a character can take until this rating is the highest. Not for RATING_FIELDING.
int cardRatings_getRoom(const StatTable* stats, CARD_RATING rating);

#endif // !__MODS_CARD_RATINGS_H_
