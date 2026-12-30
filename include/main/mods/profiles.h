#ifndef __MODS_PROFILES_H_
#define __MODS_PROFILES_H_

#include "main/mcard/save.h"
#include "main/mods/career_stats.h"
#include "main/mods/mod_settings.h"
#include "main/system/controller.h"

// Player profiles: each has a name, its own lifetime stats of every character, and its record against the others. They
// are in the save file (save_store.h), and every controller plays as one of them.

#define PROFILE_COUNT 12
#define PROFILE_NONE (-1) // a guest: nothing is kept
#define PROFILE_NAME_LENGTH MODS_PRESET_NAME_LENGTH

typedef struct ProfileRecord {
    u16 wins;
    u16 losses;
    u16 runsFor;
    u16 runsAgainst;
} ProfileRecord;

typedef struct Profile {
    char name[PROFILE_NAME_LENGTH + 1]; // empty: nobody has made it yet
    u8 spare[3];
    u32 achievements;                     // a bit for each ACHIEVEMENT
    u16 wins; // against anyone
    u16 losses;
    ProfileRecord records[PROFILE_COUNT]; // against each profile. Its own place is for the computer and for guests
    CareerStats stats[NUM_CHOOSABLE_CHARACTERS];
    CareerDetails details[NUM_CHOOSABLE_CHARACTERS];
} Profile;

extern Profile profiles[PROFILE_COUNT];

const char* profiles_getName(int profile); // of PROFILE_NONE too
void profiles_rename(int profile, const char* name); // makes a new one too. It gets a name even if this is empty
BOOL profiles_isMade(int profile);
BOOL profiles_isUsed(const Profile* profile); // the same, for one from anywhere
const char* profiles_getNameOf(const Profile* profile, int place); // of a used one
BOOL profiles_isFirstName(const char* name); // one that nobody has typed
int profiles_getFree(void); // the first one that nobody has made, or PROFILE_NONE
void profiles_erase(int profile);

// The profile of a controller, or PROFILE_NONE. If someone else has the picked one, the two trade.
int profiles_getPicked(int port);
void profiles_pick(int port, int profile);
void profiles_takeOver(int port, int profile); // the other one becomes a guest instead

// Up to PAD_MAX_CONTROLLERS profiles of the people who share a port of the game (main/mods/doubles.h). Returns how many.
int profiles_getForTeam(int port, s8* found);

// The one whose lifetime stats the game shows for that port: the first, or PROFILE_NONE.
int profiles_getShownForTeam(int port);

// Call it after changing a profile.
void profiles_noteChange(void);
BOOL profiles_isSaveNeeded(void);

void profiles_noteSaved(void); // the save file with all of it is on the memory card

// Which controller has which profile. `padding` is the one of the SaveImage.
void profiles_storePicks(u8* padding);
void profiles_loadPicks(u8* padding);

#endif // !__MODS_PROFILES_H_
