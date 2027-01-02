// Shapes that the game keeps in lists, in the form that the 3DS's chip reads (mesh.c)
#ifndef SPEED_TEST_MESH_H
#define SPEED_TEST_MESH_H
#include "draw.h"

enum { HAS_NORMAL = 1, HAS_COLOR = 2, HAS_FIRST = 4, HAS_SECOND = 8, WIDE_PLACE = 16, WIDE_FIRST = 32, WIDE_SECOND = 64, IN_ONE = 128 }; // wide: as floats; in one: one row for a corner
// Where each part of a corner is, by the chip's registers
typedef struct Attribute {
    u8 how;    // 0 not there, 1 in the list itself, 2 and 3 a number of one or two bytes
    u8 count;  // parts
    u8 form;   // 0 u8, 1 s8, 2 u16, 3 s16, 4 f32; for colors the GameCube's numbers
    u8 bytes;  // in the list
    f32 scale;
    const u8* data;
    u32 step;
} Attribute;
typedef struct Mesh {
    // The first 32 bytes are all that is read of a shape that didn't change: the cache has only 16 KB
    struct Mesh* next;
    u32 checked;       // the picture in which its changes were last looked up
    u32 moves, rest;   // changes so far of the places and normals, and of the list
    u32 indices;
    struct { u16 first, last; } listPages, placePages, normalPages; // where the game's own are. listPages.first NO_PAGE: something else has the memory now
    u32 flags;
    u32 key[14];
    u32 sum;           // of the list
    u32 vertices;
    u32 bytes;         // of the game's list that it stands for
    u32 place, colors, list; // for the chip. place: places and normals, colors: colors and where on the picture
    u8* placeData;     // the start of all of its memory
    u16* sources;      // for each corner here the numbers of its place and its normal in the game's lists
    u32 placeBytes, colorBytes; // for each corner
    u32 placeEnd, normalEnd;    // how much of the game's lists it uses, in bytes
    f32 placeScale, normalScale, firstScale, secondScale;
    Attribute from[2];          // places and normals
    u32 normalShift;            // how far the normals are moved up before only their high halves are kept
    struct { u16 first, last; } colorPages, firstPages; // as above, of the colors and the places on a picture, if they are in lists of their own
    u32 looks;                  // changes so far of those
    BOOL isLoose;               // they change as it is drawn, as those of a trail do: its corners are read anew each time
} __attribute__((aligned(32))) Mesh;
#define NO_PAGE 0xFFFF
BOOL refreshMesh(Mesh* mesh); // in case the game moved its corners. FALSE: it isn't the same list any more
// second: which of the lists of places on a picture counts as the second, AT_SECOND or a later one
Mesh* getMesh(const u8* list, u32 size, u32 second); // the shapes from here to the next setting or the end. NULL: no room
Mesh* findMesh(const u8* list, u32 size, u32 places); // places: as in the chip's registers. NULL: there is none yet
void drawMesh(const Mesh* mesh);
BOOL isKept(void);                       // the corners are in the game's own lists

enum { AT_PLACE, AT_NORMAL, AT_COLOR, AT_FIRST = AT_COLOR + 2, AT_SECOND, ATTRIBUTES = AT_COLOR + 2 + 8 };
typedef struct Layout {
    u32 skip;  // bytes of matrix numbers before the rest
    u32 bytes; // of a corner in the list
    Attribute parts[ATTRIBUTES];
} Layout;
void readLayout(Layout* layout, u32 format);
u32 readColor(const u8* from, u32 form); // red first
#endif
