#include "main/mods/card_stats.h"
#include "main/mcard/mcard.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define CARD_STATS_MAGIC 'CDST'
#define CARDS_KEPT 40 // for each profile

typedef struct CardStatsBlock {
    u32 magic;
    u16 crc; // of the stats
    u16 spare;
    CardStats stats[PROFILE_COUNT][CARDS_KEPT];
} CardStatsBlock;

SAVE_CHECK_ROOM(CardStatsBlock, SAVE_CARD_STATS_ROOM);

static CardStats stats[PROFILE_COUNT][CARDS_KEPT];

static u32 getName(const Card* card) {
    return card->kind * CARD_COUNT + card->number + 1;
}

static CardStats* find(int profile, u32 name) {
    int i;

    for (i = 0; i < CARDS_KEPT; i++) {
        if (stats[profile][i].card == name) {
            return &stats[profile][i];
        }
    }
    return NULL;
}

const CardStats* cardStats_find(int profile, const Card* card) {
    return find(profile, getName(card));
}

// The card that played last comes first, so the one that hasn't played for the longest time makes room.
static CardStats* moveToFront(int profile, u32 name) {
    CardStats* first = stats[profile];
    CardStats* place = find(profile, name);
    CardStats card;

    if (place != NULL) {
        card = *place;
    } else {
        place = &first[CARDS_KEPT - 1];
        memset(&card, 0, sizeof(card));
        card.card = name;
    }
    memmove(&first[1], first, (place - first) * sizeof(*first));
    *first = card;
    return first;
}

static u32 add(u32 total, u32 amount, int bits) {
    u32 most = (1 << bits) - 1;

    return total + amount > most ? most : total + amount;
}

void cardStats_add(int profile, const Card* card, const CardStats* game) {
    CardStats* total = moveToFront(profile, getName(card));

    total->games = add(total->games, game->games, 10);
    total->homeRuns = add(total->homeRuns, game->homeRuns, 10);
    total->atBats = add(total->atBats, game->atBats, 11);
    total->hits = add(total->hits, game->hits, 11);
    total->runsBattedIn = add(total->runsBattedIn, game->runsBattedIn, 10);
    total->outsPitched = add(total->outsPitched, game->outsPitched, 12);
    total->strikeouts = add(total->strikeouts, game->strikeouts, 10);
    total->earnedRuns = add(total->earnedRuns, game->earnedRuns, 10);
    profiles_noteChange();
}

void cardStats_erase(int profile) {
    memset(stats[profile], 0, sizeof(stats[profile]));
}

void cardStats_store(u8* padding) {
    CardStatsBlock* block = (CardStatsBlock*)&padding[SAVE_CARD_STATS_OFFSET];

    block->magic = CARD_STATS_MAGIC;
    block->spare = 0;
    memcpy(block->stats, stats, sizeof(block->stats));
    block->crc = mcardCrc16((u8*)block->stats, sizeof(block->stats));
}

void cardStats_load(u8* padding) {
    const CardStatsBlock* block = (CardStatsBlock*)&padding[SAVE_CARD_STATS_OFFSET];

    if (block->magic == CARD_STATS_MAGIC && block->crc == mcardCrc16((u8*)block->stats, sizeof(block->stats))) {
        memcpy(stats, block->stats, sizeof(stats));
    }
}
