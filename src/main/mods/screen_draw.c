#include "main/mods/screen_draw.h"
#include "main/system/sub.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_draw.h"
#include "main/ui/ui_records.h"

#define SCREEN_CENTER_X 320.0f
#define SCREEN_CENTER_Y 224.0f
#define PLANE_DISTANCE 2.0f
#define UNIT (PLANE_DISTANCE / 1280.0f) // a pixel at that distance

extern Mtx44 uiProjection;

static u8 currentAlpha;
static u8 currentBlend; // SPRITE_BLEND_x

void screenDraw_begin(int layer) {
    selectSpriteRenderState(layer);
    setCurrentSpriteProjection(uiProjection, GX_PERSPECTIVE);
    setSpriteZPreset(SPRITE_Z_PRESET_NO_TEST);
    screenDraw_setLight(FALSE);
    uiDrawingWorldSpace = 0;
    uiPlaneDistance = PLANE_DISTANCE;
    currentAlpha = 255;
}

void screenDraw_setAlpha(u8 alpha) {
    currentAlpha = alpha;
}

// The screen has no alpha, so the hardware takes that of the background as 1. The game's own effects do the same.
void screenDraw_setLight(BOOL isLight) {
    currentBlend = isLight ? SPRITE_BLEND_DST_ALPHA : SPRITE_BLEND_ALPHA;
    setTextRenderingMode(currentBlend);
}

static u32 fade(u32 rgba) {
    return COLOR_ALPHA(rgba, (rgba & 0xFF) * currentAlpha / 255);
}

// The corners go down the left side and up the right side, as the game's do.
void screenDraw_setCorners(SpriteVertex* corners, f32 x, f32 y, f32 width, f32 height, u32 top, u32 bottom) {
    int i;

    for (i = 0; i < 4; i++) {
        BOOL isRight = i >= 2;
        BOOL isBottom = i == 1 || i == 2;

        corners[i].pos.x = (x + (isRight ? width : 0.0f) - SCREEN_CENTER_X) * UNIT;
        corners[i].pos.y = (y + (isBottom ? height : 0.0f) - SCREEN_CENTER_Y) * UNIT;
        corners[i].pos.z = -PLANE_DISTANCE;
        corners[i].color = fade(isBottom ? bottom : top);
        corners[i].s = 0;
        corners[i].t = 0;
    }
}

void screenDraw_setPart(SpriteVertex* corners, int left, int top, int right, int bottom) {
    corners[0].s = corners[1].s = left;
    corners[2].s = corners[3].s = right;
    corners[0].t = corners[3].t = top;
    corners[1].t = corners[2].t = bottom;
}

static TextureBody* getPicture(int tag, int texture) {
    TextureBody* pictures = (TextureBody*)textureContainerSlots[getUIContainerSlot(tag)].textures->records;

    return &pictures[pictures[texture].redirectIndex];
}

static void drawPictureCorners(SpriteVertex* corners, TextureBody* picture) {
    setTextRenderingMode(currentBlend);
    renderSprite(corners, picture, PICTURE_PIXELS, PICTURE_PIXELS);
}

void screenDraw_rect(f32 x, f32 y, f32 width, f32 height, u32 rgba) {
    SpriteVertex corners[4];

    screenDraw_setCorners(corners, x, y, width, height, rgba, rgba);
    setTextRenderingMode(currentBlend);
    drawSpriteQuad(corners);
}

void screenDraw_quad(const Vec2f* points, u32 rgba) {
    SpriteVertex corners[4];
    int i;

    screenDraw_setCorners(corners, 0.0f, 0.0f, 0.0f, 0.0f, rgba, rgba);
    for (i = 0; i < 4; i++) {
        corners[i].pos.x = (points[i].x - SCREEN_CENTER_X) * UNIT;
        corners[i].pos.y = (points[i].y - SCREEN_CENTER_Y) * UNIT;
    }
    setTextRenderingMode(currentBlend);
    drawSpriteQuad(corners);
}

void screenDraw_shapePart(const Vec* points, const u32* colors, const SpriteTexObj* texture, const PicturePart* part) {
    SpriteVertex corners[4];
    int i;

    for (i = 0; i < 4; i++) {
        corners[i].pos.x = (points[i].x - SCREEN_CENTER_X) * UNIT;
        corners[i].pos.y = (points[i].y - SCREEN_CENTER_Y) * UNIT;
        corners[i].pos.z = points[i].z * UNIT - PLANE_DISTANCE;
        corners[i].color = fade(colors[i]);
    }
    screenDraw_setPart(corners, part->left, part->top, part->right, part->bottom);
    setTextRenderingMode(currentBlend);
    if (texture != NULL) {
        renderSprite(corners, (void*)texture, PICTURE_PIXELS, PICTURE_PIXELS);
    } else {
        drawSpriteQuad(corners);
    }
}

void screenDraw_shape(const Vec* points, const u32* colors, const SpriteTexObj* texture) {
    PicturePart part = { 0, 0, 0, 0 };

    if (texture != NULL) {
        part.right = texture->width;
        part.bottom = texture->height;
    }
    screenDraw_shapePart(points, colors, texture, &part);
}

void screenDraw_picturePart(int tag, int texture, const PicturePart* part, f32 x, f32 y, f32 width, f32 height,
                            u32 rgba) {
    SpriteVertex corners[4];

    screenDraw_setCorners(corners, x, y, width, height, rgba, rgba);
    screenDraw_setPart(corners, part->left, part->top, part->right, part->bottom);
    drawPictureCorners(corners, getPicture(tag, texture));
}

void screenDraw_picture(int tag, int texture, f32 x, f32 y, f32 width, f32 height, u32 rgba) {
    TextureBody* picture = getPicture(tag, texture);
    PicturePart part;

    part.left = part.top = 0;
    part.right = picture->width;
    part.bottom = picture->height;
    screenDraw_picturePart(tag, texture, &part, x, y, width, height, rgba);
}

void screenDraw_icon(int tag, int texture, f32 centerX, f32 centerY, f32 height, int quarterTurns, u32 rgba) {
    TextureBody* picture = getPicture(tag, texture);
    SpriteVertex upright[4];
    SpriteVertex corners[4];
    f32 width;
    int i;

    if (quarterTurns & 1) {
        width = height * picture->height / picture->width;
    } else {
        width = height * picture->width / picture->height;
    }
    screenDraw_setCorners(corners, centerX - 0.5f * width, centerY - 0.5f * height, width, height, rgba, rgba);
    screenDraw_setPart(upright, 0, 0, picture->width, picture->height);
    for (i = 0; i < 4; i++) {
        corners[i].s = upright[(i + quarterTurns) & 3].s;
        corners[i].t = upright[(i + quarterTurns) & 3].t;
    }
    drawPictureCorners(corners, picture);
}

void screenDraw_flippedIcon(int tag, int texture, f32 centerX, f32 centerY, f32 height, u32 rgba) {
    TextureBody* picture = getPicture(tag, texture);
    f32 width = height * picture->width / picture->height;
    SpriteVertex corners[4];

    screenDraw_setCorners(corners, centerX - 0.5f * width, centerY - 0.5f * height, width, height, rgba, rgba);
    screenDraw_setPart(corners, 0, picture->height, picture->width, 0);
    drawPictureCorners(corners, picture);
}

void screenDraw_element(int tag, int element, int frame, f32 x, f32 y, f32 scaleX, f32 scaleY,
                        u32 rgba) {
    TextureContainerSlot* slot = &textureContainerSlots[getUIContainerSlot(tag)];
    u32 frameCounter = UI_FRAME(frame);
    u32 keyPayload;
    Mtx mtx;

    PSMTXScale(mtx, UNIT * scaleX, UNIT * scaleY, UNIT);
    mtx[0][3] = (x - SCREEN_CENTER_X) * UNIT;
    mtx[1][3] = (y - SCREEN_CENTER_Y) * UNIT;
    mtx[2][3] = -PLANE_DISTANCE;
    drawUIElement(&frameCounter, (UILayout*)slot->layout, element, mtx, 0, fade(rgba), &keyPayload, slot->textures);
}
