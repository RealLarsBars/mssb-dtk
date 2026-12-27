#include "main/mods/duplicates.h"
#include "main/frontend/game_settings_types.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/card_box.h"
#include "main/mods/mod_settings.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "string.h"

BOOL mods_areDuplicatesAllowed(void) {
    return (MOD_ON(MOD_DUPLICATES) || cardBox_isPlaying()) && g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE;
}

void mods_freeCharacters(void) {
    if (mods_areDuplicatesAllowed()) {
        memset(Static_Stats_Tables.charOnCharacterGridSelected, FALSE,
               sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
    }
}

void mods_takeTeam(u8 team) {
    int i;

    if (!mods_areDuplicatesAllowed()) {
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        s32 charID = cursorPositions.roster.rosterCharID[team][i];

        if (charID != CHAR_ID_NONE && charID != NUM_CHOOSABLE_CHARACTERS) {
            Static_Stats_Tables.charOnCharacterGridSelected[charID] = TRUE;
            setVariantsSelected(team, charID, TRUE);
        }
    }
}

BOOL mods_isCaptainSlot(u8 team, s32 slot) {
    if (mods_areDuplicatesAllowed() && slot != 0) {
        return FALSE;
    }
    return cursorPositions.roster.rosterCharID[team][slot] == Static_Stats_Tables.captainSelectedID[team];
}

BOOL mods_isCaptainOptional(void) {
    return MOD_ON(MOD_CAPTAINS) && g_d_GameSettings.GameModeSelected != GAME_TYPE_CHALLENGE;
}

BOOL mods_isLockedSlot(u8 team, s32 slot) {
    return !mods_isCaptainOptional() && mods_isCaptainSlot(team, slot);
}

s32 mods_findStandIn(s32 team) {
    s32 i;
    s32 j;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        for (j = 0; j < NUM_CAPTAINS; j++) {
            if (inMemRoster[team][i].stats.CharID == captainIDOrderedOnCapSS[j]) {
                break;
            }
        }
        if (j == NUM_CAPTAINS) {
            return i;
        }
    }
    return 0;
}
