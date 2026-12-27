#ifndef __MODS_STAT_EDITS_H_
#define __MODS_STAT_EDITS_H_

#include "game/character_stats.h"

// The players' own stats for the characters, from the stat editor (menus/mods_menu/stat_editor.h). With MOD_STATS_EDITED, they
// are in the game's table of stats, so everything that reads it goes by them: the match, the stat cards and random teams.

typedef enum _STAT {
    // Batting
    STAT_CONTACT,
    STAT_CHARGE_CONTACT,
    STAT_POWER,
    STAT_CHARGE_POWER,
    STAT_BUNTING,
    STAT_HIT_HEIGHT, // TRAJ_HIGH_LOW
    STAT_HIT_SIDE,   // TRAJ_PUSH_PULL
    STAT_CURVED_HITS,
    STAT_STAR_SWING, // REGULAR_STAR_SWING
    // Pitching
    STAT_PITCH_SPEED,
    STAT_CHARGE_PITCH_SPEED,
    STAT_CURVE,
    STAT_CURVE_CONTROL,
    STAT_CURSED_BALL,
    STAT_STAR_PITCH, // STAR_PITCH_KIND
    // Running and fielding
    STAT_SPEED,
    STAT_ARM,
    STAT_WEIGHT,
    STAT_LASER_BEAM,
    STAT_QUICK_THROW,
    STAT_SUPER_CATCH,
    STAT_BALL_DASH,
    STAT_COUNT
} STAT;

// StatTable.NonCaptainStarPitch
typedef enum _STAR_PITCH_KIND {
    STAR_PITCH_KIND_NONE,
    STAR_PITCH_KIND_BREAKING_BALL,
    STAR_PITCH_KIND_FASTBALL,
    STAR_PITCH_KIND_CHANGE_UP,
} STAR_PITCH_KIND;

int statEdits_getLowest(STAT stat);
int statEdits_getHighest(STAT stat);

int statEdits_get(int character, STAT stat);
int statEdits_getNormal(int character, STAT stat);
BOOL statEdits_isEdited(int character); // in any stat

// Changing a stat sets MOD_STATS_EDITED. The normal value is no edit.
void statEdits_set(int character, STAT stat, int value);
void statEdits_reset(int character);

// The character's stats with the edits, even without MOD_STATS_EDITED.
void statEdits_getTable(int character, StatTable* stats);

// Call it when the game has just read its table of stats, and when MOD_STATS may have changed.
void statEdits_onTableLoaded(void);
void statEdits_apply(void);

// `padding` is the one of the SaveImage.
BOOL statEdits_isSaveNeeded(void);
void statEdits_store(u8* padding);
void statEdits_load(u8* padding);

#endif // !__MODS_STAT_EDITS_H_
