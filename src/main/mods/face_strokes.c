#include "main/mods/face_strokes.h"
#include "Dolphin/os.h"
#include "main/system/sub.h"
#include "mssbTypes.h"
#include "string.h"

#define PICTURE_FACES 153 // + CHAR_ID
#define FACE_WIDTH 52
#define FACE_HEIGHT 60
#define ROW_WIDTH 56 // the picture is stored in tiles of 8 x 4 pixels
#define PALETTE_COLORS 256
#define ALPHA_LEVELS 8 // of a color of the palette. The highest is opaque

#define STROKE_REACH 4
#define STROKE_REACH_SQUARED 13

#define RGB5(red, green, blue) (0x8000 | (red) >> 3 << 10 | (green) >> 3 << 5 | (blue) >> 3)
#define RGB4(red, green, blue) ((red) >> 4 << 8 | (green) >> 4 << 4 | (blue) >> 4)
#define STROKE(charID, red, green, blue) { charID, RGB5(red, green, blue), RGB4(red, green, blue) }

typedef struct Stroke {
    u8 charID;
    u16 opaque;
    u16 clear; // without its alpha
} Stroke;

// The gray Dry Bones keep their black outline.
static const Stroke strokes[] = {
    STROKE(CHAR_ID_DRYBONES_GREEN, 40, 200, 60), STROKE(CHAR_ID_DRYBONES_BLUE, 50, 120, 255),
    STROKE(CHAR_ID_DRYBONES_RED, 235, 40, 40),   STROKE(CHAR_ID_BRO_HAMMER, 40, 200, 60),
    STROKE(CHAR_ID_BRO_FIRE, 235, 40, 40),       STROKE(CHAR_ID_BRO_BOOMERANG, 50, 120, 255),
    STROKE(CHAR_ID_KOOPA_GREEN, 40, 200, 60),    STROKE(CHAR_ID_KOOPA_RED, 235, 40, 40),
    STROKE(CHAR_ID_PARATROOPA_GREEN, 40, 200, 60), STROKE(CHAR_ID_PARATROOPA_RED, 235, 40, 40),
};

#define STROKE_COUNT ARRAY_COUNT(strokes)
#define PICTURE_COUNT 5 // the red Dry Bones have their own, and the other colors of a character share one

static u8 newPictures[PICTURE_COUNT][ROW_WIDTH * FACE_HEIGHT] ATTRIBUTE_ALIGN(32);
static u16 newPalettes[STROKE_COUNT][PALETTE_COLORS] ATTRIBUTE_ALIGN(32);

static int getPlace(int x, int y) {
    return (y / 4) * 4 * ROW_WIDTH + (x / 8) * 32 + (y % 4) * 8 + x % 8;
}

static int getAlphaLevel(u16 color) {
    return color & 0x8000 ? ALPHA_LEVELS - 1 : (color >> 12) & 7;
}

static BOOL isClear(const u8* picture, const u16* palette, int x, int y) {
    return x < 0 || y < 0 || x >= FACE_WIDTH || y >= FACE_HEIGHT ||
           getAlphaLevel(palette[picture[getPlace(x, y)]]) < ALPHA_LEVELS / 2;
}

static BOOL isAtEdge(const u8* picture, const u16* palette, int x, int y) {
    int dx;
    int dy;

    for (dy = -STROKE_REACH; dy <= STROKE_REACH; dy++) {
        for (dx = -STROKE_REACH; dx <= STROKE_REACH; dx++) {
            if (dx * dx + dy * dy <= STROKE_REACH_SQUARED && isClear(picture, palette, x + dx, y + dy)) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

// The stroke takes colors of the palette that the picture doesn't use, one for each alpha.
static BOOL findFreeColors(const u8* picture, u8* freeColors) {
    u8 isUsed[PALETTE_COLORS];
    int count = 0;
    int i;

    memset(isUsed, FALSE, sizeof(isUsed));
    for (i = 0; i < ROW_WIDTH * FACE_HEIGHT; i++) {
        isUsed[picture[i]] = TRUE;
    }
    for (i = 0; i < PALETTE_COLORS && count < ALPHA_LEVELS; i++) {
        if (!isUsed[i]) {
            freeColors[count++] = i;
        }
    }
    return count == ALPHA_LEVELS;
}

static void drawStroke(u8* newPicture, const u8* picture, const u16* palette, const u8* freeColors) {
    int x;
    int y;

    memcpy(newPicture, picture, ROW_WIDTH * FACE_HEIGHT);
    for (y = 0; y < FACE_HEIGHT; y++) {
        for (x = 0; x < FACE_WIDTH; x++) {
            int place = getPlace(x, y);
            int level = getAlphaLevel(palette[picture[place]]);

            if (level != 0 && isAtEdge(picture, palette, x, y)) {
                newPicture[place] = freeColors[level];
            }
        }
    }
    DCFlushRange(newPicture, ROW_WIDTH * FACE_HEIGHT);
}

static BOOL isExpected(const TextureBody* face) {
    return face->width == FACE_WIDTH && face->height == FACE_HEIGHT && face->gxFormat == GX_TF_C8 &&
           face->tlutFormat == GX_TL_RGB5A3 && face->tlutEntries == PALETTE_COLORS;
}

void faceStrokes_add(TextureHeader* glyphSheets) {
    TextureBody* faces = (TextureBody*)glyphSheets->records + PICTURE_FACES;
    const u8* drawn[PICTURE_COUNT]; // the game's own picture of each new one
    u8 freeColors[PICTURE_COUNT][ALPHA_LEVELS];
    int drawnCount = 0;
    int i;
    int k;

    for (i = 0; i < STROKE_COUNT; i++) {
        const Stroke* stroke = &strokes[i];
        TextureBody* face = &faces[stroke->charID];
        const u8* picture = face->pixels;

        if (!isExpected(face)) {
            continue;
        }
        for (k = 0; k < drawnCount && drawn[k] != picture; k++) {
        }
        if (k == drawnCount) {
            if (k == PICTURE_COUNT || !findFreeColors(picture, freeColors[k])) {
                continue;
            }
            drawStroke(newPictures[k], picture, face->tlut, freeColors[k]);
            drawn[k] = picture;
            drawnCount++;
        }
        memcpy(newPalettes[i], face->tlut, sizeof(newPalettes[i]));
        {
            int level;

            for (level = 0; level < ALPHA_LEVELS; level++) {
                newPalettes[i][freeColors[k][level]] =
                    level == ALPHA_LEVELS - 1 ? stroke->opaque : level << 12 | stroke->clear;
            }
        }
        DCFlushRange(newPalettes[i], sizeof(newPalettes[i]));
        face->pixels = newPictures[k];
        face->tlut = newPalettes[i];
    }
}
