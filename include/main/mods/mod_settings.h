#ifndef __MODS_MOD_SETTINGS_H_
#define __MODS_MOD_SETTINGS_H_

#include "game/mods/auto_test.h"
#include "mssbTypes.h"

// The settings of the Mods menu. They live in the DOL, so the menus write them and the match reads them.
// Every mod has a small number of choices. The menu's names for them are in menus/mods_menu/mod_pages.c, in this order.
typedef enum _MOD {
    // Rules
    MOD_INNINGS,        // the number of innings less 1: 0 to 8
    MOD_MERCY,          // the lead that ends the game, 0 to 20 runs. 0: never
    MOD_EXTRA_INNINGS,  // MOD_EXTRA_INNINGS_*
    MOD_STAR_SKILLS,    // MOD_STAR_SKILLS_*
    MOD_CAPTAIN_COST,   // the captain star skills of a character who isn't the team's captain. 0: 2 stars, 1: 1 star
    MOD_STAR_CHANCES,   // 0: normal, 1: more
    // Batting
    MOD_BATS,         // MOD_BATS_*
    MOD_BUNTING,      // 0: on, 1: off
    MOD_STAR_SWING,   // 0: normal, 1: random
    MOD_HOT_STREAKS,  // on or off
    MOD_BATTER_PAUSING, // MOD_BATTER_PAUSING_*
    // Pitching
    MOD_STAR_PITCH,  // 0: normal, 1: random
    MOD_STAMINA,     // MOD_STAMINA_*
    MOD_STAR_FATIGUE, // whether star pitches tire the pitcher. 0: yes, 1: no
    MOD_PITCH_CLOCK, // on or off
    MOD_EEPHUS,      // on or off
    // Fielding
    MOD_BOBBLES,      // MOD_BOBBLES_*
    MOD_BAD_THROWS,   // MOD_BAD_THROWS_*
    MOD_DROP_SPOT,    // MOD_DROP_SPOT_*
    // Teams
    MOD_DUPLICATES,    // on or off
    MOD_CAPTAINS,      // 0: on the team, 1: a team can play without its captain
    MOD_STARTING_STARS, // 0: from chemistry, else the number of stars plus 1
    MOD_STATS,         // MOD_STATS_*
    MOD_CHEMISTRY,     // MOD_CHEMISTRY_*
    MOD_CAPTAIN_STARS, // 0: captain star skills, 1: regular ones
    MOD_MONTY_SPEED,   // Monty Mole's speed. 0: 60, 1: 70
    MOD_TOADS,         // 0: each its own reach, 1: all the same
    // Stadiums
    MOD_HAZARDS,       // 0: on, 1: off
    MOD_STADIUM_LOOK,  // a STADIUM_LOOK (main/mods/new_parks.h) or MOD_STADIUM_LOOK_RANDOM
    MOD_GARDEN_BLOCKS, // MOD_GARDEN_BLOCKS_*
    MOD_CASTLE_SHAKE,  // 0: on, 1: off
    MOD_WIND,          // on or off
    // Extras
    MOD_REPLAYS,    // 0: on, 1: off
    MOD_BALL_TRAIL, // 0: on, 1: off
    MOD_HOMER_DISTANCE, // on or off
    MOD_LIVE_STATS,     // MOD_LIVE_STATS_*
    MOD_INTROS,         // 0: on, 1: off
    MOD_STADIUM_ORGAN,  // on or off
    MOD_STRETCH,        // on or off
    // Not in the Mods menu: the Play Ball page has it (menus/mods_menu/side_select.h)
    MOD_SERIES, // 0: single games, 1 to 3: best of 3, 5 or 7
    MOD_COUNT,
    MOD_NONE = MOD_COUNT
} MOD;

enum { MOD_EXTRA_INNINGS_NORMAL, MOD_EXTRA_INNINGS_NO_LIMIT, MOD_EXTRA_INNINGS_RUNNER };
enum { MOD_STAR_SKILLS_OFF, MOD_STAR_SKILLS_NORMAL, MOD_STAR_SKILLS_UNLIMITED };
enum { MOD_BATTER_PAUSING_ON, MOD_BATTER_PAUSING_LIMITED, MOD_BATTER_PAUSING_OFF };
enum { MOD_BATS_NORMAL, MOD_BATS_LEFTY, MOD_BATS_RIGHTY };
enum { MOD_STAMINA_NORMAL, MOD_STAMINA_LOW, MOD_STAMINA_ENDLESS };
enum { MOD_BOBBLES_NORMAL, MOD_BOBBLES_LESS, MOD_BOBBLES_OFF, MOD_BOBBLES_ALWAYS };
enum { MOD_BAD_THROWS_NORMAL, MOD_BAD_THROWS_HALF, MOD_BAD_THROWS_ALWAYS };
enum { MOD_DROP_SPOT_LANDING, MOD_DROP_SPOT_SHADOW, MOD_DROP_SPOT_OFF };
enum { MOD_LIVE_STATS_OFF, MOD_LIVE_STATS_START, MOD_LIVE_STATS_ALWAYS };
enum { MOD_STADIUM_LOOK_RANDOM = 3 }; // after the STADIUM_LOOKs
enum { MOD_CHEMISTRY_NORMAL, MOD_CHEMISTRY_VARIANTS, MOD_CHEMISTRY_ALL_GOOD, MOD_CHEMISTRY_ALL_BAD };
enum { MOD_STATS_NORMAL, MOD_STATS_EDITED, MOD_STATS_RANDOM }; // EDITED: the players' own (main/mods/stat_edits.h)
enum { MOD_GARDEN_BLOCKS_NORMAL, MOD_GARDEN_BLOCKS_BRICK, MOD_GARDEN_BLOCKS_METAL, MOD_GARDEN_BLOCKS_NOTE, MOD_GARDEN_BLOCKS_MYSTERY };

typedef enum _MOD_PRESET {
    MOD_PRESET_NORMAL,
    MOD_PRESET_COMPETITIVE,
    MOD_PRESET_SLOT_1,
    MOD_PRESET_SLOT_2,
    MOD_PRESET_SLOT_3,
    MOD_PRESET_SLOT_4,
    MOD_PRESET_COUNT
} MOD_PRESET;

extern u8 modSettings[MOD_COUNT];

// The mods in the order they were made. The save file and the share codes go by it, so both stay good when MOD changes.
// MOD_BUILT_IN has the place of one that is always on now.
#define MODS_EVER_MADE (MOD_COUNT + 5)
#define MOD_BUILT_IN 0xFF
extern const u8 modsByAge[MODS_EVER_MADE];

#define MOD_IS(mod, choice) (modSettings[mod] == (choice))
#define MOD_ON(mod) (modSettings[mod] != 0)
#if AUTO_TEST
#define MODS_INNINGS 1
#else
#define MODS_INNINGS (modSettings[MOD_INNINGS] + 1)
#endif
#define MODS_MOST_INNINGS 9
#define MODS_MOST_MERCY_RUNS 20
#define MODS_PRESET_NAME_LENGTH 12

// Starts with the normal rules. Call it before anything else here.
void mods_init(void);

// Changes a mod and puts every mod that can't work with the new choice back to the original game's rule.
void mods_set(MOD mod, u8 choice);

// How many choices the mod has.
u8 mods_getChoiceCount(MOD mod);

// The first mod that mods_set would put back, or MOD_NONE.
MOD mods_getConflict(MOD mod, u8 choice);

// The normal rules are what the game comes with (MOD_PRESET_NORMAL): 9 innings, copies and so on.
u8 mods_getNormalChoice(MOD mod);
u8 mods_getOriginalChoice(MOD mod); // the original game's rule

#define NORMAL_RULES 4 // goes up when the normal rules change

// Brings settings from the time of older NORMAL_RULES up to date: puts in what the normal rules changed since then, unless
// it conflicts with another setting, and leaves the rest. 0 is from before the normal rules had changes.
void mods_useNormalChanges(u8* settings, int rules);

// Replaces every setting.
void mods_loadSettings(const u8* settings);

void mods_loadPreset(MOD_PRESET preset);

// Only the MOD_PRESET_SLOT_* presets can be saved to. mod_save.h puts them on the memory card.
void mods_savePreset(MOD_PRESET preset, const char* name);
void mods_storePreset(MOD_PRESET preset, const char* name, const u8* settings);
BOOL mods_isPresetSaved(MOD_PRESET preset);
const u8* mods_getPreset(MOD_PRESET preset);

// The name that a saved slot was given.
const char* mods_getPresetName(MOD_PRESET preset);

// The game setup screen only has room for 5 choices, normally 1, 3, 5, 7 and 9 innings. The mod's number takes the place
// of the nearest one: this is that choice (0 to 4), and the number of innings that each choice means.
int mods_getInningsChoice(void);
u8 mods_getInnings(int choice);

// The mercy limit for a game with the mercy rule on.
u8 mods_getMercyRuns(void);

// What the game setup screen starts with.
BOOL mods_isMercyOn(void);
BOOL mods_areStarSkillsOn(void);
BOOL mods_isDropSpotOn(void);

// The stars that a team starts a game with, which character select shows. `fromChemistry` is the original rule's number.
int mods_getStartingStars(int fromChemistry);

#endif // !__MODS_MOD_SETTINGS_H_
