#include "main/mods/card_binder.h"
#include "main/mcard/mcard.h"
#include "main/mods/profiles.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define BINDERS_MAGIC 'BIND'
#define CARD_BYTES ((CARD_COUNT + 7) / 8) // a bit for each card

typedef struct CardBinder {
    u8 cards[CARD_BYTES];
    u8 foils[CARD_BYTES];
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

static CardBinder binders[PROFILE_COUNT];

static BOOL hasBit(const u8* bits, int number) {
    return bits[number / 8] >> number % 8 & 1;
}

void cardBinder_add(int profile, const Card* card) {
    CardBinder* binder = &binders[profile];

    binder->cards[card->number / 8] |= 1 << card->number % 8;
    if (card->kind != CARD_NORMAL) {
        binder->foils[card->number / 8] |= 1 << card->number % 8;
    }
    profiles_noteChange();
}

BOOL cardBinder_has(int profile, int number) {
    return hasBit(binders[profile].cards, number);
}

BOOL cardBinder_hasFoil(int profile, int number) {
    return hasBit(binders[profile].foils, number);
}

int cardBinder_count(int profile, BOOL isFoil) {
    const u8* bits = isFoil ? binders[profile].foils : binders[profile].cards;
    int count = 0;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        count += hasBit(bits, i);
    }
    return count;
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

void cardBinder_load(u8* padding) {
    const BindersBlock* block = (BindersBlock*)&padding[SAVE_BINDERS_OFFSET];

    if (block->magic == BINDERS_MAGIC && block->crc == mcardCrc16((u8*)block->binders, sizeof(block->binders))) {
        memcpy(binders, block->binders, sizeof(binders));
    }
}
