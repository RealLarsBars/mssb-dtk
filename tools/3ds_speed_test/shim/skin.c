// Bends the players' bodies: each point and its normal moves with one bone, two bones or several. libs/C3 does this with
// the GameCube's vector instructions. This is the same work in plain C.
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

static inline void turn(Mtx m, const s16* from, f32* to) {
    f32 x = from[0], y = from[1], z = from[2];
    to[0] = m[0][0] * x + m[0][1] * y + m[0][2] * z;
    to[1] = m[1][0] * x + m[1][1] * y + m[1][2] * z;
    to[2] = m[2][0] * x + m[2][1] * y + m[2][2] * z;
}

void SKNItS16(sBone** bones, sHdr* hdr, void* points) {
    f32 scale = 1 << hdr->posNrmShift;
    u32 i, j;
    int k;

    if (skipSkin) {
        return;
    }
    for (i = 0; i < hdr->numSk1List; i++) {
        SK1List* list = &hdr->sk1ListArray[i];
        Point* from = (Point*)((u32)list->vertSrc + list->vertSrcOffset);
        Point* to = (Point*)((u32)list->vertDst + (u32)points + list->vertSrcOffset);
        MtxPtr m = bones[list->boneIndex]->skinMtx;
        f32 x = m[0][3] * scale, y = m[1][3] * scale, z = m[2][3] * scale;

        for (j = 0; j < list->count; j++, from++, to++) {
            f32 place[3], normal[3];
            turn(m, from->place, place);
            turn(m, from->normal, normal);
            to->place[0] = place[0] + x, to->place[1] = place[1] + y, to->place[2] = place[2] + z;
            to->normal[0] = normal[0], to->normal[1] = normal[1], to->normal[2] = normal[2];
        }
    }
    for (i = 0; i < hdr->numSk2List; i++) {
        SK2List* list = &hdr->sk2ListArray[i];
        Point* from = (Point*)((u32)list->vertSrc + list->vertSrcOffset);
        Point* to = (Point*)((u32)list->vertDst + (u32)points + list->vertSrcOffset);
        MtxPtr a = bones[list->bone0Index]->skinMtx, b = bones[list->bone1Index]->skinMtx;
        u8* share = (u8*)list->weights;

        for (j = 0; j < list->count; j++, from++, to++, share += 2) {
            f32 first = share[0] * (1.0f / 256.0f), second = share[1] * (1.0f / 256.0f);
            f32 x[3], y[3];
            turn(a, from->place, x);
            turn(b, from->place, y);
            for (k = 0; k < 3; k++) {
                to->place[k] = (x[k] + a[k][3] * scale) * first + (y[k] + b[k][3] * scale) * second;
            }
            turn(a, from->normal, x);
            turn(b, from->normal, y);
            for (k = 0; k < 3; k++) {
                to->normal[k] = x[k] * first + y[k] * second;
            }
        }
    }
    if (hdr->numSkAccList != 0 && hdr->skBzeroSize != 0) {
        memset((void*)((u32)hdr->skBzeroBase + (u32)points), 0, hdr->skBzeroSize);
    }
    for (i = 0; i < hdr->numSkAccList; i++) {
        SKAccList* list = &hdr->skAccListArray[i];
        Point* from = (Point*)list->vertSrc;
        u16* index = (u16*)list->vertIndices;
        u8* share = (u8*)list->weights;
        MtxPtr m = bones[list->boneIndex]->skinMtx;

        for (j = 0; j < list->count; j++, from++) {
            Point* to = (Point*)((u32)list->vertDst + (u32)points) + index[j];
            f32 part = share[j] * (1.0f / 256.0f);
            f32 x[3];
            turn(m, from->place, x);
            for (k = 0; k < 3; k++) {
                to->place[k] += (s16)((x[k] + m[k][3] * scale) * part);
            }
            turn(m, from->normal, x);
            for (k = 0; k < 3; k++) {
                to->normal[k] += (s16)(x[k] * part);
            }
        }
    }
}

extern void OSPanic(const char* file, int line, const char* text, ...);

void SKNIt(sBone** bones, sHdr* hdr, void* points) {
    OSPanic("skin.c", 0, "points made of floats aren't supported");
}

void GQRSetup5(u32 loadScale, u32 loadType, u32 storeScale, u32 storeType) {
}
