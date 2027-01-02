// The console's functions whose results the game uses. stubs.S has the others.
#include <stdarg.h>
#include "Dolphin/gx.h"
#include "Dolphin/os.h"
#include "Dolphin/pad.h"
#include "Dolphin/ar.h"
#include "main/file/aram_stack.h"
#include "host.h"

u8 fifoSink[32];
BOOL skipSkin;

#ifndef GRAPHICS
// ---- Graphics
GXRenderModeObj GXNtsc480IntDf = { 0, 640, 480, 480, 40, 0, 640, 480, 1, GX_FALSE, GX_FALSE, {}, { 8, 8, 10, 12, 10, 8, 8 } };
GXRenderModeObj GXNtsc480Int, GXMpal480IntDf, GXPal528IntDf;

typedef struct TexObj {
    u32 _00[4];
    void* image;
    u32 format;
    u16 width, height;
    u32 _1C;
} TexObj;

void GXInitTexObj(GXTexObj* obj, void* image, u16 width, u16 height, GXTexFmt format, GXTexWrapMode s, GXTexWrapMode t, GXBool mips) {
    TexObj* tex = (TexObj*)obj;

    tex->image = image;
    tex->width = width;
    tex->height = height;
    tex->format = format;
}
void GXInitTexObjCI(GXTexObj* obj, void* image, u16 width, u16 height, GXCITexFmt format, GXTexWrapMode s, GXTexWrapMode t, GXBool mips, u32 tlut) {
    GXInitTexObj(obj, image, width, height, (GXTexFmt)format, s, t, mips);
}
u32 GXGetTexObjWidth(GXTexObj* obj) { return ((TexObj*)obj)->width; }
u32 GXGetTexObjHeight(GXTexObj* obj) { return ((TexObj*)obj)->height; }

u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, GXBool mips, u8 maxLod) {
    static const u8 blockWidth[16] = { 8, 8, 8, 4, 4, 4, 4, 4, 8, 8, 4, 4, 4, 4, 8, 4 };
    static const u8 blockHeight[16] = { 8, 4, 4, 4, 4, 4, 4, 4, 8, 4, 4, 4, 4, 4, 8, 4 };
    u32 bytes = (format & 15) == GX_TF_RGBA8 ? 64 : 32;
    u32 bw = blockWidth[format & 15], bh = blockHeight[format & 15];
    u32 size = 0;

    do {
        size += ((width + bw - 1) / bw) * ((height + bh - 1) / bh) * bytes;
        width = width > 1 ? width / 2 : 1;
        height = height > 1 ? height / 2 : 1;
    } while (mips && maxLod-- > 1);
    return size;
}

static f32 projection[7];
static f32 viewport[6];
static u32 scissor[4];

void GXSetProjection(const Mtx44 m, GXProjectionType type) {
    int column = type == GX_ORTHOGRAPHIC ? 3 : 2;

    projection[0] = type;
    projection[1] = m[0][0];
    projection[2] = m[0][column];
    projection[3] = m[1][1];
    projection[4] = m[1][column];
    projection[5] = m[2][2];
    projection[6] = m[2][3];
}
void GXSetProjectionv(const f32* p) { memcpy(projection, p, sizeof(projection)); }
void GXGetProjectionv(f32* p) { memcpy(p, projection, sizeof(projection)); }
void GXSetViewport(f32 left, f32 top, f32 width, f32 height, f32 nearZ, f32 farZ) {
    viewport[0] = left;
    viewport[1] = top;
    viewport[2] = width;
    viewport[3] = height;
    viewport[4] = nearZ;
    viewport[5] = farZ;
}
void GXSetViewportJitter(f32 left, f32 top, f32 width, f32 height, f32 nearZ, f32 farZ, u32 field) {
    GXSetViewport(left, top, width, height, nearZ, farZ);
}
void GXGetViewportv(f32* v) { memcpy(v, viewport, sizeof(viewport)); }
void GXSetScissor(u32 left, u32 top, u32 width, u32 height) { scissor[0] = left; scissor[1] = top; scissor[2] = width; scissor[3] = height; }
void GXGetScissor(u32* left, u32* top, u32* width, u32* height) { *left = scissor[0]; *top = scissor[1]; *width = scissor[2]; *height = scissor[3]; }

void GXProject(f32 x, f32 y, f32 z, const Mtx m, const f32* pm, const f32* vp, f32* sx, f32* sy, f32* sz) {
    f32 ex = m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3];
    f32 ey = m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3];
    f32 ez = m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3];
    f32 cx, cy, cz = pm[6] + pm[5] * ez, w;

    if (pm[0] == 0.0f) {
        cx = ex * pm[1] + ez * pm[2];
        cy = ey * pm[3] + ez * pm[4];
        w = 1.0f / -ez;
    } else {
        cx = ex * pm[1] + pm[2];
        cy = ey * pm[3] + pm[4];
        w = 1.0f;
    }
    *sx = vp[2] / 2 + vp[0] + w * (cx * vp[2] / 2);
    *sy = vp[3] / 2 + vp[1] + w * (-cy * vp[3] / 2);
    *sz = vp[5] + w * (cz * (vp[5] - vp[4]));
}
#endif

// ---- Memory. The lower half of the audio memory only holds sounds.
#define ARAM_LOWEST 0x00804000
static u8 heap[GAME_HEAP_BYTES] __attribute__((aligned(32), section(".bss.heap")));
static u8 aram[0x01000000 - ARAM_LOWEST] __attribute__((aligned(32), section(".bss.aram")));

void* OSGetArenaLo(void) { return heap; }
void* OSGetArenaHi(void) { return heap + sizeof(heap); }
void OSSetArenaLo(void* lo) {}

void* speedTest_getAram(u32 address) {
    if (address < ARAM_LOWEST || address >= 0x01000000) {
        OSPanic("aram", 0, "address %x", address);
    }
    return aram + address - ARAM_LOWEST;
}

void ARQPostRequest(ARQRequest* request, u32 owner, u32 type, u32 priority, u32 from, u32 to, u32 size, ARQCallback callback) {
    if (type == ARQ_TYPE_MRAM_TO_ARAM) {
        memcpy(speedTest_getAram(to), (void*)from, size);
    } else {
        memcpy((void*)to, speedTest_getAram(from), size);
        DCStoreRange((void*)to, size);
    }
    if (callback != NULL) {
        callback((u32)request);
    }
}

// ---- Time: the same in every run
static s64 ticks = 0x100000000LL;
void speedTest_nextFrame(void) { ticks += 675000; } // the console's clock, a sixtieth of a second
OSTime OSGetTime(void) { return ticks += 40; }
OSTick OSGetTick(void) { return OSGetTime(); }
void OSTicksToCalendarTime(OSTime time, OSCalendarTime* calendar) { memset(calendar, 0, sizeof(*calendar)); }

static OSThread mainThread;
OSThread* OSGetCurrentThread(void) { return &mainThread; }
OSThread* GXGetCurrentGXThread(void) { return &mainThread; }

u32 PADRead(PADStatus* status) { // four controllers that nobody touches
    memset(status, 0, sizeof(*status) * 4);
    return 0;
}

// ---- Messages
static void format(char* out, char* end, const char* text, va_list args) {
    while (*text && out < end - 12) {
        char digits[12];
        int count = 0, base = 10, width = 0, minus = 0;
        u32 value;

        if (*text != '%') {
            *out++ = *text++;
            continue;
        }
        text++;
        while (*text == '-' || *text == '.' || *text == 'l' || (*text >= '0' && *text <= '9')) text++;
        switch (*text++) {
        case 's': {
            const char* s = va_arg(args, const char*);
            while (s && *s && out < end - 12) *out++ = *s++;
            continue;
        }
        case 'c':
            *out++ = va_arg(args, int);
            continue;
        case 'f':
            value = (int)va_arg(args, double);
            break;
        case 'x': case 'X': case 'p':
            base = 16;
            value = va_arg(args, u32);
            break;
        default:
            value = va_arg(args, u32);
            break;
        }
        if (base == 10 && (s32)value < 0) {
            *out++ = '-';
            value = -value;
        }
        do digits[count++] = "0123456789abcdef"[value % base]; while (value /= base);
        while (count) *out++ = digits[--count];
    }
    *out = 0;
}
void OSReport(const char* text, ...) {
    char line[256];
    va_list args;

    va_start(args, text);
    format(line, line + sizeof(line), text, args);
    va_end(args);
    host_print(line);
}
void OSPanic(const char* file, int lineNumber, const char* text, ...) {
    char line[256];
    va_list args;

    va_start(args, text);
    format(line, line + sizeof(line), text, args);
    va_end(args);
    host_print(line);
    host_stop(file);
}

// ---- Sound: every sound has ended as soon as it starts
u32 sndFXStartEx(void) { return -1; }
u32 sndFXCheck(void) { return -1; }
u32 sndSeqPlayEx(void) { return -1; }
BOOL sndPushGroup(void) { return TRUE; }
BOOL sndPopGroup(void) { return TRUE; }
s32 sndInit(void) { return 0; }
// An empty group, in place of a sound file. Its parts are offsets that the game turns into addresses.
void* speedTest_makeSoundFile(void) {
    u32* file = _OSAllocFromHeap(32, 64);
    int i;

    for (i = 0; i < 16; i++) file[i] = 32;
    return file;
}
