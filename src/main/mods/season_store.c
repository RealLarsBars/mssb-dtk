#include "main/mods/season_store.h"
#include "Dolphin/ar.h"
#include "Dolphin/os.h"
#include "main/file/aram_stack.h"
#include "string.h"

#define SEASON_MAGIC 'SSN3'

// The season in the save file
typedef struct SeasonSave {
    u32 magic;
    u8 spare[28]; // the next one starts on a multiple of 32, for the copying
    Season season;
    SeasonMatch match;
} SeasonSave;

typedef char SeasonIsCopiedWhole[sizeof(Season) % 32 == 0 ? 1 : -1];
typedef char SeasonFitsInAram[sizeof(Season) <= ARAM_SEASON_BYTES ? 1 : -1];
typedef char SeasonFitsInItsBlock[sizeof(SeasonSave) <= 0x2000 ? 1 : -1];

SeasonMatch seasonMatch;
static BOOL hasSeason;
static BOOL hasChanged; // since it was saved
static int version;
static ARQRequest request;
static volatile BOOL isBusy;

static void noteDone(u32 task) {
    isBusy = FALSE;
}

static void copy(u32 type, u32 from, u32 to) {
    isBusy = TRUE;
    ARQPostRequest(&request, 0, type, ARQ_PRIORITY_HIGH, from, to, sizeof(Season), noteDone);
    while (isBusy) {}
}

void seasonStore_take(Season* season) {
    if (hasSeason) {
        DCInvalidateRange(season, sizeof(*season));
        copy(ARQ_TYPE_ARAM_TO_MRAM, ARAM_SEASON, (u32)season);
    } else {
        memset(season, 0, sizeof(*season));
    }
}

void seasonStore_put(Season* season) {
    DCFlushRange(season, sizeof(*season));
    copy(ARQ_TYPE_MRAM_TO_ARAM, (u32)season, ARAM_SEASON);
    hasSeason = season->rules.teamCount != 0;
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

    if (!hasSeason || size < sizeof(*save)) {
        return 0;
    }
    memset(save, 0, sizeof(*save));
    save->magic = SEASON_MAGIC;
    seasonStore_take(&save->season);
    if (seasonMatch.isOver) {
        save->match = seasonMatch;
    }
    return sizeof(*save);
}

void season_read(const u8* bytes, int size) {
    SeasonSave* save = (SeasonSave*)bytes;

    if (size >= sizeof(*save) && save->magic == SEASON_MAGIC) {
        seasonStore_put(&save->season);
        seasonMatch = save->match;
    }
}
