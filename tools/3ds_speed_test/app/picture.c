// The 3DS's side of the graphics: memory for its chip, the program for corners, and sending what the game's side wrote.
#include <citro3d.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

extern const u8 programData[];
extern const u32 programSize;
static C3D_RenderTarget *target, *shadows; // the players' shadows, as seen from the sun
static shaderProgram_s program;
static C3D_BufInfo buffer;
static struct { void* at; u32 size; } places[6]; // as the arenas in gfx/draw.h
static void* dot;
static void* kept; // the words for the chip that stay
#define KEPT_BYTES 0x140000
static u32 *sentWords, sentCount, sentMoves[16][3], sentMoveCount;
#define PATIENCE_MS 4000
#define WORDS_BYTES 0x100000
#define CLEAR_COLOR 0x000000FF

static void* vramAs(vramAllocPos bank, u32* size) { // as much as there is, in steps of 64 KB
    void* p = NULL;

    for (*size = 0x300000; *size != 0 && !p; *size -= p ? 0 : 0x10000) p = vramMemAlignAt(*size, 0x80, bank);
    return p;
}

const char* picture_init(void) {
    static const u32 sizes[3] = { 0x600000, 0xC0000, 0xC0000 }; // shapes, and what is new in each picture
    u32 i;

    if (!C3D_Init(WORDS_BYTES)) return "the graphics chip didn't start";
    target = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (!target) return "no memory for the picture";
    C3D_RenderTargetSetOutput(target, GFX_TOP, GFX_LEFT, GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
    shadows = C3D_RenderTargetCreate(256, 256, GPU_RB_RGB565, -1);
    if (!shadows) return "no memory for the shadows";
    GAME(GAME_SET_MEMORY, 101, osConvertVirtToPhys(shadows->frameBuf.colorBuf));
    DVLB_s* parsed = DVLB_ParseFile((u32*)programData, programSize);
    shaderProgramInit(&program);
    shaderProgramSetVsh(&program, &parsed->DVLE[0]);

    dot = linearMemAlign(64, 0x80);
    if (!dot) return "no memory for shapes";
    memset(dot, 0, 64);
    for (i = 0; i < 3; i++) places[i].at = linearMemAlign(places[i].size = sizes[i], 0x80);
    kept = linearMemAlign(KEPT_BYTES, 0x80);
    if (!kept) return "no memory for what stays";
    GAME(GAME_SET_MEMORY, 105, kept);
    GAME(GAME_SET_MEMORY, 106, osConvertVirtToPhys(kept));
    GAME(GAME_SET_MEMORY, 107, KEPT_BYTES);
    places[3].at = vramAs(VRAM_ALLOC_A, &places[3].size);
    places[4].at = vramAs(VRAM_ALLOC_B, &places[4].size);
    places[5].size = linearSpaceFree() - 0x10000;
    places[5].at = linearMemAlign(places[5].size &= ~0xFFF, 0x80);
    for (i = 0; i < 6; i++) {
        if (!places[i].at) places[i].size = 0;
        if (!places[i].at && i < 3) return "no memory for shapes";
        GAME(GAME_SET_MEMORY, i * 3, places[i].at);
        GAME(GAME_SET_MEMORY, i * 3 + 1, places[i].at ? osConvertVirtToPhys(places[i].at) : 0);
        GAME(GAME_SET_MEMORY, i * 3 + 2, places[i].size);
    }
    GAME(GAME_SET_MEMORY, 100, osConvertVirtToPhys(places[0].at) & ~0xFFFFF); // it has to be a multiple of 16 before all shapes
    BufInfo_Init(&buffer);
    BufInfo_Add(&buffer, dot, 16, 1, 0x0);
    return NULL;
}
void picture_describe(char* text, u32 size) {
    snprintf(text, size, "Graphics memory: shapes %lu KB, pictures %lu + %lu KB of the fast kind and %lu KB", places[0].size / 1024, places[3].size / 1024, places[4].size / 1024, places[5].size / 1024);
}

// The SDK writes what it has to say about the picture only with a shape, so a dot without size comes first.
static void drawNothing(void) {
    C3D_AttrInfo* corners = C3D_GetAttrInfo();

    AttrInfo_Init(corners);
    AttrInfo_AddLoader(corners, 0, GPU_FLOAT, 4);
    C3D_SetBufInfo(&buffer);
    C3D_BindProgram(&program);
    C3D_DrawArrays(GPU_TRIANGLES, 0, 3);
}

// For a look at it later: how many words and moves, the chip's registers, the moves, the words of its last picture and those that stay
void picture_saveStop(const char* path) {
    FILE* file = fopen(path, "wb");
    u32 registers[0x300] = { 0 }, i, head[2] = { sentCount, sentMoveCount };

    if (!file) return;
    for (i = 0; i < 0x300; i += 0x20) GSPGPU_ReadHWRegs(0x401000 + i * 4, &registers[i], 0x80);
    fwrite(head, 4, 2, file);
    fwrite(registers, 4, 0x300, file);
    fwrite(sentMoves, 12, 16, file);
    if (sentWords) fwrite(sentWords, 4, sentCount, file);
    fwrite(kept, 1, KEPT_BYTES, file); // where the jumps lead
    fclose(file);
}

// The SDK ends the words here and adds its own. With jumps in them (gfx/draw.c), the chip is told the length of the first stretch,
// and that of the last one goes into the jump to it.
static bool hasWords;
void __real_GPUCMD_Split(u32** at, u32* size);
void __wrap_GPUCMD_Split(u32** at, u32* size) {
    u32 *words, count, *firstEnd;

    __real_GPUCMD_Split(&words, &count);
    if (hasWords && (firstEnd = (u32*)GAME(GAME_GET_COUNT, COUNT_JUMPS, 0)) != NULL) {
        *(u32*)GAME(GAME_GET_COUNT, COUNT_JUMPS + 1, 0) = (words + count - (u32*)GAME(GAME_GET_COUNT, COUNT_JUMPS + 2, 0)) / 2;
        count = firstEnd - words;
    }
    hasWords = false;
    if (at) *at = words;
    if (size) *size = count;
}

bool picture_draw(PictureTimes* times) {
    u32 *words, size, at, i;
    u64 since = osGetTime();

    while (!C3D_FrameBegin(C3D_FRAME_NONBLOCK)) { // until the chip is done with the picture before
        if (osGetTime() - since > PATIENCE_MS) return false;
        svcSleepThread(50000);
    }
    times->waited = svcGetSystemTick();
    times->chip = C3D_GetDrawingTime();
    for (i = 0; GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3 + 2, 0) != 0; i++) { // new pictures, into the chip's own memory
        if (i < 16) sentMoves[i][0] = GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3, 0), sentMoves[i][1] = GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3 + 1, 0), sentMoves[i][2] = GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3 + 2, 0);
        C3D_SyncTextureCopy((u32*)GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3, 0), 0, (u32*)GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3 + 1, 0), 0,
                            GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3 + 2, 0), 8);
    }
    sentMoveCount = i;
    C3D_RenderTargetClear(target, C3D_CLEAR_ALL, CLEAR_COLOR, 0xFFFFFF);
    C3D_RenderTargetClear(shadows, C3D_CLEAR_COLOR, 0, 0);
    for (i = 0; i < 2; i++) {
        C3D_FrameDrawOn(i == 0 ? shadows : target);
        drawNothing();
        GPUCMD_GetBuffer(&words, &size, &at);
        at = (at + 1) & ~1;
        if (i == 0) {
            GAME(GAME_START_PICTURE, words + at, size - at - 0x100);
        } else {
            GAME(GAME_SET_MEMORY, 104, osConvertVirtToPhys(words) - (u32)words);
            GAME(GAME_SET_MEMORY, 102, size - at - 0x100);
            GAME(GAME_SET_MEMORY, 103, words + at);
        }
        GAME(GAME_DRAW, i == 0, 0);
        at += GAME(GAME_END_PICTURE, 0, 0);
        GPUCMD_SetBufferOffset(at);
    }
    sentWords = words, sentCount = at, hasWords = true;
    times->made = svcGetSystemTick();
    C3D_FrameEnd(0);
    times->sent = svcGetSystemTick();
    return true;
}
