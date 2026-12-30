#include "main/mods/card_stats.h"
#include "Dolphin/ar.h"
#include "Dolphin/os.h"
#include "main/file/aram_stack.h"
#include "string.h"

#define ROOM_BYTES ALIGN_NEXT(sizeof(CardStats) * ALL_CARDS, 32) // of one profile
#define PLACES 2

typedef struct StatsPlace {
    union {
        CardStats stats[ALL_CARDS];
        u8 bytes[ROOM_BYTES];
    } room;
    int profile; // plus 1, or 0
    BOOL isChanged;
    u8 spare[24];
} StatsPlace;

typedef char CardStatsFitInAram[ROOM_BYTES * PROFILE_COUNT <= ARAM_CARD_STATS_BYTES ? 1 : -1];

static StatsPlace places[PLACES] ATTRIBUTE_ALIGN(32);
static int newestPlace;
static u8 isInAram[PROFILE_COUNT]; // FALSE: it has none yet, and the audio memory has something else there
static ARQRequest request;
static volatile BOOL isBusy;

static void noteDone(u32 task) {
    isBusy = FALSE;
}

static void copy(u32 type, u32 from, u32 to) {
    isBusy = TRUE;
    ARQPostRequest(&request, 0, type, ARQ_PRIORITY_HIGH, from, to, ROOM_BYTES, noteDone);
    while (isBusy) {}
}

static u32 getAddress(int profile) {
    return ARAM_CARD_STATS + profile * ROOM_BYTES;
}

static StatsPlace* load(int profile) {
    StatsPlace* place;
    int i;

    for (i = 0; i < PLACES; i++) {
        if (places[i].profile == profile + 1) {
            newestPlace = i;
            return &places[i];
        }
    }
    newestPlace ^= 1;
    place = &places[newestPlace];
    if (place->isChanged) {
        DCFlushRange(&place->room, ROOM_BYTES);
        copy(ARQ_TYPE_MRAM_TO_ARAM, (u32)&place->room, getAddress(place->profile - 1));
        isInAram[place->profile - 1] = TRUE;
    }
    if (isInAram[profile]) {
        DCInvalidateRange(&place->room, ROOM_BYTES);
        copy(ARQ_TYPE_ARAM_TO_MRAM, getAddress(profile), (u32)&place->room);
    } else {
        memset(&place->room, 0, ROOM_BYTES);
    }
    place->profile = profile + 1;
    place->isChanged = FALSE;
    return place;
}

// The name is `card` of the CardStats.
static u32 getName(const Card* card) {
    return card->kind * CARD_COUNT + card->number + 1;
}

const CardStats* cardStats_find(int profile, const Card* card) {
    const CardStats* found = &load(profile)->room.stats[getName(card) - 1];

    return found->card != 0 ? found : NULL;
}

CardStats* cardStats_getAll(int profile) {
    StatsPlace* place = load(profile);

    place->isChanged = TRUE;
    return place->room.stats;
}

static u32 add(u32 total, u32 amount, int bits) {
    u32 most = (1 << bits) - 1;

    return total + amount > most ? most : total + amount;
}

void cardStats_add(int profile, const Card* card, const CardStats* game) {
    CardStats* total = &cardStats_getAll(profile)[getName(card) - 1];

    total->card = getName(card);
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
    int i;

    isInAram[profile] = FALSE;
    for (i = 0; i < PLACES; i++) {
        if (places[i].profile == profile + 1) {
            memset(&places[i].room, 0, ROOM_BYTES);
            places[i].isChanged = FALSE;
        }
    }
}
