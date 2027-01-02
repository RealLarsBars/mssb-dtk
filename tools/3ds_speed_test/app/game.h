// The way from the app to the game's side, which is big-endian code at a fixed place.
#ifndef GAME_H
#define GAME_H
#include <3ds.h>

#define GAME_CODE 0x00102000u // as in game.ld
#define GAME_DATA 0x09800000u
int callGame(int a, int b, u32 entry);
enum { GAME_BOOT, GAME_UPDATE, GAME_DRAW, GAME_GET_STATE, GAME_SET_OPTION, GAME_SET_MEMORY, GAME_START_PICTURE, GAME_END_PICTURE, GAME_GET_COUNT }; // game_entries.S
#define GAME(entry, a, b) callGame((int)(a), (int)(b), GAME_CODE + (entry) * 4)

// The graphics test (picture.c)
enum { COUNT_DRAWS, COUNT_TRIANGLES, COUNT_NEW_MESHES, COUNT_CHANGED_MESHES, COUNT_NEW_TEXTURES, COUNT_TEXTURE_BYTES, COUNT_WORDS, COUNT_LOST, COUNT_UNKNOWN,
       COUNT_CORNERS, COUNT_LOOSE_SHAPES, COUNT_GONE = 13, COUNT_BLANKS, COUNT_MEMORY = 32, COUNT_JUMPS = 60, COUNT_MOVES = 64 }; // as GfxCounts in gfx/draw.h
typedef struct PictureTimes {
    u64 waited, made, sent; // when the chip was ready for it, when its words were made, and when they were on their way
    float chip;             // ms from the chip's start to its end for the one before
    u32 shown;              // the screen's count when that one was ready
} PictureTimes;
const char* picture_init(void); // what went wrong, or NULL
bool picture_draw(PictureTimes* times); // false: the chip stopped
void picture_show(void); // as soon as the chip is done with it
u32* picture_split(u32 count); // from the game's side: as host_split in shim/host.h
void picture_saveStop(const char* path); // what the chip was doing
void picture_describe(char* text, u32 size);

#endif
