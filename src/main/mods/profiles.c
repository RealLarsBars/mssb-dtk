#include "main/mods/profiles.h"
#include "main/mods/card_binder.h"
#include "main/mods/card_sharing.h"
#include "main/mods/card_stats.h"
#include "main/mods/ultimate_team.h"
#include "main/mods/doubles.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define PICKS_MAGIC 'PICK'

typedef struct PicksBlock {
    u32 magic;
    s8 picked[PAD_MAX_CONTROLLERS];
} PicksBlock;

SAVE_CHECK_ROOM(PicksBlock, SAVE_PICKS_ROOM);

Profile profiles[PROFILE_COUNT];

static const char* const firstNames[PROFILE_COUNT] = { "PLAYER 1", "PLAYER 2", "PLAYER 3",  "PLAYER 4",
                                                       "PLAYER 5", "PLAYER 6", "PLAYER 7",  "PLAYER 8",
                                                       "PLAYER 9", "PLAYER 10", "PLAYER 11", "PLAYER 12" };
static s8 picked[PAD_MAX_CONTROLLERS] = { 0, 1, 2, 3 };
static BOOL hasChanged;

BOOL profiles_isUsed(const Profile* made) {
    int i;

    if (made->name[0] != '\0' || made->wins != 0 || made->losses != 0) {
        return TRUE;
    }
    // Those from before profiles had to be made can have games without a name.
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if (made->stats[i].games != 0) {
            return TRUE;
        }
    }
    return FALSE;
}

BOOL profiles_isMade(int profile) {
    return profiles_isUsed(&profiles[profile]);
}

const char* profiles_getNameOf(const Profile* profile, int place) {
    return profile->name[0] != '\0' ? profile->name : firstNames[place];
}

BOOL profiles_isFirstName(const char* name) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (strcmp(name, firstNames[i]) == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

int profiles_getFree(void) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (!profiles_isMade(i)) {
            return i;
        }
    }
    return PROFILE_NONE;
}

const char* profiles_getName(int profile) {
    if (profile == PROFILE_NONE) {
        return "GUEST";
    }
    return profiles_isMade(profile) ? profiles_getNameOf(&profiles[profile], profile) : "NEW PROFILE";
}

void profiles_rename(int profile, const char* name) {
    if (name[0] == '\0') {
        name = firstNames[profile];
    }
    strncpy(profiles[profile].name, name, PROFILE_NAME_LENGTH);
    profiles[profile].name[PROFILE_NAME_LENGTH] = '\0';
    hasChanged = TRUE;
}

// The others lose their record against it too, because someone new gets its place.
void profiles_erase(int profile) {
    int i;

    memset(&profiles[profile], 0, sizeof(Profile));
    cardBinder_erase(profile);
    ultimateTeam_erase(profile);
    cardStats_erase(profile);
    cardSharing_forget(profile);
    for (i = 0; i < PROFILE_COUNT; i++) {
        if (i != profile) {
            memset(&profiles[i].records[profile], 0, sizeof(ProfileRecord));
        }
    }
    hasChanged = TRUE;
}

int profiles_getPicked(int port) {
    return picked[port];
}

void profiles_takeOver(int port, int profile) {
    int i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (i != port && profile != PROFILE_NONE && picked[i] == profile) {
            picked[i] = PROFILE_NONE;
        }
    }
    profiles_pick(port, profile);
}

void profiles_pick(int port, int profile) {
    int i;

    if (picked[port] == profile) {
        return;
    }
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (profile != PROFILE_NONE && picked[i] == profile) {
            picked[i] = picked[port];
        }
    }
    picked[port] = profile;
    hasChanged = TRUE;
}

int profiles_getForTeam(int port, s8* found) {
    int count = 0;
    int i;

    if (!doubles_isOn()) {
        found[0] = picked[port];
        return found[0] != PROFILE_NONE;
    }
    for (i = 0; port < DOUBLES_TEAMS && i < doubles_getPlayerCount(port); i++) {
        int profile = picked[doubles_getPort(port, i)];

        if (profile != PROFILE_NONE) {
            found[count++] = profile;
        }
    }
    return count;
}

int profiles_getShownForTeam(int port) {
    s8 found[PAD_MAX_CONTROLLERS];

    return port >= 0 && port < PAD_MAX_CONTROLLERS && profiles_getForTeam(port, found) != 0 ? found[0] : PROFILE_NONE;
}

// ---- The save file ----

void profiles_noteChange(void) {
    hasChanged = TRUE;
}

void profiles_noteSaved(void) {
    hasChanged = FALSE;
}

BOOL profiles_isSaveNeeded(void) {
    return hasChanged;
}

void profiles_storePicks(u8* padding) {
    PicksBlock* block = (PicksBlock*)&padding[SAVE_PICKS_OFFSET];

    block->magic = PICKS_MAGIC;
    memcpy(block->picked, picked, sizeof(picked));
}

void profiles_loadPicks(u8* padding) {
    const PicksBlock* block = (PicksBlock*)&padding[SAVE_PICKS_OFFSET];

    if (block->magic == PICKS_MAGIC) {
        memcpy(picked, block->picked, sizeof(picked));
    }
}
