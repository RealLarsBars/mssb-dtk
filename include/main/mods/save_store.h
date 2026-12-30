#ifndef __MODS_SAVE_STORE_H_
#define __MODS_SAVE_STORE_H_

#include "Dolphin/card.h"
#include "main/mods/profiles.h"
#include "main/mods/save_layout.h"

// The save file of the mods. One file holds everything, and a write that breaks off loses nothing.
//
// Blocks 0-1:   the icon, the banner and the comment
// Blocks 2-9:   the main part (SaveImage), in two places that take turns
// Blocks 10-11: the unfinished game, in two places too. It goes there during matches (card_sector.h)
// Blocks 12-38: a pool for the objects: the profiles, the season, and what the sharing between cards remembers
//
// The main part has a directory that tells which blocks of the pool each object has. A write puts every object that
// changed in free blocks and writes the main part after them. Until that is done, the file is as it was before.

#define STORE_FILE_BLOCKS 39
#define STORE_BLOCK_BYTES 0x2000
#define STORE_HEADER_BYTES 0x4000
#define STORE_COMMENT_OFFSET 0x3000 // where the icon and the banner end
#define STORE_COMMENT_BYTES 64
#define STORE_MAIN_PLACES 2
#define STORE_GAME_OFFSET (STORE_HEADER_BYTES + STORE_MAIN_PLACES * SAVE_IMAGE_BYTES)
#define STORE_GAME_PLACES 2
#define STORE_POOL_OFFSET (STORE_GAME_OFFSET + STORE_GAME_PLACES * STORE_BLOCK_BYTES)
#define STORE_POOL_BLOCKS 27

// The objects. The profiles are the first ones.
#define STORE_SEASON PROFILE_COUNT // season.h, one block
#define STORE_FIRST_SNAPSHOT (STORE_SEASON + 1)
#define STORE_SNAPSHOTS 2 // of the profiles of another card (menus/mods_menu/profile_merge.h)
#define STORE_OBJECTS (STORE_FIRST_SNAPSHOT + STORE_SNAPSHOTS)

#define STORE_WORK_BYTES SAVE_IMAGE_BYTES // the least that a write needs

// The start of a main part, where the game's save has its comment
typedef struct StoreHead {
    u32 magic;
    u32 check;  // of what follows
    u32 number; // goes up with every write, so the higher one is newer
    u32 fileID;
} StoreHead;

typedef struct StoreDirectory {
    u32 checks[STORE_OBJECTS];
    u32 sizes[STORE_OBJECTS];     // 0: there is none
    u8 owners[STORE_POOL_BLOCKS]; // of each block: the object plus 1, or 0 if it is free
    u8 parts[STORE_POOL_BLOCKS];  // which part of the object it is
} StoreDirectory;

SAVE_CHECK_ROOM(StoreDirectory, SAVE_DIRECTORY_ROOM);

// Gives an object of a write. `bytes` has room for `size`, but it can also be set to another place. Returns the size of
// the object, 0 if there is none any more, or STORE_KEEP to leave it as it is on the card.
#define STORE_KEEP (-1)
typedef int (*StoreGiver)(int object, u8** bytes, int size);

// Takes an object of a read. `size` is 0 if it can't be read. Those that don't exist are left out.
typedef void (*StoreTaker)(int object, const u8* bytes, int size);

// A read or a write of an open file. All buffers have to be aligned to 32 bytes.
typedef struct SaveStore {
    s32 chan;
    CARDFileInfo file;
    SaveImage* image; // the main part
    const u8* header; // of a new file: STORE_HEADER_BYTES
    u8* work;
    int workBytes;   // no object that is read can be larger
    StoreTaker take; // of a read. NULL: only the main part is read
    StoreGiver give; // of a write
    BOOL hasGame;    // the read looks for a newer unfinished game too

    // Its own
    int step;
    int place;
    int newest; // the place of the newest main part
    u32 number; // of that one, or 0
    u32 fileID;
    int object;
    int part;
    const u8* given; // the object that is being written
    int commits;     // main parts to write, one after the other
    BOOL isNew;
    BOOL isChanged; // the directory is different from the one on the card
    StoreDirectory directory;
    u8 used[STORE_POOL_BLOCKS]; // by the newest main part on the card, so they have to stay as they are
} SaveStore;

BOOL saveStore_isWhole(
    const CARDStat* status); // FALSE: the file is of a write that broke off before the first main part

s32 saveStore_startRead(SaveStore* store);              // both return a CARD_RESULT, less than 0 if it couldn't start
s32 saveStore_startWrite(SaveStore* store, BOOL isNew); // of a file that isn't whole yet, or has just been made
s32 saveStore_update(
    SaveStore* store); // every frame. CARD_RESULT_BUSY until it is over, CARD_RESULT_BROKEN: no main part
BOOL saveStore_hasObject(const SaveStore* store, int object); // after a read

// Whether a main part is one that this session has read with hasGame or written in slot A. A file with another one is of
// another card, or has been changed somewhere else since.
BOOL saveStore_isKnown(const StoreHead* head);
void saveStore_forget(void); // that file: none is known any more
const StoreHead* saveStore_getLastRead(void); // of the newest main part of the file in slot A. Without one, it is empty

// During matches, the unfinished game goes in the file of slot A by itself. `block` is a whole block to build it in,
// and `game` can have SAVE_GAME_ROOM. Returns the place in the file. Only after a read with hasGame or a write.
s32 saveStore_buildGame(u8* block, const u8* game, int size);
BOOL saveStore_canBuildGame(void);

#endif // !__MODS_SAVE_STORE_H_
