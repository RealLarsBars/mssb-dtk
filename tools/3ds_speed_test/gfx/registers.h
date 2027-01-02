// The graphics chip's registers, which the SDK's own functions fill (prepare.py turns their writes into these calls).
#ifndef SPEED_TEST_REGISTERS_H
#define SPEED_TEST_REGISTERS_H

typedef unsigned long GfxWord;
typedef struct { GfxWord v; } __attribute__((packed)) LooseWord;
typedef struct { unsigned short v; } __attribute__((packed)) LooseHalf;

extern unsigned char* fifo;            // where the next write of vertices or of a matrix goes
extern unsigned char* fifoVertices;    // the vertices after GXBegin that aren't drawn yet, or NULL
extern GfxWord bpReg[256];                // texture stages, blending, depth
extern GfxWord cpReg[256];                // the form of the vertices and where they are
extern GfxWord xfReg[0x1060];             // matrices, lights, and from 0x1000 what is done with them
extern GfxWord tevColor[4][2], tevConstant[4][2]; // the two halves of each color
extern GfxWord gfx_changes;             // bits for what the 3DS has to be told again: gfx/draw.h

void gfx_bp(GfxWord value);
void gfx_cp(GfxWord address, GfxWord value);
void gfx_xf(GfxWord header);
void gfx_xfRegister(GfxWord address, GfxWord value);
void gfx_wrote(const void* start, GfxWord size); // for the copies of shapes and pictures
void gfx_flushVertices(void);
void gfx_unknown(const char* what, GfxWord value); // something that isn't translated: said once each

static inline void fifoPut_u8(unsigned char v) { *fifo++ = v; }
static inline void fifoPut_u16(unsigned short v) { ((LooseHalf*)fifo)->v = v; fifo += 2; }
static inline void fifoPut_u32(GfxWord v) { ((LooseWord*)fifo)->v = v; fifo += 4; }
static inline void fifoPut_f32(float v) { union { float f; GfxWord w; } u; u.f = v; fifoPut_u32(u.w); }
#define fifoPut_s8(v) fifoPut_u8(v)
#define fifoPut_s16(v) fifoPut_u16(v)
#define fifoPut_s32(v) fifoPut_u32((GfxWord)(v))

// The bits from first to last of value turned left, in place of the same bits of into
static inline __attribute__((always_inline)) GfxWord __rlwimi(GfxWord into, GfxWord value, int left, int first, int last) {
    GfxWord mask = (0xFFFFFFFFu >> first) & (0xFFFFFFFFu << (31 - last));

    return (into & ~mask) | (((value << left) | (value >> ((32 - left) & 31))) & mask);
}

#endif
