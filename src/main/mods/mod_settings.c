#include "main/mods/mod_settings.h"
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
    // With unlimited stars the count is always full.
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_UNLIMITED, MOD_STARTING_STARS, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_UNLIMITED, MOD_CAPTAIN_COST, ANY_CHANGE },
    { MOD_STAR_SKILLS, MOD_STAR_SKILLS_UNLIMITED, MOD_STAR_CHANCES, ANY_CHANGE },
    // Random star skills are captain star skills.
    { MOD_STAR_SWING, ANY_CHANGE, MOD_CAPTAIN_STARS, ANY_CHANGE },
    { MOD_STAR_PITCH, ANY_CHANGE, MOD_CAPTAIN_STARS, ANY_CHANGE },
    // Nobody throws badly when everyone gets along.
    { MOD_CHEMISTRY, MOD_CHEMISTRY_ALL_GOOD, MOD_BAD_THROWS, ANY_CHANGE },
};

#define NORMAL_INNINGS (5 - 1)

// The choices that aren't here are 0.
static const u8 normalSettings[MOD_COUNT] = {
    NORMAL_INNINGS, 0, MOD_EXTRA_INNINGS_NORMAL, MOD_STAR_SKILLS_NORMAL,
};

static u8 competitiveSettings[MOD_COUNT];

u8 modSettings[MOD_COUNT] = {
    NORMAL_INNINGS, 0, MOD_EXTRA_INNINGS_NORMAL, MOD_STAR_SKILLS_NORMAL,
};

// The usual rules of Project Rio's competitive games without superstars.
static void initCompetitiveSettings(void) {
    memcpy(competitiveSettings, normalSettings, sizeof(competitiveSettings));
    competitiveSettings[MOD_INNINGS] = 9 - 1;
    competitiveSettings[MOD_MERCY] = 10;
    competitiveSettings[MOD_DROP_SPOT] = MOD_DROP_SPOT_OFF;
}

static u8 savedPresets[SAVED_PRESETS][MOD_COUNT];
static u8 presetSaved[SAVED_PRESETS];

static BOOL matches(int mod, int choice, int wanted) {
    if (wanted == ANY_CHANGE) {
        return choice != normalSettings[mod];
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
            modSettings[other] = normalSettings[other];
        }
    }
    modSettings[mod] = choice;
}

BOOL mods_isChanged(MOD mod) {
    return modSettings[mod] != normalSettings[mod];
}

const u8* mods_getPreset(MOD_PRESET preset) {
    switch (preset) {
    case MOD_PRESET_NORMAL:
        return normalSettings;
    case MOD_PRESET_COMPETITIVE:
        initCompetitiveSettings();
        return competitiveSettings;
    default:
        return savedPresets[preset - MOD_PRESET_SLOT_1];
    }
}

BOOL mods_isPresetSaved(MOD_PRESET preset) {
    return preset < MOD_PRESET_SLOT_1 || presetSaved[preset - MOD_PRESET_SLOT_1];
}

void mods_loadPreset(MOD_PRESET preset) {
    if (mods_isPresetSaved(preset)) {
        memcpy(modSettings, mods_getPreset(preset), sizeof(modSettings));
    }
}

void mods_savePreset(MOD_PRESET preset) {
    if (preset >= MOD_PRESET_SLOT_1) {
        memcpy(savedPresets[preset - MOD_PRESET_SLOT_1], modSettings, sizeof(modSettings));
        presetSaved[preset - MOD_PRESET_SLOT_1] = TRUE;
    }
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
