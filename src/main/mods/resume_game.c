#include "main/mods/resume_game.h"
#include "main/mcard/mcard.h"
#include "main/mods/card_sector.h"
#include "main/mods/mod_settings.h"
#include "main/mods/save_store.h"
#include "string.h"

#define GAME_MAGIC 'GAM1'

SAVE_CHECK_ROOM(UnfinishedGame, SAVE_GAME_ROOM);

// The last block of g_SaveImage. A save makes all of its parts again first, so between saves its memory is free.
#define WRITE_BLOCK ((u8*)&g_SaveImage + SAVE_IMAGE_BYTES - STORE_BLOCK_BYTES)

UnfinishedGame unfinishedGame;

static BOOL isStarting;
static BOOL isWriteWaiting;
static BOOL hasOwnSettings; // modSettings are those of the unfinished game, or have the rules of a season
static u8 ownSettings[MOD_COUNT];

static const u8 statPlaces[RESUME_STATS] = {
    OFFSET_OF(StatTable, CurveBallSpeed),    OFFSET_OF(StatTable, FastBallSpeed),     OFFSET_OF(StatTable, cursedBall),
    OFFSET_OF(StatTable, Curve),             OFFSET_OF(StatTable, curveControl),      OFFSET_OF(StatTable, SlapContactSize),
    OFFSET_OF(StatTable, ChargeContactSize), OFFSET_OF(StatTable, SlapHitPower),      OFFSET_OF(StatTable, ChargeHitPower),
    OFFSET_OF(StatTable, BuntingContactSize), OFFSET_OF(StatTable, Speed),            OFFSET_OF(StatTable, ThrowingArm),
};

void resumeGame_readStats(const StatTable* stats, u8* values) {
    int i;

    for (i = 0; i < RESUME_STATS; i++) {
        values[i] = ((const u8*)stats)[statPlaces[i]];
    }
}

void resumeGame_setStats(StatTable* stats, const u8* values) {
    int i;

    for (i = 0; i < RESUME_STATS; i++) {
        ((u8*)stats)[statPlaces[i]] = values[i];
    }
}

void resumeGame_readBars(const StatTable* stats, u8* bars) {
    memcpy(bars, &stats->BattingStatBar, RESUME_STAT_BARS);
}

void resumeGame_setBars(StatTable* stats, const u8* bars) {
    memcpy(&stats->BattingStatBar, bars, RESUME_STAT_BARS);
}

BOOL resumeGame_isThere(void) {
    return unfinishedGame.size != 0;
}

void resumeGame_forget(void) {
    unfinishedGame.size = 0;
}

// ---- The part of the save file ----

static u16 getCrc(const UnfinishedGame* game) {
    return mcardCrc16((u8*)&game->size, sizeof(*game) - OFFSET_OF(UnfinishedGame, size));
}

static void stamp(void) {
    unfinishedGame.magic = GAME_MAGIC;
    unfinishedGame.crc = getCrc(&unfinishedGame);
}

void resumeGame_store(u8* padding) {
    stamp();
    memcpy(&padding[SAVE_GAME_OFFSET], &unfinishedGame, sizeof(unfinishedGame));
}

void resumeGame_load(u8* padding) {
    const UnfinishedGame* saved = (UnfinishedGame*)&padding[SAVE_GAME_OFFSET];

    if (saved->magic == GAME_MAGIC && saved->size == sizeof(*saved) && saved->crc == getCrc(saved)) {
        unfinishedGame = *saved;
    }
}

void resumeGame_write(void) {
    isWriteWaiting = TRUE;
}

// The block that is being written mustn't change.
void resumeGame_update(void) {
    if (isWriteWaiting && !cardSector_isWriting()) {
        isWriteWaiting = FALSE;
        if (saveStore_canBuildGame()) {
            stamp();
            cardSector_write(WRITE_BLOCK, saveStore_buildGame(WRITE_BLOCK, (u8*)&unfinishedGame, sizeof(unfinishedGame)));
        }
    }
    cardSector_update();
}

// ---- Going on with it ----

void resumeGame_keepOwnSettings(void) {
    if (!hasOwnSettings) {
        memcpy(ownSettings, modSettings, sizeof(ownSettings));
        hasOwnSettings = TRUE;
    }
}

void resumeGame_start(void) {
    u8 settings[MOD_COUNT];

    resumeGame_keepOwnSettings();
    modSave_unpackChoices(unfinishedGame.choices, unfinishedGame.modCount, settings);
    mods_loadSettings(settings);
    isStarting = TRUE;
}

BOOL resumeGame_isStarting(void) {
    return isStarting;
}

void resumeGame_noteStarted(void) {
    isStarting = FALSE;
}

void resumeGame_stop(void) {
    if (hasOwnSettings) {
        hasOwnSettings = FALSE;
        mods_loadSettings(ownSettings);
    }
}

const u8* resumeGame_getOwnSettings(void) {
    return hasOwnSettings ? ownSettings : modSettings;
}
