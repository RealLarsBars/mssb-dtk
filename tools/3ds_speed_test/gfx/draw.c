// Tells the 3DS's graphics chip what the registers of the GameCube's say, as far as it changed, and then to draw a shape.
// The order of the words and what the chip needs around a drawing follow CitroGX (MIT license, github.com/EstebanPdN/CitroGX)
// and the SDK for the 3DS.
#include "mesh.h"

Arena arenas[ARENAS];
u32* gfxWords;
static u32 *wordsStart, *wordsEnd;
GfxCounts gfxCounts;
u32 pictureNumber;
BOOL isFull, isMeshFull; // the pictures or the shapes take all the room
void gfx_forgetTextures(void);
void gfx_finishMoves(void);
void gfx_forgetMeshes(void);
static BOOL isDrawing; // between the start and the end of a picture, with memory for it
static u32 chipBase;   // all memory for shapes is counted from here
Arena* pictureArena;
Arena keptArena;
BOOL canJump;

void OSReport(const char*, ...);
void gfx_unknown(const char* what, u32 value) {
    static const char* said[64];
    static u32 values[64];
    static u32 count;
    u32 i;

    gfxCounts.unknown++;
    for (i = 0; i < count; i++) {
        if (said[i] == what && values[i] == value) return;
    }
    if (count < 64) {
        said[count] = what, values[count++] = value;
        OSReport("graphics: %s (%x)\n", what, value);
    }
}
void* takeMemory(Arena* arena, u32 size, u32 alignment) {
    u32 at = (arena->used + alignment - 1) & ~(alignment - 1);

    if (arena->start == NULL || at + size > arena->size) return NULL;
    arena->used = at + size;
    return arena->start + at;
}

// ---- Uniforms, by their places in program.v.pica
enum { U_PROJECTION = 0, U_VIEW = 4, U_NORMALS = 7, U_FIRST = 10, U_SECOND = 12, U_THIRD = 14, U_MATERIAL = 16 };
enum { B_LIT = 1, B_COLOR = 2, B_SECOND = 4, B_FROM_NORMAL = 8, B_FROM_PLACE = 16, B_FROM_FIRST = 32, B_THIRD = 64, B_THIRD_FROM_FIRST = 128, B_THIRD_FROM_PLACE = 256 };
#define XF(at) (*(f32*)&xfReg[at])

static void startUniforms(u32 first, u32 rows) {
    put(first | 0x80000000), put(0x2C0 | 0xF0000);
}
static inline u32 finiteWord(f32 f) { // the chip stops at a number that isn't finite, and its own go to 2^63
    u32 i = floatWord(f);

    return (i >> 23 & 255) >= 190 ? 0 : i;
}
static void putRows(u32 first, const f32 (*rows)[4], u32 count) {
    u32 i;

    putRegister(0x2C0, first | 0x80000000);
    put(finiteWord(rows[0][3]));
    put(0x2C1 | 0xF0000 | (count * 4 - 1) << 20);
    put(finiteWord(rows[0][2])), put(finiteWord(rows[0][1])), put(finiteWord(rows[0][0]));
    for (i = 1; i < count; i++) {
        put(finiteWord(rows[i][3])), put(finiteWord(rows[i][2])), put(finiteWord(rows[i][1])), put(finiteWord(rows[i][0]));
    }
    put(0); // an even number of words
}
static u32 float24(f32 f) {
    u32 i = floatWord(f);
    s32 exponent = (s32)(i >> 23 & 255) - 127 + 63;

    if (exponent < 0 || exponent > 126) return i >> 31 << 23;
    return i >> 31 << 23 | (u32)exponent << 16 | (i & 0x7FFFFF) >> 7;
}

// ---- State
typedef struct Shape {
    u32 flags;
    u32 place, colors, list, indices;
    u32 placeBytes, colorBytes;
    f32 placeScale, normalScale, firstScale, secondScale;
} Shape;
static struct {
    u32 format;              // of the corners
    u32 place, colors;
    f32 placeScale, normalScale, firstScale, secondScale, pictureScale[3][2];
    u32 bools, lights;
    Combiner* combiner;
    Texture* texture[3];
    u32 textureMode[3];
    u32 constants[6], constantCount;
    u32 units;
    u32 normalMatrix;        // the lit shapes need it, so it can be late
} told;

BOOL isForShadows;

static void tellView(void) {
    f32 rows[4][4], x[4] = { 0 }, y[4] = { 0 }, z[4] = { 0 }, w[4] = { 0 };
    f32 scaleX = XF(0x101A), scaleY = XF(0x101B), scaleZ = XF(0x101C), offsetX = XF(0x101D) - 342.0f, offsetY = XF(0x101E) - 342.0f, offsetZ = XF(0x101F);
    f32 across, acrossStart, up, upStart;
    u32 i, top, bottom;
    s32 x0, y0, x1, y1;

    if (xfReg[0x1026] == 0) { // things get smaller with the distance
        x[0] = XF(0x1020), x[2] = XF(0x1021), y[1] = XF(0x1022), y[2] = XF(0x1023), z[2] = XF(0x1024), z[3] = XF(0x1025), w[2] = -1.0f;
    } else {
        x[0] = XF(0x1020), x[3] = XF(0x1021), y[1] = XF(0x1022), y[3] = XF(0x1023), z[2] = XF(0x1024), z[3] = XF(0x1025), w[3] = 1.0f;
    }
    top = bpReg[0x20], bottom = bpReg[0x21];
    if (isForShadows) { // all that the game draws for it to all of a square, which isn't turned
        for (i = 0; i < 4; i++) rows[0][i] = x[i], rows[1][i] = y[i], rows[2][i] = z[i], rows[3][i] = w[i];
        putRows(U_PROJECTION, rows, 4);
        putRegister(0x04D, float24(scaleZ / 16777216.0f));
        putRegister(0x04E, float24(offsetZ / 16777216.0f));
        putRegister(0x065, 3);
        putRegister(0x066, 1 | 1 << 16); // its edge stays clear: it is what everything farther away shows
        putRegister(0x067, (SHADOW_SIDE - 2) | (SHADOW_SIDE - 2) << 16);
        return;
    }
    // The game's 640 by 448 dots go to 320 by 240 in the middle of the 3DS's 400, and its screen is turned
    across = scaleX / 400.0f, acrossStart = (offsetX / 2.0f + 40.0f) / 200.0f - 1.0f;
    up = -scaleY / 224.0f, upStart = 1.0f - offsetY / 224.0f;
    for (i = 0; i < 4; i++) {
        rows[0][i] = up * y[i] + upStart * w[i];
        rows[1][i] = -(across * x[i] + acrossStart * w[i]);
        rows[2][i] = z[i];
        rows[3][i] = w[i];
    }
    putRows(U_PROJECTION, rows, 4);
    putRegister(0x04D, float24(scaleZ / 16777216.0f));
    putRegister(0x04E, float24(offsetZ / 16777216.0f));
    x0 = ((s32)(top >> 12 & 0x7FF) - 342) / 2 + 40, y0 = ((s32)(top & 0x7FF) - 342) * 240 / 448;
    x1 = ((s32)(bottom >> 12 & 0x7FF) - 341) / 2 + 40, y1 = ((s32)(bottom & 0x7FF) - 341) * 240 / 448;
    if (x0 < 40) x0 = 40;
    if (y0 < 0) y0 = 0;
    if (x0 > 359) x0 = 359;
    if (y0 > 239) y0 = 239;
    if (x1 > 360) x1 = 360;
    if (y1 > 240) y1 = 240;
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    putRegister(0x065, 3);
    putRegister(0x066, (240 - y1) | (400 - x1) << 16);
    putRegister(0x067, (239 - y0) | (399 - x0) << 16);
}

static void tellBlending(void) {
    static const u8 compares[8] = { 0, 4, 2, 5, 6, 3, 7, 1 };
    // The last two go by how solid the screen is. The GameCube's doesn't keep that, so it counts as all: 1 and 0
    static const u8 from[8] = { 0, 1, 4, 5, 6, 7, 1, 0 }, onto[8] = { 0, 1, 2, 3, 6, 7, 1, 0 };
    u32 mode = bpReg[0x41], depth = bpReg[0x40], alpha = bpReg[0xF3], first = alpha >> 16 & 7, second = alpha >> 19 & 7, cull = bpReg[0] >> 14 & 3;
    u32 source = 1, target = 0, equation = 0, mask;

    if (mode & 0x800) { // what is there less the new
        equation = 2, source = 1, target = 1;
    } else if (mode & 1) {
        source = from[mode >> 8 & 7], target = onto[mode >> 5 & 7];
    } else if (mode & 2) {
        gfx_unknown("a logic operation", mode >> 12 & 15);
    }
    putRegister(0x101, equation | equation << 8 | source << 16 | target << 20 | source << 24 | target << 28);
    if (first == 7 && second == 7) {
        putRegister(0x104, 0);
    } else if (first == 7) {
        putRegister(0x104, 1 | compares[second] << 4 | (alpha >> 8 & 255) << 8);
    } else {
        if (second != 7 && (alpha >> 22 & 3) == 0 && second != first) gfx_unknown("two limits for what is clear", alpha);
        if (second == 7 && (alpha >> 22 & 3) == 1) putRegister(0x104, 0);
        else putRegister(0x104, 1 | compares[first] << 4 | (alpha & 255) << 8);
    }
    mask = (mode & 8 ? 0x700 : 0) | (mode & 16 ? 0x800 : 0) | ((depth & 0x11) == 0x11 ? 0x1000 : 0);
    if (isForShadows) mask = 0xF00, depth = 0; // all lie on the ground
    putRegister(0x107, (depth & 1) | compares[depth & 1 ? depth >> 1 & 7 : 7] << 4 | mask);
    putRegister(0x040, cull == 0 ? 0 : cull == 1 ? 1 : 2);
    if (cull == 3) gfx_unknown("shapes that don't show", cull);
}

static void tellStages(Combiner* c) {
    static const u16 places[6] = { 0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8 };
    static u32 stagesTold;
    u32 i;

    if (told.combiner == NULL) stagesTold = 6;
    for (i = 0; i < c->stages; i++) {
        put(c->source[i]), put(inARow(places[i], 3)), put(c->operand[i]), put(c->function[i]);
        putRegister(places[i] + 4, c->scale[i]);
    }
    for (; i < stagesTold; i++) { // the rest only hands on
        put(0x000F000F), put(inARow(places[i], 3)), put(0), put(0);
        putRegister(places[i] + 4, 0);
    }
    stagesTold = c->stages;
    putPart(0x0E0, 2, c->update);
    told.combiner = c;
}
static u32 constantsOf(u32 code) { // as part() in combine.c reads them
    if (code >= ONE_COLOR) return 0;
    if (code >= 48) return 1 << (4 + code - 48);
    if (code >= 32) return 1 << ((code - 32) & 3);
    if (code >= 16 || code == 0) return 0;
    return code >= 8 ? 1 << (4 + code - 8) : 1 << (code - 1);
}
static void tellConstants(const Combiner* c) {
    static const u16 places[6] = { 0xC3, 0xCB, 0xD3, 0xDB, 0xF3, 0xFB };
    u32 i;

    if (recording.isOn) {
        u32 used = constantsOf(c->bufferRgb) | constantsOf(c->bufferAlpha);

        for (i = 0; i < c->stages; i++) used |= constantsOf(c->rgb[i]) | constantsOf(c->alpha[i]);
        used &= ~recording.constantsSet & ~recording.inherited;
        for (i = 0; i < 8; i++) {
            if (used >> i & 1) memcpy(recording.constants[i], i < 4 ? tevConstant[i] : tevColor[i - 4], 8);
        }
        recording.inherited |= used;
    }
    for (i = 0; i < c->stages; i++) {
        if (c->rgb[i] | c->alpha[i]) putRegister(places[i], constantColor(c->rgb[i], c->alpha[i]));
    }
    if (c->bufferRgb | c->bufferAlpha) putRegister(0x0FD, constantColor(c->bufferRgb, c->bufferAlpha));
}

static Texture blank; // clear, for this picture
static BOOL tellTextures(const Combiner* c) { // TRUE: another part of a picture counts as all of it
    static const u16 borders[3] = { 0x81, 0x91, 0x99 }, kinds[3] = { 0x8E, 0x96, 0x9E };
    static const u8 wraps[4] = { 0, 2, 3, 2 };
    BOOL isNewScale = FALSE, isNew = FALSE;
    u32 i, units = 0;

    for (i = 0; i < c->units; i++) {
        Texture* tex = getTexture(c->map[i]);
        u32 at = 0x80 + (c->map[i] & 3) + (c->map[i] > 3 ? 0x20 : 0), mode = bpReg[at], words;

        if (tex != NULL && recording.isOn) {
            gfx_noteTexture(tex);
            if (!(recording.written[(at + 0x14) >> 5] >> ((at + 0x14) & 31) & 1) && !(recording.oldPictures >> c->map[i] & 1)) {
                recording.oldPictures |= 1 << c->map[i], recording.pictures[c->map[i]] = pictureRegisters(c->map[i]);
            }
        }
        if (tex == NULL || tex->words[1] == 0) { // not there yet. The chip mustn't read from a unit that is off
            recording.isOn = FALSE;
            gfxCounts.blanks++;
            if (blank.words[1] == 0) continue;
            tex = &blank;
        }
        units |= 1 << i;
        mode &= 0xFF;
        if (tex == told.texture[i] && mode == told.textureMode[i]) continue;
        if ((tex->scaleS != told.pictureScale[i][0] || tex->scaleT != told.pictureScale[i][1])) {
            told.pictureScale[i][0] = tex->scaleS, told.pictureScale[i][1] = tex->scaleT;
            isNewScale = TRUE;
        }
        words = (mode >> 4 & 1) << 1 | (mode >> 7 & 1) << 2 | wraps[mode & 3] << 12 | wraps[mode >> 2 & 3] << 8 | (tex->levels > 1 && (mode >> 5 & 3) == 2 ? 1 << 24 : 0);
        put(tex->words[0]), put(inARow(borders[i] + 1, 4)), put(words), put(tex->lod), put(tex->words[1]), put(0);
        putRegister(kinds[i], tex->words[2]);
        told.texture[i] = tex, told.textureMode[i] = mode;
        isNew = TRUE;
    }
    if (units != told.units || isNew) {
        // it has to forget what it holds of the pictures before
        putRegister(0x080, units | 0x1000 | (isNew ? 0x10000 : 0));
        told.units = units;
    }
    return isNewScale;
}

static u32 secondList(void) { // where the second picture's places come from
    const Combiner* c = gfx_changes & GFX_TEV || told.combiner == NULL ? getCombiner() : told.combiner;
    u32 i, source;

    for (i = 1; i < c->units; i++) {
        source = xfReg[0x1040 + c->coordinate[i]] >> 7 & 31;
        if (source > 6) return AT_FIRST + source - 5;
    }
    return AT_SECOND;
}

static void writeCoordinate(u32 which, u32 setup, u32 post, u32 index, f32 scale, const f32* size) {
    u32 source = setup >> 7 & 31, row, i, k;
    const f32(*m)[4] = (const f32(*)[4]) & xfReg[index * 4];
    f32 first[3][4], out[2][4];

    for (i = 0; i < 3; i++) {
        for (k = 0; k < 4; k++) first[i][k] = i < 2 || setup & 2 ? m[i][k] : 0.0f;
    }
    if (!(setup & 2)) first[2][3] = 1.0f;
    if (source >= 5) { // it is s, t, 1, 1
        for (i = 0; i < 3; i++) first[i][3] += first[i][2], first[i][2] = 0.0f;
    }
    if (xfReg[0x1012] & 1) {
        const f32(*p)[4];

        row = post & 63;
        p = (const f32(*)[4]) & xfReg[0x500 + row * 4];
        if (post & 0x100) { // each at the same length: a matrix of normals has the same scale for all
            f32 length = first[0][0] * first[0][0] + first[0][1] * first[0][1] + first[0][2] * first[0][2];

            if (length > 0.0f) {
                length = 1.0f / __builtin_sqrtf(length);
                for (i = 0; i < 3; i++) for (k = 0; k < 4; k++) first[i][k] *= length;
            }
        }
        for (i = 0; i < 2; i++) {
            for (k = 0; k < 4; k++) out[i][k] = p[i][0] * first[0][k] + p[i][1] * first[1][k] + p[i][2] * first[2][k];
            out[i][3] += p[i][3];
        }
    } else {
        memcpy(out, first, sizeof(out));
    }
    for (k = 0; k < 4; k++) {
        f32 by = k < 3 ? scale : 1.0f;

        out[0][k] *= by * size[0];
        out[1][k] *= -by * size[1]; // the 3DS counts from the bottom
    }
    out[1][3] += 1.0f;
    putRows(U_FIRST + 2 * which, (const f32(*)[4])out, 2);
}
static void tellCoordinate(u32 which, u32 coordinate, const Shape* shape, u32* bools) {
    u32 setup = xfReg[0x1040 + coordinate], source = setup >> 7 & 31;
    u32 index = coordinate < 4 ? xfReg[0x1018] >> (6 + 6 * coordinate) & 63 : xfReg[0x1019] >> (6 * (coordinate - 4)) & 63;
    f32 scale;

    if ((setup >> 4 & 7) != 0) gfx_unknown("colors as places on a picture", setup);
    if (source >= 5) {
        scale = source == 5 ? shape->firstScale : shape->secondScale;
        if (which == 0 ? source != 5 : source > 6 && source - 5 + AT_FIRST != secondList()) gfx_unknown("places on a picture from another list", source << 8 | which);
        if (source == 5 && which != 0) *bools |= which == 1 ? B_FROM_FIRST : B_THIRD_FROM_FIRST;
    } else {
        *bools |= source == 1 ? B_FROM_NORMAL : which == 2 ? B_THIRD_FROM_PLACE : B_FROM_PLACE;
        scale = source == 1 ? shape->normalScale : shape->placeScale;
        if (which == 0 || (which == 2 && source != 0)) gfx_unknown("another picture than the second placed by", source);
        if (source > 1) gfx_unknown("places on a picture from", source);
        if (recording.isOn) gfx_notePatch(PATCH_COORDINATE, scale, which, coordinate, told.pictureScale[which]);
    }
    writeCoordinate(which, setup, xfReg[0x1050 + coordinate], index, scale, told.pictureScale[which]);
}

static void tellPlaceMatrix(f32 scale) {
    const f32* m = (const f32*)&xfReg[(xfReg[0x1018] & 63) * 4];
    f32 rows[3][4];
    u32 i;

    if (recording.isOn) gfx_notePatch(PATCH_PLACE, scale, 0, 0, NULL);

    for (i = 0; i < 3; i++, m += 4) rows[i][0] = m[0] * scale, rows[i][1] = m[1] * scale, rows[i][2] = m[2] * scale, rows[i][3] = m[3];
    putRows(U_VIEW, (const f32(*)[4])rows, 3);
}
static void tellNormalMatrix(f32 scale) {
    const f32* m = (const f32*)&xfReg[0x400 + (xfReg[0x1018] & 63) * 3];
    f32 rows[3][4];
    u32 i;

    if (recording.isOn) gfx_notePatch(PATCH_NORMAL, scale, 0, 0, NULL);

    for (i = 0; i < 3; i++, m += 3) rows[i][0] = m[0] * scale, rows[i][1] = m[1] * scale, rows[i][2] = m[2] * scale, rows[i][3] = 0.0f;
    putRows(U_NORMALS, (const f32(*)[4])rows, 3);
}
static void colorRow(f32* out, u32 color) {
    out[0] = (color >> 24) / 255.0f, out[1] = (color >> 16 & 255) / 255.0f, out[2] = (color >> 8 & 255) / 255.0f, out[3] = (color & 255) / 255.0f;
}
static void tellLights(u32 control) {
    f32 rows[10][4];
    u32 mask = (control >> 2 & 15) | (control >> 11 & 15) << 4, i, count = 0;

    if (recording.isOn) gfx_notePatch(PATCH_LIGHTS, 0.0f, 0, 0, NULL);
    colorRow(rows[0], xfReg[0x100C]);
    colorRow(rows[1], xfReg[0x100A]);
    rows[1][3] = 1.0f;
    if (control & 2) {
        for (i = 0; i < 8; i++) {
            const u32* light = &xfReg[0x600 + i * 16];

            if (!(mask >> i & 1)) continue;
            if (count == 4) {
                gfx_unknown("more than 4 lights", mask);
                break;
            }
            if (*(f32*)&light[7] != 1.0f || light[8] << 1 || light[9] << 1) gfx_unknown("lights that fade", i);
            rows[2 + count * 2][0] = *(f32*)&light[10], rows[2 + count * 2][1] = *(f32*)&light[11], rows[2 + count * 2][2] = *(f32*)&light[12], rows[2 + count * 2][3] = 1.0f;
            colorRow(rows[3 + count * 2], light[3]);
            count++;
        }
        if (count != 0 && (control >> 7 & 3) != 2) gfx_unknown("light from behind", control);
    }
    putRows(U_MATERIAL, (const f32(*)[4])rows, 2 + count * 2);
    told.lights = count;
    if (count != 0) putRegister(0x2B1, (count - 1) | 0 << 8 | 2 << 16);
}

static void tellCorners(const Shape* shape) {
    enum { BYTES = 0, COLORS = 1, SHORTS = 2, FLOATS = 3 };
    u32 flags = shape->flags & 255, format, missing = 0, order0 = 0, order1 = 0, parts0 = 1, parts1 = 0;
    u32 place = shape->place - chipBase, colors = shape->colors - chipBase, i;
    static const f32 otherwise[5] = { 0.0f, 0.0f, 255.0f, 0.0f, 0.0f };

    if (flags == told.format) {
        if (place != told.place) putRegister(0x203, place);
        if (!(flags & IN_ONE) && shape->colorBytes != 0 && colors != told.colors) putRegister(0x206, colors);
        told.place = place, told.colors = colors;
        return;
    }
    told.format = flags, told.place = place, told.colors = colors;
    if (flags & IN_ONE) { // place, color and where on the picture, in one row: each row's length has to be the sum of its parts
        put(FLOATS | 2 << 2 | (COLORS | 3 << 2) << 8 | (FLOATS | 1 << 2) << 12), put(inARow(0x201, 8));
        put(18 << 16 | 4u << 28);
        put(place), put(0x320), put(shape->placeBytes << 16 | 3u << 28);
        put(0), put(0), put(0);
        put(0);
        missing = 18;
    } else {
    format = flags & WIDE_PLACE ? FLOATS | 2 << 2 : SHORTS | 3 << 2;
    if (flags & HAS_NORMAL) format |= (BYTES | 3 << 2) << 4, order0 |= 1 << 4 * parts0++; else missing |= 2;
    if (flags & HAS_COLOR) format |= (COLORS | 3 << 2) << 8, order1 |= 2 << 4 * parts1++; else missing |= 4;
    if (flags & HAS_FIRST) format |= ((flags & WIDE_FIRST ? FLOATS : SHORTS) | 1 << 2) << 12, order1 |= 3 << 4 * parts1++; else missing |= 8;
    if (flags & HAS_SECOND) format |= ((flags & WIDE_SECOND ? FLOATS : SHORTS) | 1 << 2) << 16, order1 |= 4 << 4 * parts1++; else missing |= 16;
    put(format), put(inARow(0x201, 8));
    put(missing << 16 | 4u << 28);
    put(place), put(order0), put(shape->placeBytes << 16 | parts0 << 28);
    put(parts1 ? colors : 0), put(order1), put(parts1 ? shape->colorBytes << 16 | parts1 << 28 : 0);
    put(0);
    }
    for (i = 1; i < 5; i++) {
        if (missing >> i & 1) {
            u32 x = float24(otherwise[i]), w = float24(i == 2 ? 255.0f : 1.0f);

            putRegister(0x232, i);
            put(w << 8 | x >> 16), put(inARow(0x233, 3)), put(x << 16 | x >> 8), put(x << 24 | x);
        }
    }
}

// Everything that changed, then the shape
static void drawShape(const Shape* shape) {
    u32 changes = gfx_changes, bools = 0, control = xfReg[0x100E];
    Combiner* combiner = told.combiner;

    if (wordsEnd - gfxWords < 400) {
        gfxCounts.lost++;
        return;
    }
    gfx_changes = 0;
    if (changes & GFX_VIEW) tellView();
    if (changes & GFX_BLEND) tellBlending();
    if (changes & GFX_TEV) {
        combiner = getCombiner();
        if (combiner != told.combiner) {
            tellStages(combiner);
            changes |= GFX_TEV_COLORS | GFX_TEXTURES | GFX_TEXTURE_MATRIX;
        }
    }
    if ((changes & GFX_TEV_COLORS) || combiner->hasOneColor) tellConstants(combiner);
    if ((changes & GFX_TEXTURES) && tellTextures(combiner)) changes |= GFX_TEXTURE_MATRIX;
    if ((changes & GFX_POSITION_MATRIX) || shape->placeScale != told.placeScale) tellPlaceMatrix(shape->placeScale);
    if (changes & GFX_LIGHTS) tellLights(control);
    if (changes & GFX_NORMAL_MATRIX) told.normalMatrix = TRUE;
    if ((control & 2) && (shape->flags & HAS_NORMAL)) {
        bools |= B_LIT;
        if (told.normalMatrix || shape->normalScale != told.normalScale) {
            tellNormalMatrix(shape->normalScale);
            told.normalMatrix = FALSE;
            told.normalScale = shape->normalScale;
        }
    }
    if ((control & 1) && (shape->flags & HAS_COLOR)) bools |= B_COLOR;
    if (combiner->units > 1) bools |= B_SECOND;
    if (combiner->units > 2) bools |= B_THIRD;
    if (changes & GFX_TEXTURE_MATRIX || shape->firstScale != told.firstScale || shape->secondScale != told.secondScale || shape->placeScale != told.placeScale) {
        u32 sources = 0;

        if (combiner->units > 0) tellCoordinate(0, combiner->coordinate[0], shape, &sources);
        if (combiner->units > 1) tellCoordinate(1, combiner->coordinate[1], shape, &sources);
        if (combiner->units > 2) tellCoordinate(2, combiner->coordinate[2], shape, &sources);
        bools |= sources;
        told.firstScale = shape->firstScale, told.secondScale = shape->secondScale;
    } else {
        bools |= told.bools & (B_FROM_NORMAL | B_FROM_PLACE | B_FROM_FIRST | B_THIRD_FROM_FIRST | B_THIRD_FROM_PLACE);
    }
    told.placeScale = shape->placeScale;
    if (bools != told.bools) {
        putRegister(0x2B0, 0x7FFF0000 | bools);
        told.bools = bools;
    }
    tellCorners(shape);
    putPart(0x25E, 2, 0x300);
    putRegister(0x25F, 1);
    putRegister(0x227, 0x80000000 | (shape->list - chipBase));
    putRegister(0x228, shape->indices);
    putRegister(0x22A, 0);
    putPart(0x229, 2, 0x100);
    putPart(0x253, 2, 0x100);
    putPart(0x245, 1, 0);
    putRegister(0x22F, 1);
    putPart(0x245, 1, 1);
    putPart(0x229, 2, 0);
    putPart(0x253, 2, 0);
    putRegister(0x231, 1);
    putPart(0x25E, 8, 0);
    putPart(0x25E, 8, 0);
    gfxCounts.draws++;
    gfxCounts.triangles += shape->indices / 3;
}

// ---- Shapes that are new in each picture are collected until something changes
#define LOOSE_BYTES 24 // place, color, and where on the picture
static u32 *looseCorners, *looseNext, *looseEnd;
static u16 *looseList, *looseListNext, *looseListEnd;
static u32 looseCount;

static BOOL startLoose(void) {
    looseCorners = takeMemory(pictureArena, 1024 * LOOSE_BYTES, 16);
    looseList = takeMemory(pictureArena, 2048 * 2, 16);
    if (looseCorners == NULL || looseList == NULL) {
        looseCorners = NULL;
        return FALSE;
    }
    looseNext = looseCorners, looseEnd = looseCorners + 1024 * LOOSE_BYTES / 4;
    looseListNext = looseList, looseListEnd = looseList + 2048;
    looseCount = 0;
    return TRUE;
}
static u16* looseFrom; // the first of those that aren't drawn yet
static u32 looseFlags;

void gfx_endShapes(void) {
    if (looseFrom != NULL && looseListNext != looseFrom) {
        Shape shape;
        u32 start = physicalOf(pictureArena, looseCorners);

        shape.flags = HAS_COLOR | HAS_FIRST | WIDE_PLACE | WIDE_FIRST | IN_ONE | looseFlags;
        shape.place = start, shape.colors = start + 12;
        shape.placeBytes = shape.colorBytes = LOOSE_BYTES;
        shape.list = physicalOf(pictureArena, looseFrom), shape.indices = looseListNext - looseFrom;
        shape.placeScale = shape.normalScale = shape.firstScale = shape.secondScale = 1.0f;
        looseFrom = NULL;
        drawShape(&shape);
    }
    looseFrom = NULL;
}

static f32 loosePart(const u8* from, u32 form, u32 i, f32 scale) {
    switch (form) {
    case 0: return from[i] * scale;
    case 1: return ((s8*)from)[i] * scale;
    case 2: return (from[i * 2] << 8 | from[i * 2 + 1]) * scale;
    case 3: return (s16)(from[i * 2] << 8 | from[i * 2 + 1]) * scale;
    default: {
        union { u32 w; f32 f; } u;
        u.w = ((LooseWord*)from)[i].v;
        return u.f;
    }
    }
}

// The game's flat pictures say by how many dots their coordinates count, and for the letters that isn't the size of the picture
static BOOL hasSizes;
static BOOL otherSizes(f32* s, f32* t) {
    u32 map = bpReg[0x28] & 7, size = bpReg[0x88 + (map & 3) + (map > 3 ? 0x20 : 0)], width = (size & 1023) + 1, height = (size >> 10 & 1023) + 1;
    u32 forWidth = (bpReg[0x30] & 0xFFFF) + 1, forHeight = (bpReg[0x31] & 0xFFFF) + 1;

    if (!hasSizes || (width == forWidth && height == forHeight)) return FALSE;
    *s = (f32)forWidth / width, *t = (f32)forHeight / height;
    return TRUE;
}

// One shape whose corners are read one by one. Returns where it ends.
static const u8* looseShape(const u8* list) {
    static Layout layout;
    static u32 layoutKey[6];
    static BOOL isPlain; // the usual kind: three numbers, a color, two numbers
    f32 timesS = 1.0f, timesT = 1.0f;
    u32 kind = *list & 0xF8, format = *list & 7, count = list[1] << 8 | list[2], i, k;
    const u8* end;

    list += 3;
    if (layoutKey[0] != cpReg[0x50] || layoutKey[1] != cpReg[0x60] || layoutKey[2] != cpReg[0x70 + format] || layoutKey[3] != cpReg[0x80 + format] || layoutKey[4] != cpReg[0x90 + format]
        || (cpReg[0x50] & 0x15400) || (cpReg[0x60] & 0xAAAA)) { // it can be another list by now
        readLayout(&layout, format);
        layoutKey[0] = cpReg[0x50], layoutKey[1] = cpReg[0x60], layoutKey[2] = cpReg[0x70 + format], layoutKey[3] = cpReg[0x80 + format], layoutKey[4] = cpReg[0x90 + format];
        isPlain = layout.skip == 0 && layout.bytes == LOOSE_BYTES;
        for (k = 0; k < AT_SECOND && isPlain; k++) {
            const Attribute* part = &layout.parts[k];

            if (k == AT_PLACE) isPlain = part->how == 1 && part->form == 4 && part->count == 3;
            else if (k == AT_COLOR) isPlain = part->how == 1 && part->form == 5;
            else if (k == AT_FIRST) isPlain = part->how == 1 && part->form == 4 && part->count == 2;
            else isPlain = part->how == 0;
        }
    }
    end = list + count * layout.bytes;
    if (!isDrawing || count < 3) return end;
    if (kind >= 0xA8) {
        gfx_unknown("lines or dots", kind);
        return end;
    }
    if (looseCorners == NULL || looseNext + count * (LOOSE_BYTES / 4) > looseEnd || looseListNext + count * 3 > looseListEnd) {
        gfx_endShapes();
        if (!startLoose() || looseNext + count * (LOOSE_BYTES / 4) > looseEnd) {
            gfxCounts.lost++;
            return end;
        }
    }
    if (looseFrom == NULL) looseFrom = looseListNext;
    if (!otherSizes(&timesS, &timesT) && isPlain) {
        const LooseWord* from = (const LooseWord*)list;
        u32* to = looseNext;

#define FINITE(w) (((w) >> 23 & 255) >= 190 ? 0 : reversed(w))
        for (i = count; i != 0; i--, from += 6, to += 6) {
            u32 x = from[0].v, y = from[1].v, z = from[2].v, color = from[3].v, s = from[4].v, t = from[5].v;

            to[0] = FINITE(x), to[1] = FINITE(y), to[2] = FINITE(z), to[3] = color, to[4] = FINITE(s), to[5] = FINITE(t);
        }
        looseNext = to;
    } else for (i = 0; i < count; i++) {
        const u8* at = list + layout.skip;
        f32 values[2] = { 0.0f, 0.0f };
        u32 color = 0xFFFFFFFF;

        list += layout.bytes;
        for (k = 0; k < AT_SECOND; k++) {
            const Attribute* part = &layout.parts[k];
            const u8* from = at;

            if (part->how == 0) continue;
            at += part->bytes;
            if (part->how != 1) from = part->data + (part->how == 2 ? *from : from[0] << 8 | from[1]) * part->step;
            if (k == AT_PLACE) {
                looseNext[0] = reversed(finiteWord(loosePart(from, part->form, 0, part->scale)));
                looseNext[1] = reversed(finiteWord(loosePart(from, part->form, 1, part->scale)));
                looseNext[2] = part->count == 3 ? reversed(finiteWord(loosePart(from, part->form, 2, part->scale))) : 0;
            } else if (k == AT_COLOR) {
                color = readColor(from, part->form);
            } else if (k == AT_FIRST) {
                values[0] = loosePart(from, part->form, 0, part->scale);
                if (part->count == 2) values[1] = loosePart(from, part->form, 1, part->scale);
            }
        }
        looseNext[3] = color;
        looseNext[4] = reversed(finiteWord(values[0] * timesS)), looseNext[5] = reversed(finiteWord(values[1] * timesT));
        looseNext += LOOSE_BYTES / 4;
    }
#define SWAPPED(n) ((u16)__builtin_bswap16(looseCount + (n)))
#define TRIANGLE(a, b, c) (looseListNext[0] = SWAPPED(a), looseListNext[1] = SWAPPED(b), looseListNext[2] = SWAPPED(c), looseListNext += 3)
    switch (kind) {
    case 0x80: case 0x88: for (i = 0; i + 3 < count; i += 4) TRIANGLE(i, i + 1, i + 2), TRIANGLE(i, i + 2, i + 3); break;
    case 0x90: for (i = 0; i + 2 < count; i += 3) TRIANGLE(i, i + 1, i + 2); break;
    case 0x98: for (i = 0; i + 2 < count; i++) TRIANGLE(i + (i & 1), i + 1 - (i & 1), i + 2); break;
    case 0xA0: for (i = 1; i + 1 < count; i++) TRIANGLE(0, i, i + 1); break;
    }
    looseCount += count;
    gfxCounts.shapes++;
    return end;
}

void drawMesh(const Mesh* mesh) {
    Shape shape;

    if (recording.isOn) gfx_noteMesh((Mesh*)mesh);
    if (mesh->indices == 0) return;
    shape.flags = mesh->flags;
    shape.place = mesh->place, shape.colors = mesh->colors, shape.list = mesh->list, shape.indices = mesh->indices;
    shape.placeBytes = mesh->placeBytes, shape.colorBytes = mesh->colorBytes;
    shape.placeScale = mesh->placeScale, shape.normalScale = mesh->normalScale, shape.firstScale = mesh->firstScale, shape.secondScale = mesh->secondScale;
    drawShape(&shape);
}

void gfx_drawVertices(const u8* list, u32 size) { looseShape(list); }

void gfx_drawList(const u8* list, u32 size) {
    const u8* end = list + size;

    if (!isDrawing) return;
    hasSizes = FALSE;
    while (list < end) { // the game's flat pictures, with their settings in the same list
        u32 kind = *list;

        if (kind == 0) {
            list++;
        } else if (kind == 0x61) {
            if (list[1] == 0x30 || list[1] == 0x31) hasSizes = TRUE;
            gfx_bp(((LooseWord*)(list + 1))->v);
            list += 5;
        } else if (kind == 8) {
            gfx_cp(list[1], ((LooseWord*)(list + 2))->v);
            list += 6;
        } else if (kind == 0x10) {
            u32 header = ((LooseWord*)(list + 1))->v, i;

            gfx_xf(header);
            for (i = 0, list += 5; i <= header >> 16; i++, list += 4) fifoPut_u32(((LooseWord*)list)->v);
        } else if (kind >= 0x80 && isKept()) {
            Mesh* mesh;

            gfx_endShapes();
            mesh = getMesh(list, end - list, secondList());
            if (mesh == NULL) return;
            if (mesh->isLoose) {
                const u8* last = list + mesh->bytes;

                while (list < last) list = *list ? looseShape(list) : list + 1;
            } else {
                drawMesh(mesh);
                list += mesh->bytes;
            }
        } else if (kind >= 0x80) {
            list = looseShape(list);
        } else {
            gfx_unknown("something else in a list", kind);
            return;
        }
    }
    hasSizes = FALSE;
}

void gfx_copy(u32 value) { if (!isForShadows) gfx_unknown("the picture as a texture or for the screen", bpReg[0x4B]); }

u32 gfx_getMove(u32 which);

// ---- Jumps. Each stretch of words has to end right after its jump, and its length, a multiple of 16 bytes, is told by the jump
// before it: so that is written when the stretch ends. The app does it for the first and the last one.
static struct {
    u32 *firstEnd, *size, *start; // where the first stretch ends, and for the last one where its length goes and where it starts
} jumps;
static u32 wordsToPhysical; // to add to the address of a word

static void putJump(u32 channel, u32 bytes, u32 physical) { // ends at a multiple of 16 bytes
    if (((u32)gfxWords & 15) == 0) putRegister(0x238 + channel, bytes >> 3);
    jumps.size = gfxWords;
    putRegister(0x238 + channel, bytes >> 3);
    putRegister(0x23A + channel, physical >> 3);
    putRegister(0x23C + channel, 1);
}
void gfx_goThrough(u32* words, u32 count) {
    u32* end = words + count;
    u32 *size = jumps.size, *next;

    putJump(0, ((u32)(end + 6) + 15 & ~15) - (u32)words, physicalOf(&keptArena, words));
    if (jumps.firstEnd == NULL) jumps.firstEnd = gfxWords;
    else *size = reversed((u32)(gfxWords - jumps.start) >> 1);
    jumps.start = next = gfxWords;
    gfxWords = end;
    putJump(1, 0, (u32)next + wordsToPhysical);
    gfxWords = next;
}

// ---- From the app. Its numbers for the memory are those of the arenas, with three values each: where it is, where it is for
// the chip, and its size.
enum { GFX_BASE = 100, GFX_SHADOWS, GFX_ROOM, GFX_GO_ON, GFX_WORDS_PHYSICAL, GFX_KEPT, GFX_KEPT_PHYSICAL, GFX_KEPT_SIZE, GFX_CAN_JUMP };
static u32 room;
static void goOn(u32* words, u32 count);
void gfx_setMemory(u32 which, u32 value) {
    Arena* arena = &arenas[which / 3];

    if (which == GFX_BASE) chipBase = value;
    else if (which == GFX_SHADOWS) gfx_setShadows(value);
    else if (which == GFX_ROOM) room = value;
    else if (which == GFX_GO_ON) goOn((u32*)value, room);
    else if (which == GFX_WORDS_PHYSICAL) wordsToPhysical = value;
    else if (which == GFX_KEPT) keptArena.start = (u8*)value, keptArena.used = 0;
    else if (which == GFX_KEPT_PHYSICAL) keptArena.physical = value;
    else if (which == GFX_KEPT_SIZE) keptArena.size = value;
    else if (which == GFX_CAN_JUMP) canJump = value;
    else if (which >= ARENAS * 3) return;
    else if (which % 3 == 0) arena->start = (u8*)value, arena->used = 0;
    else if (which % 3 == 1) arena->physical = value;
    else arena->size = value;
}
void gfx_startOver(void) {
    memset(&told, 0, sizeof(told));
    told.format = told.bools = told.units = ~0;
    told.placeScale = told.normalScale = told.firstScale = told.secondScale = -1.0f;
    gfx_changes |= GFX_ALL & ~GFX_VIEW;
}
void gfx_startObject(void) {
    if (gfx_changes & GFX_VIEW) tellView();
    gfx_changes &= ~GFX_VIEW;
}
BOOL gfx_hasRoom(u32 words) { return wordsEnd - gfxWords > (s32)words; }
BOOL gfx_isDrawing(void) { return isDrawing; }
void gfx_writePatch(const Patch* patch) {
    switch (patch->kind) {
    case PATCH_PLACE: tellPlaceMatrix(patch->scale); break;
    case PATCH_NORMAL: tellNormalMatrix(patch->scale); break;
    case PATCH_LIGHTS: tellLights(xfReg[0x100E]); break;
    case PATCH_COORDINATE:
        writeCoordinate(patch->which, patch->setup, patch->post, patch->matrix, patch->scale, patch->part);
        break;
    }
}
static void setUp(void);
void gfx_startPicture(u32* words, u32 count) { // what comes first are the shadows
    isForShadows = TRUE;
    pictureNumber++;
    if (isFull || isMeshFull) { // what the scenes before this one left takes the room
        if (isFull) gfx_forgetTextures();
        if (isMeshFull) gfx_forgetMeshes();
        gfx_forgetObjects();
        isFull = isMeshFull = FALSE;
    }
    if (gfx_hasNoRoom()) gfx_forgetObjects();
    memset(&gfxCounts, 0, (u32)&gfxCounts.textureBytes - (u32)&gfxCounts);
    gfxCounts.words = gfxCounts.lost = gfxCounts.unknown = gfxCounts.vertices = gfxCounts.shapes = gfxCounts.kept = gfxCounts.gone = gfxCounts.blanks = 0;
    gfxWords = wordsStart = words, wordsEnd = words + count;
    gfx_startOver();
    gfx_changes = GFX_ALL;
    pictureArena = &arenas[pictureNumber & 1 ? ARENA_PICTURE : ARENA_OTHER_PICTURE];
    pictureArena->used = 0;
    gfx_finishMoves();
    blank.words[1] = 0;
    if (words != NULL && (blank.place = takeMemory(pictureArena, 128, 128)) != NULL) {
        memset(blank.place, 0, 128);
        blank.words[0] = 8 | 8 << 16, blank.words[1] = physicalOf(pictureArena, blank.place) >> 3, blank.words[2] = 9; // of the kind LA4
        blank.levels = 1, blank.scaleS = blank.scaleT = 1.0f;
    }
    looseCorners = NULL, looseFrom = NULL;
    isDrawing = words != NULL;
    if (!isDrawing) return;
    setUp();
}
// The shadows are done: now the picture itself, with words of its own
static void goOn(u32* words, u32 count) {
    jumps.firstEnd = NULL;
    gfxWords = wordsStart = words, wordsEnd = words + count;
    gfx_startOver();
    gfx_changes = GFX_ALL;
    isForShadows = FALSE, isDrawing = TRUE;
    setUp();
}
static void setUp(void) {
    putRegister(0x200, chipBase >> 3);
    putPart(0x2B9, 11, 0xA0000004); // five parts a corner
    putRegister(0x242, 4);
    put(0x43210), put(inARow(0x2BB, 2)), put(0), put(0);
    putRegister(0x06D, 1);
    putPart(0x100, 15, 0x00E40100); // blending
}
// The chip begins while the rest is still being made, so that the picture is ready sooner. After each third of the shapes, by
// those of the picture before: all that the words so far point to is written only once in a picture
#define PARTS_OF_PICTURE 3
#define WORTH_IT 200 // shapes
static u32 partsSent, shapesBefore;
unsigned* host_split(unsigned count);
void gfx_letChipBegin(void) {
    u32* next;

    if (isForShadows || !isDrawing || partsSent >= PARTS_OF_PICTURE - 1 || shapesBefore < WORTH_IT || gfxCounts.draws * PARTS_OF_PICTURE < shapesBefore * (partsSent + 1)) return;
    partsSent++;
    next = (u32*)host_split(gfxWords - wordsStart);
    if (next == NULL) return;
    gfxCounts.words += gfxWords - wordsStart;
    gfxWords = wordsStart = next;
    jumps.firstEnd = NULL;
}
u32 gfx_endPicture(void) { // how many words there are
    gfx_flushVertices();
    gfx_endShapes();
    if (isDrawing) putRegister(0x2B0, 0x7FFF0000); // for the dot that the next picture starts with
    isDrawing = FALSE;
    if (!isForShadows) shapesBefore = gfxCounts.draws, partsSent = 0;
    gfxCounts.words += gfxWords - wordsStart;
    return gfxWords - wordsStart;
}
u32 gfx_getCount(u32 which) { // from 32: bytes used of each part of the memory; from 60: as in jumps; from 64: what to move, before the next picture
    if (which >= 60 && which < 63) return (u32)(&jumps.firstEnd)[which - 60];
    if (which == 63) return keptArena.used;
    if (which >= 64) return gfx_getMove(which - 64);
    return which >= 32 ? arenas[which - 32].used : ((u32*)&gfxCounts)[which];
}
