#include "main/mods/profiles.h"
#include "main/mcard/mcard.h"
#include "main/mods/card_binder.h"
#include "main/mods/card_sharing.h"
#include "main/mods/card_stats.h"
#include "main/mods/ultimate_team.h"
#include "main/mods/doubles.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define PROFILES_MAGIC 'PROF'

typedef struct ProfilesBlock {
    u32 magic;
    u16 crc; // of what follows
    u16 spare;
    s8 picked[PAD_MAX_CONTROLLERS];
    Profile saved[PROFILE_COUNT];
} ProfilesBlock;

// The tables of the versions before
typedef struct OldTable {
    u32 magic;
    u16 crc; // of what follows
    u16 characterCount;
} OldTable;

SAVE_CHECK_ROOM(ProfilesBlock, SAVE_PROFILES_ROOM);
typedef char ProfilesFitInMemory[sizeof(Profile) * PROFILE_COUNT <= sizeof(g_SaveMirror.profileRoom) ? 1 : -1];

static const char* const firstNames[PROFILE_COUNT] = { "PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4", "PLAYER 5" };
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

void profiles_pick(int port, int profile) {
    int i;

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

// ---- The part of the save file ----

void profiles_noteChange(void) {
    hasChanged = TRUE;
}

BOOL profiles_isSaveNeeded(void) {
    return hasChanged;
}

static u16 getCrc(ProfilesBlock* block) {
    return mcardCrc16((u8*)&block->spare, sizeof(ProfilesBlock) - OFFSET_OF(ProfilesBlock, spare));
}

void profiles_store(u8* padding) {
    ProfilesBlock* block = (ProfilesBlock*)&padding[SAVE_PROFILES_OFFSET];

    block->magic = PROFILES_MAGIC;
    block->spare = 0;
    memcpy(block->picked, picked, sizeof(picked));
    memcpy(block->saved, profiles, sizeof(block->saved));
    block->crc = getCrc(block);
    hasChanged = FALSE;
}

void profiles_load(u8* padding) {
    ProfilesBlock* block = (ProfilesBlock*)&padding[SAVE_PROFILES_OFFSET];

    if (block->magic == PROFILES_MAGIC && block->crc == getCrc(block)) {
        memcpy(picked, block->picked, sizeof(picked));
        memcpy(profiles, block->saved, sizeof(block->saved));
    }
}

Profile* profiles_findIn(u8* padding) {
    ProfilesBlock* block = (ProfilesBlock*)&padding[SAVE_PROFILES_OFFSET];

    return block->magic == PROFILES_MAGIC && block->crc == getCrc(block) ? block->saved : NULL;
}

void profiles_stampIn(u8* padding) {
    ProfilesBlock* block = (ProfilesBlock*)&padding[SAVE_PROFILES_OFFSET];

    block->crc = getCrc(block);
}

static void loadOldTable(u8* padding, u32 offset, u32 magic, void* stats, u32 size) {
    OldTable* table = (OldTable*)&padding[offset];

    if (table->magic == magic &&
        table->crc == mcardCrc16((u8*)&table->characterCount, sizeof(table->characterCount) + size)) {
        memcpy(stats, table + 1, size);
        hasChanged = TRUE;
    }
}

void profiles_loadOldTotals(u8* padding) {
    loadOldTable(padding, OLD_SAVE_STATS_OFFSET, 'CARS', profiles[0].stats, sizeof(profiles[0].stats));
    loadOldTable(padding, OLD_SAVE_DETAILS_OFFSET, 'CARD', profiles[0].details, sizeof(profiles[0].details));
}
