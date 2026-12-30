#ifndef __MENUS_MODS_MENU_PROFILE_MERGE_H_
#define __MENUS_MODS_MENU_PROFILE_MERGE_H_

#include "main/mods/card_sharing.h"
#include "main/mods/profiles.h"
#include "main/mods/save_store.h"

// Adds the games of the profiles on another memory card to the ones here, and gives the other card the new totals.
// Profiles with the same name are the same person, unless the player links them to others. Only the games since the
// last time count: the other card keeps what its profiles had then in a Snapshot.
//
// One of the cards is the main card, whichever slot it is in. Sharing takes three writes: a snapshot on the other card of
// what gets added, the save file of the main card, and the totals on the other card. It can stop after each of them, and
// both cards can get more games before the next try.

typedef struct Snapshot {
    u32 magic; // 0: there is none
    u32 cardID;
    u16 round;
    u16 isGiven; // these are the totals that the card got. FALSE: what it had when this one took its games
    char names[PROFILE_COUNT][PROFILE_NAME_LENGTH + 4]; // empty: nobody
    Profile saved[PROFILE_COUNT];
} Snapshot;

// The other card has STORE_SNAPSHOTS. One gets written while the other one is still good.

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

// Looks at the main part of the save file in Slot B and its profiles, and at the snapshots of the other card.
MERGE_CHECK profileMerge_check(u8* padding, Profile* inSlotB, const Snapshot* snapshots);

// Links a profile of the other card to the next one here that is free, or to a new one. FALSE: there is no other
// choice.
BOOL profileMerge_changeTarget(int from, int direction);

// The same person's place on the other card, for one that is on both of them now. Otherwise PROFILE_NONE.
int profileMerge_findSame(int place, BOOL isInSlotB);

// TRUE: the card in Slot B is the main card. Then the names of the lines and the snapshots are those of the card in
// Slot A, and the targets are profiles in Slot B.
BOOL profileMerge_isReversed(void);
const char* profileMerge_getName(int target);
int profileMerge_countGames(int target);
const char* profileMerge_getNameInSlotB(int place); // NULL: nobody

BOOL profileMerge_isSure(void); // everyone on the other card has shared before

// The three steps. The first and the last one change the save file of the other card, and return the snapshot that goes
// in it. The last one also makes the other snapshot empty. The second one changes the save file of the main card.
int profileMerge_stamp(u8* padding, Snapshot* snapshots);
void profileMerge_apply(u8* padding);
int profileMerge_giveBack(u8* padding, Snapshot* snapshots);
void profileMerge_undoGiveBack(void); // if the card in Slot A couldn't be written

// A snapshot as an object of the save file. Returns its size.
int profileMerge_packSnapshot(const Snapshot* snapshot, u8* bytes, int size);
void profileMerge_unpackSnapshot(Snapshot* snapshot, const u8* bytes, int size); // it is empty if the bytes are bad

#endif // !__MENUS_MODS_MENU_PROFILE_MERGE_H_
