#include "main/mods/menu_draw.h"
#include "Dolphin/os.h"
#include "main/graphics/sprt.h"
#include "main/mods/screen_draw.h"
#include "main/ui/ui_records.h"
#include "string.h"

#include "mods/menu_font.inc" // made by tools/mods/build_menu_font.py

typedef char LettersAreAsInHeader[MENU_FONT_LINE == LETTER_ROWS && MENU_FONT_ABOVE == LETTER_ABOVE && MENU_FONT_CAPITAL == LETTER_CAPITAL ? 1 : -1];

// The pieces of the pause menu's window, in the glyph sheets
#define PICTURE_WINDOW_SIDE 84
#define PICTURE_WINDOW_BOTTOM_CORNER 85
#define PICTURE_WINDOW_TOP_CORNER 86
#define PICTURE_WINDOW_BOTTOM 87
#define PICTURE_WINDOW_TOP 88
#define WINDOW_PIECE_WIDTH 20
#define WINDOW_PIECE_HEIGHT 30
#define WINDOW_GLASS_COLOR 0x04060CC8

#define OUTLINE_COLOR 0x14161EFF
#define SPACE_WIDTH 8

// The textures that menuDraw_orangePill and menuDraw_pill are made of
#define PILL_ORANGE 112 // left end; the middle and the right end are the second and fourth ones after it
#define PILL_WHITE 113
#define PILL_END_PIXELS 12
#define PILL_ROWS 18
#define PILL_END_SHAPE (10.0f / 22.0f) // the width of an end for a height

// The graphics chip only reads pictures and palettes from addresses that are a multiple of this. The game loads the menu
// code with its data at any multiple of 8, so menuDraw_init moves the font up into its spare room.
#define TEXTURE_ALIGNMENT 32

static MenuFont* font; // NULL: not moved yet
static SpriteTexObj outlineFont;
static SpriteTexObj faceFont;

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

static void drawPill(int texture, f32 x, f32 centerY, f32 width, f32 height, u32 rgba) {
    PicturePart part = { 0, 0, PILL_END_PIXELS, PILL_ROWS };
    f32 end = height * PILL_END_SHAPE;
    f32 y = centerY - 0.5f * height;

    if (end > 0.5f * width) {
        end = 0.5f * width;
    }
    screenDraw_picturePart(UI_TAG_GLYPH_SHEETS, texture, &part, x, y, end, height, rgba);
    screenDraw_picturePart(UI_TAG_GLYPH_SHEETS, texture + 2, &part, x + end, y, width - 2.0f * end, height, rgba);
    screenDraw_picturePart(UI_TAG_GLYPH_SHEETS, texture + 4, &part, x + width - end, y, end, height, rgba);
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

const u16* menuDraw_getLetter(char character, BOOL isSlanted) {
    f32 scale;

    return getLetter(character, isSlanted, &scale);
}

int menuDraw_getLetterLevel(int x, int y) {
    int place = (y / 8 * (MENU_FONT_WIDTH / 8) + x / 8) * 64 + y % 8 * 8 + x % 8;
    u8 pair = font->pixels[place / 2];

    return place % 2 == 0 ? pair >> 4 : pair & 0xF;
}

#define NARROWEST_LETTERS 0.93f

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

u32 menuDraw_getRowColor(const MenuTextStyle* style, int row) {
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
        screenDraw_setCorners(corners, x - letter[3] * scale * scaleX, foot - (MENU_FONT_ABOVE + MENU_FONT_CAPITAL) * scale * scaleY,
                   letter[2] * scale * scaleX, MENU_FONT_LINE * scale * scaleY, top, bottom);
        screenDraw_setPart(corners, letter[0], letter[1], letter[0] + letter[2], letter[1] + MENU_FONT_LINE);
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
        // The letters only get this much narrower before they get smaller too, so that they keep their shape.
        f32 fit = maxWidth / width;

        scaleX *= fit;
        if (fit < NARROWEST_LETTERS) {
            scaleY *= fit / NARROWEST_LETTERS;
        }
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
    drawLetters(text, x, centerY, scaleX, scaleY, style->isSlanted, &faceFont, menuDraw_getRowColor(style, 0),
                menuDraw_getRowColor(style, MENU_FONT_LINE));
    return width;
}

// ---- Windows ----

static void drawWindowPiece(int picture, BOOL isMirrored, f32 x, f32 y, f32 width, f32 height) {
    PicturePart part;

    part.left = isMirrored ? WINDOW_PIECE_WIDTH : 0;
    part.right = isMirrored ? 0 : WINDOW_PIECE_WIDTH;
    part.top = 0;
    part.bottom = WINDOW_PIECE_HEIGHT;
    screenDraw_picturePart(UI_TAG_GLYPH_SHEETS, picture, &part, x, y, width, height, COLOR_WHITE);
}

void menuDraw_window(f32 x, f32 y, f32 width, f32 height) {
    f32 right = x + width - WINDOW_PIECE_WIDTH;
    f32 bottom = y + height - WINDOW_PIECE_HEIGHT;
    f32 middleWidth = width - 2.0f * WINDOW_PIECE_WIDTH;
    f32 sideHeight = height - 2.0f * WINDOW_PIECE_HEIGHT;

    screenDraw_rect(x + MENU_WINDOW_SIDE, y + MENU_WINDOW_TOP - 3.0f, width - 2.0f * MENU_WINDOW_SIDE,
                    height - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM + 6.0f, WINDOW_GLASS_COLOR);
    drawWindowPiece(PICTURE_WINDOW_TOP_CORNER, FALSE, x, y, WINDOW_PIECE_WIDTH, WINDOW_PIECE_HEIGHT);
    drawWindowPiece(PICTURE_WINDOW_TOP, FALSE, x + WINDOW_PIECE_WIDTH, y, middleWidth, WINDOW_PIECE_HEIGHT);
    drawWindowPiece(PICTURE_WINDOW_TOP_CORNER, TRUE, right, y, WINDOW_PIECE_WIDTH, WINDOW_PIECE_HEIGHT);
    drawWindowPiece(PICTURE_WINDOW_SIDE, FALSE, x, y + WINDOW_PIECE_HEIGHT, WINDOW_PIECE_WIDTH, sideHeight);
    drawWindowPiece(PICTURE_WINDOW_SIDE, TRUE, right, y + WINDOW_PIECE_HEIGHT, WINDOW_PIECE_WIDTH, sideHeight);
    drawWindowPiece(PICTURE_WINDOW_BOTTOM_CORNER, FALSE, x, bottom, WINDOW_PIECE_WIDTH, WINDOW_PIECE_HEIGHT);
    drawWindowPiece(PICTURE_WINDOW_BOTTOM, FALSE, x + WINDOW_PIECE_WIDTH, bottom, middleWidth, WINDOW_PIECE_HEIGHT);
    drawWindowPiece(PICTURE_WINDOW_BOTTOM_CORNER, TRUE, right, bottom, WINDOW_PIECE_WIDTH, WINDOW_PIECE_HEIGHT);
}
