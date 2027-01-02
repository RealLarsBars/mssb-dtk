// The graphics chip's registers as plain memory, and the state they start in (GXInit).
#include "Dolphin/gx.h"
#include "Dolphin/gd.h"
#include "draw.h"

u8* fifo;
u8* fifoVertices;
u32 bpReg[256], cpReg[256], xfReg[0x1060] __attribute__((aligned(32)));
u32 tevColor[4][2], tevConstant[4][2];
u32 gfx_changes = ~0;
u32 tlutAddress[1024]; // by where they are in the chip's own memory, in steps of 512 bytes
static u32 bpMask = 0xFFFFFF;

static GXData gxData;
GXData* const __GXData = &gxData;
void* __cpReg;

#define GX_BEGIN_BYTES 0x8000
static u8 vertexSpace[GX_BEGIN_BYTES] __attribute__((aligned(32)));

// A new value is only news if it is another one. The shapes before it still need the old one.
#define NEWS(kinds) (gfx_endShapes(), gfx_changes |= (kinds))

void gfx_bp(u32 value) {
    u32 at = value >> 24;

    if (fifoVertices != NULL) gfx_flushVertices();
    if (bpReg[at] == value && bpMask == 0xFFFFFF && at != 0x52 && at != 0x65 && at < 0xE0) { // what most are
        recording.written[at >> 5] |= 1u << (at & 31);
        return;
    }
    if (bpMask != 0xFFFFFF) {
        value = (bpReg[at] & ~bpMask) | (value & (bpMask | 0xFF000000));
        bpMask = 0xFFFFFF;
    }
    recording.written[at >> 5] |= 1u << (at & 31);
    if (at == 0xFE) {
        bpMask = value & 0xFFFFFF;
    } else if (at >= 0xE0 && at < 0xE8) {
        u32* to = (value & 0x800000 ? tevConstant : tevColor)[(at - 0xE0) / 2] + (at & 1);

        recording.constantsSet |= 1 << ((at - 0xE0) / 2 + (value & 0x800000 ? 0 : 4));
        if (*to != value) {
            NEWS(GFX_TEV_COLORS);
            *to = value;
        }
    } else if (at == 0x52) { // what is drawn goes to a texture or the screen
        gfx_endShapes();
        gfx_copy(value);
    } else if (at == 0x65) {
        u32 from = (bpReg[0x64] & 0x1FFFFF) << 5;

        if (tlutAddress[value & 0x3FF] != from) {
            NEWS(GFX_TEXTURES);
            tlutAddress[value & 0x3FF] = from;
        }
    } else if (bpReg[at] != value) {
        if (at >= 0x80 && at < 0xC0) {
            NEWS(GFX_TEXTURES);
        } else if (at >= 0xC0 && at != 0xF3) {
            NEWS(GFX_TEV);
        } else if (at >= 0x28 && at < 0x30) {
            NEWS(GFX_TEV);
        } else if (at == 0) {
            NEWS(GFX_TEV | GFX_BLEND);
        } else if ((at >= 0x40 && at < 0x44) || at == 0xF3) {
            NEWS(GFX_BLEND);
        } else if (at == 0x20 || at == 0x21 || at == 0x59) {
            NEWS(GFX_VIEW);
        }
        bpReg[at] = value;
    }
}

void gfx_cp(u32 at, u32 value) {
    gfx_flushVertices();
    cpReg[at & 0xFF] = value;
}

static u32 kindOf(u32 at) {
    if (at < 0x600) return at < 0x78 ? GFX_POSITION_MATRIX : at >= 0x400 && at < 0x500 ? GFX_NORMAL_MATRIX : GFX_TEXTURE_MATRIX;
    if (at < 0x1000 || (at >= 0x1009 && at < 0x1012)) return GFX_LIGHTS;
    if (at >= 0x101A && at < 0x1027) return GFX_VIEW;
    if (at == 0x1018 || at == 0x1019) return GFX_POSITION_MATRIX | GFX_NORMAL_MATRIX | GFX_TEXTURE_MATRIX;
    return at >= 0x1012 ? GFX_TEXTURE_MATRIX : 0;
}
// What follows is written to the matrices, lights or settings that the header names
void gfx_xf(u32 header) {
    u32 at = header & 0xFFFF;

    gfx_flushVertices();
    NEWS(kindOf(at));
    fifo = (u8*)&xfReg[at];
}
void gfx_xfRegister(u32 at, u32 value) { // one value
    gfx_flushVertices();
    if (xfReg[at] != value) {
        NEWS(kindOf(at));
        xfReg[at] = value;
    }
}

void GXBegin(GXPrimitive type, GXVtxFmt format, u16 count) {
    gfx_flushVertices();
    if (gx->dirtyState) {
        __GXSetDirtyState();
    }
    fifo = fifoVertices = vertexSpace;
    fifoPut_u8(type | format);
    fifoPut_u16(count);
}

void GXCallDisplayList(void* list, u32 size) {
    gfx_flushVertices();
    if (gx->dirtyState) {
        __GXSetDirtyState();
    }
    gfx_drawList(list, size);
}

void gfx_flushVertices(void) {
    u8* from = fifoVertices;

    if (from != NULL) {
        fifoVertices = NULL;
        gfx_drawVertices(from, fifo - from);
    }
}

// Nothing here draws fog or bends textures
void GXSetFog(GXFogType type, f32 start, f32 end, f32 nearZ, f32 farZ, GXColor color) {}
void GXSetTevDirect(GXTevStageID stage) {}

// Which of the chip's memory a texture goes to doesn't matter here
static GXTexRegion anyRegion;
static GXTexRegion* getRegion(const GXTexObj* obj, GXTexMapID id) { return &anyRegion; }
static GXTlutRegion* getTlutRegion(u32 tlut) { return tlut < GX_MAX_TLUT_ALL ? &gx->TlutRegions[tlut] : NULL; }

GXFifoObj* GXInit(void* base, u32 size) { // as the SDK's, without the parts for the console's own hardware
    static u16 white[16] __attribute__((aligned(32))) = { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
                                                          0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF };
    static const f32 projection[7] = { 1.0f, 0.0f, 1.0f, 0.0f, -1.0f, -2.0f, 0.0f };
    GXColor gray = { 64, 64, 64, 255 }, none = { 0, 0, 0, 0 }, full = { 255, 255, 255, 255 };
    GXTexObj tex;
    Mtx unit;
    int i;

    gx->tcsManEnab = 0xFF; // the 3DS doesn't ask for the sizes of textures in the registers for coordinates
    for (i = 0; i < GX_MAXTEVSTAGE; i++) {
        gx->tevc[i] = (0xC0 + i * 2) << 24;
        gx->teva[i] = (0xC1 + i * 2) << 24;
        gx->tref[i / 2] = (0x28 + i / 2) << 24;
        gx->tevKsel[i / 2] = (0xF6 + i / 2) << 24;
        gx->texmapId[i] = GX_TEXMAP_NULL;
    }
    gx->iref = 0x27000000;
    for (i = 0; i < GX_MAX_TEXCOORD; i++) {
        gx->suTs0[i] = (0x30 + i * 2) << 24;
        gx->suTs1[i] = (0x31 + i * 2) << 24;
    }
    gx->suScis0 = 0x20000000, gx->suScis1 = 0x21000000;
    gx->cmode0 = 0x41000000, gx->cmode1 = 0x42000000, gx->zmode = 0x40000000, gx->peCtrl = 0x43000000;
    gx->bpMask = 0x0F000000, gx->lpSize = 0x22000000;
    gx->zScale = 16777216.0f;

    for (i = 0; i < 8; i++) {
        GXSetTexCoordGen2(i, GX_TG_MTX2X4, GX_TG_TEX0 + i, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    }
    GXSetNumTexGens(1);
    GXClearVtxDesc();
    for (i = 0; i < GX_MAX_VTXFMT; i++) {
        int attribute;

        GXSetVtxAttrFmt(i, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(i, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(i, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GXSetVtxAttrFmt(i, GX_VA_CLR1, GX_CLR_RGBA, GX_RGBA8, 0);
        for (attribute = GX_VA_TEX0; attribute <= GX_VA_TEX7; attribute++) {
            GXSetVtxAttrFmt(i, attribute, GX_TEX_ST, GX_F32, 0);
        }
    }
    memset(unit, 0, sizeof(unit));
    unit[0][0] = unit[1][1] = unit[2][2] = 1.0f;
    GXLoadPosMtxImm(unit, GX_PNMTX0);
    GXLoadNrmMtxImm(unit, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXLoadTexMtxImm(unit, GX_IDENTITY, GX_MTX3x4);
    GXLoadTexMtxImm(unit, GX_PTIDENTITY, GX_MTX3x4);
    GXSetViewport(0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f);
    GXSetProjectionv(projection);
    GXSetCullMode(GX_CULL_BACK);
    GXSetScissor(0, 0, 640, 480);
    GXSetScissorBoxOffset(0, 0);
    GXSetNumChans(0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetChanAmbColor(GX_COLOR0A0, none);
    GXSetChanMatColor(GX_COLOR0A0, full);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetChanAmbColor(GX_COLOR1A1, none);
    GXSetChanMatColor(GX_COLOR1A1, full);
    gx->texRegionCallback = getRegion;
    gx->tlutRegionCallback = getTlutRegion;
    for (i = 0; i < GX_MAX_TLUT_ALL; i++) {
        GXInitTlutRegion(&gx->TlutRegions[i], i < GX_MAX_TLUT ? 0xC0000 + 0x2000 * i : 0xE0000 + 0x8000 * (i - GX_MAX_TLUT), i < GX_MAX_TLUT ? GX_TLUT_256 : GX_TLUT_1K);
    }
    GXInitTexObj(&tex, white, 4, 4, GX_TF_IA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    for (i = 0; i < 8; i++) {
        GXLoadTexObj(&tex, i);
        GXSetTevOrder(i, i, i, GX_COLOR0A0);
        GXSetTevOrder(i + 8, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    }
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    for (i = 0; i < GX_MAXTEVSTAGE; i++) {
        GXSetTevKColorSel(i, GX_TEV_KCSEL_1_4);
        GXSetTevKAlphaSel(i, GX_TEV_KASEL_1);
        GXSetTevSwapMode(i, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevDirect(i);
    }
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetNumIndStages(0);
    GXSetFog(GX_FOG_NONE, 0.0f, 1.0f, 0.1f, 1.0f, none);
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetColorUpdate(GX_TRUE);
    GXSetAlphaUpdate(GX_TRUE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetZCompLoc(GX_TRUE);
    GXSetCopyClear(gray, 0xFFFFFF);
    GXSetDispCopySrc(0, 0, 640, 480);
    GXSetDispCopyDst(640, 480);
    return NULL;
}
