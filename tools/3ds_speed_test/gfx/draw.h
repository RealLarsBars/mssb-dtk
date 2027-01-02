// Turns what the game draws into work for the 3DS's graphics chip, the PICA200.
#ifndef SPEED_TEST_DRAW_H
#define SPEED_TEST_DRAW_H
#include "types.h"
#include "registers.h"

// What changed since the last shape
enum {
    GFX_TEV = 1, GFX_TEV_COLORS = 2, GFX_TEXTURES = 4, GFX_BLEND = 8, GFX_VIEW = 16, GFX_POSITION_MATRIX = 32,
    GFX_NORMAL_MATRIX = 64, GFX_TEXTURE_MATRIX = 128, GFX_LIGHTS = 256, GFX_ALL = 511
};
extern u32 tlutAddress[1024];

void gfx_copy(u32 value);
void gfx_drawList(const u8* list, u32 size);
void gfx_drawVertices(const u8* list, u32 size); // one shape, right after GXBegin
void gfx_endShapes(void);                        // draws the shapes that were collected, before something changes

// ---- Words for the chip, which reads them the other way around
extern u32* gfxWords;
static inline u32 reversed(u32 v) { return __builtin_bswap32(v); }
static inline u32 floatWord(f32 f) { union { f32 f; u32 w; } u; u.f = f; return u.w; }
static inline void put(u32 v) { *gfxWords++ = __builtin_bswap32(v); }
static inline void putRegister(u32 at, u32 value) { put(value), put(at | 0xF0000); }
static inline void putPart(u32 at, u32 bytes, u32 value) { put(value), put(at | bytes << 16); }
// The chip goes on with words that are kept elsewhere and comes back. After the count words there has to be room for KEPT_END more,
// and they start at a multiple of 16 bytes
#define KEPT_END 8
extern BOOL canJump;
void gfx_goThrough(u32* words, u32 count);
static inline u32 inARow(u32 at, u32 count) { return at | 0xF0000 | (count - 1) << 20 | 0x80000000; } // the second word of several

// ---- Memory that the chip can read
typedef struct Arena {
    u8* start;
    u32 physical; // where it is for the chip
    u32 used, size;
} Arena;
enum { ARENA_MESHES, ARENA_PICTURE, ARENA_OTHER_PICTURE, ARENA_TEXTURES, ARENAS = ARENA_TEXTURES + 3 }; // the fastest place for textures first
extern Arena arenas[ARENAS];
extern Arena keptArena;     // for the words that stay (object.c)
extern Arena* pictureArena; // for what only this picture needs; it stays until the one after the next starts
void* takeMemory(Arena* arena, u32 size, u32 alignment); // NULL if there is no room
// The same where something older may have to go for it (room.c). which: the number of the arena
struct Texture;
struct Mesh;
void* takeTextureRoom(u32 which, struct Texture* tex, u32 size, u32 latest); // only for what wasn't drawn since that picture. 0: for good
void* takeMeshRoom(struct Mesh* mesh, u32 size);
void leaveRoom(u32 which, const void* place); // it isn't needed any more
void forgetRoom(u32 which);
extern BOOL isFull, isMeshFull;                           // there was none, so the next picture starts anew
u32 checksum(const void* data, u32 size);
static inline u32 physicalOf(const Arena* arena, const void* p) { return arena->physical + ((const u8*)p - arena->start); }

// ---- What the game wrote to since the start, by pages of 4 KB (changes.c)
#define PAGE_SHIFT 12
extern u16 pageChanges[];
u32 changesOf(const void* start, u32 size);
static inline u32 pageOf(const void* at) { return ((u32)at & 0x03FFFFFF) >> PAGE_SHIFT; }
static inline u32 changesOfPages(u32 page, u32 last) {
    const u16* from = &pageChanges[page];
    u32 sum = *from;

    while (page++ < last) sum += *++from;
    return sum;
}
// The chip's addresses leave out the top bits. What lies below the game's memory on the 3DS is its code and constants,
// where those bits are 0 (see app/game.ld). The Linux program has no game_start, and everything in its first 64 MB.
extern u8 game_start[] __attribute__((weak));
extern u8 __attribute__((aligned(4))) gameMemory[];
static inline void* gameAddress(u32 physical) {
    u32 start = (u32)game_start;
    u32 low = physical & 0x03FFFFFF;
    return (void*)(low < (start & 0x03FFFFFF) ? low : low | (start & 0xFC000000));
}

// ---- Textures (texture.c)
typedef struct Texture {
    u32 key[3]; // image registers 0 and 3, and the address and kind of the palette
    struct Texture* next;
    u32 changes, checked, sum;
    u32 words[3]; // size, address, kind
    u32 lod;
    u32 bytes;
    u8* place;   // where it is written
    u8* to;      // where it stays
    u32 address; // where it is from the next picture on
    f32 scaleS, scaleT; // the part of it that is used
    u8 hasAlpha, levels, isFast;
    u32 version; // another one when what the chip has to be told about it changed
    u8 times, live; // how often it was made; 1 and on: it is in the list of those that change in parts
    u8 arena; // where its memory is
} Texture;
#define SHADOW_SIDE 256
void gfx_setShadows(u32 address);
extern BOOL isForShadows; // what is drawn now
u32 pictureRegisters(u32 map);
Texture* getTexture(u32 map);
void refreshTexture(Texture* tex); // in case the game changed it

// ---- Texture stages (combine.c)
#define ONE_COLOR 64
typedef struct Combiner {
    u32 key[34];
    u32 keyWords;
    struct Combiner* next;
    u32 stages;
    u32 source[6], operand[6], function[6], scale[6];
    u8 rgb[6], alpha[6];  // where a stage's constant color comes from: 0 none, 1-4 constants, 5-8 registers, 16 and on shares, ONE_COLOR and on a picture's
    BOOL hasOneColor;     // which changes without a word
    u32 update, colorStart; // the buffer
    u8 bufferRgb, bufferAlpha;
    u32 units;              // how many textures are read
    u8 map[3], coordinate[3];
} Combiner;
Combiner* getCombiner(void);
u32 constantColor(u32 rgb, u32 alpha);

// ---- Counters for the log
typedef struct GfxCounts {
    u32 draws, triangles, newMeshes, changedMeshes, newTextures, textureBytes, words, lost, unknown, vertices, shapes, states, kept, gone, blanks;
} GfxCounts;
extern GfxCounts gfxCounts;
extern u32 pictureNumber;
void gfx_unknown(const char* what, u32 value); // something that isn't translated: said once each

// ---- Objects whose words are kept (object.c)
struct Mesh;
enum { PATCH_PLACE, PATCH_NORMAL, PATCH_LIGHTS, PATCH_COORDINATE };
typedef struct Patch { // words that are written anew each time
    u32 at;
    f32 scale;
    u32 setup, post; // for a coordinate, what the chip's registers say
    f32 part[2];     // and how much of the picture is used
    u16 state;       // and which of the object's states worked out its matrices
    u8 kind, which, matrix;
} Patch;
typedef struct Recording {
    BOOL isOn;
    struct Record* old;
    u32 state;
    u32 constantsSet, inherited, constants[8][2]; // the stages' fixed colors: 4 constants, then 4 registers
    u32 written[8];                              // a bit for each of the graphics chip's registers that the object sets
    u32 oldPictures, pictures[8];                // those that were set up before the object, and what they were
} Recording;
extern Recording recording;
void gfx_notePatch(u32 kind, f32 scale, u32 which, u32 coordinate, const f32* part);
void gfx_noteMesh(struct Mesh* mesh);
void gfx_noteTexture(Texture* tex);
void gfx_writePatch(const Patch* patch);
void gfx_startObject(void); // tells what is the same for all objects
void gfx_startOver(void);   // everything else is told again
BOOL gfx_hasRoom(u32 words);
void gfx_letChipBegin(void); // between two objects
BOOL gfx_isDrawing(void);
void gfx_forgetObjects(void);
BOOL gfx_hasNoRoom(void); // for the words of objects, so they start anew
#endif
