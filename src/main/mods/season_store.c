#include "main/mods/season_store.h"
#include "Dolphin/ar.h"
#include "Dolphin/os.h"
#include "main/file/aram_stack.h"
#include "string.h"

typedef char SeasonIsCopiedWhole[sizeof(Season) % 32 == 0 ? 1 : -1];
typedef char SeasonExtrasAreCopiedWhole[sizeof(SeasonExtras) % 32 == 0 ? 1 : -1];
typedef char SeasonFitsInAram[sizeof(Season) + sizeof(SeasonExtras) <= ARAM_SEASON_BYTES ? 1 : -1];
typedef char SeasonExtrasAreAligned[OFFSET_OF(SeasonSave, extras) % 32 == 0 ? 1 : -1];
typedef char SeasonFitsInItsBlock[sizeof(SeasonSave) <= 0x2000 ? 1 : -1];

#define ARAM_EXTRAS (ARAM_SEASON + sizeof(Season))

SeasonMatch seasonMatch;
static BOOL hasSeason;
static BOOL hasExtras;
static BOOL hasChanged; // since it was saved
static int version;
static ARQRequest request;
static volatile BOOL isBusy;

static void noteDone(u32 task) {
    isBusy = FALSE;
}

static void copy(u32 type, u32 from, u32 to, u32 size) {
    isBusy = TRUE;
    ARQPostRequest(&request, 0, type, ARQ_PRIORITY_HIGH, from, to, size, noteDone);
    while (isBusy) {}
}

void seasonStore_take(Season* season) {
    if (hasSeason) {
        DCInvalidateRange(season, sizeof(*season));
        copy(ARQ_TYPE_ARAM_TO_MRAM, ARAM_SEASON, (u32)season, sizeof(*season));
    } else {
        memset(season, 0, sizeof(*season));
    }
}

void seasonStore_put(Season* season) {
    DCFlushRange(season, sizeof(*season));
    copy(ARQ_TYPE_MRAM_TO_ARAM, (u32)season, ARAM_SEASON, sizeof(*season));
    hasSeason = season->rules.teamCount != 0;
    version++;
}

void seasonStore_takeExtras(SeasonExtras* extras) {
    if (hasExtras) {
        DCInvalidateRange(extras, sizeof(*extras));
        copy(ARQ_TYPE_ARAM_TO_MRAM, ARAM_EXTRAS, (u32)extras, sizeof(*extras));
    } else {
        memset(extras, 0, sizeof(*extras));
    }
}

void seasonStore_putExtras(SeasonExtras* extras) {
    DCFlushRange(extras, sizeof(*extras));
    copy(ARQ_TYPE_MRAM_TO_ARAM, (u32)extras, ARAM_EXTRAS, sizeof(*extras));
    hasExtras = TRUE;
    version++;
}

BOOL seasonStore_exists(void) {
    return hasSeason;
}

int seasonStore_getVersion(void) {
    return version;
}

static u8 capRuns(int runs) {
    return runs >= SEASON_NOT_PLAYED ? SEASON_NOT_PLAYED - 1 : runs;
}

void seasonStore_endMatch(int winner, int runs0, int runs1) {
    seasonMatch.winner = winner;
    seasonMatch.runs[0] = capRuns(runs0);
    seasonMatch.runs[1] = capRuns(runs1);
    seasonMatch.isOver = TRUE;
    season_noteChange();
}

// ---- The save file ----

void season_noteChange(void) {
    hasChanged = TRUE;
}

BOOL season_isSaveNeeded(void) {
    return hasChanged;
}

void season_noteSaved(void) {
    hasChanged = FALSE;
}

int season_write(u8* bytes, int size) {
    SeasonSave* save = (SeasonSave*)bytes;

    if ((!hasSeason && !hasExtras) || size < sizeof(*save)) {
        return 0;
    }
    memset(save, 0, sizeof(*save));
    save->magic = SEASON_MAGIC;
    seasonStore_take(&save->season);
    seasonStore_takeExtras(&save->extras);
    if (!hasSeason && save->extras.pastSeasons == 0) {
        return 0;
    }
    if (seasonMatch.isOver) {
        save->match = seasonMatch;
    }
    return sizeof(*save);
}

BOOL season_copySave(SeasonSave* save, const u8* bytes, int size) {
    memset(save, 0, sizeof(*save));
    if (size < SEASON_FIRST_SAVE_BYTES || ((const SeasonSave*)bytes)->magic != SEASON_MAGIC) {
        return FALSE;
    }
    memcpy(save, bytes, size < sizeof(*save) ? size : sizeof(*save));
    return TRUE;
}

void season_read(const u8* bytes, int size) {
    SeasonSave* save = (SeasonSave*)bytes;

    if (size < SEASON_FIRST_SAVE_BYTES || save->magic != SEASON_MAGIC) {
        return;
    }
    seasonStore_put(&save->season);
    seasonMatch = save->match;
    hasExtras = FALSE;
    if (size >= sizeof(*save)) {
        seasonStore_putExtras(&save->extras);
    }
}
