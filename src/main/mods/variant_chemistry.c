#include "main/mods/variant_chemistry.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/mod_settings.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"

// The best score that counts as good chemistry everywhere: some of the game's lists leave 100 out.
#define VARIANT_CHEMISTRY 99

typedef enum _VARIANT_CHEMISTRY_KIND {
    VARIANT_CHEMISTRY_USUAL,
    VARIANT_CHEMISTRY_COPIES, // a character and itself
    VARIANT_CHEMISTRY_ALL,    // and its other colors
} VARIANT_CHEMISTRY_KIND;

static VARIANT_CHEMISTRY_KIND current;
static u8 usualChemistry[NUM_CHOOSABLE_CHARACTERS][CSS_VARIANTS_PER_GROUP]; // with each character of getRelative

// The characters of an ID's color group, itself included, or only itself if it has no variants.
static s32 getRelative(s32 charID, s32 i) {
    s32 group;
    s32 j;

    for (group = 0; group < CSS_VARIANT_GROUPS; group++) {
        for (j = 0; j < CSS_VARIANTS_PER_GROUP; j++) {
            if (variantPairs[group][j] == charID) {
                return variantPairs[group][i];
            }
        }
    }
    return i == 0 ? charID : CHAR_ID_NONE;
}

static VARIANT_CHEMISTRY_KIND getWanted(void) {
    if (MOD_IS(MOD_CHEMISTRY, MOD_CHEMISTRY_VARIANTS)) {
        return VARIANT_CHEMISTRY_ALL;
    }
    return MOD_ON(MOD_DUPLICATES) ? VARIANT_CHEMISTRY_COPIES : VARIANT_CHEMISTRY_USUAL;
}

void mods_updateVariantChemistry(void) {
    VARIANT_CHEMISTRY_KIND wanted = getWanted();
    s32 charID;
    s32 i;

    if (wanted == current) {
        return;
    }
    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        u8* chemistry = Static_Stats_Tables.characterStats[charID / CHAR_STATS_PER_ROW][charID % CHAR_STATS_PER_ROW]
                            .chemistryByCharacter;

        for (i = 0; i < CSS_VARIANTS_PER_GROUP; i++) {
            s32 relative = getRelative(charID, i);

            if (relative == CHAR_ID_NONE) {
                continue;
            }
            if (current == VARIANT_CHEMISTRY_USUAL) {
                usualChemistry[charID][i] = chemistry[relative];
            }
            if (wanted == VARIANT_CHEMISTRY_ALL || (wanted == VARIANT_CHEMISTRY_COPIES && relative == charID)) {
                chemistry[relative] = VARIANT_CHEMISTRY;
            } else {
                chemistry[relative] = usualChemistry[charID][i];
            }
        }
    }
    current = wanted;
}

void mods_onChemistryLoaded(void) {
    current = VARIANT_CHEMISTRY_USUAL;
    mods_updateVariantChemistry();
}
