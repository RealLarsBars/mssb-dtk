// Bends the players' bodies: each point and its normal moves with one bone, two bones or several. libs/C3 does this with
// the GameCube's vector instructions. This is the same work with whole numbers, which the 3DS's processor multiplies two at
// a time (fast.S), and in plain C for a bone that stretches a body to more than its double size.
#include "C3/skinning/SKNControl.h"
#include "C3/actor.h"
#include "C3/skinning.h"

typedef struct Point {
    s16 place[3];
    s16 normal[3];
} Point;

extern BOOL skipSkin; // set by main.c to time a frame without this work

void SKNLoadFile(void* file, void* pal) {
    sHdr* hdr = file;
    u32 i;

#define MOVE(field) field = (void*)((u32)(field) + (u32)hdr)
    if (hdr->sk1ListArray) MOVE(hdr->sk1ListArray);
    if (hdr->sk2ListArray) MOVE(hdr->sk2ListArray);
    if (hdr->skAccListArray) MOVE(hdr->skAccListArray);
    if (hdr->flushIndices) MOVE(hdr->flushIndices);
    for (i = 0; i < hdr->numSk1List; i++) {
        MOVE(hdr->sk1ListArray[i].vertSrc);
    }
    for (i = 0; i < hdr->numSk2List; i++) {
        MOVE(hdr->sk2ListArray[i].vertSrc);
        MOVE(hdr->sk2ListArray[i].weights);
    }
    for (i = 0; i < hdr->numSkAccList; i++) {
        MOVE(hdr->skAccListArray[i].vertSrc);
        MOVE(hdr->skAccListArray[i].weights);
        MOVE(hdr->skAccListArray[i].vertIndices);
    }
}

typedef struct Bone {
    s32 move[3];
    s16 turn[3][2]; // the first two of each row
    s16 turnZ[4];
} Bone;

void movePoints(const Point* from, Point* to, const Point* end, const Bone* bone);
void blendPoints(const Point* a, Point* to, const Point* b, const u8* shares, int count);
void addPoints(const Point* from, Point* to, const u16* index, const u8* shares, int count);

#define ONE 16384.0f
#define PIECE 64
static Point moved[2][PIECE];

static void movePointsSlowly(const Point* from, Point* to, const Point* end, Mtx m, f32 scale) {
    int i;

    for (; from != end; from++, to++) {
        for (i = 0; i < 3; i++) {
            to->place[i] = m[i][0] * from->place[0] + m[i][1] * from->place[1] + m[i][2] * from->place[2] + m[i][3] * scale;
            to->normal[i] = m[i][0] * from->normal[0] + m[i][1] * from->normal[1] + m[i][2] * from->normal[2];
        }
    }
}

void DCStoreRange(void* start, u32 size); // tells the graphics that the points are new (gfx/changes.c)

static inline void wrote(Point* to, int count) { DCStoreRange(to, count * sizeof(Point)); }

static void move(const Point* from, Point* to, int count, Mtx m, f32 scale) {
    Bone bone;
    int i, j;

    if (count == 0) {
        return;
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            if (!(m[i][j] < 1.999f && m[i][j] > -1.999f)) {
                movePointsSlowly(from, to, from + count, m, scale);
                return;
            }
        }
        bone.turn[i][0] = m[i][0] * ONE;
        bone.turn[i][1] = m[i][1] * ONE;
        bone.turnZ[i == 2 ? 3 : i] = m[i][2] * ONE;
        bone.move[i] = (s32)(m[i][3] * scale * ONE) + 8192;
    }
    movePoints(from, to, from + count, &bone);
}

void SKNItS16(sBone** bones, sHdr* hdr, void* points) {
    f32 scale = 1 << hdr->posNrmShift;
    u32 i, j;

    if (skipSkin) {
        return;
    }
    for (i = 0; i < hdr->numSk1List; i++) {
        SK1List* list = &hdr->sk1ListArray[i];

        move((Point*)((u32)list->vertSrc + list->vertSrcOffset), (Point*)((u32)list->vertDst + (u32)points + list->vertSrcOffset), list->count,
             bones[list->boneIndex]->skinMtx, scale);
        wrote((Point*)((u32)list->vertDst + (u32)points + list->vertSrcOffset), list->count);
    }
    for (i = 0; i < hdr->numSk2List; i++) {
        SK2List* list = &hdr->sk2ListArray[i];
        Point* from = (Point*)((u32)list->vertSrc + list->vertSrcOffset);
        Point* to = (Point*)((u32)list->vertDst + (u32)points + list->vertSrcOffset);

        wrote(to, list->count);
        for (j = 0; j < list->count; j += PIECE) {
            int count = list->count - j < PIECE ? list->count - j : PIECE;

            move(from + j, moved[0], count, bones[list->bone0Index]->skinMtx, scale);
            move(from + j, moved[1], count, bones[list->bone1Index]->skinMtx, scale);
            blendPoints(moved[0], to + j, moved[1], (u8*)list->weights + j * 2, count);
        }
    }
    if (hdr->numSkAccList != 0 && hdr->skBzeroSize != 0) {
        memset((void*)((u32)hdr->skBzeroBase + (u32)points), 0, hdr->skBzeroSize);
        DCStoreRange((void*)((u32)hdr->skBzeroBase + (u32)points), hdr->skBzeroSize);
    }
    for (i = 0; i < hdr->numSkAccList; i++) {
        SKAccList* list = &hdr->skAccListArray[i];

        for (j = 0; j < list->count; j += PIECE) {
            int count = list->count - j < PIECE ? list->count - j : PIECE;

            move((Point*)list->vertSrc + j, moved[0], count, bones[list->boneIndex]->skinMtx, scale);
            addPoints(moved[0], (Point*)((u32)list->vertDst + (u32)points), (u16*)list->vertIndices + j, (u8*)list->weights + j, count);
        }
    }
}

extern void OSPanic(const char* file, int line, const char* text, ...);

void SKNIt(sBone** bones, sHdr* hdr, void* points) {
    OSPanic("skin.c", 0, "points made of floats aren't supported");
}

void GQRSetup5(u32 loadScale, u32 loadType, u32 storeScale, u32 storeType) {
}
