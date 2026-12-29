#include "main/mods/card_stats.h"
#include "main/mcard/mcard.h"
#include "main/mods/card_sharing.h"
#include "main/mods/extra_save.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define CARD_STATS_MAGIC 'CDST'
#define CARD_STATS_VERSION 1 // 0 ends with the stats
#define RECENT_CARDS 40      // for each profile

typedef struct CardStatsBlock {
    u32 magic;
    u16 crc; // of the stats
    u16 version;
    CardStats stats[PROFILE_COUNT][RECENT_CARDS];
    u32 saveID; // the same as in the ExtraSave
    u8 resets[PROFILE_COUNT];
    u8 spare[3];
} CardStatsBlock;

SAVE_CHECK_ROOM(CardStatsBlock, SAVE_CARD_STATS_ROOM);

#define allStats extraSave.save.cardStats

// Copies of the cards that played last, with the newest one first
static CardStats recent[PROFILE_COUNT][RECENT_CARDS];
static u32 saveID;
static u8 resets[PROFILE_COUNT];

// The name is `card` of the CardStats.
static u32 getName(const Card* card) {
    return card->kind * CARD_COUNT + card->number + 1;
}

const CardStats* cardStats_find(int profile, const Card* card) {
    const CardStats* found = &allStats[profile][getName(card) - 1];

    return found->card != 0 ? found : NULL;
}

static void addToRecent(int profile, const CardStats* card) {
    CardStats* first = recent[profile];
    int i;

    for (i = 0; i < RECENT_CARDS - 1 && first[i].card != card->card; i++) {}
    memmove(&first[1], first, i * sizeof(*first));
    *first = *card;
}

static u32 add(u32 total, u32 amount, int bits) {
    u32 most = (1 << bits) - 1;

    return total + amount > most ? most : total + amount;
}

void cardStats_add(int profile, const Card* card, const CardStats* game) {
    u32 name = getName(card);
    CardStats* total = &allStats[profile][name - 1];

    total->card = name;
    total->games = add(total->games, game->games, 10);
    total->homeRuns = add(total->homeRuns, game->homeRuns, 10);
    total->atBats = add(total->atBats, game->atBats, 11);
    total->hits = add(total->hits, game->hits, 11);
    total->runsBattedIn = add(total->runsBattedIn, game->runsBattedIn, 10);
    total->outsPitched = add(total->outsPitched, game->outsPitched, 12);
    total->strikeouts = add(total->strikeouts, game->strikeouts, 10);
    total->earnedRuns = add(total->earnedRuns, game->earnedRuns, 10);
    addToRecent(profile, total);
    profiles_noteChange();
}

void cardStats_erase(int profile) {
    memset(allStats[profile], 0, sizeof(allStats[profile]));
    memset(recent[profile], 0, sizeof(recent[profile]));
    resets[profile]++;
}

void cardStats_store(u8* padding) {
    CardStatsBlock* block = (CardStatsBlock*)&padding[SAVE_CARD_STATS_OFFSET];

    if (saveID == 0) {
        saveID = cardSharing_makeID();
    }
    memset(block, 0, sizeof(*block));
    block->magic = CARD_STATS_MAGIC;
    block->version = CARD_STATS_VERSION;
    memcpy(block->stats, recent, sizeof(block->stats));
    block->crc = mcardCrc16((u8*)block->stats, sizeof(block->stats));
    block->saveID = saveID;
    memcpy(block->resets, resets, sizeof(block->resets));
}

void cardStats_load(u8* padding) {
    const CardStatsBlock* block = (CardStatsBlock*)&padding[SAVE_CARD_STATS_OFFSET];

    if (block->magic == CARD_STATS_MAGIC && block->crc == mcardCrc16((u8*)block->stats, sizeof(block->stats))) {
        memcpy(recent, block->stats, sizeof(recent));
        if (block->version >= CARD_STATS_VERSION) {
            saveID = block->saveID;
            memcpy(resets, block->resets, sizeof(resets));
        }
    }
}

// The save file is written first, so it can be a step ahead of the ExtraSave.
void cardStats_finishLoad(BOOL isRead) {
    const ExtraSave* save = &extraSave.save;
    int i;
    int j;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (!isRead || save->saveID != saveID || save->resets[i] != resets[i]) {
            memset(allStats[i], 0, sizeof(allStats[i]));
        }
        for (j = 0; j < RECENT_CARDS; j++) {
            const CardStats* card = &recent[i][j];

            if (card->card != 0 && card->card <= ALL_CARDS && card->games >= allStats[i][card->card - 1].games) {
                allStats[i][card->card - 1] = *card;
            }
        }
    }
}

void cardStats_stampExtra(ExtraSave* save) {
    save->saveID = saveID;
    memcpy(save->resets, resets, sizeof(save->resets));
}
