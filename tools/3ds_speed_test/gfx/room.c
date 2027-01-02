// Shares out the memory for shapes and for pictures. What the scenes before this one left stays until its room is needed: then
// what wasn't drawn for the longest time goes, and only as much as it takes. Nothing that this picture or the one before uses
// ever goes.
#include "mesh.h"

enum { LEFT, FOR_MESH, FOR_TEXTURE, FOR_GOOD }; // left: its owner has another place now
typedef struct Block {
    u32 at, size;
    void* owner;
    u16 kind;
    u32 used; // the picture in which it was left
} Block;
#define BLOCKS 3200
typedef struct Room {
    Arena* arena;
    u32 start, count, max;
    Block* blocks; // by address
    u32 fullPicture, fullSize, fullLatest; // what there was no room for in which picture: no need to look again
} Room;
static Block meshBlocks[BLOCKS], textureBlocks[ARENAS - ARENA_TEXTURES][640];
static Room rooms[ARENAS];

static u32 lastUse(const Block* block) { // ~0: it has to stay
    u32 used = block->kind == FOR_MESH ? ((Mesh*)block->owner)->checked : block->kind == FOR_TEXTURE ? ((Texture*)block->owner)->checked : block->used;

    return block->kind == FOR_GOOD || used + 1 >= pictureNumber ? ~0 : block->kind == LEFT ? 0 : used;
}

static void letGo(Block* block) {
    if (block->kind == FOR_MESH) {
        ((Mesh*)block->owner)->listPages.first = NO_PAGE;
        gfxCounts.gone++;
    } else if (block->kind == FOR_TEXTURE) {
        Texture* tex = block->owner;

        gfxCounts.textureBytes -= tex->bytes;
        tex->bytes = 0, tex->words[1] = 0;
        tex->version++;
        gfxCounts.gone++;
    }
}

void forgetRoom(u32 which) { rooms[which].count = 0, rooms[which].blocks = NULL, arenas[which].used = 0; }

// best: what was used in this picture or later has to stay
static void* takeRoom(u32 which, u32 size, u32 alignment, void* owner, u32 kind, u32 best) {
    Room* room = &rooms[which];
    Arena* arena = &arenas[which];
    static u32 uses[BLOCKS + 1];
    u32 first, end, oldest, latest = best, bestFirst = 0, bestEnd = 0, at;
    Block* blocks;

    if (arena->start == NULL || size == 0) return NULL;
    if (room->blocks == NULL) { // what is taken already, by takeMemory, stays
        room->blocks = which == ARENA_MESHES ? meshBlocks : textureBlocks[which - ARENA_TEXTURES];
        room->max = which == ARENA_MESHES ? BLOCKS : 640;
        room->start = (arena->used + 127) & ~127;
        room->count = 0;
    }
    blocks = room->blocks;
    size = (size + alignment - 1) & ~(alignment - 1);
    if (room->fullPicture == pictureNumber && size >= room->fullSize && best <= room->fullLatest) return NULL;
    at = room->count ? blocks[room->count - 1].at + blocks[room->count - 1].size : room->start;
    if (at + size <= arena->size && room->count < room->max) { // behind all others: no need to look at them
        best = 0, bestFirst = bestEnd = room->count;
    } else {
        for (first = 0; first < room->count; first++) uses[first] = lastUse(&blocks[first]);
        uses[first] = ~0;
    }
    // Every row of neighbors that makes enough room, and of those the one that wasn't used for the longest time
    for (first = 0; best != 0 && first <= room->count; first++) {
        at = first ? blocks[first - 1].at + blocks[first - 1].size : room->start;
        for (end = first, oldest = 0; (end < room->count ? blocks[end].at : arena->size) < at + size; end++) {
            if (uses[end] > oldest) oldest = uses[end];
            if (oldest >= best) break;
        }
        if (oldest < best) {
            best = oldest, bestFirst = first, bestEnd = end;
        }
    }
    if (best == latest || (bestEnd == bestFirst && room->count == room->max)) {
        room->fullPicture = pictureNumber, room->fullSize = size, room->fullLatest = latest;
        return NULL;
    }
    for (first = bestFirst; first < bestEnd; first++) arena->used -= blocks[first].size, letGo(&blocks[first]);
    at = bestFirst ? blocks[bestFirst - 1].at + blocks[bestFirst - 1].size : room->start;
    if (bestEnd != bestFirst + 1) memmove(&blocks[bestFirst + 1], &blocks[bestEnd], (room->count - bestEnd) * sizeof(Block));
    room->count += 1 - (bestEnd - bestFirst);
    blocks[bestFirst].at = at, blocks[bestFirst].size = size, blocks[bestFirst].owner = owner, blocks[bestFirst].kind = kind;
    arena->used += size;
    return arena->start + at;
}
void* takeMeshRoom(Mesh* mesh, u32 size) { return takeRoom(ARENA_MESHES, size, 16, mesh, FOR_MESH, ~0); }
void* takeTextureRoom(u32 which, Texture* tex, u32 size, u32 latest) { return takeRoom(which, size, 128, tex, latest == 0 ? FOR_GOOD : FOR_TEXTURE, latest ? latest : ~0); }

void leaveRoom(u32 which, const void* place) { // the chip may still be at it
    Room* room = &rooms[which];
    u32 low = 0, high = room->count, at = (const u8*)place - arenas[which].start;

    while (low < high) {
        u32 middle = (low + high) / 2;

        if (room->blocks[middle].at < at) low = middle + 1;
        else high = middle;
    }
    if (low < room->count && room->blocks[low].at == at) {
        room->blocks[low].kind = LEFT, room->blocks[low].used = pictureNumber;
        room->fullPicture = 0;
    }
}
