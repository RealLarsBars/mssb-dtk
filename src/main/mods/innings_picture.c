#include "main/mods/innings_picture.h"
#include "Dolphin/os.h"
#include "main/mods/mod_settings.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_draw.h"
#include "main/ui/ui_records.h"
#include "string.h"

// Textures of UI_TAG_GLYPH_SHEETS
#define FIRST_INNINGS_PICTURE 126 // 1, 3, 5, 7 and 9
#define DIGIT_PICTURE 214         // plus the digit

// The number is in the middle of a wide picture. A digit is smaller, in a picture of its own.
#define NUMBER_CENTER_X 60.0f
#define NUMBER_CENTER_Y 9.0f
#define NUMBER_WIDTH 24
#define DIGIT_CENTER_X 8.5f
#define DIGIT_CENTER_Y 9.5f
#define DIGIT_SCALE (17.0f / 14.0f)

// Both are GX_TF_C4: 4 bits to a pixel, in tiles of 8 by 8.
#define TILE 8
#define TILE_BYTES 32
#define PALETTE_COLORS 16
#define INNINGS_PICTURE_BYTES (120 * 24 / 2)

static u8 originalPixels[INNINGS_PICTURE_BYTES];
static u8* changedPixels; // NULL: every picture is the original one

static TextureRecord* getPicture(int texture) {
    return &textureContainerSlots[getUIContainerSlot(UI_TAG_GLYPH_SHEETS)].textures->records[texture];
}

static u8* getPixelByte(TextureRecord* picture, int x, int y) {
    int tilesAcross = (picture->width + TILE - 1) / TILE;

    return (u8*)picture->pixels + (y / TILE * tilesAcross + x / TILE) * TILE_BYTES + y % TILE * (TILE / 2) + x % TILE / 2;
}

static int getPixel(TextureRecord* picture, int x, int y) {
    u8 pair = *getPixelByte(picture, x, y);

    return x & 1 ? pair & 0xF : pair >> 4;
}

static void setPixel(TextureRecord* picture, int x, int y, int color) {
    u8* pair = getPixelByte(picture, x, y);

    *pair = x & 1 ? (*pair & 0xF0) | color : (*pair & 0x0F) | color << 4;
}

// The alpha and brightness between the four pixels around a point. Outside the picture there is nothing.
static void sample(TextureRecord* picture, f32 x, f32 y, f32* alpha, f32* brightness) {
    int left = (int)(x + 1.0f) - 1;
    int top = (int)(y + 1.0f) - 1;
    int i;

    *alpha = *brightness = 0.0f;
    for (i = 0; i < 4; i++) {
        int column = left + (i & 1);
        int row = top + (i >> 1);
        f32 weight = (i & 1 ? x - left : 1.0f - (x - left)) * (i >> 1 ? y - top : 1.0f - (y - top));

        if (column >= 0 && row >= 0 && column < picture->width && row < picture->height) {
            u16 color = ((u16*)picture->tlut)[getPixel(picture, column, row)];

            *alpha += weight * (color >> 8);
            *brightness += weight * (color & 0xFF);
        }
    }
}

static int findColor(const u16* palette, f32 alpha, f32 brightness) {
    f32 bestDistance = 0.0f;
    int best = 0;
    int i;

    for (i = 0; i < PALETTE_COLORS; i++) {
        f32 alphaError = (palette[i] >> 8) - alpha;
        f32 brightnessError = (palette[i] & 0xFF) - brightness;
        f32 distance = alphaError * alphaError + brightnessError * brightnessError;

        if (i == 0 || distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    return best;
}

static void drawDigit(TextureRecord* picture, TextureRecord* digit) {
    int left = (int)NUMBER_CENTER_X - NUMBER_WIDTH / 2;
    int x;
    int y;

    for (y = 0; y < picture->height; y++) {
        for (x = left; x < left + NUMBER_WIDTH; x++) {
            f32 alpha;
            f32 brightness;

            sample(digit, (x - NUMBER_CENTER_X) / DIGIT_SCALE + DIGIT_CENTER_X,
                   (y - NUMBER_CENTER_Y) / DIGIT_SCALE + DIGIT_CENTER_Y, &alpha, &brightness);
            setPixel(picture, x, y, findColor(picture->tlut, alpha, brightness));
        }
    }
}

static void restorePicture(void) {
    int i;

    for (i = 0; i <= MODS_MOST_INNINGS / 2; i++) {
        // The pictures may have been loaded again since, somewhere else.
        if (getPicture(FIRST_INNINGS_PICTURE + i)->pixels == changedPixels) {
            memcpy(changedPixels, originalPixels, INNINGS_PICTURE_BYTES);
            DCFlushRange(changedPixels, INNINGS_PICTURE_BYTES);
        }
    }
    changedPixels = NULL;
}

void inningsPicture_update(void) {
    int choice = mods_getInningsChoice();
    int innings = mods_getInnings(choice);

    if (changedPixels != NULL) {
        restorePicture();
    }
    if (innings % 2 == 0) {
        TextureRecord* picture = getPicture(FIRST_INNINGS_PICTURE + choice);

        changedPixels = picture->pixels;
        memcpy(originalPixels, changedPixels, INNINGS_PICTURE_BYTES);
        drawDigit(picture, getPicture(DIGIT_PICTURE + innings));
        DCFlushRange(changedPixels, INNINGS_PICTURE_BYTES);
    }
}
