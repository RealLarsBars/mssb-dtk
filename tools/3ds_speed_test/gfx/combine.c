// The stages that mix pictures and colors. A stage of the GameCube's chip makes d + a * (1 - c) + b * c, and the 3DS's has six
// stages with a choice of simpler sums, so each setup that the game uses is turned into those once.
#include "draw.h"

enum { ZERO, ONE, PICTURE, LIGHT, FIXED, RESULT }; // what a part is
typedef struct Part {
    u8 what;
    u8 which;   // the picture's unit, the fixed color, or the register with an earlier result
    u8 channel; // for colors: 0 color, 1 alpha, 2-4 red, green, blue in all. For alpha: 1 alpha, 2-4 the same.
} Part;
enum { REPLACE, MODULATE, ADD, ADD_SIGNED, INTERPOLATE, SUBTRACT, MULTIPLY_ADD = 8 };
enum { SOURCE_LIGHT = 0, SOURCE_PICTURE = 3, SOURCE_BUFFER = 13, SOURCE_FIXED = 14, SOURCE_PREVIOUS = 15 };

static Combiner combiners[128];
static Combiner* table[64];
static u32 combinerCount;

static Combiner* now;
static s8 madeBy[2][4]; // the stage here that made what is in each register, colors and alpha; -1 as it was set
static u32 isBroken;

static void broken(const char* why, u32 value) {
    isBroken = TRUE;
    gfx_unknown(why, value);
}
static BOOL isSame(const Part* a, const Part* b) { return a->what == b->what && a->which == b->which && a->channel == b->channel; }

// Writes what a stage reads: isAlpha says which half of it, and at is the place among the three
static void setSource(u32 isAlpha, u32 at, const Part* part) {
    static const u8 colorChannels[5] = { 0, 2, 4, 8, 12 }, alphaChannels[5] = { 0, 0, 2, 4, 6 };
    u32 stage = now->stages, source = 0, operand = isAlpha ? alphaChannels[part->channel] : colorChannels[part->channel];
    u8* fixed = isAlpha ? &now->alpha[stage] : &now->rgb[stage];
    u32 code = 0;

    switch (part->what) {
    case PICTURE: source = SOURCE_PICTURE + part->which; break;
    case LIGHT: source = SOURCE_LIGHT; break;
    case RESULT: {
        u32 half = part->channel == 1 || isAlpha; // where it was made
        s32 by = madeBy[half][part->which];

        if (by == (s32)stage - 1) {
            source = SOURCE_PREVIOUS;
        } else if (by >= 0 && by <= 3) {
            source = SOURCE_BUFFER;
            now->update |= 1 << (by + (half ? 12 : 8));
        } else {
            broken("a result from too far back", by);
        }
        break;
    }
    case ONE: code = 16; break;
    case ZERO: code = 24; break;
    case FIXED: code = part->which; break;
    }
    if (code != 0) {
        source = SOURCE_FIXED;
        operand = 0;
        if (*fixed != 0 && *fixed != code) {
            u8* second = isAlpha ? &now->bufferAlpha : &now->bufferRgb;

            if (*second != 0 && *second != code) broken("too many fixed colors", code);
            *second = code;
            source = SOURCE_BUFFER;
        } else {
            *fixed = code;
        }
    }
    now->source[stage] |= source << ((isAlpha ? 16 : 0) + at * 4);
    now->operand[stage] |= operand << ((isAlpha ? 12 : 0) + at * 4);
}
static void setInverse(u32 isAlpha, u32 at) { now->operand[now->stages] |= 1 << ((isAlpha ? 12 : 0) + at * 4); }
static void setFunction(u32 isAlpha, u32 function) { now->function[now->stages] |= function << (isAlpha ? 16 : 0); }

typedef struct Sum { // one half of a stage of the game's
    Part a, b, c, d;
    u32 subtract, scale, to;
    u32 steps; // how many of the stages here it takes
    u32 form;  // 0 nothing, 1 one part, 2 a product, 3 a product with the inverse, 4 a mix
    Part x, y, z;
} Sum;

static void simplify(Sum* s) {
    if (s->c.what == ZERO || isSame(&s->a, &s->b)) {
        s->form = s->a.what != ZERO, s->x = s->a;
    } else if (s->c.what == ONE) {
        s->form = s->b.what != ZERO, s->x = s->b;
    } else if (s->a.what == ZERO) {
        s->form = 2, s->x = s->b, s->y = s->c;
        if (s->b.what == ONE) s->form = 1, s->x = s->c;
    } else if (s->b.what == ZERO) {
        s->form = 3, s->x = s->a, s->y = s->c;
    } else {
        s->form = 4, s->x = s->b, s->y = s->a, s->z = s->c;
    }
    s->steps = s->d.what != ZERO && (s->form == 4 || (s->subtract && s->form >= 2)) ? 2 : 1;
    if (s->subtract && s->d.what == ZERO) s->form = 0; // less than nothing
}
static void writeLonely(u32 isAlpha, const Sum* s) { // the mix without d
    switch (s->form) {
    case 0: {
        static const Part zero = { ZERO };
        setFunction(isAlpha, REPLACE), setSource(isAlpha, 0, &zero);
        break;
    }
    case 1: setFunction(isAlpha, REPLACE), setSource(isAlpha, 0, &s->x); break;
    case 2: case 3:
        setFunction(isAlpha, MODULATE), setSource(isAlpha, 0, &s->x), setSource(isAlpha, 1, &s->y);
        if (s->form == 3) setInverse(isAlpha, 1);
        break;
    case 4: setFunction(isAlpha, INTERPOLATE), setSource(isAlpha, 0, &s->x), setSource(isAlpha, 1, &s->y), setSource(isAlpha, 2, &s->z); break;
    }
}
static void writeSum(u32 isAlpha, const Sum* s) {
    if (s->d.what == ZERO) {
        writeLonely(isAlpha, s);
    } else if (s->form == 0) {
        setFunction(isAlpha, REPLACE), setSource(isAlpha, 0, &s->d);
    } else if (s->form == 1 && s->subtract) {
        setFunction(isAlpha, SUBTRACT), setSource(isAlpha, 0, &s->d), setSource(isAlpha, 1, &s->x);
    } else if (s->form == 1) {
        setFunction(isAlpha, ADD), setSource(isAlpha, 0, &s->x), setSource(isAlpha, 1, &s->d);
    } else {
        setFunction(isAlpha, MULTIPLY_ADD), setSource(isAlpha, 0, &s->x), setSource(isAlpha, 1, &s->y), setSource(isAlpha, 2, &s->d);
        if (s->form == 3) setInverse(isAlpha, 1);
    }
    now->scale[now->stages] |= (s->scale == 3 ? 0 : s->scale) << (isAlpha ? 16 : 0);
}
static void passOn(u32 isAlpha) { // this half keeps what the stage before made
    u32 i;

    setFunction(isAlpha, REPLACE);
    now->source[now->stages] |= SOURCE_PREVIOUS << (isAlpha ? 16 : 0);
    for (i = 0; i < 4; i++) {
        if (madeBy[isAlpha][i] == (s32)now->stages - 1 && now->stages != 0) madeBy[isAlpha][i] = now->stages;
    }
}

static u32 swapChannel(u32 table, u32 isAlpha) { // which channel a color is read from
    u32 first = bpReg[0xF6 + table * 2], second = bpReg[0xF7 + table * 2];
    u32 r = first & 3, g = first >> 2 & 3, b = second & 3, a = second >> 2 & 3;

    if (isAlpha) return a == 3 ? 1 : a + 2;
    if (r == 0 && g == 1 && b == 2) return 0;
    if (r == g && g == b) return r == 3 ? 1 : r + 2;
    broken("channels in another order", first);
    return 0;
}
static u32 unitOf(u32 order) {
    u32 map = order & 7, coordinate = order >> 3 & 7, i;

    for (i = 0; i < now->units; i++) {
        if (now->map[i] == map && now->coordinate[i] == coordinate) return i;
    }
    if (i == 3) {
        broken("too many pictures in one shape", i);
        return 0;
    }
    now->map[i] = map, now->coordinate[i] = coordinate;
    return now->units++;
}
static void colorPart(Part* part, u32 code, u32 order, u32 alphaWord, u32 constant) {
    part->what = ZERO, part->which = part->channel = 0;
    if (code < 8) {
        u32 which = code >> 1;

        part->channel = code & 1;
        if (madeBy[part->channel][which] >= 0) {
            part->what = RESULT, part->which = which;
        } else {
            part->what = FIXED, part->which = (part->channel ? 48 : 8) + which, part->channel = 0;
        }
    } else if (code < 10) {
        if (!(order & 64)) { broken("a picture that isn't set", order); return; }
        part->what = PICTURE, part->which = unitOf(order);
        part->channel = code == 9 ? swapChannel(alphaWord >> 2 & 3, 1) : swapChannel(alphaWord >> 2 & 3, 0);
    } else if (code < 12) {
        u32 ras = order >> 7 & 7;

        if (ras == 7) return;
        if (ras != 0) broken("another color of the corners", ras);
        part->what = LIGHT;
        part->channel = code == 11 ? swapChannel(alphaWord & 3, 1) : swapChannel(alphaWord & 3, 0);
    } else if (code == 12) {
        part->what = ONE;
    } else if (code == 13) {
        part->what = FIXED, part->which = 16 + 4;
    } else if (code == 14) {
        u32 k = constant & 31;

        part->what = k == 0 ? ONE : FIXED;
        part->which = k < 8 ? 16 + k : k < 12 ? 24 : k < 16 ? 1 + k - 12 : 32 + k - 16;
    }
}
static void alphaPart(Part* part, u32 code, u32 order, u32 alphaWord, u32 constant) {
    part->what = ZERO, part->which = 0, part->channel = 1;
    if (code < 4) {
        if (madeBy[1][code] >= 0) part->what = RESULT, part->which = code;
        else part->what = FIXED, part->which = 48 + code;
    } else if (code == 4) {
        if (!(order & 64)) { broken("a picture that isn't set", order); return; }
        part->what = PICTURE, part->which = unitOf(order), part->channel = swapChannel(alphaWord >> 2 & 3, 1);
    } else if (code == 5) {
        if ((order >> 7 & 7) == 7) return;
        part->what = LIGHT, part->channel = swapChannel(alphaWord & 3, 1);
    } else if (code == 6) {
        u32 k = constant >> 5 & 31;
        part->what = k == 0 ? ONE : FIXED, part->which = k < 8 ? 16 + k : k < 16 ? 24 : 32 + k - 16;
    }
}

// The glow of a batter who charges is a picture of 4 by 4 dots that is read at one place: a fixed color for the shape
#define ADDS_GLOW 0xF890
static BOOL isOneColor(u32 order) { return (bpReg[(order & 4 ? 0xA8 : 0x88) + (order & 3)] & 0xFFFFFF) == (6 << 20 | 3 << 10 | 3); }
// A stage that only adds a shine, where the 3DS has no unit left for its picture
static BOOL isTooMuch(u32 color, u32 alpha, u32 order) {
    u32 i;

    if ((color & 0xFF0F) != 0xF800 || (alpha & 0xFFF0) != 0xFF80 || !(order & 64) || now->units < 3) return FALSE;
    for (i = 0; i < 3 && (now->map[i] != (order & 7) || now->coordinate[i] != (order >> 3 & 7)); i++) {}
    return i == 3;
}

static void build(u32 count) {
    u32 i, half, step;

    memset(madeBy, -1, sizeof(madeBy));
    isBroken = FALSE;
    for (i = 0; i < count; i++) {
        u32 color = bpReg[0xC0 + i * 2], alpha = bpReg[0xC1 + i * 2];
        u32 order = bpReg[0x28 + i / 2] >> (i & 1 ? 12 : 0) & 0x3FF, constant = bpReg[0xF6 + i / 2] >> (i & 1 ? 14 : 4) & 0x3FF;
        Sum sums[2];
        u32 steps;

        if (isTooMuch(color, alpha, order)) continue;
        if ((color >> 16 & 3) != 0 || (alpha >> 16 & 3) != 0) broken("a half more or less, or a comparison", color >> 16 & 3);
        memset(sums, 0, sizeof(sums));
        if ((color & 0xFFFF) == ADDS_GLOW && isOneColor(order)) {
            sums[0].b.what = ONE, sums[0].c.what = FIXED, sums[0].c.which = ONE_COLOR + (order & 63);
            now->hasOneColor = TRUE;
        } else {
            colorPart(&sums[0].a, color >> 12 & 15, order, alpha, constant);
            colorPart(&sums[0].b, color >> 8 & 15, order, alpha, constant);
            colorPart(&sums[0].c, color >> 4 & 15, order, alpha, constant);
        }
        colorPart(&sums[0].d, color & 15, order, alpha, constant);
        alphaPart(&sums[1].a, alpha >> 13 & 7, order, alpha, constant);
        alphaPart(&sums[1].b, alpha >> 10 & 7, order, alpha, constant);
        alphaPart(&sums[1].c, alpha >> 7 & 7, order, alpha, constant);
        alphaPart(&sums[1].d, alpha >> 4 & 7, order, alpha, constant);
        for (half = 0; half < 2; half++) {
            u32 word = half ? alpha : color;

            sums[half].subtract = word >> 18 & 1, sums[half].scale = word >> 20 & 3, sums[half].to = word >> 22 & 3;
            simplify(&sums[half]);
        }
        steps = sums[0].steps > sums[1].steps ? sums[0].steps : sums[1].steps;
        for (step = 0; step < steps; step++) {
            BOOL isLast = step == steps - 1;

            if (now->stages == 6) {
                broken("too many stages", count);
                now->stages = 5;
            }
            for (half = 0; half < 2; half++) {
                Sum* s = &sums[half];

                if (!isLast && s->steps == 1) {
                    passOn(half);
                } else if (!isLast) {
                    writeLonely(half, s);
                } else if (s->steps == 2) { // d and what the step before made
                    u32 shift = half ? 16 : 0;

                    setFunction(half, s->subtract ? SUBTRACT : ADD);
                    setSource(half, 0, &s->d);
                    now->source[now->stages] |= SOURCE_PREVIOUS << (shift + 4);
                    now->scale[now->stages] |= (s->scale == 3 ? 0 : s->scale) << shift;
                } else {
                    writeSum(half, s);
                }
            }
            if (isLast) {
                for (half = 0; half < 2; half++) madeBy[half][sums[half].to] = now->stages;
            }
            now->stages++;
        }
    }
    if (isBroken) { // the first picture, or the corners' color
        memset(&now->source, 0, (u8*)&now->units - (u8*)&now->source);
        now->stages = 1;
        now->source[0] = now->units ? 0x00030003 | 0x00000000 : 0;
        now->function[0] = now->units ? MODULATE << 16 | MODULATE : 0;
    }
}

Combiner* getCombiner(void) {
    u32 key[40], count = (bpReg[0] >> 10 & 15) + 1, words = 0, i, hash = 0;
    Combiner** slot;

    if (count > 8) {
        gfx_unknown("more than 8 stages", count);
        count = 8;
    }
    key[words++] = count;
    for (i = 0; i < count; i++) {
        key[words++] = bpReg[0xC0 + i * 2];
        key[words++] = bpReg[0xC1 + i * 2];
        if ((bpReg[0xC0 + i * 2] & 0xFFFF) == ADDS_GLOW && isOneColor(bpReg[0x28 + i / 2] >> (i & 1 ? 12 : 0))) key[0] |= 256 << i;
        if (!(i & 1)) {
            key[words++] = i == count - 1 ? bpReg[0x28 + i / 2] & 0xFFF : bpReg[0x28 + i / 2];
            key[words++] = (i == count - 1 ? bpReg[0xF6 + i / 2] & 0x3FFF : bpReg[0xF6 + i / 2]) & ~15;
        }
    }
    for (i = 0; i < words; i++) hash = (hash ^ key[i]) * 16777619;
    for (i = 0; i < 8; i++) hash = (hash ^ (bpReg[0xF6 + i] & 15)) * 16777619;
    key[words++] = hash; // the channels' order is only in this
    slot = &table[(hash >> 16 ^ hash) & 63];
    for (now = *slot; now != NULL; now = now->next) {
        if (now->keyWords == words) {
            for (i = words; i > 0 && now->key[i - 1] == key[i - 1]; i--) {}
            if (i == 0) return now;
        }
    }
    if (combinerCount == 128) {
        gfx_unknown("too many kinds of stages", 128);
        return &combiners[0];
    }
    now = &combiners[combinerCount++];
    memset(now, 0, sizeof(*now));
    memcpy(now->key, key, words * 4);
    now->keyWords = words;
    now->next = *slot, *slot = now;
    build(count);
    return now;
}

static u32 clamped(u32 eleven) { return eleven & 0x400 ? 0 : eleven & 0x300 ? 255 : eleven & 255; }
static u32 oneColor(u32 order, u32 channel) { // a dot of 4 by 4, times how solid it is
    u32 map = order & 7, coordinate = order >> 3;
    u32 index = coordinate < 4 ? xfReg[0x1018] >> (6 + 6 * coordinate) & 63 : xfReg[0x1019] >> (6 * (coordinate - 4)) & 63;
    const u8* dot = gameAddress((bpReg[(map & 4 ? 0xB4 : 0x94) + (map & 3)] & 0xFFFFFF) << 5);

    if (*(f32*)&xfReg[index * 4 + 7] > 0.5f) dot += 3 * 8; // the lowest of its rows
    return (channel == 0 ? dot[1] : channel == 1 ? dot[0x20] : dot[0x21]) * dot[0] / 255;
}
static u32 part(u32 code, u32 channel) { // channel: 0-3 red, green, blue, alpha
    const u32* words;

    if (code >= ONE_COLOR) return channel < 3 ? oneColor(code - ONE_COLOR, channel) : 0;
    if (code >= 48) return clamped(tevColor[code - 48][0] >> 12 & 0x7FF);
    if (code >= 32) { // one channel of a constant, in all
        channel = (code - 32) >> 2, words = tevConstant[(code - 32) & 3];
        return (channel == 0 ? words[0] : channel == 1 ? words[1] >> 12 : channel == 2 ? words[1] : words[0] >> 12) & 255;
    }
    if (code >= 24 || code == 0) return 0;
    if (code >= 16) return (255 * (8 - (code - 16)) + 4) / 8;
    words = code >= 8 ? tevColor[code - 8] : tevConstant[code - 1];
    return clamped((channel == 0 ? words[0] : channel == 1 ? words[1] >> 12 : channel == 2 ? words[1] : words[0] >> 12) & (code >= 8 ? 0x7FF : 255));
}
u32 constantColor(u32 rgb, u32 alpha) { return part(rgb, 0) | part(rgb, 1) << 8 | part(rgb, 2) << 16 | part(alpha, 3) << 24; }
