// Reads the words for the 3DS's graphics chip as the chip does, and says where they don't keep to what a real one needs.
// An emulator draws such a picture well, where the console stops or draws something else. The rules are from 3dbrew
// (GPU/Pitfalls) and the book of CitroGX. Only for the Linux program.
#ifdef GRAPHICS
#include "host.h"

void OSReport(const char*, ...);
#define SWAP __builtin_bswap32
unsigned gfx_wrongs;
static unsigned memoryStart, memoryEnd;

static void wrong(const char* what, unsigned a, unsigned b) {
    static const char* said[40];
    static unsigned times[40];
    int i;

    gfx_wrongs++;
    for (i = 0; i < 40 && said[i] && said[i] != what; i++) {}
    if (i == 40) return;
    said[i] = what;
    if (times[i]++ < 3) OSReport("WRONG: %s (%x %x)\n", what, a, b);
}
static int isInside(unsigned at, unsigned size) { return at >= memoryStart && at + size <= memoryEnd; }
static int isFinite(unsigned word) { return (word >> 23 & 255) < 190; }
static int isSide(unsigned n) { return n >= 8 && n <= 1024 && (n & (n - 1)) == 0; }

static void checkCorners(const unsigned* reg) {
    static const unsigned char sizes[4] = { 1, 1, 2, 4 };
    unsigned i, k, c, j, n, base = reg[0x200] << 3, count = reg[0x228], most = 0, has = reg[0x202] >> 16 & 0xFFF;
    const unsigned short* list = (const unsigned short*)(base + (reg[0x227] & 0x7FFFFFFF));

    if (count == 0 || count % 3 != 0) wrong("the number of corners", count, 0);
    if (!isInside((unsigned)list, count * 2)) {
        wrong("the list is outside", (unsigned)list, count);
        return;
    }
    for (i = 0; i < count; i++) {
        n = __builtin_bswap16(list[i]);
        if (n > most) most = n;
    }
    if (reg[0x202] >> 28 != 4) wrong("the number of parts", reg[0x202], 0);
    for (i = 0; i < 12; i++) {
        unsigned start = base + reg[0x203 + i * 3], order = reg[0x204 + i * 3], about = reg[0x205 + i * 3], parts = about >> 28, step = about >> 16 & 255, at = 0;

        if (parts == 0) continue;
        if (!isInside(start, (most + 1) * step)) {
            wrong("corners outside", start, most);
            continue;
        }
        for (k = 0; k < parts; k++) {
            unsigned which = k < 8 ? order >> 4 * k & 15 : about >> 4 * (k - 8) & 15;
            unsigned form = which < 8 ? reg[0x201] >> 4 * which & 15 : reg[0x202] >> 4 * (which - 8) & 15;
            unsigned size = sizes[form & 3], of = (form >> 2) + 1;

            if (has >> which & 1) wrong("a part that is there twice", which, reg[0x202]);
            has |= 1 << which;
            if ((start + at) % size != 0) wrong("a part at an odd place", start, at);
            for (c = 0; size == 4 && c <= most; c++) {
                for (j = 0; j < of; j++) {
                    unsigned v = SWAP(*(unsigned*)(start + at + c * step + j * 4));
                    if (!isFinite(v)) wrong("a number that isn't finite", v, c);
                }
            }
            at += size * of;
        }
        if (at != step) wrong("a row that isn't the sum of its parts", at, step);
        if (step & 1) wrong("an odd row", step, 0);
    }
    if (has != 31) wrong("a part of the corners isn't there", has, 0);
}

static void checkPictures(const unsigned* reg, unsigned* shown, int hasForgotten) {
    static const unsigned short units[3] = { 0x82, 0x92, 0x9A }, kinds[3] = { 0x8E, 0x96, 0x9E };
    static const unsigned char bits[16] = { 32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8, 0, 0 };
    unsigned i, k;
    int isNew = 0;

    for (i = 0; i < 3; i++) {
        unsigned size = reg[units[i]], address = reg[units[i] + 3] << 3, kind = reg[kinds[i]] & 15;
        unsigned w = size >> 16, h = size & 0xFFFF, levels = (reg[units[i] + 2] >> 16 & 15) + 1, bytes = 0;

        if (!(reg[0x80] >> i & 1)) continue;
        if (address % 128 != 0) wrong("a picture at an odd place", address, i);
        if (!isSide(w) || !isSide(h)) wrong("the size of a picture", size, i);
        for (k = 0; k < levels; k++) {
            if (w >> k < 8 || h >> k < 8) wrong("a copy that is too small", size, levels);
            bytes += (w >> k) * (h >> k) * bits[kind] / 8;
        }
        if (bits[kind] < 8) wrong("a picture of a kind that can't be in the fast memory", kind, 0);
        if (!isInside(address, bytes)) wrong("a picture outside", address, size);
        if (shown[i] != address) isNew = 1;
        shown[i] = address;
    }
    if (isNew && !hasForgotten) wrong("a new picture, and the one before isn't forgotten", reg[0x80], 0);
}

static void checkStages(const unsigned* reg) {
    static const unsigned short stages[6] = { 0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8 };
    static const unsigned char uses[16] = { 1, 3, 3, 3, 7, 3, 3, 3, 7, 7 };
    unsigned i, half, k;

    for (i = 0; i < 12; i++) {
        unsigned stage = stages[i / 2], from, used, seen = 0, kinds = 0;

        half = i % 2 * 16;
        from = reg[stage] >> half, used = uses[reg[stage + 2] >> half & 15];
        for (k = 0; k < 3; k++) {
            unsigned source = from >> 4 * k & 15;

            if (!(used >> k & 1) || source >= 6) continue;
            kinds += !(seen >> source & 1), seen |= 1 << source;
            if (source >= 3 && !(reg[0x80] >> (source - 3) & 1)) wrong("a stage reads a picture that is off", i, reg[0x80]);
        }
        if (i > 1 && kinds > 2) wrong("a late stage with three pictures or colors", i, reg[stage]);
    }
}

// width and height: of what it draws on
void checkWords(const unsigned* words, unsigned count, unsigned start, unsigned end, unsigned width, unsigned height) {
    static unsigned reg[0x300];
    unsigned at = 0, row = 0, column = 0, i, k, shown[3] = { 0 };
    int hasForgotten = 0;

    memoryStart = start, memoryEnd = end;
    while (at + 1 < count) {
        unsigned value = SWAP(words[at]), head = SWAP(words[at + 1]), more = head >> 20 & 255, to = head & 0xFFFF, mask = 0;

        at += 2;
        if ((head & 0x70000000) || to >= 0x300 || at + more > count) {
            wrong("not a command", head, at);
            return;
        }
        for (k = 0; k < 4; k++) mask |= head >> (16 + k) & 1 ? 255u << 8 * k : 0;
        for (i = 0; i <= more; i++) {
            unsigned v = i == 0 ? value : SWAP(words[at + i - 1]), r = to + (head >> 31 ? i : 0);

            reg[r] = (reg[r] & ~mask) | (v & mask);
            if (r == 0x80 && (v & 0x10000)) hasForgotten = 1;
            if (r == 0x2C0) row = v & 127, column = 0;
            if (r == 0x2C1 && row < 96) {
                if (!isFinite(v)) wrong("a uniform that isn't finite", row, v);
                if (++column == 4) column = 0, row++;
            }
            if (r == 0x22F) {
                checkCorners(reg);
                checkPictures(reg, shown, hasForgotten);
                checkStages(reg);
                hasForgotten = 0;
                if ((reg[0x66] & 1023) >= width || (reg[0x67] & 1023) >= width || reg[0x66] >> 16 >= height || reg[0x67] >> 16 >= height
                    || (reg[0x66] & 1023) > (reg[0x67] & 1023) || reg[0x66] >> 16 > reg[0x67] >> 16) {
                    wrong("the edges", reg[0x66], reg[0x67]);
                }
                if (reg[0x245] & 1) wrong("the chip isn't ready to draw", reg[0x245], 0);
            }
        }
        at += more + (more & 1);
    }
    if (at != count) wrong("the number of words", at, count);
}
#endif
