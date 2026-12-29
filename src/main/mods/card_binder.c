#include "main/mods/card_binder.h"
#include "main/mcard/mcard.h"
#include "main/mods/profiles.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define BINDERS_MAGIC 'BND2'

typedef struct CardBinder {
    u8 cards[CARD_SET_BYTES];
    u16 wins;
    u16 losses;
} CardBinder;

typedef struct BindersBlock {
    u32 magic;
    u16 crc; // of the binders
    u16 spare;
    CardBinder binders[PROFILE_COUNT];
} BindersBlock;

SAVE_CHECK_ROOM(BindersBlock, SAVE_BINDERS_ROOM);

// Up to version 1.0.0 it only knew whether a card was ever a foil.
#define OLD_BINDERS_MAGIC 'BIND'
#define OLD_CARD_BYTES ((CARD_COUNT + 7) / 8)

typedef struct OldCardBinder {
    u8 cards[OLD_CARD_BYTES];
    u8 foils[OLD_CARD_BYTES];
    u16 wins;
    u16 losses;
} OldCardBinder;

typedef struct OldBindersBlock {
    u32 magic;
    u16 crc; // of the binders
    u16 spare;
    OldCardBinder binders[PROFILE_COUNT];
} OldBindersBlock;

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

void cardBinder_store(u8* padding) {
    BindersBlock* block = (BindersBlock*)&padding[SAVE_BINDERS_OFFSET];

    block->magic = BINDERS_MAGIC;
    block->spare = 0;
    memcpy(block->binders, binders, sizeof(block->binders));
    block->crc = mcardCrc16((u8*)block->binders, sizeof(block->binders));
}

static void loadOld(u8* padding) {
    const OldBindersBlock* block = (OldBindersBlock*)&padding[SAVE_OLD_BINDERS_OFFSET];
    int i;
    int k;

    if (block->magic != OLD_BINDERS_MAGIC || block->crc != mcardCrc16((u8*)block->binders, sizeof(block->binders))) {
        return;
    }
    for (i = 0; i < PROFILE_COUNT; i++) {
        const OldCardBinder* old = &block->binders[i];

        for (k = 0; k < CARD_COUNT; k++) {
            if (old->cards[k / 8] >> k % 8 & 1) {
                cardSet_add(binders[i].cards, k, CARD_NORMAL);
            }
            if (old->foils[k / 8] >> k % 8 & 1) {
                cardSet_add(binders[i].cards, k, CARD_FOIL);
            }
        }
        binders[i].wins = old->wins;
        binders[i].losses = old->losses;
    }
}

void cardBinder_load(u8* padding) {
    const BindersBlock* block = (BindersBlock*)&padding[SAVE_BINDERS_OFFSET];

    if (block->magic == BINDERS_MAGIC && block->crc == mcardCrc16((u8*)block->binders, sizeof(block->binders))) {
        memcpy(binders, block->binders, sizeof(binders));
    } else {
        loadOld(padding);
    }
}
