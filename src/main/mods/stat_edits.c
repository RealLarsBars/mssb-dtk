#include "main/mods/stat_edits.h"
#include "main/mcard/mcard.h"
#include "main/mods/mod_settings.h"
#include "main/mods/save_layout.h"
#include "main/team_management/roster_data.h"
#include "string.h"

#define EDITS_MAGIC 'STAT'

#define NOT_EDITED 0 // in place of a value plus 1

// Where a stat is: a byte of StatTable, or one of its fielding abilities.
typedef struct StatPlace {
    u8 offset;
    u8 lowest;
    u8 highest;
    u32 ability; // 0: none
} StatPlace;

#define STAT_BYTE(field, lowest, highest) { OFFSET_OF(StatTable, field), lowest, highest, 0 }
#define STAT_ABILITY(ability) { 0, FALSE, TRUE, ability }

// The match adds up to 50 to the stats of superstars, and 20 to their pitch speeds.
static const StatPlace places[STAT_COUNT] = {
    STAT_BYTE(SlapContactSize, 1, 100),
    STAT_BYTE(ChargeContactSize, 1, 100),
    STAT_BYTE(SlapHitPower, 1, 100),
    STAT_BYTE(ChargeHitPower, 1, 100),
    STAT_BYTE(BuntingContactSize, 1, 100),
    STAT_BYTE(HitTrajectoryHighLow, TRAJ_HIGH_LOW_LEVEL, TRAJ_HIGH_LOW_LOW),
    STAT_BYTE(HitTrajectoryPushPull, TRAJ_PUSH_PULL_NEUTRAL, TRAJ_PUSH_PULL_PUSH),
    STAT_ABILITY(FIELDING_ABILITIES_SUPER_CURVE),
    STAT_BYTE(NonCaptainStarSwing, REGULAR_STAR_SWING_POPFLY, REGULAR_STAR_SWING_LINEDRIVE),
    STAT_BYTE(CurveBallSpeed, 90, 160),
    STAT_BYTE(FastBallSpeed, 130, 200),
    STAT_BYTE(Curve, 1, 100),
    STAT_BYTE(curveControl, 1, 100),
    STAT_BYTE(cursedBall, 1, 100),
    STAT_BYTE(NonCaptainStarPitch, STAR_PITCH_KIND_BREAKING_BALL, STAR_PITCH_KIND_CHANGE_UP),
    STAT_BYTE(Speed, 1, 100),
    STAT_BYTE(ThrowingArm, 1, 100),
    STAT_BYTE(Weight, 0, 4),
    STAT_ABILITY(FIELDING_ABILITIES_LASER),
    STAT_ABILITY(FIELDING_ABILITIES_QUICK_THROW),
    STAT_ABILITY(FIELDING_ABILITIES_SUPER_CATCH),
    STAT_ABILITY(FIELDING_ABILITIES_BALL_DASH),
};

#define SAVED_STATS 32 // room for more

typedef struct EditsBlock {
    u32 magic;
    u16 crc; // of the edits
    u16 spare;
    u8 edits[NUM_CHOOSABLE_CHARACTERS][SAVED_STATS]; // the value plus 1, or NOT_EDITED
} EditsBlock;

SAVE_CHECK_ROOM(EditsBlock, SAVE_STAT_EDITS_ROOM);

static u8 edits[NUM_CHOOSABLE_CHARACTERS][SAVED_STATS];
static StatTable normalStats[NUM_CHOOSABLE_CHARACTERS];
static BOOL isTableLoaded;
static BOOL hasChanged; // since it was saved

static StatTable* getGameStats(int character) {
    return &Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats;
}

static int read(const StatTable* stats, STAT stat) {
    const StatPlace* place = &places[stat];

    if (place->ability != 0) {
        return (stats->FieldingStats & place->ability) != 0;
    }
    return ((const u8*)stats)[place->offset];
}

static void write(StatTable* stats, STAT stat, int value) {
    const StatPlace* place = &places[stat];

    if (place->ability == 0) {
        ((u8*)stats)[place->offset] = value;
    } else if (value) {
        stats->FieldingStats |= place->ability;
    } else {
        stats->FieldingStats &= ~place->ability;
    }
}

int statEdits_getLowest(STAT stat) {
    return places[stat].lowest;
}

int statEdits_getHighest(STAT stat) {
    return places[stat].highest;
}

int statEdits_getNormal(int character, STAT stat) {
    return read(&normalStats[character], stat);
}

int statEdits_get(int character, STAT stat) {
    int edit = edits[character][stat];

    return edit == NOT_EDITED ? statEdits_getNormal(character, stat) : edit - 1;
}

BOOL statEdits_isEdited(int character) {
    int stat;

    for (stat = 0; stat < STAT_COUNT; stat++) {
        if (edits[character][stat] != NOT_EDITED) {
            return TRUE;
        }
    }
    return FALSE;
}

void statEdits_getTable(int character, StatTable* stats) {
    int stat;

    *stats = normalStats[character];
    for (stat = 0; stat < STAT_COUNT; stat++) {
        if (edits[character][stat] != NOT_EDITED) {
            write(stats, (STAT)stat, edits[character][stat] - 1);
        }
    }
}

void statEdits_apply(void) {
    int i;

    if (!isTableLoaded) {
        return;
    }
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if (MOD_IS(MOD_STATS, MOD_STATS_EDITED)) {
            statEdits_getTable(i, getGameStats(i));
        } else {
            *getGameStats(i) = normalStats[i];
        }
    }
}

void statEdits_onTableLoaded(void) {
    int i;

    // The green Hammer Bro bats from the left side here, unless a player changes it.
    getGameStats(CHAR_ID_BRO_HAMMER)->BattingStance = BATTING_HAND_LEFT;
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        normalStats[i] = *getGameStats(i);
    }
    isTableLoaded = TRUE;
    statEdits_apply();
}

void statEdits_set(int character, STAT stat, int value) {
    edits[character][stat] = value == statEdits_getNormal(character, stat) ? NOT_EDITED : value + 1;
    hasChanged = TRUE;
    if (!MOD_IS(MOD_STATS, MOD_STATS_EDITED)) {
        mods_set(MOD_STATS, MOD_STATS_EDITED);
    }
    statEdits_apply();
}

void statEdits_reset(int character) {
    memset(edits[character], NOT_EDITED, sizeof(edits[character]));
    hasChanged = TRUE;
    statEdits_apply();
}

// ---- The part of the save file ----

static u16 getCrc(EditsBlock* block) {
    return mcardCrc16((u8*)block->edits, sizeof(block->edits));
}

BOOL statEdits_isSaveNeeded(void) {
    return hasChanged;
}

void statEdits_store(u8* padding) {
    EditsBlock* block = (EditsBlock*)&padding[SAVE_STAT_EDITS_OFFSET];

    block->magic = EDITS_MAGIC;
    memcpy(block->edits, edits, sizeof(edits));
    block->crc = getCrc(block);
    hasChanged = FALSE;
}

void statEdits_load(u8* padding) {
    EditsBlock* block = (EditsBlock*)&padding[SAVE_STAT_EDITS_OFFSET];

    if (block->magic == EDITS_MAGIC && block->crc == getCrc(block)) {
        memcpy(edits, block->edits, sizeof(edits));
        statEdits_apply();
    }
}
