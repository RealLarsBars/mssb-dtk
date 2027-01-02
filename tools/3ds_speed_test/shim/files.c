// Loads the game's files at once, where the game has threads that read the disc and unpack.
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/file/disk_read.h"
#include "main/mods/new_parks.h"
#include "main/system/memory_stack.h"
#include "host.h"

int filesRead, bytesRead;
void* speedTest_getAram(u32 address);

// What DecompressDiskData does, without its queue of pieces from the disc: bits from the bottom of each word up
static const u32* nextWord;
static u32 bitsLeft, bits;
static inline u32 readBits(u32 count) {
    u32 value;

    if (bitsLeft >= count) {
        bitsLeft -= count;
    } else {
        u32 more = count - bitsLeft;
        u32 word = *nextWord++;

        value = bits << more | (word & ((1 << more) - 1));
        bits = word >> more;
        bitsLeft = 32 - more;
        return value;
    }
    value = bits & ((1 << count) - 1);
    bits >>= count;
    return value;
}

static BOOL unpackAll(const void* from, u8* to, s32 size, u32 backBits, u32 countBits) {
    u8 *start = to, *end = to + size;

    nextWord = from;
    bitsLeft = bits = 0;
    while (to < end) {
        if (readBits(1)) {
            *to++ = readBits(8);
        } else {
            u32 back = readBits(backBits) + 1;
            u32 count = readBits(countBits) + 2;

            if (count > end - to || back > to - start) {
                return FALSE;
            }
            if (back >= 4) {
                for (; count >= 4; count -= 4, to += 4) {
                    *(Loose_u32*)to = *(Loose_u32*)(to - back);
                }
            }
            for (; count != 0; count--, to++) {
                *to = to[-(s32)back];
            }
        }
    }
    return TRUE;
}

static void unpack(AssetLoadInstructions* file, void* from, void* to) {
    if (file->compressionFlag == 0) {
        memcpy(to, from, file->originalDiskSize);
        return;
    }
    SetReadParameters(file, from, to, 0);
    if (!unpackAll(from, to, gDataDecompressorValues.BytesToRead, gDataDecompressorValues.LookBackSize, gDataDecompressorValues.RepetitionSize)) {
        OSPanic("files.c", 0, "can't unpack the file at %x", file->diskLocation);
    }
    gDataDecompressorValues.ShouldWriteDataFlag = FALSE;
}

static void readFile(AssetLoadInstructions* file, u32 size, void* to) {
    if (!host_read(newParks_isOwnFile(file) ? HOST_FILE_OWN : HOST_FILE_GAME, file->diskLocation, size, to)) {
        OSPanic("files.c", 0, "can't read %d bytes at %x", size, file->diskLocation);
    }
    filesRead++;
    bytesRead += size;
}

void* ARAMTransfer(void* record, s32 destination, s32 mode, s32 aramAddress) {
    AssetLoadInstructions* file = newParks_getFile(record);
    u32 size = ALIGN_NEXT(file->compressedSize, 32);
    void* to = (void*)destination;
    void* packed;

    g_DiskLoader.instr = file;
    g_DiskLoader.loadType = mode;
    if (to == NULL) {
        to = _OSAllocFromHeap(0x20, mode == DISK_LOAD_DECOMPRESS || mode == DISK_LOAD_ARAM_DECOMPRESS ? ALIGN_NEXT(file->originalDiskSize, 32) : size);
    }
    switch (mode) {
    case DISK_LOAD_RAW:
        readFile(file, size, to);
        break;
    case DISK_LOAD_DECOMPRESS: {
        extern u8 packedFile[];
        if (size > 0x180000) {
            OSPanic("files.c", 0, "a file of %d bytes is too big", size);
        }
        readFile(file, size, packedFile);
        unpack(file, packedFile, to);
        break;
    }
    case DISK_LOAD_TO_ARAM:
        readFile(file, size, speedTest_getAram(destination));
        break;
    case DISK_LOAD_ARAM_DECOMPRESS:
        unpack(file, speedTest_getAram(aramAddress), to);
        break;
    case DISK_LOAD_ARAM_RAW:
        memcpy(to, speedTest_getAram(aramAddress), size);
        break;
    }
    if (mode != DISK_LOAD_TO_ARAM) { // the graphics may have made something of what was there before
        DCStoreRange(to, mode == DISK_LOAD_DECOMPRESS || mode == DISK_LOAD_ARAM_DECOMPRESS ? file->originalDiskSize : size);
    }
    g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
    return to;
}
u8 packedFile[0x180000] __attribute__((aligned(32)));
