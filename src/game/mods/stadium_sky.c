#include "C3/geoPalette.h"
#include "Dolphin/gx.h"
#include "Dolphin/mtx.h"
#include "game/mods/stadium_looks.h"
#include "game/stadium/stadium_framework.h"
#include "game/stadium/stadium_draw.h"
#include "main/system/sub.h"
#include "stl/math.h"

// The sky of a stadium look: a dome that fades from the horizon to the top, stars, a sun or a moon, and the clouds of
// the stadium's own sky in other colors. It is drawn first, and everything else over it.

#define SKY_RADIUS 300.0f
#define DEGREES (3.1415927f / 180.0f)
#define SKY_SIDES 24
#define SKY_RINGS 9
#define CLOUD_SIDES 48
#define CLOUD_RINGS 3
#define DISC_SIDES 20
#define GLOW_SIDES 12
#define GLOW_RINGS 4
#define STAR_COUNT 170
#define STAR_LOWEST 4.0f
#define SKY_STEEPNESS 2.2f
#define SUN_SIZE 0.65f

// The start of stadium_draw.c's own draw task
typedef struct SkyTask {
    u32 tag;
    void (*draw)(void*);
    Mtx transform; // turns the clouds
    Mtx view;
} SkyTask;

// Degrees above the horizon
static const f32 skyRings[SKY_RINGS] = { -60.0f, -9.0f, -2.0f, 3.0f, 8.0f, 14.0f, 21.0f, 30.0f, 90.0f };

// How strong a glow is at a part of its radius
static const f32 glowRings[GLOW_RINGS][2] = { { 0.0f, 1.0f }, { 0.08f, 0.55f }, { 0.45f, 0.13f }, { 1.0f, 0.0f } };

static u32 mixColors(u32 a, u32 b, f32 part) {
    u32 result = 0;
    int shift;

    for (shift = 0; shift < 32; shift += 8) {
        int from = a >> shift & 0xFF;
        int to = b >> shift & 0xFF;

        result |= (u32)(int)(from + (to - from) * part + 0.5f) << shift;
    }
    return result;
}

static u32 fadeColor(u32 color, f32 part) {
    return (color & 0xFFFFFF00) | (u32)((color & 0xFF) * part);
}

static void beginDrawing(MtxPtr view, BOOL hasTexture) {
    GXLoadPosMtxImm(view, 0);
    GXSetCurrentMtx(0);
    GXSetCullMode(GX_CULL_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumIndStages(0);
    GXSetNumTevStages(1);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    if (hasTexture) {
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXSetNumTexGens(1);
        GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    } else {
        GXSetNumTexGens(0);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    }
}

static void getSkyPoint(f32 turn, f32 height, Vec* point) {
    f32 flat = SKY_RADIUS * cos(height);

    point->x = flat * sin(turn);
    point->y = -SKY_RADIUS * sin(height); // down is y in the game
    point->z = flat * cos(turn);
}

static void drawDome(const StadiumLook* look) {
    Vec point;
    int ring;
    int side;
    int edge;

    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    for (ring = 0; ring < SKY_RINGS - 1; ring++) {
        u32 colors[2];

        for (edge = 0; edge < 2; edge++) {
            f32 up = SKY_STEEPNESS * sin(DEGREES * skyRings[ring + edge]);

            colors[edge] = up < -0.3f ? look->skyBelow
                                      : mixColors(look->skyEdge, look->skyTop,
                                                  up <= 0.0f   ? 0.0f
                                                  : up >= 1.0f ? 1.0f
                                                               : pow(up, 0.6));
        }
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 2 * (SKY_SIDES + 1));
        for (side = 0; side <= SKY_SIDES; side++) {
            for (edge = 0; edge < 2; edge++) {
                getSkyPoint(side * (360.0f / SKY_SIDES) * DEGREES, DEGREES * skyRings[ring + edge], &point);
                GXPosition3f32(point.x, point.y, point.z);
                GXColor1u32(colors[edge]);
            }
        }
        GXEnd();
    }
}

static u32 nextRandom(u32* seed) {
    *seed = *seed * 1664525 + 1013904223;
    return *seed >> 16;
}

static f32 nextPart(u32* seed) {
    return (nextRandom(seed) & 0xFFF) / 4096.0f;
}

// The same stars every time
static void drawStars(const StadiumLook* look) {
    u32 seed = 1985;
    int i;

    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4 * STAR_COUNT);
    for (i = 0; i < STAR_COUNT; i++) {
        f32 turn = nextPart(&seed) * 360.0f * DEGREES;
        f32 height = nextPart(&seed);
        f32 brightness = nextPart(&seed);
        f32 size = 0.45f + 0.55f * brightness * brightness;
        u32 color = 0xF0F4FF00 | (u32)(255.0f * look->stars * (0.3f + 0.7f * brightness));
        f32 step = size / SKY_RADIUS;
        f32 across;
        Vec point;

        height = DEGREES * STAR_LOWEST + (90.0f - STAR_LOWEST) * DEGREES * height * (0.35f + 0.65f * height);
        across = step / cos(height > 1.45f ? 1.45f : height);
        getSkyPoint(turn, height + step, &point); // a diamond
        GXPosition3f32(point.x, point.y, point.z);
        GXColor1u32(color);
        getSkyPoint(turn + across, height, &point);
        GXPosition3f32(point.x, point.y, point.z);
        GXColor1u32(color);
        getSkyPoint(turn, height - step, &point);
        GXPosition3f32(point.x, point.y, point.z);
        GXColor1u32(color);
        getSkyPoint(turn - across, height, &point);
        GXPosition3f32(point.x, point.y, point.z);
        GXColor1u32(color);
    }
    GXEnd();
}

// A round that faces the camera, around a point that is already seen from there.
static void drawRing(const Vec* center, f32 inside, u32 insideColor, f32 outside, u32 outsideColor, int sides) {
    int side;

    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 2 * (sides + 1));
    for (side = 0; side <= sides; side++) {
        f32 angle = side * (360.0f * DEGREES) / sides;
        f32 x = cos(angle);
        f32 y = sin(angle);

        GXPosition3f32(center->x + inside * x, center->y + inside * y, center->z);
        GXColor1u32(insideColor);
        GXPosition3f32(center->x + outside * x, center->y + outside * y, center->z);
        GXColor1u32(outsideColor);
    }
    GXEnd();
}

static void drawGlow(const Vec* center, f32 radius, u32 color, int sides) {
    int ring;

    for (ring = 0; ring < GLOW_RINGS - 1; ring++) {
        drawRing(center, radius * glowRings[ring][0], fadeColor(color, glowRings[ring][1]),
                 radius * glowRings[ring + 1][0], fadeColor(color, glowRings[ring + 1][1]), sides);
    }
}

static void getSeenPoint(MtxPtr view, const f32* position, Vec* point) {
    point->x = position[0];
    point->y = -position[1];
    point->z = position[2];
    PSMTXMultVec(view, point, point);
}

static void drawSunOrMoon(const StadiumLook* look, MtxPtr view) {
    Mtx seen;
    Vec center;

    getSeenPoint(view, look->sun, &center);
    PSMTXIdentity(seen);
    beginDrawing(seen, FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    drawGlow(&center, look->haloRadius, look->haloColor, DISC_SIDES);
    if (look->sunRadius != 0.0f) {
        f32 radius = SUN_SIZE * look->sunRadius;

        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
        drawRing(&center, 0.0f, look->sunColor, 0.88f * radius, look->sunColor, DISC_SIDES);
        drawRing(&center, 0.88f * radius, look->sunColor, radius, look->sunColor & 0xFFFFFF00, DISC_SIDES);
    }
}

static void drawClouds(const StadiumLook* look, MtxPtr view) {
    const StadiumClouds* clouds = stadiumLooks_getClouds();
    TextureBody* picture = (TextureBody*)g_StadiumDetails.textures + clouds->texture;
    GXTexObj texture;
    Vec point;
    int ring;
    int side;
    int edge;

    beginDrawing(view, TRUE);
    GXInitTexObj(&texture, picture->pixels, picture->width, picture->height, GX_TF_CMPR, GX_REPEAT, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&texture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXLoadTexObj(&texture, GX_TEXMAP0);
    // stadium_looks.c put how much cloud there is in the picture's red.
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_RED);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP1);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    for (ring = 0; ring < CLOUD_RINGS; ring++) {
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 2 * (CLOUD_SIDES + 1));
        for (side = 0; side <= CLOUD_SIDES; side++) {
            for (edge = 0; edge < 2; edge++) {
                f32 up = (f32)(ring + edge) / CLOUD_RINGS;
                u32 color =
                    (look->cloud & 0xFFFFFF00) | (ring + edge == CLOUD_RINGS ? 0 : (u32)(255.0f * look->cloudAmount));

                getSkyPoint(side * (360.0f / CLOUD_SIDES) * DEGREES,
                            DEGREES * (clouds->lowest + (clouds->highest - clouds->lowest) * up), &point);
                GXPosition3f32(point.x, point.y, point.z);
                GXColor1u32(color);
                GXTexCoord2f32((f32)(side * clouds->repeats) / CLOUD_SIDES, 0.99f - 0.98f * clouds->top * up);
            }
        }
        GXEnd();
    }
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_ALPHA);
}

static void endDrawing(void) {
    GXSetCullMode(GX_CULL_BACK);
    GXSetZMode(TRUE, GX_LEQUAL, TRUE);
}

void stadiumSky_draw(void* task) {
    SkyTask* sky = task;
    const StadiumLook* look = stadiumLooks_get();
    Mtx turned;

    if (look == NULL) {
        return;
    }
    GXSetZMode(FALSE, GX_ALWAYS, FALSE);
    beginDrawing(sky->view, FALSE);
    drawDome(look);
    if (look->stars > 0.0f) {
        drawStars(look);
    }
    if (look->haloRadius != 0.0f) {
        drawSunOrMoon(look, sky->view);
    }
    PSMTXConcat(sky->view, sky->transform, turned);
    drawClouds(look, turned);
    endDrawing();
}

void stadiumSky_drawGlows(void* task) {
    const StadiumLook* look = stadiumLooks_get();
    MtxPtr view = ((SkyTask*)task)->view;
    Mtx seen;
    int i;

    if (look == NULL) {
        return;
    }
    PSMTXIdentity(seen);
    beginDrawing(seen, FALSE);
    GXSetZMode(TRUE, GX_LEQUAL, FALSE);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
    for (i = 0; i < look->glowCount; i++) {
        const LookGlow* glow = &look->glows[i];
        Vec center;

        getSeenPoint(view, glow->position, &center);
        drawGlow(&center, glow->radius, glow->rgba, GLOW_SIDES);
    }
    endDrawing();
}
