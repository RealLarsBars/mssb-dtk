#include "game/mods/stadium_looks.h"
#include "Dolphin/OS/OSCache.h"
#include "main/mods/new_parks.h"
#include "main/model/stadium_lights.h"
#include "string.h"
#include "main/system/sub.h"
#include "main/frontend/game_settings_types.h"
#include "main/team_management/character_tables.h"
#include "main/system/main.h"
#include "stl/math.h"

// The file is read here as it is on the disc, by offsets: the game hasn't turned them into pointers yet.
#define FILE_STADIUM_LAYOUT 0x00
#define FILE_STADIUM_GEOMETRY 0x0C
#define FILE_TEXTURES 0x14
#define FILE_SUN_TEXTURES 0x28

#define BONES 0x20
#define BONE_SIZE 0x1C
#define BONE_MODEL 0x14
#define BONE_FLAGS 0x1A
#define BLEND_MASK 6
#define BLEND_ADD 2
#define NO_MODEL 0xFFFF

#define MATRIX_SCALE 0x01
#define MATRIX_ANGLES 0x02
#define MATRIX_QUATERNION 0x04
#define MATRIX_MOVE 0x08
#define MATRIX_WHOLE 0x80

#define ATTRIBUTE_COUNT 13
#define ATTRIBUTE_POSITION 1
#define ATTRIBUTE_COLOR 3
#define INDEX_8 2
#define INDEX_16 3

#define STATE_TEXTURE 1
#define STATE_VERTEX 2
#define STATE_TEV 3
#define TEV_TEXTURE_ALPHA_ONLY 10
#define TEV_NO_TEXTURE 5
#define TEV_BLEND 7 // of two textures

#define TEXTURE_SIZE 32
#define TEXTURE_LIMIT 256
#define FORMAT_C4 8
#define FORMAT_C8 9
#define FORMAT_CMPR 14
#define PALETTE_IA8 0
#define PALETTE_RGB565 1
#define PALETTE_RGB5A3 2

#define COLOR_RGB565 0
#define COLOR_RGB8 1
#define COLOR_RGBX8 2
#define COLOR_RGBA4 3
#define COLOR_RGBA6 4
#define COLOR_RGBA8 5

#define COLOR_LIMIT 6144
#define SLOT_COUNT 8192  // a power of 2
#define SHARED_LIMIT 256 // the colors of a model with one byte for each, which stay where they are

#define FIELD_CENTER_Z 38.0f
#define FIELD_LIGHT_NEAR 46.0f
#define FIELD_LIGHT_FAR 95.0f
#define FIELD_LIGHT_LOW 1.5f
#define FIELD_LIGHT_HIGH 7.0f
#define ADDED_KEEPS 0.35f // of the color of what the game adds to the picture, like glass
#define HIGH_UP 2.0f

#define TEXTURE_TINTED 0x01 // its colors can be changed
#define TEXTURE_GLOWS 0x02
#define TEXTURE_HIGH 0x04

#define DEGREES (3.1415927f / 180.0f)

#define READ16(p) ((u32)((p)[0] << 8 | (p)[1]))
#define READ32(p) ((u32)(p)[0] << 24 | (u32)(p)[1] << 16 | (u32)(p)[2] << 8 | (u32)(p)[3])
#define READ_OFFSET(p) ((s32)READ32(p)) // the new parks have some that go back

typedef struct PaintedModel {
    u8* start; // its offsets count from here
    f32 matrix[3][4];
    const u8* positions;
    int positionType;
    f32 positionScale;
    u8* colorHeader;
    const u8* colors;
    int colorType;
    int colorCount;
    BOOL isShared;
    BOOL isAdded;
    BOOL isFire;
    BOOL hasNormals;
} PaintedModel;

static const StadiumLook* currentLook;
static const StadiumClouds* currentClouds;
static u8* textures;
static int textureCount;
static u8 textureFlags[TEXTURE_LIMIT];
static u16 usesHigh[TEXTURE_LIMIT];
static u16 usesLow[TEXTURE_LIMIT];
static f32 gain[3]; // of the textures, and so taken out of the colors of the corners

static u8 litColors[COLOR_LIMIT][4] ATTRIBUTE_ALIGN(32);
static u16 colorSlots[SLOT_COUNT]; // the number of a color plus 1, by its hash
static int litCount;

static StadiumLightParams* tintedLights;
static StadiumLightParams originalLights;

const StadiumLook* stadiumLooks_get(void) {
    return currentLook;
}

const StadiumClouds* stadiumLooks_getClouds(void) {
    return currentClouds;
}

static void write16(u8* p, int value) {
    p[0] = value >> 8;
    p[1] = value;
}

static void write32(u8* p, u32 value) {
    write16(p, value >> 16);
    write16(p + 2, value);
}

static f32 readFloat(const u8* p) {
    union {
        u32 bits;
        f32 value;
    } number;

    number.bits = READ32(p);
    return number.value;
}

static f32 clampUnit(f32 value) {
    return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

static f32 smoothStep(f32 low, f32 high, f32 value) {
    value = clampUnit((value - low) / (high - low));
    return value * value * (3.0f - 2.0f * value);
}

static f32 getBrightness(const f32* color) {
    return 0.3f * color[0] + 0.59f * color[1] + 0.11f * color[2];
}

//
// Textures
//

static void unpack565(u32 value, f32* color) {
    color[0] = (value >> 11) / 31.0f;
    color[1] = (value >> 5 & 63) / 63.0f;
    color[2] = (value & 31) / 31.0f;
}

static u32 pack565(const f32* color) {
    return (u32)(clampUnit(color[0]) * 31.0f + 0.5f) << 11 | (u32)(clampUnit(color[1]) * 63.0f + 0.5f) << 5 |
           (u32)(clampUnit(color[2]) * 31.0f + 0.5f);
}

static BOOL isPaintFor(const LookPaint* paint, int texture, const f32* color, f32 brightness) {
    if (paint->texture == PAINT_ALL ? !(textureFlags[texture] & TEXTURE_HIGH) : paint->texture != texture) {
        return FALSE;
    }
    if (brightness < paint->darkest || brightness > paint->brightest) {
        return FALSE;
    }
    if ((paint->flags & PAINT_IF_GREEN) && color[1] <= 1.05f * color[0]) {
        return FALSE;
    }
    return !(paint->flags & PAINT_IF_WARM) || color[0] > 1.6f * color[2];
}

static void paintColor(int texture, f32* color) {
    const LookPaint* paint = currentLook->paints;
    f32 brightness = getBrightness(color);
    BOOL isGlowing = FALSE;
    int i;
    int k;

    for (i = 0; i < currentLook->paintCount; i++, paint++) {
        if (isPaintFor(paint, texture, color, brightness)) {
            const f32* tone = (paint->flags & PAINT_VARIES) && (texture % 3) == 0 ? paint->add : paint->tone;

            for (k = 0; k < 3; k++) {
                color[k] = color[k] * paint->keep + brightness * tone[k] +
                           (paint->flags & PAINT_VARIES ? 0.0f : paint->add[k]);
            }
            isGlowing = paint->flags & PAINT_GLOWS;
            break;
        }
    }
    for (k = 0; k < 3; k++) {
        if (textureFlags[texture] & TEXTURE_GLOWS) {
            color[k] *= isGlowing ? 1.0f : currentLook->aroundLight[k];
        } else {
            color[k] *= gain[k];
        }
    }
}

// The clouds keep where they are (red) and how bright they are (green and blue).
static void paintCloudColor(f32* color) {
    f32 brightness = getBrightness(color);

    color[0] = smoothStep(currentLook->cloudDark, currentLook->cloudBright, brightness);
    color[1] = 0.55f + 0.6f * brightness / currentLook->cloudBright;
    color[2] = color[1];
}

static void paintAnyColor(int texture, f32* color) {
    if (texture == currentClouds->texture) {
        paintCloudColor(color);
    } else {
        paintColor(texture, color);
    }
}

static void paintPalette(int texture, u8* palette, int type, int count) {
    f32 color[3];
    int i;

    for (i = 0; i < count; i++, palette += 2) {
        u32 value = READ16(palette);

        if (type == PALETTE_RGB565) {
            unpack565(value, color);
            paintAnyColor(texture, color);
            write16(palette, pack565(color));
        } else if (type == PALETTE_RGB5A3) {
            if (value & 0x8000) {
                color[0] = (value >> 10 & 31) / 31.0f;
                color[1] = (value >> 5 & 31) / 31.0f;
                color[2] = (value & 31) / 31.0f;
                paintAnyColor(texture, color);
                write16(palette, 0x8000 | (u32)(clampUnit(color[0]) * 31.0f + 0.5f) << 10 |
                                     (u32)(clampUnit(color[1]) * 31.0f + 0.5f) << 5 |
                                     (u32)(clampUnit(color[2]) * 31.0f + 0.5f));
            } else {
                color[0] = (value >> 8 & 15) / 15.0f;
                color[1] = (value >> 4 & 15) / 15.0f;
                color[2] = (value & 15) / 15.0f;
                paintAnyColor(texture, color);
                write16(palette, (value & 0x7000) | (u32)(clampUnit(color[0]) * 15.0f + 0.5f) << 8 |
                                     (u32)(clampUnit(color[1]) * 15.0f + 0.5f) << 4 |
                                     (u32)(clampUnit(color[2]) * 15.0f + 0.5f));
            }
        }
    }
}

// A block has two colors and the steps between them. Which of the two is higher says whether it has a clear step, so
// that must stay, and the colors change places when it wouldn't.
static void paintBlocks(int texture, u8* block, int count) {
    f32 color[3];
    u32 lastFirst = 0;
    u32 lastSecond = 0;
    u32 lastNewFirst = 0;
    u32 lastNewSecond = 0;
    BOOL hasLast = FALSE;
    int i;
    int k;

    for (i = 0; i < count; i++, block += 8) {
        u32 first = READ16(block);
        u32 second = READ16(block + 2);
        u32 newFirst;
        u32 newSecond;

        if (hasLast && first == lastFirst && second == lastSecond) {
            newFirst = lastNewFirst;
            newSecond = lastNewSecond;
        } else {
            unpack565(first, color);
            paintAnyColor(texture, color);
            newFirst = pack565(color);
            unpack565(second, color);
            paintAnyColor(texture, color);
            newSecond = pack565(color);
            lastFirst = first;
            lastSecond = second;
            lastNewFirst = newFirst;
            lastNewSecond = newSecond;
            hasLast = TRUE;
        }
        if (first > second) {
            if (newFirst == newSecond) {
                memset(block + 4, 0, 4);
            } else if (newFirst < newSecond) {
                write16(block, newSecond);
                write16(block + 2, newFirst);
                for (k = 4; k < 8; k++) {
                    block[k] ^= 0x55;
                }
                continue;
            }
        } else if (newFirst > newSecond) {
            write16(block, newSecond);
            write16(block + 2, newFirst);
            for (k = 4; k < 8; k++) {
                block[k] ^= ~(block[k] >> 1) & 0x55; // only the two colors themselves change places
            }
            continue;
        }
        write16(block, newFirst);
        write16(block + 2, newSecond);
    }
}

static BOOL isPaintedBefore(int texture, int field, u32 offset) {
    int i;

    for (i = 0; i < texture; i++) {
        if (READ32(textures + 4 + i * TEXTURE_SIZE + field) == offset) {
            return TRUE;
        }
    }
    return FALSE;
}

static void paintTextures(void) {
    int i;

    for (i = 0; i < textureCount; i++) {
        const u8* record = textures + 4 + i * TEXTURE_SIZE;
        u32 pixels = READ32(record);
        u32 palette = READ32(record + 4);

        if (!(textureFlags[i] & TEXTURE_TINTED)) {
            continue;
        }
        if (record[23] == FORMAT_CMPR) {
            if (!isPaintedBefore(i, 0, pixels)) {
                int height = READ16(record + 8);
                int width = READ16(record + 10);
                int count = 0;
                int level;

                for (level = 0; level <= record[22]; level++) {
                    count += ((width + 7) / 8) * ((height + 7) / 8) * 4;
                    width = width > 1 ? width / 2 : 1;
                    height = height > 1 ? height / 2 : 1;
                }
                paintBlocks(i, textures + pixels, count);
            }
        } else if (!isPaintedBefore(i, 4, palette)) {
            paintPalette(i, textures + palette, READ16(record + 26), READ16(record + 24));
        }
    }
}

static void findTextures(u8* file) {
    const LookPaint* paint = currentLook->paints;
    int i;

    textures = file + READ32(file + FILE_TEXTURES);
    textureCount = READ16(textures);
    if (textureCount > TEXTURE_LIMIT) {
        textureCount = TEXTURE_LIMIT;
    }
    memset(textureFlags, 0, sizeof(textureFlags));
    memset(usesHigh, 0, sizeof(usesHigh));
    memset(usesLow, 0, sizeof(usesLow));
    for (i = 0; i < textureCount; i++) {
        const u8* record = textures + 4 + i * TEXTURE_SIZE;
        int format = record[23];

        if (READ32(record) == 0 || READ16(record + 10) == 0) {
            continue;
        }
        if (format == FORMAT_CMPR || ((format == FORMAT_C4 || format == FORMAT_C8) && READ32(record + 4) != 0 &&
                                      READ16(record + 26) != PALETTE_IA8)) {
            textureFlags[i] = TEXTURE_TINTED;
        }
    }
    for (i = 0; i < currentLook->paintCount; i++, paint++) {
        if ((paint->flags & PAINT_GLOWS) && paint->texture < textureCount) {
            textureFlags[paint->texture] |= TEXTURE_GLOWS;
        }
    }
}

//
// The light on the corners of the stadium's surfaces
//

static void multiplyMatrix(f32 a[3][3], f32 b[3][3], f32 result[3][3]) {
    int row;
    int column;

    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) {
            result[row][column] = a[row][0] * b[0][column] + a[row][1] * b[1][column] + a[row][2] * b[2][column];
        }
    }
}

static void readMatrix(const u8* control, f32 matrix[3][4]) {
    f32 turn[3][3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
    int type = control[0];
    int row;
    int column;

    if (type & MATRIX_WHOLE) {
        for (row = 0; row < 3; row++) {
            for (column = 0; column < 4; column++) {
                matrix[row][column] = readFloat(control + 4 + 4 * (4 * row + column));
            }
        }
        return;
    }
    if (type & MATRIX_ANGLES) {
        f32 angleX = DEGREES * readFloat(control + 16);
        f32 angleY = DEGREES * readFloat(control + 20);
        f32 angleZ = DEGREES * readFloat(control + 24);
        f32 aroundX[3][3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } };
        f32 aroundY[3][3] = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } };
        f32 aroundZ[3][3] = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
        f32 part[3][3];

        aroundX[1][1] = aroundX[2][2] = cos(angleX);
        aroundX[2][1] = sin(angleX);
        aroundX[1][2] = -aroundX[2][1];
        aroundY[0][0] = aroundY[2][2] = cos(angleY);
        aroundY[0][2] = sin(angleY);
        aroundY[2][0] = -aroundY[0][2];
        aroundZ[0][0] = aroundZ[1][1] = cos(angleZ);
        aroundZ[1][0] = sin(angleZ);
        aroundZ[0][1] = -aroundZ[1][0];
        multiplyMatrix(aroundZ, aroundY, part);
        multiplyMatrix(part, aroundX, turn);
    }
    if (type & MATRIX_QUATERNION) {
        f32 x = readFloat(control + 16);
        f32 y = readFloat(control + 20);
        f32 z = readFloat(control + 24);
        f32 w = readFloat(control + 28);

        turn[0][0] = 1.0f - 2.0f * (y * y + z * z);
        turn[0][1] = 2.0f * (x * y - z * w);
        turn[0][2] = 2.0f * (x * z + y * w);
        turn[1][0] = 2.0f * (x * y + z * w);
        turn[1][1] = 1.0f - 2.0f * (x * x + z * z);
        turn[1][2] = 2.0f * (y * z - x * w);
        turn[2][0] = 2.0f * (x * z - y * w);
        turn[2][1] = 2.0f * (y * z + x * w);
        turn[2][2] = 1.0f - 2.0f * (x * x + y * y);
    }
    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) {
            matrix[row][column] =
                turn[row][column] * (type & MATRIX_SCALE ? readFloat(control + 4 + 4 * column) : 1.0f);
        }
        matrix[row][3] = type & MATRIX_MOVE ? readFloat(control + 32 + 4 * row) : 0.0f;
    }
}

static void readPosition(const PaintedModel* model, int index, f32* position) {
    f32 local[3];
    int i;

    for (i = 0; i < 3; i++) {
        int item = index * 3 + i;

        switch (model->positionType) {
            case 0:
                local[i] = model->positions[item];
                break;
            case 1:
                local[i] = (s8)model->positions[item];
                break;
            case 2:
                local[i] = READ16(model->positions + 2 * item);
                break;
            case 3:
                local[i] = (s16)READ16(model->positions + 2 * item);
                break;
            default:
                local[i] = readFloat(model->positions + 4 * item);
                break;
        }
        local[i] *= model->positionScale;
    }
    for (i = 0; i < 3; i++) {
        position[i] = model->matrix[i][0] * local[0] + model->matrix[i][1] * local[1] + model->matrix[i][2] * local[2] +
                      model->matrix[i][3];
    }
    position[1] = -position[1]; // down in the file
}

static void readColor(const PaintedModel* model, int index, u8* color) {
    const u8* p = model->colors;
    u32 value;

    color[3] = 255;
    switch (model->colorType) {
        case COLOR_RGB565:
            value = READ16(p + 2 * index);
            color[0] = (value >> 11) * 255 / 31;
            color[1] = (value >> 5 & 63) * 255 / 63;
            color[2] = (value & 31) * 255 / 31;
            break;
        case COLOR_RGB8:
            memcpy(color, p + 3 * index, 3);
            break;
        case COLOR_RGBX8:
            memcpy(color, p + 4 * index, 3);
            break;
        case COLOR_RGBA4:
            value = READ16(p + 2 * index);
            color[0] = (value >> 12) * 17;
            color[1] = (value >> 8 & 15) * 17;
            color[2] = (value >> 4 & 15) * 17;
            color[3] = (value & 15) * 17;
            break;
        case COLOR_RGBA6:
            p += 3 * index;
            value = (u32)(p[0] << 16 | p[1] << 8 | p[2]);
            color[0] = (value >> 18) * 255 / 63;
            color[1] = (value >> 12 & 63) * 255 / 63;
            color[2] = (value >> 6 & 63) * 255 / 63;
            color[3] = (value & 63) * 255 / 63;
            break;
        default:
            memcpy(color, p + 4 * index, 4);
            break;
    }
}

static void getLight(const f32* position, f32* light) {
    const LookLight* lamp = currentLook->lights;
    f32 z = position[2] - FIELD_CENTER_Z;
    f32 field = (1.0f - smoothStep(FIELD_LIGHT_NEAR, FIELD_LIGHT_FAR, dolsqrtf2(position[0] * position[0] + z * z))) *
                (1.0f - smoothStep(FIELD_LIGHT_LOW, FIELD_LIGHT_HIGH, position[1]));
    int i;
    int k;

    for (k = 0; k < 3; k++) {
        light[k] = currentLook->aroundLight[k] + (currentLook->fieldLight[k] - currentLook->aroundLight[k]) * field;
    }
    for (i = 0; i < currentLook->lightCount; i++, lamp++) {
        f32 x = position[0] - lamp->position[0];
        f32 y = position[1] - lamp->position[1];
        f32 square;

        z = position[2] - lamp->position[2];
        square = x * x + y * y + z * z;
        if (square < lamp->radius * lamp->radius) {
            f32 part = 1.0f - dolsqrtf2(square) / lamp->radius;

            for (k = 0; k < 3; k++) {
                light[k] += lamp->color[k] * part * part;
            }
        }
    }
}

// How much brighter the color of a corner gets. The textures have the gain already.
static void getColorChange(const PaintedModel* model, int texture, int tev, const f32* position, f32* change) {
    int kind = tev & 15;
    BOOL isTinted = texture >= 0 && (textureFlags[texture] & TEXTURE_TINTED) && kind != TEV_TEXTURE_ALPHA_ONLY &&
                    kind != TEV_NO_TEXTURE;
    int k;

    if (texture >= 0 && (textureFlags[texture] & TEXTURE_GLOWS)) {
        change[0] = change[1] = change[2] = 1.0f;
        return;
    }
    if (model->isFire) {
        change[0] = change[1] = change[2] = 1.0f;
    } else {
        getLight(position, change);
        if (model->isAdded) {
            for (k = 0; k < 3; k++) {
                change[k] = change[k] * (1.0f - ADDED_KEEPS) + ADDED_KEEPS;
            }
        }
    }
    if (isTinted) {
        for (k = 0; k < 3; k++) {
            change[k] /= gain[k];
        }
    }
    if (model->hasNormals && (kind == TEV_BLEND || (tev >> 4 & 15) == TEV_BLEND)) {
        for (k = 0; k < 3; k++) {
            change[k] = dolsqrtf2(change[k]); // such surfaces get their color twice
        }
    }
}

static int changeChannel(int value, f32 change) {
    value = value * change + 0.5f;
    return value > 255 ? 255 : value;
}

// The place of a color in the list, where it is added if it's new.
static int addColor(const u8* color) {
    u32 slot = (color[0] * 0x9E37u ^ color[1] * 0x79B9u ^ color[2] * 0x1F35u ^ color[3] * 0x5A1Bu) & (SLOT_COUNT - 1);
    int number;

    while (colorSlots[slot] != 0) {
        number = colorSlots[slot] - 1;
        if (memcmp(litColors[number], color, 4) == 0) {
            return number;
        }
        slot = (slot + 1) & (SLOT_COUNT - 1);
    }
    if (litCount == COLOR_LIMIT) { // the closest one, as there is no more room
        int best = 0;
        int leastDifference = 0x7FFFFFFF;

        for (number = 0; number < COLOR_LIMIT; number++) {
            int difference = 0;
            int k;

            for (k = 0; k < 4; k++) {
                int step = litColors[number][k] - color[k];

                difference += step * step;
            }
            if (difference < leastDifference) {
                leastDifference = difference;
                best = number;
            }
        }
        return best;
    }
    memcpy(litColors[litCount], color, 4);
    colorSlots[slot] = ++litCount;
    return litCount - 1;
}

static f32 sharedChange[SHARED_LIMIT][3];
static u16 sharedUses[SHARED_LIMIT];

typedef void (*CornerFunc)(const PaintedModel* model, u8* corner, const u8* offsets, const u8* kinds, int texture,
                           int tev);

static int readIndex(const u8* corner, int offset, int kind) {
    return kind == INDEX_16 ? READ16(corner + offset) : corner[offset];
}

static void countCorner(const PaintedModel* model, u8* corner, const u8* offsets, const u8* kinds, int texture,
                        int tev) {
    f32 position[3];
    f32 change[3];
    int index;
    int k;

    if (texture < 0) {
        return;
    }
    readPosition(model, readIndex(corner, offsets[ATTRIBUTE_POSITION], kinds[ATTRIBUTE_POSITION]), position);
    if (position[1] > HIGH_UP) {
        usesHigh[texture]++;
    } else {
        usesLow[texture]++;
    }
    if (model->isShared && kinds[ATTRIBUTE_COLOR] != 0) {
        index = readIndex(corner, offsets[ATTRIBUTE_COLOR], kinds[ATTRIBUTE_COLOR]);
        if (index < SHARED_LIMIT) {
            getColorChange(model, texture, tev, position, change);
            sharedUses[index]++;
            for (k = 0; k < 3; k++) {
                sharedChange[index][k] += change[k];
            }
        }
    }
}

static void lightCorner(const PaintedModel* model, u8* corner, const u8* offsets, const u8* kinds, int texture,
                        int tev) {
    f32 position[3];
    f32 change[3];
    u8 color[4];
    int k;

    if (kinds[ATTRIBUTE_COLOR] != INDEX_16) {
        return;
    }
    readPosition(model, readIndex(corner, offsets[ATTRIBUTE_POSITION], kinds[ATTRIBUTE_POSITION]), position);
    getColorChange(model, texture, tev, position, change);
    readColor(model, READ16(corner + offsets[ATTRIBUTE_COLOR]), color);
    for (k = 0; k < 3; k++) {
        color[k] = changeChannel(color[k], change[k]) & ~3; // fewer different ones; nobody can tell
    }
    write16(corner + offsets[ATTRIBUTE_COLOR], addColor(color));
}

// Goes through the corners of all triangles of a model.
static void forEachCorner(PaintedModel* model, CornerFunc func) {
    u8* display = model->start + READ32(model->start + 16);
    u8* state = model->start + READ32(display + 4);
    int stateCount = READ16(display + 8);
    u8 offsets[ATTRIBUTE_COUNT];
    u8 kinds[ATTRIBUTE_COUNT];
    int cornerSize = 0;
    int texture = -1;
    int tev = 0;
    int i;

    memset(kinds, 0, sizeof(kinds));
    for (; stateCount > 0; stateCount--, state += 16) {
        u32 setting = READ32(state + 4);
        u32 list = READ32(state + 8);

        if (state[0] == STATE_TEXTURE && (setting >> 13 & 7) == 0) {
            texture = setting & 0x1FFF;
            if (texture >= textureCount) {
                texture = -1;
            }
        } else if (state[0] == STATE_VERTEX) {
            cornerSize = 0;
            for (i = 0; i < ATTRIBUTE_COUNT; i++) {
                kinds[i] = setting >> (2 * i) & 3;
                offsets[i] = cornerSize;
                cornerSize += kinds[i] == 0 ? 0 : i > 0 && kinds[i] == INDEX_16 ? 2 : 1;
            }
        } else if (state[0] == STATE_TEV) {
            tev = setting;
        }
        if (list != 0) {
            u8* p = model->start + (s32)list;
            u8* end = p + READ32(state + 12);

            while (p < end) {
                int command = *p++;

                if (command == 0) {
                    continue;
                }
                if (command == 0x61) { // a register of the graphics chip
                    p += 4;
                } else if (command == 0x08) {
                    p += 5;
                } else if (command == 0x10) {
                    p += 4 + 4 * (READ16(p) + 1);
                } else if (command >= 0x80) {
                    int count = READ16(p);

                    for (p += 2; count > 0; count--, p += cornerSize) {
                        func(model, p, offsets, kinds, texture, tev);
                    }
                } else {
                    return; // nothing that the game's stadiums have
                }
            }
        }
    }
}

static BOOL hasShortColorIndices(const PaintedModel* model) {
    const u8* display = model->start + READ32(model->start + 16);
    const u8* state = model->start + READ32(display + 4);
    int stateCount = READ16(display + 8);

    for (; stateCount > 0; stateCount--, state += 16) {
        if (state[0] == STATE_VERTEX && (READ32(state + 4) >> (2 * ATTRIBUTE_COLOR) & 3) == INDEX_8) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL containsWord(const char* text, const char* word) {
    int length = strlen(word);

    for (; *text != '\0'; text++) {
        if (strncmp(text, word, length) == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL isFireName(const char* name) {
    return containsWord(name, "flame") || containsWord(name, "fire") || containsWord(name, "foundry") ||
           containsWord(name, "hot_ball") || containsWord(name, "glass");
}

static void forEachModel(u8* file, void (*func)(PaintedModel* model)) {
    u8* layout = file + READ32(file + FILE_STADIUM_LAYOUT);
    u8* geometry = file + READ32(file + FILE_STADIUM_GEOMETRY);
    u8* descriptors = geometry + READ32(geometry + 16);
    int boneCount = READ16(layout + 6);
    int i;
    int k;

    for (i = 0; i < boneCount; i++) {
        const u8* bone = layout + BONES + i * BONE_SIZE;
        int number = READ16(bone + BONE_MODEL);
        const u8* descriptor = descriptors + 8 * number;
        const u8* header;
        PaintedModel model;

        if (number == NO_MODEL) {
            continue;
        }
        for (k = 0; k < i; k++) {
            if (READ16(layout + BONES + k * BONE_SIZE + BONE_MODEL) == number) {
                break;
            }
        }
        if (k < i) {
            continue; // it stands in more than one place, and has only one set of colors
        }
        model.start = geometry + READ32(descriptor);
        if (READ32(model.start) == 0 || READ32(model.start + 4) == 0 || READ32(model.start + 16) == 0) {
            continue;
        }
        if (READ32(bone) != 0) {
            readMatrix(layout + READ32(bone), model.matrix);
        } else {
            memset(model.matrix, 0, sizeof(model.matrix));
            model.matrix[0][0] = model.matrix[1][1] = model.matrix[2][2] = 1.0f;
        }
        header = model.start + READ_OFFSET(model.start);
        model.positions = model.start + READ_OFFSET(header);
        model.positionType = header[6] >> 4;
        model.positionScale = model.positionType == 4 ? 1.0f : 1.0f / (1 << (header[6] & 15));
        model.colorHeader = model.start + READ_OFFSET(model.start + 4);
        model.colors = model.start + READ_OFFSET(model.colorHeader);
        model.colorCount = READ16(model.colorHeader + 4);
        model.colorType = model.colorHeader[6] >> 4;
        model.isShared = hasShortColorIndices(&model);
        model.isAdded = (READ16(bone + BONE_FLAGS) & BLEND_MASK) == BLEND_ADD;
        model.hasNormals = READ32(model.start + 12) != 0;
        model.isFire = isFireName((const char*)geometry + READ32(descriptor + 4));
        func(&model);
    }
}

static void setColorList(PaintedModel* model, int first, int count) {
    write32(model->colorHeader, (u32)litColors[first] - (u32)model->start);
    write16(model->colorHeader + 4, count);
    model->colorHeader[6] = COLOR_RGBA8 << 4;
    model->colorHeader[7] = 4;
}

static void lightModel(PaintedModel* model) {
    int i;
    int k;

    if (!model->isShared) {
        forEachCorner(model, lightCorner);
        setColorList(model, 0, COLOR_LIMIT);
        return;
    }
    // Each color gets the average light of the places where it is.
    if (model->colorCount > SHARED_LIMIT || litCount + model->colorCount > COLOR_LIMIT) {
        return;
    }
    memset(sharedChange, 0, sizeof(sharedChange));
    memset(sharedUses, 0, sizeof(sharedUses));
    forEachCorner(model, countCorner);
    for (i = 0; i < model->colorCount; i++) {
        u8* color = litColors[litCount + i];

        readColor(model, i, color);
        for (k = 0; k < 3 && sharedUses[i] != 0; k++) {
            color[k] = changeChannel(color[k], sharedChange[i][k] / sharedUses[i]);
        }
    }
    setColorList(model, litCount, model->colorCount);
    litCount += model->colorCount;
}

static void countModel(PaintedModel* model) {
    forEachCorner(model, countCorner);
}

//
// The light on players and moving things
//

static u8 tintChannel(int value, f32 light) {
    return changeChannel(value, light > 1.15f ? 1.15f : light);
}

static void tintLights(void) {
    int i;

    tintedLights = &inputParams[g_d_GameSettings.stadiumLightsRow];
    originalLights = *tintedLights;
    for (i = 0; i < (int)ARRAY_COUNT(tintedLights->lights); i++) {
        tintedLights->lights[i].r = tintChannel(tintedLights->lights[i].r, currentLook->fieldLight[0]);
        tintedLights->lights[i].g = tintChannel(tintedLights->lights[i].g, currentLook->fieldLight[1]);
        tintedLights->lights[i].b = tintChannel(tintedLights->lights[i].b, currentLook->fieldLight[2]);
    }
    tintedLights->ambient.r =
        tintChannel(tintedLights->ambient.r, 0.5f * (currentLook->fieldLight[0] + currentLook->aroundLight[0]));
    tintedLights->ambient.g =
        tintChannel(tintedLights->ambient.g, 0.5f * (currentLook->fieldLight[1] + currentLook->aroundLight[1]));
    tintedLights->ambient.b =
        tintChannel(tintedLights->ambient.b, 0.5f * (currentLook->fieldLight[2] + currentLook->aroundLight[2]));
}

void stadiumLooks_unload(void) {
    if (tintedLights != NULL) {
        *tintedLights = originalLights;
        tintedLights = NULL;
    }
    currentLook = NULL;
}

void stadiumLooks_paint(void* data) {
    u8* file = data;
    int stadium = newParks_getStadium();
    int look = newParks_getLook();
    int i;
    int k;

    stadiumLooks_unload();
    if (look == STADIUM_LOOK_ORIGINAL) {
        return;
    }
    if (stadium > STADIUM_ID_TOY_FIELD) {
        stadium--; // the list has no Toy Field
    }
    currentLook = &stadiumLooks[stadium][look - 1];
    currentClouds = &stadiumClouds[stadium];
    for (k = 0; k < 3; k++) {
        gain[k] = currentLook->aroundLight[k] > currentLook->fieldLight[k] ? currentLook->aroundLight[k]
                                                                           : currentLook->fieldLight[k];
        if (gain[k] < 1.0f) {
            gain[k] = 1.0f;
        }
    }
    findTextures(file);
    forEachModel(file, countModel);
    for (i = 0; i < textureCount; i++) {
        if (usesHigh[i] > usesLow[i]) {
            textureFlags[i] |= TEXTURE_HIGH;
        }
    }
    litCount = 0;
    memset(colorSlots, 0, sizeof(colorSlots));
    forEachModel(file, lightModel);
    paintTextures();
    DCStoreRange(litColors, sizeof(litColors));
    DCStoreRange(file, READ32(file + FILE_SUN_TEXTURES));
    tintLights();
}
