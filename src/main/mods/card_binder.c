#include "main/mods/card_binder.h"
#include "main/mods/profiles.h"
#include "string.h"

typedef struct CardBinder {
    u8 cards[CARD_SET_BYTES];
    u16 wins;
    u16 losses;
} CardBinder;

static CardBinder binders[PROFILE_COUNT];

void cardBinder_add(int profile, const Card* card) {
    cardSet_add(binders[profile].cards, card->number, (CARD_KIND)card->kind);
    profiles_noteChange();
}

BOOL cardBinder_has(int profile, int number, CARD_KIND kind) {
    return cardSet_has(binders[profile].cards, number, kind);
}

int cardBinder_count(int profile, CARD_KIND kind) {
    return cardSet_count(binders[profile].cards, kind);
}

void cardBinder_endGame(int profile, BOOL isWon) {
    u16* total = isWon ? &binders[profile].wins : &binders[profile].losses;

    if (*total < 0xFFFF) {
        (*total)++;
    }
    profiles_noteChange();
}

int cardBinder_getWins(int profile) {
    return binders[profile].wins;
}

int cardBinder_getLosses(int profile) {
    return binders[profile].losses;
}

void cardBinder_erase(int profile) {
    memset(&binders[profile], 0, sizeof(binders[profile]));
}

void cardBinder_setRecord(int profile, int wins, int losses) {
    binders[profile].wins = wins;
    binders[profile].losses = losses;
}
