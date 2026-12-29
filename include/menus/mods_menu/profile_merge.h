#ifndef __MENUS_MODS_MENU_PROFILE_MERGE_H_
#define __MENUS_MODS_MENU_PROFILE_MERGE_H_

#include "main/mods/card_sharing.h"
#include "main/mods/profiles.h"

// Adds the games of the profiles on another memory card to the ones here, and gives the other card the new totals.
// Profiles with the same name are the same person, unless the player links them to others. Only the games since the
// last time count: the other card keeps what its profiles had then in a file of its own, a SharedProfiles.
//
// One of the cards is the main card, whichever slot it is in. Sharing takes three writes: a snapshot on the other card of
// what gets added, the save file of the main card, and the totals on the other card. It can stop after each of them, and
// both cards can get more games before the next try.

typedef struct Snapshot {
    u32 magic;
    u16 crc; // of what follows
    u16 round;
    u32 cardID;
    u32 isGiven; // these are the totals that the card got. FALSE: what it had when this one took its games
    char names[PROFILE_COUNT][PROFILE_NAME_LENGTH + 4]; // empty: nobody
    Profile saved[PROFILE_COUNT];
} Snapshot;

// The file on the other card. A part gets written while the other one is still good.
#define SHARED_PARTS 2
#define SHARED_PART_BYTES 0x8000
typedef union SharedPart {
    struct {
        char comment[2][32]; // for the memory card menu of the console
        Snapshot snapshot;
    };
    u8 bytes[SHARED_PART_BYTES];
} SharedPart;

typedef struct SharedProfiles {
    SharedPart parts[SHARED_PARTS];
} SharedProfiles;

typedef enum MERGE_CHECK {
    MERGE_CHECK_OK,
    MERGE_CHECK_NO_PROFILES,
    MERGE_CHECK_SAME_CARD,  // a copy of the card in Slot A
    MERGE_CHECK_NOT_MAIN,   // the card in Slot A gives its games to a third one
    MERGE_CHECK_OTHER_MAIN, // the other card gives its games to a third one
    MERGE_CHECK_TWO_MAINS,  // both get games from others
    MERGE_CHECK_TOO_MANY,
} MERGE_CHECK;

typedef struct MergeLine {
    const char* name; // NULL: no profile in this place
    s8 target;        // the profile here, or PROFILE_NONE without room for it
    u8 isNew;
    u8 isLinked;   // since an earlier time, so the target stays
    u8 isSent;     // it is only here, and the other card gets it in this free place
    u16 games;     // that this one doesn't have yet
    u16 gamesOwed; // that the other one doesn't have yet
} MergeLine;

extern MergeLine mergeLines[PROFILE_COUNT];
extern int mergeTeams; // the saved teams that come along. 0 leaves them out

// Looks at the other card's save file and at its SharedProfiles, which can be all 0.
MERGE_CHECK profileMerge_check(u8* padding, SharedProfiles* shared);

// Links a profile of the other card to the next one here that is free, or to a new one. FALSE: there is no other
// choice.
BOOL profileMerge_changeTarget(int from, int direction);

// TRUE: the card in Slot B is the main card. Then the names of the lines and the SharedProfiles are those of the card in
// Slot A, and the targets are profiles in Slot B.
BOOL profileMerge_isReversed(void);
const char* profileMerge_getName(int target);
int profileMerge_countGames(int target);
const char* profileMerge_getNameInSlotB(int place); // NULL: nobody

BOOL profileMerge_isSure(void); // everyone on the other card has shared before

// If this is TRUE, the save file in Slot A has to be saved before the three steps.
BOOL profileMerge_makeID(void);

// The three steps. The first and the last one change the save file of the other card, and return the part of the
// SharedProfiles that has to be on it before that. The second one changes the save file of the main card.
int profileMerge_stamp(u8* padding, SharedProfiles* shared);
void profileMerge_apply(u8* padding);
int profileMerge_giveBack(u8* padding, SharedProfiles* shared);
void profileMerge_undoGiveBack(void); // if the SharedProfiles couldn't be written to the card in Slot A

#endif // !__MENUS_MODS_MENU_PROFILE_MERGE_H_
