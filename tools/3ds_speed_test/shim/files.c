// Loads the game's files at once, where the game has threads that read the disc and unpack.
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/file/disk_read.h"
#include "main/mods/new_parks.h"
#include "main/system/memory_stack.h"
#include "host.h"

int filesRead, bytesRead;
void* speedTest_getAram(u32 address);

static void unpack(AssetLoadInstructions* file, void* from, void* to) {
    if (file->compressionFlag == 0) {
        memcpy(to, from, file->originalDiskSize);
        return;
    }
    SetReadParameters(file, from, to, 0);
    DecompressDiskData();
    if (gDataDecompressorValues.error) {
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
    g_DiskLoader.loadStatus.word = DISK_LOAD_IDLE_WORD;
    return to;
}
u8 packedFile[0x180000] __attribute__((aligned(32)));
