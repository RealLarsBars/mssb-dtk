#include "main/mods/always_on.h"
#include "main/challenge/unlocks.h"
#include "main/frontend/game_settings_types.h"
#include "main/mcard/save.h"
#include "main/team_management/character_tables.h"
#include "string.h"

#define ALL_MINIGAMES_UNLOCKED 2     // GameInitVariables.minigameUnlockLevel: Star Dash and the Grand Prix
#define ALL_DIFFICULTIES_UNLOCKED 3  // GameInitVariables.minigameUnlockedDifficulty
#define CHALLENGE_DIFFICULTIES 4

void mods_unlockEverything(void) {
    g_d_GameSettings.minigameUnlockLevel = ALL_MINIGAMES_UNLOCKED;
    memset(g_d_GameSettings.minigameUnlockedDifficulty, ALL_DIFFICULTIES_UNLOCKED,
           sizeof(g_d_GameSettings.minigameUnlockedDifficulty));
    memset(g_d_GameSettings.characterUnlocked, TRUE, sizeof(g_d_GameSettings.characterUnlocked));
    memset(g_SaveMirror.wasMvp, TRUE, sizeof(g_SaveMirror.wasMvp));
    memset(superstarUnlocked, TRUE, NUM_CHOOSABLE_CHARACTERS);
    memset(&superstarUnlocked[UNLOCK_CHALLENGE_DIFFICULTY_CLEARED], TRUE, CHALLENGE_DIFFICULTIES);
    superstarUnlocked[UNLOCK_CHALLENGE_BOWSER] = TRUE;
    superstarUnlocked[UNLOCK_BOWSERS_CASTLE] = TRUE;
}
