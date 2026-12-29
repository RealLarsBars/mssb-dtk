#ifndef __MENUS_MODS_MENU_PROFILE_MERGE_H_
#define __MENUS_MODS_MENU_PROFILE_MERGE_H_

#include "main/mods/card_sharing.h"
#include "main/mods/profiles.h"

// Adds the games of the profiles on another memory card to the ones here, and gives the other card the new totals. Profiles
// with the same name are the same person. Only the games since the last time count: the other card keeps what its profiles
// had then in a file of its own, a SharedProfiles.

// The file on the other card
typedef struct SharedProfiles {
    char comment[2][32]; // for the memory card menu of the console
    u32 magic;
    u16 crc; // of what follows
    u16 round;
    u32 cardID;
    char joined[PROFILE_COUNT][PROFILE_NAME_LENGTH + 4]; // the name of the profile that each one belonged to
    Profile given[PROFILE_COUNT];                        // what they had
} SharedProfiles;

typedef enum MERGE_CHECK {
    MERGE_CHECK_OK,
    MERGE_CHECK_NO_PROFILES,
    MERGE_CHECK_SAME_CARD,  // a copy of the card in Slot A
    MERGE_CHECK_NOT_MAIN,   // the card in Slot A gives its games to another one
    MERGE_CHECK_OTHER_MAIN, // the other card gives its games to a different one
    MERGE_CHECK_IS_MAIN,    // the other card gets games from others itself
    MERGE_CHECK_TOO_MANY,
} MERGE_CHECK;

typedef struct MergeLine {
    const char* name; // NULL: no profile here
    s8 target;        // the profile here, or PROFILE_NONE without room for it
    u8 isNew;
    u16 games; // that this one doesn't have yet
} MergeLine;

extern MergeLine mergeLines[PROFILE_COUNT];
extern int mergeTeams; // the saved teams that come along

// Looks at the other card's save file and at its SharedProfiles, which can be all 0.
MERGE_CHECK profileMerge_check(u8* padding, SharedProfiles* shared);

// Gives the other card an ID in its save file. It has to be on that card before anything else happens.
void profileMerge_stamp(u8* padding);

// Adds the games to the profiles here. Then these have to be saved, and after that what profileMerge_giveBack writes.
void profileMerge_apply(u8* padding, const SharedProfiles* shared);
void profileMerge_giveBack(u8* padding, SharedProfiles* shared);

#endif // !__MENUS_MODS_MENU_PROFILE_MERGE_H_
