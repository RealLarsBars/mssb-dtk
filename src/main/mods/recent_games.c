#include "main/mods/recent_games.h"
#include "main/file/aram_stack.h"
#include "main/mcard/mcard.h"
#include "main/mods/aram_copy.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define RECENT_MAGIC 'RCT1'
#define ARAM_GAME(which) (ARAM_RECENT_GAMES + (which) * sizeof(RecentGame))

SAVE_CHECK_ROOM(RecentGames, SAVE_RECENT_ROOM);
typedef char RecentGamesFitInAram[sizeof(RecentGame) * RECENT_GAMES <= ARAM_RECENT_GAMES_BYTES ? 1 : -1];
typedef char RecentGameIsCopiedWhole[sizeof(RecentGame) % 32 == 0 ? 1 : -1];
typedef char RecentGamesAreAligned[(OFFSET_OF(SaveImage, padding) + SAVE_RECENT_OFFSET) % 32 == 0 ? 1 : -1];

static BOOL isUsed[RECENT_GAMES]; // the audio memory starts with anything in it
static u8 places[RECENT_GAMES] = { 0, 1, 2, 3 }; // where they are there, the last one first

static RecentGames* getSaved(const u8* padding) {
    return (RecentGames*)&padding[SAVE_RECENT_OFFSET];
}

static u16 getCrc(const RecentGames* saved) {
    return mcardCrc16((u8*)saved->games, sizeof(saved->games));
}

void recentGames_add(const RecentGame* game) {
    int place = places[RECENT_GAMES - 1];
    int i;

    for (i = RECENT_GAMES - 1; i > 0; i--) {
        places[i] = places[i - 1];
        isUsed[i] = isUsed[i - 1];
    }
    places[0] = place;
    isUsed[0] = TRUE;
    aramCopy_put(ARAM_GAME(place), game, sizeof(*game));
}

void recentGames_take(RecentGame* game, int which) {
    if (isUsed[which]) {
        aramCopy_take(game, ARAM_GAME(places[which]), sizeof(*game));
    } else {
        memset(game, 0, sizeof(*game));
    }
}

BOOL recentGames_isWhole(const u8* padding) {
    const RecentGames* saved = getSaved(padding);

    return saved->magic == RECENT_MAGIC && saved->crc == getCrc(saved);
}

const RecentGame* recentGames_get(const u8* padding, int which) {
    return &getSaved(padding)->games[which];
}

void recentGames_store(u8* padding) {
    RecentGames* saved = getSaved(padding);
    int i;

    memset(saved, 0, sizeof(*saved));
    for (i = 0; i < RECENT_GAMES; i++) {
        recentGames_take(&saved->games[i], i);
    }
    saved->magic = RECENT_MAGIC;
    saved->crc = getCrc(saved);
}

void recentGames_load(u8* padding) {
    int i;

    memset(isUsed, 0, sizeof(isUsed));
    if (!recentGames_isWhole(padding)) {
        return;
    }
    for (i = RECENT_GAMES - 1; i >= 0; i--) {
        if (recentGames_get(padding, i)->id != 0) {
            recentGames_add(recentGames_get(padding, i));
        }
    }
}
