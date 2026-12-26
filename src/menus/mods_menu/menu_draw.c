#include "menus/mods_menu/menu_draw.h"
#include "Dolphin/mtx.h"
#include "Dolphin/os.h"
#include "main/graphics/sprt.h"
#include "main/system/sub.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_draw.h"
#include "main/ui/ui_records.h"
#include "string.h"

#include "mods/menu_font.inc" // made by tools/mods/build_menu_font.py

#define LAYER 7 // where the game draws its menu buttons; the fades between screens are in front of it
#define SCREEN_CENTER_X 320.0f
#define SCREEN_CENTER_Y 224.0f
#define PLANE_DISTANCE 2.0f
#define UNIT (PLANE_DISTANCE / 1280.0f) // a pixel at that distance

#define PICTURE_PIXELS 0x400 // makes the texture coordinates of renderSprite count pixels
#define OUTLINE_COLOR 0x14161EFF
#define SPACE_WIDTH 8

// The textures that menuDraw_orangePill and menuDraw_pill are made of
#define PILL_ORANGE 112 // left end; the middle and the right end are the second and fourth ones after it
#define PILL_WHITE 113
#define PILL_END_PIXELS 12
#define PILL_ROWS 18
#define PILL_END_SHAPE (10.0f / 22.0f) // the width of an end for a height

extern Mtx44 uiProjection;

// The graphics chip only reads pictures and palettes from addresses that are a multiple of this. The game loads the menu
// code with its data at any multiple of 8, so menuDraw_init moves the font up into its spare room.
#define TEXTURE_ALIGNMENT 32

static MenuFont* font; // NULL: not moved yet
static SpriteTexObj outlineFont;
static SpriteTexObj faceFont;
static u8 currentAlpha;

static void initFont(SpriteTexObj* texture, u16* palette) {
    texture->image = (u32)font->pixels;
    texture->tlut = (u32)palette;
    texture->height = MENU_FONT_HEIGHT;
    texture->width = MENU_FONT_WIDTH;
    texture->wrapS = GX_CLAMP;
    texture->wrapT = GX_CLAMP;
    texture->minFilter = GX_LINEAR;
    texture->magFilter = GX_LINEAR;
    texture->lodBias = 0.0f;
    texture->minLod = 0;
    texture->maxLod = 0;
    texture->format = GX_TF_C4;
    texture->tlutCount = 16;
    texture->tlutFormat = GX_TL_IA8;
}

void menuDraw_init(void) {
    if (font == NULL) {
        font = (MenuFont*)(((u32)&menuFontFile.font + TEXTURE_ALIGNMENT - 1) & ~(TEXTURE_ALIGNMENT - 1));
        memmove(font, &menuFontFile.font, sizeof(*font));
        DCFlushRange(font, sizeof(*font));
    }
    initFont(&outlineFont, font->outlinePalette);
    initFont(&faceFont, font->facePalette);
}

void menuDraw_begin(void) {
    selectSpriteRenderState(LAYER);
    setCurrentSpriteProjection(uiProjection, GX_PERSPECTIVE);
    setSpriteZPreset(SPRITE_Z_PRESET_NO_TEST);
    setTextRenderingMode(SPRITE_BLEND_ALPHA);
    uiDrawingWorldSpace = 0;
    uiPlaneDistance = PLANE_DISTANCE;
    currentAlpha = 255;
}

void menuDraw_setAlpha(u8 alpha) {
    currentAlpha = alpha;
}

static u32 fade(u32 rgba) {
    return COLOR_ALPHA(rgba, (rgba & 0xFF) * currentAlpha / 255);
}

// The corners go down the left side and up the right side, as the game's do.
static void setCorners(SpriteVertex* corners, f32 x, f32 y, f32 width, f32 height, u32 top, u32 bottom) {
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

static void setPart(SpriteVertex* corners, int left, int top, int right, int bottom) {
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
    setTextRenderingMode(SPRITE_BLEND_ALPHA);
    renderSprite(corners, picture, PICTURE_PIXELS, PICTURE_PIXELS);
}

void menuDraw_rect(f32 x, f32 y, f32 width, f32 height, u32 rgba) {
    SpriteVertex corners[4];

    setCorners(corners, x, y, width, height, rgba, rgba);
    setTextRenderingMode(SPRITE_BLEND_ALPHA);
    drawSpriteQuad(corners);
}

void menuDraw_picturePart(int tag, int texture, const MenuPicturePart* part, f32 x, f32 y, f32 width, f32 height,
                          u32 rgba) {
    SpriteVertex corners[4];

    setCorners(corners, x, y, width, height, rgba, rgba);
    setPart(corners, part->left, part->top, part->right, part->bottom);
    drawPictureCorners(corners, getPicture(tag, texture));
}

void menuDraw_picture(int tag, int texture, f32 x, f32 y, f32 width, f32 height, u32 rgba) {
    TextureBody* picture = getPicture(tag, texture);
    MenuPicturePart part;

    part.left = part.top = 0;
    part.right = picture->width;
    part.bottom = picture->height;
    menuDraw_picturePart(tag, texture, &part, x, y, width, height, rgba);
}

void menuDraw_icon(int tag, int texture, f32 centerX, f32 centerY, f32 height, int quarterTurns, u32 rgba) {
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
    setCorners(corners, centerX - 0.5f * width, centerY - 0.5f * height, width, height, rgba, rgba);
    setPart(upright, 0, 0, picture->width, picture->height);
    for (i = 0; i < 4; i++) {
        corners[i].s = upright[(i + quarterTurns) & 3].s;
        corners[i].t = upright[(i + quarterTurns) & 3].t;
    }
    drawPictureCorners(corners, picture);
}

void menuDraw_element(int tag, int element, int frame, f32 x, f32 y, f32 scaleY, u32 rgba) {
    TextureContainerSlot* slot = &textureContainerSlots[getUIContainerSlot(tag)];
    u32 frameCounter = UI_FRAME(frame);
    u32 keyPayload;
    Mtx mtx;

    PSMTXScale(mtx, UNIT, UNIT * scaleY, UNIT);
    mtx[0][3] = (x - SCREEN_CENTER_X) * UNIT;
    mtx[1][3] = (y - SCREEN_CENTER_Y) * UNIT;
    mtx[2][3] = -PLANE_DISTANCE;
    drawUIElement(&frameCounter, (UILayout*)slot->layout, element, mtx, 0, fade(rgba), &keyPayload, slot->textures);
}

static void drawPill(int texture, f32 x, f32 centerY, f32 width, f32 height, u32 rgba) {
    MenuPicturePart part = { 0, 0, PILL_END_PIXELS, PILL_ROWS };
    f32 end = height * PILL_END_SHAPE;
    f32 y = centerY - 0.5f * height;

    if (end > 0.5f * width) {
        end = 0.5f * width;
    }
    menuDraw_picturePart(UI_TAG_GLYPH_SHEETS, texture, &part, x, y, end, height, rgba);
    menuDraw_picturePart(UI_TAG_GLYPH_SHEETS, texture + 2, &part, x + end, y, width - 2.0f * end, height, rgba);
    menuDraw_picturePart(UI_TAG_GLYPH_SHEETS, texture + 4, &part, x + width - end, y, end, height, rgba);
}

void menuDraw_orangePill(f32 x, f32 centerY, f32 width, f32 height) {
    drawPill(PILL_ORANGE, x, centerY, width, height, COLOR_WHITE);
}

void menuDraw_pill(f32 x, f32 centerY, f32 width, f32 height, u32 rgba) {
    drawPill(PILL_WHITE, x, centerY, width, height, rgba);
}

// The font has no j, q or z, so they are small capitals.
#define SMALL_CAPITAL 0.76f

static const u16* getLetter(char character, BOOL isSlanted, f32* scale) {
    int index = menuFontIndex[character & 0x7F];

    *scale = 1.0f;
    if (index < 0 && character >= 'a' && character <= 'z') {
        index = menuFontIndex[character - 'a' + 'A'];
        *scale = SMALL_CAPITAL;
    }
    if (index < 0) {
        return NULL;
    }
    if (isSlanted && index < MENU_FONT_LETTERS) {
        index += MENU_FONT_CHARACTERS;
    }
    return menuFontLetters[index];
}

static f32 getTextPixels(const char* text, BOOL isSlanted) {
    f32 pixels = 0.0f;

    for (; *text != '\0'; text++) {
        f32 scale;
        const u16* letter = getLetter(*text, isSlanted, &scale);

        pixels += letter != NULL ? letter[4] * scale : SPACE_WIDTH;
    }
    return pixels;
}

f32 menuDraw_textWidth(const char* text, f32 size, const MenuTextStyle* style) {
    return getTextPixels(text, style->isSlanted) * size / MENU_FONT_CAPITAL;
}

// The color at a row of the letter picture, when `top` is at the top of the capitals and `bottom` at their foot.
static u32 getRowColor(const MenuTextStyle* style, int row) {
    u32 color = 0;
    int shift;

    for (shift = 8; shift < 32; shift += 8) {
        int top = style->top >> shift & 0xFF;
        int bottom = style->bottom >> shift & 0xFF;
        int value = top + (bottom - top) * (row - MENU_FONT_ABOVE) / MENU_FONT_CAPITAL;

        value = value < 0 ? 0 : value > 255 ? 255 : value;
        color |= (u32)value << shift;
    }
    return color | (style->top & 0xFF);
}

static void drawLetters(const char* text, f32 x, f32 centerY, f32 scaleX, f32 scaleY, BOOL isSlanted,
                        SpriteTexObj* texture, u32 top, u32 bottom) {
    f32 foot = centerY + 0.5f * MENU_FONT_CAPITAL * scaleY;

    for (; *text != '\0'; text++) {
        SpriteVertex corners[4];
        f32 scale;
        const u16* letter = getLetter(*text, isSlanted, &scale);

        if (letter == NULL) {
            x += SPACE_WIDTH * scaleX;
            continue;
        }
        setCorners(corners, x - letter[3] * scale * scaleX, foot - (MENU_FONT_ABOVE + MENU_FONT_CAPITAL) * scale * scaleY,
                   letter[2] * scale * scaleX, MENU_FONT_LINE * scale * scaleY, top, bottom);
        setPart(corners, letter[0], letter[1], letter[0] + letter[2], letter[1] + MENU_FONT_LINE);
        renderSprite(corners, texture, PICTURE_PIXELS, PICTURE_PIXELS);
        x += letter[4] * scale * scaleX;
    }
}

f32 menuDraw_text(const char* text, f32 x, f32 centerY, f32 size, const MenuTextStyle* style, MENU_TEXT_ALIGN align,
                  f32 maxWidth) {
    f32 scaleX = size / MENU_FONT_CAPITAL;
    f32 scaleY = scaleX;
    f32 width = menuDraw_textWidth(text, size, style);

    if (maxWidth > 0.0f && width > maxWidth) {
        scaleX *= maxWidth / width;
        width = maxWidth;
    }
    if (align == MENU_TEXT_CENTER) {
        x -= 0.5f * width;
    } else if (align == MENU_TEXT_RIGHT) {
        x -= width;
    }
    setTextRenderingMode(SPRITE_BLEND_ALPHA);
    // All outlines come first, so that none covers the letter beside it.
    if (style->hasOutline) {
        u32 color = COLOR_ALPHA(OUTLINE_COLOR, style->top & 0xFF);

        drawLetters(text, x, centerY, scaleX, scaleY, style->isSlanted, &outlineFont, color, color);
    }
    drawLetters(text, x, centerY, scaleX, scaleY, style->isSlanted, &faceFont, getRowColor(style, 0),
                getRowColor(style, MENU_FONT_LINE));
    return width;
}
