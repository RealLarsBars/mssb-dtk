// The 3DS's side of the graphics: memory for its chip, the program for corners, and sending what the game's side wrote.
#include <citro3d.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

extern const u8 programData[];
extern const u32 programSize;
static C3D_RenderTarget* target;
static shaderProgram_s program;
static C3D_BufInfo buffer;
static struct { void* at; u32 size; } places[6]; // as the arenas in gfx/draw.h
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
    DVLB_s* parsed = DVLB_ParseFile((u32*)programData, programSize);
    shaderProgramInit(&program);
    shaderProgramSetVsh(&program, &parsed->DVLE[0]);

    for (i = 0; i < 3; i++) places[i].at = linearMemAlign(places[i].size = sizes[i], 0x80);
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
    memset(places[0].at, 0, 64);
    BufInfo_Init(&buffer);
    BufInfo_Add(&buffer, places[1].at, 16, 1, 0x0);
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

void picture_draw(PictureTimes* times) {
    u32 *words, size, at, i;

    C3D_FrameBegin(0); // waits until the chip is done with the picture before
    times->waited = svcGetSystemTick();
    times->chip = C3D_GetDrawingTime();
    for (i = 0; GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3 + 2, 0) != 0; i++) { // new pictures, into the chip's own memory
        C3D_SyncTextureCopy((u32*)GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3, 0), 0, (u32*)GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3 + 1, 0), 0,
                            GAME(GAME_GET_COUNT, COUNT_MOVES + i * 3 + 2, 0), 8);
    }
    C3D_RenderTargetClear(target, C3D_CLEAR_ALL, CLEAR_COLOR, 0xFFFFFF);
    C3D_FrameDrawOn(target);
    drawNothing();
    GPUCMD_GetBuffer(&words, &size, &at);
    at = (at + 1) & ~1;
    GAME(GAME_START_PICTURE, words + at, size - at - 0x100);
    GAME(GAME_DRAW, 0, 0);
    at += GAME(GAME_END_PICTURE, 0, 0);
    GPUCMD_SetBufferOffset(at);
    times->made = svcGetSystemTick();
    C3D_FrameEnd(0);
    times->sent = svcGetSystemTick();
}
