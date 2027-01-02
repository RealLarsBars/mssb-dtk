// The game's pictures in the form that the 3DS's chip reads: small squares in a winding order, each side a power of two.
#include "draw.h"
#include "main/graphics/shadow_map.h"

enum { I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8, C4 = 8, C8, C14X2, CMPR = 14 };
enum { PICA_RGBA8 = 0, PICA_RGBA5551 = 2, PICA_RGB565 = 3, PICA_RGBA4 = 4, PICA_LA8 = 5, PICA_LA4 = 9 };
#define TEXTURES 1024

static Texture textures[TEXTURES];
static Texture* table[1024];
static u32 textureCount;

typedef struct Level {
    const u8* data;
    u32 width, height, format;
} Level;
static u16 palette[256]; // in the chip's form
static u32 kind;

static u32 from565(u32 c) {
    u32 r = c >> 11, g = c >> 5 & 63, b = c & 31;
    return (r << 3 | r >> 2) << 24 | (g << 2 | g >> 4) << 16 | (b << 3 | b >> 2) << 8 | 255;
}
static u32 from5A3(u32 c) {
    u32 r, g, b, a;

    if (c & 0x8000) {
        r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31;
        return (r << 3 | r >> 2) << 24 | (g << 3 | g >> 2) << 16 | (b << 3 | b >> 2) << 8 | 255;
    }
    a = c >> 12 & 7, r = c >> 8 & 15, g = c >> 4 & 15, b = c & 15;
    return r * 17 << 24 | g * 17 << 16 | b * 17 << 8 | (a << 5 | a << 2 | a >> 1);
}
static u32 paletteColor(const u16* colors, u32 form, u32 i) {
    u32 c = colors[i];

    if (form == 0) return (c & 255) * 0x01010100 | c >> 8; // IA8
    return form == 1 ? from565(c) : from5A3(c);
}
static u32 mix(u32 a, u32 b, u32 first, u32 second, u32 shift) { // each part of two colors
    u32 out = 0, i;

    for (i = 8; i < 32; i += 8) {
        out |= (((a >> i & 255) * first + (b >> i & 255) * second) >> shift & 255) << i;
    }
    return out | 255;
}
static u32 blockColor(const u8* block, u32 x, u32 y) { // of a CMPR block of 4 by 4
    u32 c0 = block[0] << 8 | block[1], c1 = block[2] << 8 | block[3], which = block[4 + y] >> (6 - 2 * x) & 3;

    if (which == 0) return from565(c0);
    if (which == 1) return from565(c1);
    if (c0 > c1) {
        return which == 2 ? mix(from565(c0), from565(c1), 5, 3, 3) : mix(from565(c0), from565(c1), 3, 5, 3);
    }
    return which == 2 ? mix(from565(c0), from565(c1), 1, 1, 1) : mix(from565(c0), from565(c1), 1, 1, 1) & ~255; // see-through, but with a color
}

// The color of one dot, or its number in the palette
static u32 dot(const Level* level, u32 x, u32 y) {
    const u8* data = level->data;
    u32 width = level->width;

    switch (level->format) {
    case I4:
        data += ((y >> 3) * ((width + 7) >> 3) + (x >> 3)) * 32 + (y & 7) * 4 + ((x & 7) >> 1);
        return (x & 1 ? *data & 15 : *data >> 4) * 0x11111111u;
    case C4:
        data += ((y >> 3) * ((width + 7) >> 3) + (x >> 3)) * 32 + (y & 7) * 4 + ((x & 7) >> 1);
        return x & 1 ? *data & 15 : *data >> 4;
    case I8:
        return data[((y >> 2) * ((width + 7) >> 3) + (x >> 3)) * 32 + (y & 3) * 8 + (x & 7)] * 0x01010101u;
    case C8:
        return data[((y >> 2) * ((width + 7) >> 3) + (x >> 3)) * 32 + (y & 3) * 8 + (x & 7)];
    case IA4: {
        u32 c = data[((y >> 2) * ((width + 7) >> 3) + (x >> 3)) * 32 + (y & 3) * 8 + (x & 7)];
        return (c & 15) * 0x11111100u | (c >> 4) * 17;
    }
    case IA8: {
        u32 c = ((const u16*)data)[((y >> 2) * ((width + 3) >> 2) + (x >> 2)) * 16 + (y & 3) * 4 + (x & 3)];
        return (c & 255) * 0x01010100 | c >> 8;
    }
    case RGB565:
        return from565(((const u16*)data)[((y >> 2) * ((width + 3) >> 2) + (x >> 2)) * 16 + (y & 3) * 4 + (x & 3)]);
    case RGB5A3:
        return from5A3(((const u16*)data)[((y >> 2) * ((width + 3) >> 2) + (x >> 2)) * 16 + (y & 3) * 4 + (x & 3)]);
    case RGBA8: {
        const u8* at = data + ((y >> 2) * ((width + 3) >> 2) + (x >> 2)) * 64 + (y & 3) * 8 + (x & 3) * 2;
        return at[1] << 24 | at[32] << 16 | at[33] << 8 | at[0];
    }
    case CMPR:
        data += ((y >> 3) * ((width + 7) >> 3) + (x >> 3)) * 32 + ((y >> 2 & 1) * 2 + (x >> 2 & 1)) * 8;
        return blockColor(data, x & 3, y & 3);
    }
    return ~0;
}
static u32 inForm(u32 c) {
    switch (kind) {
    case PICA_RGB565: return (c >> 27) << 11 | (c >> 18 & 63) << 5 | (c >> 11 & 31);
    case PICA_RGBA5551: return (c >> 27) << 11 | (c >> 19 & 31) << 6 | (c >> 11 & 31) << 1 | (c >> 7 & 1);
    case PICA_RGBA4: return (c >> 28) << 12 | (c >> 20 & 15) << 8 | (c >> 12 & 15) << 4 | (c >> 4 & 15);
    case PICA_LA8: return (c >> 24) << 8 | (c & 255);
    default: return (c >> 28) << 4 | (c >> 4 & 15); // LA4
    }
}
static u32 levelBytes(u32 format, u32 width, u32 height) {
    static const u8 wide[16] = { 3, 3, 3, 2, 2, 2, 2, 2, 3, 3, 2, 2, 2, 2, 3, 2 }, high[16] = { 3, 2, 2, 2, 2, 2, 2, 2, 3, 2, 2, 2, 2, 2, 3, 2 };
    u32 w = wide[format], h = high[format];

    return ((width + (1 << w) - 1) >> w) * ((height + (1 << h) - 1) >> h) * (format == RGBA8 ? 64 : 32);
}

static u32 alphaOf(const Level* level, const u16* colors, u32 form) { // 0 none, 1 only all or nothing, 2 more
    u32 result = 0, x, y, i, bytes = levelBytes(level->format, level->width, level->height);

    if (level->format == RGB565 || (colors != NULL && form == 1)) return 0;
    if (((level->width | level->height) & 7) == 0) { // without dots beyond the edge, so all of the memory counts
        if (colors != NULL) {
            u8 kinds[256];
            u32 count = level->format == C4 ? 16 : 256, any = 0;

            for (i = 0; i < count; i++) {
                u32 a = paletteColor(colors, form, i) & 255;
                any |= kinds[i] = a == 255 ? 0 : a == 0 ? 1 : 2;
            }
            if (any == 0) return 0;
            for (i = 0; i < bytes; i++) {
                u32 c = level->data[i];
                result |= count == 16 ? kinds[c >> 4] | kinds[c & 15] : kinds[c];
                if (result & 2) return 2;
            }
            return result;
        }
        if (level->format == CMPR) {
            for (i = 0; i < bytes; i += 8) {
                u32 both = *(const u32*)(level->data + i), which = *(const u32*)(level->data + i + 4);
                if (both >> 16 <= (both & 0xFFFF) && (which & which >> 1 & 0x55555555)) return 1;
            }
            return 0;
        }
        if (level->format == RGB5A3) {
            for (i = 0; i < bytes; i += 2) {
                u32 c = *(const u16*)(level->data + i);
                if ((c & 0x8000) || (c & 0x7000) == 0x7000) continue;
                if (c & 0x7000) return 2;
                result = 1;
            }
            return result;
        }
    }
    for (y = 0; y < level->height; y++) {
        for (x = 0; x < level->width; x++) {
            u32 c = dot(level, x, y), a;

            if (colors != NULL) c = paletteColor(colors, form, c);
            a = c & 255;
            if (a != 255) {
                if (a != 0) return 2;
                result = 1;
            }
        }
    }
    return result;
}

static inline u32 stored(u32 c) { return (c << 8 | c >> 8) & 0xFFFF; } // as the chip reads it

// Eight by eight dots at once, which are also whole blocks of the game's form. FALSE: not for this form
static BOOL writeSquare(const Level* level, u32 x, u32 y, u8* to) {
    // Where the dots are that come one after the other for the chip, in rows of eight and in a block of 4 by 4
    static const u8 order[32] = { 0, 1, 8, 9, 2, 3, 10, 11, 16, 17, 24, 25, 18, 19, 26, 27, 4, 5, 12, 13, 6, 7, 14, 15, 20, 21, 28, 29, 22, 23, 30, 31 };
    static const u8 small[16] = { 0, 1, 4, 5, 2, 3, 6, 7, 8, 9, 12, 13, 10, 11, 14, 15 };
    u16* out = (u16*)to;
    u32 i, k;

    switch (level->format) {
    case C4:
    case I4: {
        const u8* from = level->data + ((y >> 3) * ((level->width + 7) >> 3) + (x >> 3)) * 32;

        for (k = 0; k < 2; k++, from += 16) {
            for (i = 0; i < 32; i += 2) { // two dots side by side are in one byte
                u32 both = from[order[i] >> 1];

                if (level->format == C4) out[0] = stored(palette[both >> 4]), out[1] = stored(palette[both & 15]), out += 2;
                else to[0] = (both >> 4) * 17, to[1] = (both & 15) * 17, to += 2;
            }
        }
        return TRUE;
    }
    case C8:
    case I8:
    case IA4: {
        u32 row = (level->width + 7) >> 3;
        const u8* from = level->data + ((y >> 2) * row + (x >> 3)) * 32;

        for (k = 0; k < 2; k++, from += row * 32) {
            if (level->format == C8) for (i = 0; i < 32; i++) *out++ = stored(palette[from[order[i]]]);
            else if (level->format == I8) for (i = 0; i < 32; i++) *out++ = from[order[i]] * 0x101;
            else for (i = 0; i < 32; i++) *to++ = from[order[i]] << 4 | from[order[i]] >> 4;
        }
        return TRUE;
    }
    case IA8:
    case RGB565:
    case RGB5A3: {
        u32 row = (level->width + 3) >> 2;

        for (k = 0; k < 4; k++) {
            const u16* from = (const u16*)level->data + (((y >> 2) + (k >> 1)) * row + (x >> 2) + (k & 1)) * 16;

            if (level->format == IA8) for (i = 0; i < 16; i++) *out++ = from[small[i]];
            else if (level->format == RGB565) for (i = 0; i < 16; i++) *out++ = stored(from[small[i]]);
            else for (i = 0; i < 16; i++) *out++ = stored(inForm(from5A3(from[small[i]])));
        }
        return TRUE;
    }
    case CMPR: {
        const u8* from = level->data + ((y >> 3) * ((level->width + 7) >> 3) + (x >> 3)) * 32;

        for (k = 0; k < 4; k++, from += 8) {
            u32 both = *(const u32*)from, which = *(const u32*)(from + 4), c0 = both >> 16, c1 = both & 0xFFFF, a = from565(c0), b = from565(c1);
            u16 colors[4];

            colors[0] = stored(inForm(a)), colors[1] = stored(inForm(b));
            if (c0 > c1) {
                colors[2] = stored(inForm(mix(a, b, 5, 3, 3))), colors[3] = stored(inForm(mix(a, b, 3, 5, 3)));
            } else {
                a = mix(a, b, 1, 1, 1);
                colors[2] = stored(inForm(a)), colors[3] = stored(inForm(a & ~255));
            }
            for (i = 0; i < 16; i++) *out++ = colors[which >> (30 - 2 * small[i]) & 3];
        }
        return TRUE;
    }
    }
    return FALSE;
}

static void writeLevel(const Level* level, u8* to, u32 width, u32 height) {
    u32 x, y, i, bytes = kind == PICA_LA4 ? 64 : kind == PICA_RGBA8 ? 256 : 128;

    for (y = 0; y < height; y += 8) {
        for (x = 0; x < width; x += 8) {
            if (x + 8 <= level->width && y + 8 <= level->height && writeSquare(level, x, y, to)) {
                to += bytes;
                continue;
            }
            for (i = 0; i < 64; i++) {
                u32 dx = (i & 1) | (i >> 1 & 2) | (i >> 2 & 4), dy = (i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4);
                u32 px = x + dx, py = y + dy, c;

                if (px >= level->width) px = level->width - 1; // what is beyond the edge is as the edge
                if (py >= level->height) py = level->height - 1;
                c = dot(level, px, py);
                if (level->format == C4 || level->format == C8) {
                    c = palette[c];
                } else if (kind == PICA_RGBA8) {
                    *(u32*)to = reversed(c), to += 4;
                    continue;
                } else {
                    c = inForm(c);
                }
                if (kind == PICA_LA4) {
                    *to++ = c;
                } else {
                    *(u16*)to = c << 8 | c >> 8, to += 2;
                }
            }
        }
    }
}

// The next smaller copy of a picture in the chip's own form. In its order the four dots that become one always lie side by side,
// and four squares become one.
static void writeHalf(const u16* from, u16* to, u32 width, u32 height) {
    u32 x, y, k, i;

    for (y = 0; y < height; y += 16) {
        for (x = 0; x < width; x += 16) {
            for (k = 0; k < 4; k++) {
                const u16* dots = from + ((y + (k >> 1) * 8) * width + (x + (k & 1) * 8) * 8);

                for (i = 0; i < 16; i++, dots += 4) {
                    u32 a = stored(dots[0]), b = stored(dots[1]), c = stored(dots[2]), d = stored(dots[3]);

                    if (kind == PICA_RGB565) {
#define SPREAD(c) (((c) | (c) << 16) & 0x07E0F81F)
                        a = (SPREAD(a) + SPREAD(b) + SPREAD(c) + SPREAD(d) + 0x00401002) >> 2 & 0x07E0F81F;
                        a = (a | a >> 16) & 0xFFFF;
                    } else { // what is see-through doesn't count for the color
                        u32 all = (a & 15) + (b & 15) + (c & 15) + (d & 15), shift, out = (all + 2) >> 2;

                        for (shift = 4; shift < 16 && all != 0; shift += 4) {
                            out |= (((a >> shift & 15) * (a & 15) + (b >> shift & 15) * (b & 15) + (c >> shift & 15) * (c & 15) + (d >> shift & 15) * (d & 15) + all / 2) / all) << shift;
                        }
                        a = out;
                    }
                    *to++ = stored(a);
                }
            }
        }
    }
}
// Most pictures come without smaller copies. On this screen, with half the dots, those far away would flicker, and the chip would
// have to fetch far more of them than it shows.
#define MADE_LEVELS 3
static BOOL wantsCopies(u32 format, u32 width, u32 height) {
    if (width < 64 || height < 64 || (width & (width - 1)) != 0 || (height & (height - 1)) != 0) return FALSE;
    return kind == PICA_RGB565 || (kind == PICA_RGBA4 && format == C8 && width == 128 && height == 128);
}

static u32 sideFor(u32 size) {
    u32 side = 8;

    while (side < size) side *= 2;
    return side;
}

// ---- The fast memory. The processor must not write there, so a picture is made in other memory, where the chip finds it at
// first. Before the next picture the app has the chip copy it.
typedef struct Move {
    u8 *from, *to;
    u32 size;
} Move;
static Move moves[2][16]; // those to do now, and those of the picture that is being made
static u32 moveCount[2], moving;
static Texture* moved[256];
static u32 movedCount;

static BOOL addMove(u8* from, u8* to, u32 size) {
    Move* last = &moves[moving][moveCount[moving]];

    if (moveCount[moving] != 0 && last[-1].from + last[-1].size == from && last[-1].to + last[-1].size == to) {
        last[-1].size += size;
        return TRUE;
    }
    if (moveCount[moving] == 16) return FALSE;
    last->from = from, last->to = to, last->size = size;
    moveCount[moving]++;
    return TRUE;
}
void gfx_finishMoves(void) { // at the start of a picture, when the app has those of the one before
    u32 i;

    for (i = 0; i < movedCount; i++) moved[i]->words[1] = moved[i]->address, moved[i]->version++;
    movedCount = 0;
    moving ^= 1;
    moveCount[moving] = 0;
}
u32 gfx_getMove(u32 which) {
    const Move* move = &moves[moving][which / 3];

    if (which / 3 >= moveCount[moving]) return 0;
    return which % 3 == 0 ? (u32)move->from : which % 3 == 1 ? (u32)move->to : move->size;
}

static u32 fullPicture; // the one in which no more could be moved
static BOOL getPlace(Texture* tex, u32 bytes) { // FALSE: not in this picture
    u32 arena, latest = pictureNumber > 300 ? pictureNumber - 300 : 1;
    u8 *from, *to = NULL;

    if (tex->bytes < bytes) {
        if (tex->bytes != 0) { // it was a smaller one
            leaveRoom(tex->arena, tex->to);
            gfxCounts.textureBytes -= tex->bytes;
            tex->bytes = 0;
        }
        for (arena = ARENA_TEXTURES; to == NULL; arena++) {
            if (arena == ARENAS) { // what was there ten seconds ago may come back, so it only goes if there is no other way
                if (latest == ~0) break;
                arena = ARENA_TEXTURES, latest = ~0;
            }
            // Those in the fast memory have to be moved there
            if (arena != ARENAS - 1 && (pictureArena->used + bytes + 0x8000 > pictureArena->size || moveCount[moving] == 16)) continue;
            to = takeTextureRoom(arena, tex, bytes, latest);
        }
        if (to == NULL) {
            gfx_unknown("no room for a picture of", bytes);
            isFull = TRUE;
            tex->words[1] = 0;
            fullPicture = pictureNumber;
            tex->changes = ~0, tex->sum = ~tex->sum; // again in the next one
            return FALSE;
        }
        arena--;
        gfxCounts.textureBytes += bytes;
        tex->bytes = bytes;
        tex->to = to;
        tex->address = physicalOf(&arenas[arena], to) >> 3;
        tex->isFast = arena != ARENAS - 1, tex->arena = arena;
    }
    if (!tex->isFast) {
        tex->place = tex->to;
        tex->words[1] = tex->address;
        return TRUE;
    }
    from = movedCount < 256 ? takeMemory(pictureArena, bytes, 128) : NULL;
    if (from == NULL || !addMove(from, tex->to, bytes)) {
        tex->changes = ~0, tex->sum = ~tex->sum;
        return FALSE;
    }
    moved[movedCount++] = tex;
    tex->place = from;
    tex->words[1] = physicalOf(pictureArena, from) >> 3;
    return TRUE;
}

// At the start of a scene there are more new pictures than can go through a picture's own memory. The rest go to the slower
// memory first, and from there to the fast one, a few at a time
#define PROMOTED_BYTES 0x40000
static u32 promoted, promotedPicture;
static void promote(Texture* tex) {
    u32 arena;
    u8* to = NULL;

    if (promotedPicture != pictureNumber) promotedPicture = pictureNumber, promoted = 0;
    if (promoted + tex->bytes > PROMOTED_BYTES || moveCount[moving] == 16 || movedCount == 256) return;
    for (arena = ARENA_TEXTURES; arena < ARENAS - 1 && to == NULL; arena++) {
        to = takeTextureRoom(arena, tex, tex->bytes, pictureNumber > 300 ? pictureNumber - 300 : 1);
    }
    if (to == NULL) {
        promoted = PROMOTED_BYTES; // enough looking for now
        return;
    }
    addMove(tex->to, to, tex->bytes);
    leaveRoom(tex->arena, tex->to);
    promoted += tex->bytes;
    moved[movedCount++] = tex;
    tex->arena = arena - 1, tex->isFast = TRUE;
    tex->to = to, tex->address = physicalOf(&arenas[tex->arena], to) >> 3; // the chip reads it from there in the next picture
}

static void convert(Texture* tex, const u8* data, u32 format, u32 width, u32 height, u32 levels) {
    Level level = { data, width, height, format };
    u32 w = sideFor(width), h = sideFor(height), i, bytes = 0, alpha, bits = 16, own = 0;
    const u16* colors = format == C4 || format == C8 ? gameAddress(tex->key[2] & ~31) : NULL;
    u32 form = tex->key[2] & 3;
    u8* to;

    alpha = alphaOf(&level, colors, form);
    kind = format == I4 || format == IA4 ? PICA_LA4 : format == I8 || format == IA8 ? PICA_LA8 : format == RGBA8 ? PICA_RGBA8
         : alpha == 0 ? PICA_RGB565 : alpha == 1 ? PICA_RGBA5551 : PICA_RGBA4;
    if (kind == PICA_LA4) bits = 8;
    if (kind == PICA_RGBA8) bits = 32;
    if (colors != NULL) {
        for (i = 0; i < (format == C4 ? 16 : 256); i++) palette[i] = inForm(paletteColor(colors, form, i));
    }
    if (levels == 1 && wantsCopies(format, width, height)) own = MADE_LEVELS - 1;
    for (i = 0; i < levels + own && (w >> i) >= 8 && (h >> i) >= 8; i++) bytes += (w >> i) * (h >> i) * bits / 8;
    levels = i - own;

    if (!getPlace(tex, (bytes + 127) & ~127)) {
        return;
    }
    to = tex->place;
    for (i = 0; i < levels; i++) {
        writeLevel(&level, to, w >> i, h >> i);
        to += (w >> i) * (h >> i) * bits / 8;
        level.data += levelBytes(format, level.width, level.height);
        if (level.width > 1) level.width /= 2;
        if (level.height > 1) level.height /= 2;
    }
    for (i = 1; i <= own; i++) {
        writeHalf((u16*)(to - (w >> (i - 1)) * (h >> (i - 1)) * 2), (u16*)to, w >> (i - 1), h >> (i - 1));
        to += (w >> i) * (h >> i) * 2;
    }
    levels += own;
    tex->words[0] = h | w << 16;
    tex->words[2] = kind;
    tex->lod = (levels - 1) << 16;
    tex->levels = levels;
    tex->hasAlpha = alpha != 0;
    tex->scaleS = (f32)width / w;
    tex->scaleT = (f32)height / h;
}

// ---- A picture that the game keeps changing in parts: the crowd. Only the squares of 32 by 32 that changed are made again,
// in place, in memory that the processor may write to.
#define LIVE 4
#define SQUARES 64
static struct { Texture* tex; u32 turn, sums[SQUARES]; } live[LIVE];
static u32 liveCount;

static void updateLive(Texture* tex, const u8* data, u32 width, u32 height) {
    static const u8 winding[8] = { 0, 1, 4, 5, 16, 17, 20, 21 };
    static u32 wide[256]; // the colors, as words: quicker to get
    u32* sums = live[tex->live - 1].sums;
    BOOL isSecond = (live[tex->live - 1].turn ^= 1);
    const u16* colors = gameAddress(tex->key[2] & ~31);
    u32 x, y, i, k, square = 0, sum, rowBytes = width * 4; // of blocks with 8 by 4 dots
    BOOL hasPalette = FALSE;

    for (y = 0; y < height; y += 32) {
        for (x = 0; x < width; x += 32, square++) {
            const u8* from = data + y / 4 * rowBytes + x * 4;

            if (((x ^ y) >> 5 & 1) == isSecond && sums[square] != 0xFFFFFFFF) continue; // the other half comes the next time
            for (i = 0, sum = 0; i < 8; i++) sum = sum * 31 + checksum(from + i * rowBytes, 128);
            if (sum == sums[square]) continue;
            sums[square] = sum;
            if (!hasPalette) {
                kind = tex->words[2];
                for (i = 0; i < 256; i++) {
                    u32 c = inForm(paletteColor(colors, tex->key[2] & 3, i));
                    wide[i] = (c << 8 | c >> 8) & 0xFFFF;
                }
                hasPalette = TRUE;
            }
            for (i = 0; i < 16; i++) { // tiles of 8 by 8
                u32 tileX = i & 3, tileY = i >> 2;
                const u32* dots = (const u32*)(from + tileY * 2 * rowBytes + tileX * 32);
                u32* to = (u32*)((u16*)tex->to + (y / 8 + tileY) * width * 8 + (x / 8 + tileX) * 64);

                for (k = 0; k < 8; k++, dots += 2) { // rows. Two dots side by side are next to each other in the chip's order too
                    u32* row = to + winding[k];
                    u32 left = dots[0], right = dots[1];

                    row[0] = wide[left >> 24] << 16 | wide[left >> 16 & 255], row[2] = wide[left >> 8 & 255] << 16 | wide[left & 255];
                    row[8] = wide[right >> 24] << 16 | wide[right >> 16 & 255], row[10] = wide[right >> 8 & 255] << 16 | wide[right & 255];
                    if (k == 3) dots += rowBytes / 4 - 8;
                }
            }
        }
    }
}
static BOOL makeLive(Texture* tex, u32 format, u32 width, u32 height, u32 levels) {
    Arena* arena = &arenas[ARENAS - 1];
    u32 bytes = width * height * 2, i;
    u8* to;

    if (format != C8 || levels != 1 || liveCount == LIVE || ((width | height) & 31) != 0 || (width & (width - 1)) != 0 || (height & (height - 1)) != 0
        || width * height > SQUARES * 1024) {
        return FALSE;
    }
    to = takeTextureRoom(ARENAS - 1, tex, bytes, 0);
    if (to == NULL) return FALSE;
    if (tex->bytes != 0) leaveRoom(tex->arena, tex->to), gfxCounts.textureBytes -= tex->bytes;
    tex->arena = ARENAS - 1;
    live[liveCount].tex = tex;
    for (i = 0; i < SQUARES; i++) live[liveCount].sums[i] = 0xFFFFFFFF;
    tex->live = ++liveCount;
    gfxCounts.textureBytes += bytes;
    tex->to = tex->place = to, tex->bytes = bytes, tex->isFast = FALSE;
    tex->levels = 1, tex->lod = 0;
    tex->address = tex->words[1] = physicalOf(arena, to) >> 3;
    return TRUE;
}

static void update(Texture* tex) {
    u32 size = tex->key[0], address = tex->key[1], colors = tex->key[2];
    u32 format = size >> 20 & 15, width = (size & 1023) + 1, height = (size >> 10 & 1023) + 1, levels = size >> 24, bytes, i, w, h, changes, sum;

    for (i = 0, bytes = 0, w = width, h = height; i < levels; i++) {
        bytes += levelBytes(format, w, h);
        w = w > 1 ? w / 2 : 1, h = h > 1 ? h / 2 : 1;
    }
    changes = changesOf(gameAddress(address), bytes);
    if (colors != 0) changes += changesOf(gameAddress(colors & ~31), format == C4 ? 32 : 512);
    tex->checked = pictureNumber;
    if (tex->bytes != 0 && tex->changes == changes) {
        if (!tex->isFast && !tex->live && tex->words[1] != 0) promote(tex);
        return;
    }
    if (tex->live) {
        if ((pictureNumber + tex->live) & 1) return; // every second picture is enough
        if (live[tex->live - 1].turn) tex->changes = changes; // both halves are done after this one
        updateLive(tex, gameAddress(address), width, height);
        return;
    }
    if (tex->bytes == 0 && fullPicture == pictureNumber) { // not worth a look in this picture
        tex->words[1] = 0;
        return;
    }
    sum = checksum(gameAddress(address), bytes);
    if (colors != 0) sum += checksum(gameAddress(colors & ~31), format == C4 ? 32 : 512);
    tex->changes = changes;
    if (tex->bytes != 0 && tex->sum == sum) return; // something else on the same page changed
    tex->sum = sum;
    tex->version++;
    gfxCounts.newTextures++;
    if (tex->times < 4) tex->times++;
    if (tex->times == 4 && tex->words[1] != 0 && tex->levels != 0 && tex->words[2] != PICA_RGBA8 && makeLive(tex, format, width, height, levels)) {
        updateLive(tex, gameAddress(address), width, height);
        return;
    }
    convert(tex, gameAddress(address), format, width, height, levels);
}
// What the players' shadows were drawn on in this picture stands for the texture that the game copies them to
static Texture shadows;
void gfx_setShadows(u32 address) {
    shadows.words[0] = SHADOW_SIDE | SHADOW_SIDE << 16, shadows.words[1] = address >> 3, shadows.words[2] = 3; // two bytes a dot
    shadows.levels = 1, shadows.scaleS = shadows.scaleT = 1.0f;
}
static BOOL isShadows(u32 address) {
    const ShadowState* state = getShadowState();

    return shadows.words[1] != 0 && state->texBuffers != NULL && gameAddress(address) == state->texBuffers[0];
}

void refreshTexture(Texture* tex) {
    if (tex == &shadows) return;
    if (tex->checked != pictureNumber) update(tex);
}

u32 pictureRegisters(u32 map) { // one number for what getTexture goes by
    u32 at = 0x80 + (map & 3) + (map > 3 ? 0x20 : 0), lut = bpReg[at + 0x18];

    return bpReg[at] + bpReg[at + 4] * 3 + bpReg[at + 8] * 5 + bpReg[at + 0x14] * 7 + (lut + tlutAddress[lut & 1023]) * 9;
}

Texture* getTexture(u32 map) {
    u32 at = 0x80 + (map & 3) + (map > 3 ? 0x20 : 0);
    u32 size = bpReg[at + 8] & 0xFFFFFF, address = (bpReg[at + 0x14] & 0x1FFFFF) << 5, mode = bpReg[at];
    u32 format = size >> 20 & 15, width = (size & 1023) + 1, height = (size >> 10 & 1023) + 1, colors = 0, levels = 1;
    Texture* tex;
    Texture** slot;

    if (format == C4 && isShadows(address)) return &shadows;
    if (format == C4 || format == C8) {
        u32 lut = bpReg[at + 0x18];
        colors = tlutAddress[lut & 1023] | (lut >> 10 & 3);
    }
    if (mode >> 5 & 3) { // it has smaller copies
        levels = ((bpReg[at + 4] >> 8 & 255) + 15) / 16 + 1;
    }
    slot = &table[(address >> 5 ^ address >> 15 ^ colors >> 5) & 1023];
    for (tex = *slot; tex != NULL; tex = tex->next) {
        if (tex->key[0] == (size | levels << 24) && tex->key[1] == address && tex->key[2] == colors) break;
    }
    if (tex == NULL) {
        if (textureCount == TEXTURES) {
            gfx_unknown("too many pictures", textureCount);
            isFull = TRUE;
            return NULL;
        }
        tex = &textures[textureCount++];
        memset(tex, 0, sizeof(*tex));
        tex->key[0] = size | levels << 24, tex->key[1] = address, tex->key[2] = colors;
        tex->next = *slot, *slot = tex;
        update(tex);
    }
    refreshTexture(tex);
    return tex;
}

void gfx_forgetTextures(void) {
    u32 i;

    memset(table, 0, sizeof(table));
    textureCount = liveCount = 0;
    gfxCounts.textureBytes = 0;
    movedCount = moveCount[0] = moveCount[1] = 0;
    for (i = ARENA_TEXTURES; i < ARENAS; i++) forgetRoom(i);
}
