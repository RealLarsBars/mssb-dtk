#include "main/mods/mod_settings.h"
#include "main/frontend/game_settings_types.h"
#include "main/mods/stat_edits.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "string.h"

#define SAVED_PRESETS (MOD_PRESET_COUNT - MOD_PRESET_SLOT_1)
#define DEFAULT_MERCY_RUNS 10 // what the game setup screen's own ON means

// Two choices that can't work together. Picking one puts the other mod back to normal.
typedef struct ModConflict {
    u8 mod;
    u8 choice;
    u8 otherMod;
    u8 otherChoice;
} ModConflict;

#define ANY_CHANGE 0xFF // every choice but the normal one

static const ModConflict conflicts[] = {
    // Without star skills there are no stars to spend.
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_OFF, MOD_STARTING_STARS, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_OFF, MOD_CAPTAIN_COST, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_OFF, MOD_STAR_CHANCES, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_OFF, MOD_STAR_SWING, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_OFF, MOD_STAR_PITCH, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_OFF, MOD_CAPTAIN_STARS, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_OFF, MOD_STAR_FATIGUE, ANY_CHANGE },
    // Endless stamina covers star pitches too.
    { MOD_STAMINA, MOD_STAMINA_ENDLESS, MOD_STAR_FATIGUE, ANY_CHANGE },
    // With unlimited stars the count is always full.
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_UNLIMITED, MOD_STARTING_STARS, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_UNLIMITED, MOD_CAPTAIN_COST, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_UNLIMITED, MOD_STAR_CHANCES, ANY_CHANGE },
    // Random star skills are captain star skills.
    { MOD_STAR_SWING, ANY_CHANGE, MOD_CAPTAIN_STARS, ANY_CHANGE },
    { MOD_STAR_PITCH, ANY_CHANGE, MOD_CAPTAIN_STARS, ANY_CHANGE },
    // Nobody throws badly when everyone gets along.
    { MOD_CHEMISTRY, MOD_CHEMISTRY_ALL_GOOD, MOD_BAD_THROWS, ANY_CHANGE },
    // Edited and random stats replace Monty's speed.
    { MOD_STATS, ANY_CHANGE, MOD_MONTY_SPEED, ANY_CHANGE },
};

#define ORIGINAL_INNINGS (5 - 1)
#define NORMAL_INNINGS (9 - 1)

static const u8 choiceCounts[MOD_COUNT] = {
    MODS_MOST_INNINGS, MODS_MOST_MERCY_RUNS + 1, 3, 3, 2, 2,    // Rules
    3, 2, 2, 2, 3,                                              // Batting
    2, 3, 2, 2, 2,                                              // Pitching
    4, 3, 3,                                                    // Fielding
    2, 2, 7, 3, 4, 2, 2, 2,                                     // Teams
    2, 4, 5, 2, 2,                                              // Stadiums
    2, 2, 2, 3, 2, 2, 2,                                        // Extras
    4,                                                          // Series
};

// The original game's rules. The choices that aren't here are 0.
static const u8 originalSettings[MOD_COUNT] = {
    ORIGINAL_INNINGS, 0, MOD_EXTRA_INNINGS_NORMAL, MOD_STAR_SKILLS_NORMAL,
};

// What the normal rules change in them.
static const struct {
    u8 mod;
    u8 choice;
    u8 rules; // the NORMAL_RULES that it came with
} normalChanges[] = {
    { MOD_INNINGS, NORMAL_INNINGS, 1 },
    { MOD_MERCY, DEFAULT_MERCY_RUNS, 1 },
    { MOD_EXTRA_INNINGS, MOD_EXTRA_INNINGS_NO_LIMIT, 1 },
    { MOD_DUPLICATES, TRUE, 1 },
    { MOD_CAPTAINS, TRUE, 1 },
    { MOD_CHEMISTRY, MOD_CHEMISTRY_VARIANTS, 1 },
    { MOD_MONTY_SPEED, TRUE, 1 },
    { MOD_TOADS, TRUE, 1 },
    { MOD_GARDEN_BLOCKS, MOD_GARDEN_BLOCKS_NOTE, 1 },
    { MOD_CASTLE_SHAKE, TRUE, 1 },
    { MOD_STARTING_STARS, 2 + 1, 2 },
    { MOD_STAR_FATIGUE, TRUE, 2 },
    { MOD_HOMER_DISTANCE, TRUE, 2 },
    { MOD_LIVE_STATS, MOD_LIVE_STATS_ALWAYS, 3 },
    { MOD_STADIUM_ORGAN, TRUE, 4 },
    { MOD_STRETCH, TRUE, 4 },
};

// Only ever add to the end.
const u8 modsByAge[MODS_EVER_MADE] = {
    MOD_INNINGS, MOD_MERCY, MOD_EXTRA_INNINGS, MOD_STAR_SKILLS, MOD_STARTING_STARS, MOD_CAPTAIN_COST,
    MOD_STAR_CHANCES, MOD_BATTER_PAUSING, MOD_BATS, MOD_BUILT_IN /* slice hits */, MOD_BUNTING, MOD_STAR_SWING, MOD_STAR_PITCH,
    MOD_STAMINA, MOD_PITCH_CLOCK, MOD_EEPHUS, MOD_BOBBLES, MOD_BAD_THROWS, MOD_BUILT_IN /* bunt defense */, MOD_DROP_SPOT,
    MOD_BUILT_IN /* random stats, in MOD_STATS now */, MOD_CHEMISTRY, MOD_CAPTAIN_STARS, MOD_MONTY_SPEED, MOD_TOADS, MOD_BUILT_IN /* night in Mario Stadium, a STADIUM_LOOK now */,
    MOD_GARDEN_BLOCKS, MOD_CASTLE_SHAKE, MOD_REPLAYS, MOD_BALL_TRAIL,
    MOD_DUPLICATES, MOD_HOT_STREAKS, MOD_WIND, MOD_HOMER_DISTANCE, MOD_INTROS,
    MOD_SERIES, MOD_BUILT_IN /* tournament, on the main menu now */, MOD_STATS, MOD_LIVE_STATS, MOD_CAPTAINS, MOD_STAR_FATIGUE,
    MOD_HAZARDS, MOD_STADIUM_LOOK, MOD_STADIUM_ORGAN, MOD_STRETCH,
};

static u8 normalSettings[MOD_COUNT];
static u8 competitiveSettings[MOD_COUNT];

u8 modSettings[MOD_COUNT];

static void initNormalSettings(void) {
    int i;

    memcpy(normalSettings, originalSettings, sizeof(normalSettings));
    for (i = 0; i < ARRAY_COUNT(normalChanges); i++) {
        normalSettings[normalChanges[i].mod] = normalChanges[i].choice;
    }
}

void mods_init(void) {
    initNormalSettings();
    memcpy(modSettings, normalSettings, sizeof(modSettings));
}

// Project Rio's rules for ranked games without superstars, as of December 2025.
static void initCompetitiveSettings(void) {
    memcpy(competitiveSettings, originalSettings, sizeof(competitiveSettings));
    competitiveSettings[MOD_INNINGS] = 9 - 1;
    competitiveSettings[MOD_MERCY] = 10;
    competitiveSettings[MOD_BATTER_PAUSING] = MOD_BATTER_PAUSING_LIMITED;
    competitiveSettings[MOD_STAR_FATIGUE] = TRUE;
    competitiveSettings[MOD_PITCH_CLOCK] = TRUE;
    competitiveSettings[MOD_TOADS] = TRUE;
}

typedef struct SavedPreset {
    u8 isSaved;
    char name[MODS_PRESET_NAME_LENGTH + 1];
    u8 settings[MOD_COUNT];
} SavedPreset;

static SavedPreset savedPresets[SAVED_PRESETS];

static BOOL matches(int mod, int choice, int wanted) {
    if (wanted == ANY_CHANGE) {
        return choice != originalSettings[mod];
    }
    return choice == wanted;
}

// The mod that row i turns off when `mod` becomes `choice`, or MOD_NONE.
static int getConflictOfRow(int i, int mod, int choice) {
    const ModConflict* row = &conflicts[i];

    if (row->mod == mod && matches(mod, choice, row->choice) &&
        matches(row->otherMod, modSettings[row->otherMod], row->otherChoice)) {
        return row->otherMod;
    }
    if (row->otherMod == mod && matches(mod, choice, row->otherChoice) &&
        matches(row->mod, modSettings[row->mod], row->choice)) {
        return row->mod;
    }
    return MOD_NONE;
}

MOD mods_getConflict(MOD mod, u8 choice) {
    int i;

    for (i = 0; i < ARRAY_COUNT(conflicts); i++) {
        int other = getConflictOfRow(i, mod, choice);

        if (other != MOD_NONE) {
            return (MOD)other;
        }
    }
    return MOD_NONE;
}

void mods_set(MOD mod, u8 choice) {
    int i;

    for (i = 0; i < ARRAY_COUNT(conflicts); i++) {
        int other = getConflictOfRow(i, mod, choice);

        if (other != MOD_NONE) {
            modSettings[other] = originalSettings[other];
        }
    }
    modSettings[mod] = choice;
    statEdits_apply();
}

u8 mods_getChoiceCount(MOD mod) {
    return choiceCounts[mod];
}

u8 mods_getNormalChoice(MOD mod) {
    return normalSettings[mod];
}

u8 mods_getOriginalChoice(MOD mod) {
    return originalSettings[mod];
}

static BOOL hasConflict(const u8* settings, int mod, int choice) {
    int i;

    for (i = 0; i < ARRAY_COUNT(conflicts); i++) {
        const ModConflict* row = &conflicts[i];

        if ((row->mod == mod && matches(mod, choice, row->choice) &&
             matches(row->otherMod, settings[row->otherMod], row->otherChoice)) ||
            (row->otherMod == mod && matches(mod, choice, row->otherChoice) &&
             matches(row->mod, settings[row->mod], row->choice))) {
            return TRUE;
        }
    }
    return FALSE;
}

void mods_useNormalChanges(u8* settings, int rules) {
    int i;

    for (i = 0; i < ARRAY_COUNT(normalChanges); i++) {
        if (normalChanges[i].rules > rules && !hasConflict(settings, normalChanges[i].mod, normalChanges[i].choice)) {
            settings[normalChanges[i].mod] = normalChanges[i].choice;
        }
    }
}

void mods_loadSettings(const u8* settings) {
    memcpy(modSettings, settings, sizeof(modSettings));
    statEdits_apply();
}

const u8* mods_getPreset(MOD_PRESET preset) {
    switch (preset) {
    case MOD_PRESET_NORMAL:
        return normalSettings;
    case MOD_PRESET_COMPETITIVE:
        initCompetitiveSettings();
        return competitiveSettings;
    default:
        return savedPresets[preset - MOD_PRESET_SLOT_1].settings;
    }
}

BOOL mods_isPresetSaved(MOD_PRESET preset) {
    return preset < MOD_PRESET_SLOT_1 || savedPresets[preset - MOD_PRESET_SLOT_1].isSaved;
}

const char* mods_getPresetName(MOD_PRESET preset) {
    return savedPresets[preset - MOD_PRESET_SLOT_1].name;
}

void mods_loadPreset(MOD_PRESET preset) {
    if (mods_isPresetSaved(preset)) {
        mods_loadSettings(mods_getPreset(preset));
    }
}

void mods_storePreset(MOD_PRESET preset, const char* name, const u8* settings) {
    SavedPreset* saved;
    int i;

    if (preset < MOD_PRESET_SLOT_1) {
        return;
    }
    saved = &savedPresets[preset - MOD_PRESET_SLOT_1];
    memcpy(saved->settings, settings, sizeof(saved->settings));
    for (i = 0; i < MODS_PRESET_NAME_LENGTH && name[i] != '\0'; i++) {
        saved->name[i] = name[i];
    }
    saved->name[i] = '\0';
    saved->isSaved = TRUE;
}

void mods_savePreset(MOD_PRESET preset, const char* name) {
    mods_storePreset(preset, name, modSettings);
}

u8 mods_getMercyRuns(void) {
    return MOD_ON(MOD_MERCY) ? modSettings[MOD_MERCY] : DEFAULT_MERCY_RUNS;
}

BOOL mods_isMercyOn(void) {
    return MOD_ON(MOD_MERCY);
}

int mods_getInningsChoice(void) {
    return MODS_INNINGS / 2;
}

u8 mods_getInnings(int choice) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE && choice == mods_getInningsChoice()) {
        return MODS_INNINGS;
    }
    return choice * 2 + 1;
}

BOOL mods_areStarSkillsOn(void) {
    return !MOD_IS(MOD_STAR_SKILLS, MOD_STAR_SKILLS_OFF);
}

BOOL mods_isDropSpotOn(void) {
    return !MOD_IS(MOD_DROP_SPOT, MOD_DROP_SPOT_OFF);
}

int mods_getStartingStars(int fromChemistry) {
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE) {
        return fromChemistry;
    }
    if (MOD_IS(MOD_STAR_SKILLS, MOD_STAR_SKILLS_OFF)) {
        return 0;
    }
    if (MOD_IS(MOD_STAR_SKILLS, MOD_STAR_SKILLS_UNLIMITED)) {
        return 5;
    }
    return MOD_ON(MOD_STARTING_STARS) ? modSettings[MOD_STARTING_STARS] - 1 : fromChemistry;
}
