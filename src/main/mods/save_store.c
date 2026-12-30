#include "main/mods/save_store.h"
#include "main/mcard/mcard.h"
#include "main/mods/card_sharing.h"
#include "string.h"

#define SLOT_A 0
#define MAIN_MAGIC 'MSB3'
#define GAME_MAGIC 'MSBG'
#define NO_ADDRESS 0xFFFFFFFF
#define FREE 0
#define KNOWN_MAINS 16

typedef enum STORE_STEP {
    STORE_STEP_READ_MAIN,
    STORE_STEP_READ_NEWEST, // again, as the older one came last
    STORE_STEP_READ_GAME,
    STORE_STEP_READ_PART,
    STORE_STEP_WRITE_HEADER,
    STORE_STEP_GIVE,
    STORE_STEP_WRITE_PART,
    STORE_STEP_WRITE_MAIN,
    STORE_STEP_DONE,
} STORE_STEP;

// A block of the unfinished game. The game follows it.
typedef struct GameHead {
    u32 magic;
    u32 check; // of what follows, with the game
    u32 number;
    u32 fileID;
    u32 mainNumber; // of the main part that it belongs to. A newer main part has a newer game in it
    u32 spare[3];
} GameHead;

#define GAME_CHECK_BYTES (sizeof(GameHead) - OFFSET_OF(GameHead, number) + SAVE_GAME_ROOM)

typedef char StoreHeadFits[sizeof(StoreHead) <= OFFSET_OF(SaveImage, header) ? 1 : -1];
typedef char GameFitsInABlock[sizeof(GameHead) + SAVE_GAME_ROOM <= STORE_BLOCK_BYTES ? 1 : -1];

// Of the file in slot A
static u32 fileIDInSlotA; // 0: unknown
static u32 numberInSlotA;
static u32 gameNumber;
static u32 knownMains[KNOWN_MAINS]; // checks of the main parts that this session has read or written there
static u8 knownNext;
static StoreHead lastRead; // of the last file that was read there

// Two different sums, so that a change can hardly go unnoticed.
static u32 getCheck(const void* bytes, int size) {
    const u8* next = bytes;
    u32 sum = 0;
    int i;

    for (i = 0; i < size; i++) {
        sum += next[i] * ((i & 63) + 1);
    }
    return (u32)mcardCrc16((u8*)bytes, size) << 16 | (sum & 0xFFFF);
}

static StoreHead* getHead(SaveImage* image) {
    return (StoreHead*)image;
}

static u32 getMainCheck(const SaveImage* image) {
    return getCheck((const u8*)image + OFFSET_OF(StoreHead, number), SAVE_IMAGE_BYTES - OFFSET_OF(StoreHead, number));
}

static StoreDirectory* getDirectory(SaveImage* image) {
    return (StoreDirectory*)&image->padding[SAVE_DIRECTORY_OFFSET];
}

static int countParts(int size) {
    return (size + STORE_BLOCK_BYTES - 1) / STORE_BLOCK_BYTES;
}

BOOL saveStore_isWhole(const CARDStat* status) {
    return status->iconAddr != NO_ADDRESS && status->commentAddr != NO_ADDRESS;
}

BOOL saveStore_hasObject(const SaveStore* store, int object) {
    return store->directory.sizes[object] != 0;
}

// Each of the functions below that starts something returns the result of starting it.

static s32 startRead(SaveStore* store, void* bytes, int size, int offset, STORE_STEP step) {
    store->step = step;
    return CARDReadAsync(&store->file, bytes, size, offset, NULL);
}

static s32 startWrite(SaveStore* store, const void* bytes, int size, int offset, STORE_STEP step) {
    store->step = step;
    return CARDWriteAsync(&store->file, (void*)bytes, size, offset, NULL);
}

static void noteSlotA(const SaveStore* store) {
    fileIDInSlotA = store->fileID;
    numberInSlotA = store->number;
}

static void noteMain(const SaveStore* store, const StoreHead* head) {
    if (store->chan == SLOT_A && !saveStore_isKnown(head)) {
        knownMains[knownNext++ % KNOWN_MAINS] = head->check;
    }
}

BOOL saveStore_isKnown(const StoreHead* head) {
    int i;

    for (i = 0; i < KNOWN_MAINS; i++) {
        if (head->check != 0 && knownMains[i] == head->check) {
            return TRUE;
        }
    }
    return FALSE;
}

void saveStore_forget(void) {
    memset(knownMains, 0, sizeof(knownMains));
    fileIDInSlotA = 0;
}

const StoreHead* saveStore_getLastRead(void) {
    return &lastRead;
}

// ---- Reading ----

// A write needs the image for what it is going to write.
static SaveImage* getReadImage(SaveStore* store) {
    return store->give != NULL ? (SaveImage*)store->work : store->image;
}

static s32 readMain(SaveStore* store, int place, STORE_STEP step) {
    store->place = place;
    return startRead(store, getReadImage(store), SAVE_IMAGE_BYTES, STORE_HEADER_BYTES + place * SAVE_IMAGE_BYTES, step);
}

static BOOL checkMain(SaveStore* store) {
    const StoreHead* head = getHead(getReadImage(store));

    return head->magic == MAIN_MAGIC && head->number != 0 && head->check == getMainCheck(getReadImage(store));
}

static s32 readGame(SaveStore* store, int place) {
    store->place = place;
    return startRead(store, store->work, STORE_BLOCK_BYTES, STORE_GAME_OFFSET + place * STORE_BLOCK_BYTES,
                     STORE_STEP_READ_GAME);
}

static void takeGame(SaveStore* store) {
    const GameHead* head = (GameHead*)store->work;

    if (head->magic == GAME_MAGIC && head->fileID == store->fileID && head->mainNumber == store->number &&
        head->number > gameNumber && head->check == getCheck(&head->number, GAME_CHECK_BYTES)) {
        gameNumber = head->number;
        memcpy(&store->image->padding[SAVE_GAME_OFFSET], head + 1, SAVE_GAME_ROOM);
    }
}

static int findBlock(const SaveStore* store, int object, int part) {
    int i;

    for (i = 0; i < STORE_POOL_BLOCKS; i++) {
        if (store->directory.owners[i] == object + 1 && store->directory.parts[i] == part) {
            return i;
        }
    }
    return STORE_POOL_BLOCKS;
}

// Goes on with the first part of the next object, once one is over.
static s32 readPart(SaveStore* store) {
    int block;

    while (store->object < STORE_OBJECTS) {
        u32 size = store->directory.sizes[store->object];

        if (size != 0) {
            block = findBlock(store, store->object, store->part);
            if (size <= store->workBytes && block < STORE_POOL_BLOCKS) {
                return startRead(store, &store->work[store->part * STORE_BLOCK_BYTES], STORE_BLOCK_BYTES,
                                 STORE_POOL_OFFSET + block * STORE_BLOCK_BYTES, STORE_STEP_READ_PART);
            }
            store->take(store->object, NULL, 0);
        }
        store->object++;
        store->part = 0;
    }
    store->step = STORE_STEP_DONE;
    return CARD_RESULT_READY;
}

static s32 endPart(SaveStore* store) {
    int size = store->directory.sizes[store->object];

    if (++store->part < countParts(size)) {
        return readPart(store);
    }
    if (getCheck(store->work, size) == store->directory.checks[store->object]) {
        store->take(store->object, store->work, size);
    } else {
        store->take(store->object, NULL, 0);
    }
    store->object++;
    store->part = 0;
    return readPart(store);
}

static s32 startObjects(SaveStore* store) {
    store->object = 0;
    store->part = 0;
    if (store->give != NULL) {
        store->step = STORE_STEP_GIVE;
        return CARD_RESULT_READY;
    }
    if (store->hasGame) {
        noteSlotA(store);
    }
    if (store->take != NULL) {
        return readPart(store);
    }
    store->step = STORE_STEP_DONE;
    return CARD_RESULT_READY;
}

static s32 endMains(SaveStore* store) {
    int i;

    for (i = 0; i < STORE_POOL_BLOCKS; i++) {
        store->used[i] = store->directory.owners[i] != FREE;
    }
    if (store->give == NULL && store->hasGame) {
        gameNumber = 0;
        return readGame(store, 0);
    }
    return startObjects(store);
}

static s32 endMain(SaveStore* store) {
    SaveImage* image = getReadImage(store);

    if (checkMain(store) && getHead(image)->number > store->number) {
        store->number = getHead(image)->number;
        store->fileID = getHead(image)->fileID;
        store->newest = store->place;
        store->directory = *getDirectory(image);
        if (store->give == NULL && store->chan == SLOT_A) {
            lastRead = *getHead(image);
        }
    }
    if (store->hasGame && checkMain(store)) {
        noteMain(store, getHead(image));
    }
    if (store->place + 1 < STORE_MAIN_PLACES) {
        return readMain(store, store->place + 1, STORE_STEP_READ_MAIN);
    }
    if (store->number == 0) {
        if (store->give == NULL) {
            return CARD_RESULT_BROKEN;
        }
        store->isNew = TRUE;
        store->fileID = cardSharing_makeID();
    }
    if (store->give == NULL && store->newest != store->place) {
        return readMain(store, store->newest, STORE_STEP_READ_NEWEST);
    }
    return endMains(store);
}

// ---- Writing ----

static s32 writeMain(SaveStore* store) {
    StoreHead* head = getHead(store->image);

    *getDirectory(store->image) = store->directory;
    head->magic = MAIN_MAGIC;
    head->number = store->number + 1;
    head->fileID = store->fileID;
    head->check = getMainCheck(store->image);
    noteMain(store, head); // even if it seems to fail, it can be on the card
    return startWrite(store, store->image, SAVE_IMAGE_BYTES,
                      STORE_HEADER_BYTES + (store->newest ^ 1) * SAVE_IMAGE_BYTES, STORE_STEP_WRITE_MAIN);
}

static s32 endWriteMain(SaveStore* store) {
    int i;

    store->number++;
    store->newest ^= 1;
    store->isChanged = FALSE;
    for (i = 0; i < STORE_POOL_BLOCKS; i++) {
        store->used[i] = store->directory.owners[i] != FREE;
    }
    if (store->chan == SLOT_A) {
        noteSlotA(store);
    }
    if (--store->commits > 0) {
        return writeMain(store);
    }
    store->step = store->object < STORE_OBJECTS ? STORE_STEP_GIVE : STORE_STEP_DONE;
    return CARD_RESULT_READY;
}

static void release(SaveStore* store, int object) {
    StoreDirectory* directory = &store->directory;
    int i;

    for (i = 0; i < STORE_POOL_BLOCKS; i++) {
        if (directory->owners[i] == object + 1) {
            directory->owners[i] = FREE;
        }
    }
    directory->sizes[object] = 0;
    directory->checks[object] = 0;
    store->isChanged = TRUE;
}

static BOOL findRoom(SaveStore* store, int object, int parts) {
    StoreDirectory* directory = &store->directory;
    int found = 0;
    int i;

    for (i = 0; i < STORE_POOL_BLOCKS; i++) {
        found += !store->used[i] && (directory->owners[i] == FREE || directory->owners[i] == object + 1);
    }
    if (found < parts) {
        return FALSE;
    }
    release(store, object);
    found = 0;
    for (i = 0; i < STORE_POOL_BLOCKS && found < parts; i++) {
        if (!store->used[i] && directory->owners[i] == FREE) {
            directory->owners[i] = object + 1;
            directory->parts[i] = found++;
        }
    }
    return TRUE;
}

static s32 writePart(SaveStore* store) {
    return startWrite(store, &store->given[store->part * STORE_BLOCK_BYTES], STORE_BLOCK_BYTES,
                      STORE_POOL_OFFSET + findBlock(store, store->object, store->part) * STORE_BLOCK_BYTES,
                      STORE_STEP_WRITE_PART);
}

// The blocks that the older versions of the objects have get free with a new main part. The profiles are more important
// than the snapshots, which only save the players a question the next time they share.
static s32 makeRoom(SaveStore* store) {
    int i;

    if (!store->isChanged) {
        if (store->object >= STORE_FIRST_SNAPSHOT) {
            return CARD_RESULT_INSSPACE;
        }
        for (i = STORE_FIRST_SNAPSHOT; i < STORE_OBJECTS; i++) {
            if (store->directory.sizes[i] != 0) {
                release(store, i);
            }
        }
        if (!store->isChanged) {
            return CARD_RESULT_INSSPACE;
        }
    }
    store->commits = 1;
    return writeMain(store);
}

static s32 giveNext(SaveStore* store) {
    StoreDirectory* directory = &store->directory;
    int object = store->object;
    u8* bytes;
    int size;
    u32 check;

    if (object == STORE_OBJECTS) {
        store->commits = store->isNew ? STORE_MAIN_PLACES : 1; // so that nothing of an old file stays
        return writeMain(store);
    }
    bytes = store->work;
    size = store->give(object, &bytes, store->workBytes);
    if (size == STORE_KEEP) {
        store->object++;
        return CARD_RESULT_READY;
    }
    if (size == 0) {
        if (directory->sizes[object] != 0) {
            release(store, object);
        }
        store->object++;
        return CARD_RESULT_READY;
    }
    check = getCheck(bytes, size);
    if (directory->sizes[object] == size && directory->checks[object] == check) {
        store->object++;
        return CARD_RESULT_READY;
    }
    if (!findRoom(store, object, countParts(size))) {
        return makeRoom(store); // and then this object again
    }
    directory->sizes[object] = size;
    directory->checks[object] = check;
    store->given = bytes;
    store->part = 0;
    return writePart(store);
}

static s32 endWritePart(SaveStore* store) {
    if (++store->part < countParts(store->directory.sizes[store->object])) {
        return writePart(store);
    }
    store->object++;
    store->step = STORE_STEP_GIVE;
    return CARD_RESULT_READY;
}

// ---- Both ----

static void start(SaveStore* store) {
    store->number = 0;
    store->fileID = 0;
    store->newest = STORE_MAIN_PLACES - 1;
    store->isChanged = FALSE;
    store->object = 0;
    store->part = 0;
    memset(&store->directory, 0, sizeof(store->directory));
    memset(store->used, 0, sizeof(store->used));
}

static s32 end(s32 result, SaveStore* store) {
    if (result < 0) {
        store->step = STORE_STEP_DONE;
        return result;
    }
    return store->step == STORE_STEP_DONE ? CARD_RESULT_READY : CARD_RESULT_BUSY;
}

s32 saveStore_startRead(SaveStore* store) {
    start(store);
    store->give = NULL;
    if (store->chan == SLOT_A) {
        memset(&lastRead, 0, sizeof(lastRead));
    }
    return readMain(store, 0, STORE_STEP_READ_MAIN);
}

s32 saveStore_startWrite(SaveStore* store, BOOL isNew) {
    start(store);
    store->isNew = isNew;
    if (!isNew) {
        return readMain(store, 0, STORE_STEP_READ_MAIN);
    }
    store->fileID = cardSharing_makeID();
    return startWrite(store, store->header, STORE_HEADER_BYTES, 0, STORE_STEP_WRITE_HEADER);
}

static s32 startNext(SaveStore* store) {
    switch (store->step) {
        case STORE_STEP_READ_MAIN:
            return endMain(store);
        case STORE_STEP_READ_NEWEST:
            return checkMain(store) ? endMains(store) : CARD_RESULT_IOERROR;
        case STORE_STEP_READ_GAME:
            takeGame(store);
            return store->place + 1 < STORE_GAME_PLACES ? readGame(store, store->place + 1) : startObjects(store);
        case STORE_STEP_READ_PART:
            return endPart(store);
        case STORE_STEP_WRITE_HEADER:
            store->step = STORE_STEP_GIVE;
            return CARD_RESULT_READY;
        case STORE_STEP_GIVE:
            return giveNext(store);
        case STORE_STEP_WRITE_PART:
            return endWritePart(store);
        case STORE_STEP_WRITE_MAIN:
            return endWriteMain(store);
        default:
            return CARD_RESULT_READY;
    }
}

s32 saveStore_update(SaveStore* store) {
    s32 result = CARDGetResultCode(store->chan);

    if (result == CARD_RESULT_BUSY) {
        return result;
    }
    return end(result < 0 ? result : startNext(store), store);
}

// ---- The unfinished game ----

BOOL saveStore_canBuildGame(void) {
    return fileIDInSlotA != 0;
}

s32 saveStore_buildGame(u8* block, const u8* game, int size) {
    GameHead* head = (GameHead*)block;

    memset(block, 0, STORE_BLOCK_BYTES);
    head->magic = GAME_MAGIC;
    head->number = ++gameNumber;
    head->fileID = fileIDInSlotA;
    head->mainNumber = numberInSlotA;
    memcpy(head + 1, game, size);
    head->check = getCheck(&head->number, GAME_CHECK_BYTES);
    return STORE_GAME_OFFSET + gameNumber % STORE_GAME_PLACES * STORE_BLOCK_BYTES;
}
