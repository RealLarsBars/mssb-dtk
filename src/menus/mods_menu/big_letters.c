#include "menus/mods_menu/big_letters.h"
#include "Dolphin/gx.h"
#include "Dolphin/os.h"
#include "string.h"

// Those of the names of the gold cards and the better kinds, the positions and numbers. There is hardly room for more.
#define BIG_LETTERS "-ABCFGILPRSadegilmnort0123456789"

#define DETAIL 3 // big pixels for each pixel of the font
#define SHEET_WIDTH 512
#define SHEET_HEIGHT 536 // room for six rows of letters
#define SHEET_BYTES (SHEET_WIDTH * SHEET_HEIGHT / 2)
#define GAP 2
#define SPACE_WIDTH 8
#define OUTLINE_COLOR 0x14161EFF

// Where the outline and the letter start, in levels of menuDraw_getLetterLevel
#define OUTLINE_LEVEL 2.2f
#define FACE_LEVEL 10.0f
#define SHARPNESS 0.45f // how much of a palette step each level is

typedef struct BigLetter {
    u16 x;
    u16 y;
    u16 width;
    const u16* small; // NULL: not in the sheet
} BigLetter;

static u8 sheetRoom[SHEET_BYTES + 32];
static u16 paletteRoom[2 * 16 + 16];
static u8* sheet; // NULL: not made yet
static BigLetter letters[sizeof(BIG_LETTERS) - 1];
static SpriteTexObj outlines;
static SpriteTexObj faces;

// The font is softened a little, so that its steps don't show at the bigger size.
static f32 getSoftLevel(const u16* small, int x, int y) {
    f32 sum = 0.0f;
    int column;
    int row;

    for (row = -1; row <= 1; row++) {
        for (column = -1; column <= 1; column++) {
            if (x + column >= 0 && x + column < small[2] && y + row >= 0 && y + row < LETTER_ROWS) {
                sum += (row == 0 ? 0.84f : 0.08f) * (column == 0 ? 0.84f : 0.08f) *
                       menuDraw_getLetterLevel(small[0] + x + column, small[1] + y + row);
            }
        }
    }
    return sum;
}

static f32 clamp(f32 value) {
    return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

// The palettes read these: 0 to 5 fade the outline in, and 5 to 15 the letter over it.
static int sharpen(f32 level) {
    f32 face = clamp((level - FACE_LEVEL) * SHARPNESS + 0.5f);
    f32 outline = clamp((level - OUTLINE_LEVEL) * SHARPNESS + 0.5f);

    return (int)((face > 0.0f ? 5.0f + 10.0f * face : 5.0f * outline) + 0.5f);
}

static void setPixel(int x, int y, int value) {
    int place = (y / 8 * (SHEET_WIDTH / 8) + x / 8) * 64 + y % 8 * 8 + x % 8;

    sheet[place / 2] |= place % 2 == 0 ? value << 4 : value;
}

static void makeLetter(const BigLetter* letter) {
    static f32 soft[LETTER_ROWS + 1][64];
    const u16* small = letter->small;
    int x;
    int y;

    for (y = 0; y <= LETTER_ROWS; y++) {
        for (x = 0; x <= small[2]; x++) {
            soft[y][x] = getSoftLevel(small, x, y);
        }
    }
    for (y = 0; y < LETTER_ROWS * DETAIL; y++) {
        for (x = 0; x < letter->width; x++) {
            // Pixels are where their middle is, so the first big one is before the middle of the first small one.
            f32 left = clamp((x % DETAIL) / (f32)DETAIL);
            f32 up = clamp((y % DETAIL) / (f32)DETAIL);
            const f32* top = &soft[y / DETAIL][x / DETAIL];
            const f32* bottom = &soft[y / DETAIL + 1][x / DETAIL];
            f32 level = (top[0] * (1.0f - left) + top[1] * left) * (1.0f - up) + (bottom[0] * (1.0f - left) + bottom[1] * left) * up;

            setPixel(letter->x + x, letter->y + y, sharpen(level));
        }
    }
}

static void initTexture(SpriteTexObj* texture, const u16* palette) {
    texture->image = (u32)sheet;
    texture->tlut = (u32)palette;
    texture->height = SHEET_HEIGHT;
    texture->width = SHEET_WIDTH;
    texture->wrapS = texture->wrapT = GX_CLAMP;
    texture->minFilter = texture->magFilter = GX_LINEAR;
    texture->lodBias = 0.0f;
    texture->minLod = texture->maxLod = 0;
    texture->format = GX_TF_C4;
    texture->tlutCount = 16;
    texture->tlutFormat = GX_TL_IA8;
}

void bigLetters_init(void) {
    u16* palettes = (u16*)ALIGN_NEXT((u32)paletteRoom, 32);
    int x = 0;
    int y = 0;
    int i;

    if (sheet != NULL) {
        return;
    }
    sheet = (u8*)ALIGN_NEXT((u32)sheetRoom, 32);
    for (i = 0; i < 16; i++) {
        int outline = i < 5 ? i * 51 : 255;
        int face = i > 5 ? (i - 5) * 255 / 10 : 0;

        // The font's own palettes: opacity, then white
        palettes[i] = outline << 8 | 0xFF;
        palettes[16 + i] = face << 8 | 0xFF;
    }
    for (i = 0; i < ARRAY_COUNT(letters); i++) {
        BigLetter* letter = &letters[i];

        letter->small = menuDraw_getLetter(BIG_LETTERS[i], TRUE);
        letter->width = letter->small[2] * DETAIL;
        if (x + letter->width > SHEET_WIDTH) {
            x = 0;
            y += LETTER_ROWS * DETAIL + GAP;
        }
        letter->x = x;
        letter->y = y;
        x += letter->width + GAP;
        makeLetter(letter);
    }
    DCFlushRange(sheet, SHEET_BYTES);
    DCFlushRange(palettes, 2 * 16 * sizeof(u16));
    GXInvalidateTexAll();
    initTexture(&outlines, palettes);
    initTexture(&faces, &palettes[16]);
}

static const BigLetter* find(char character) {
    int i;

    for (i = 0; i < ARRAY_COUNT(letters); i++) {
        if (BIG_LETTERS[i] == character) {
            return &letters[i];
        }
    }
    return NULL;
}

static f32 drawLetters(const char* text, f32 x, f32 top, f32 scale, SpriteTexObj* texture, u32 first, u32 last) {
    for (; *text != '\0'; text++) {
        const BigLetter* letter = find(*text);
        SpriteVertex corners[4];

        if (letter == NULL) {
            x += SPACE_WIDTH * scale;
            continue;
        }
        if (texture != NULL) {
            screenDraw_setCorners(corners, x - letter->small[3] * scale, top, letter->small[2] * scale, LETTER_ROWS * scale, first, last);
            screenDraw_setPart(corners, letter->x, letter->y, letter->x + letter->width, letter->y + LETTER_ROWS * DETAIL);
            renderSprite(corners, texture, PICTURE_PIXELS, PICTURE_PIXELS);
        }
        x += letter->small[4] * scale;
    }
    return x;
}

void bigLetters_draw(const char* text, f32 x, f32 centerY, f32 size, const MenuTextStyle* style) {
    f32 scale = size / LETTER_CAPITAL;
    f32 left = x - 0.5f * drawLetters(text, 0.0f, 0.0f, scale, NULL, 0, 0);
    f32 top = centerY - (LETTER_ABOVE + 0.5f * LETTER_CAPITAL) * scale;

    setTextRenderingMode(SPRITE_BLEND_ALPHA);
    drawLetters(text, left, top, scale, &outlines, OUTLINE_COLOR, OUTLINE_COLOR);
    drawLetters(text, left, top, scale, &faces, menuDraw_getRowColor(style, 0), menuDraw_getRowColor(style, LETTER_ROWS));
}
