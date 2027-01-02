// The parts of the C library that the game uses. devkitARM has no big-endian one.
#define NO_LOOP_CALLS __attribute__((optimize("no-tree-loop-distribute-patterns")))
typedef unsigned char u8;
typedef unsigned u32;
typedef unsigned long long u64;

int errno;
int __float_nan[] = { 0x7FFFFFFF };

// The game copies a batter that it has loaded ahead and doesn't tell the graphics (its European version does)
#define WHOLE_MODEL 0x1000
void DCStoreRange(void* start, u32 size);

NO_LOOP_CALLS void* memcpy(void* to, const void* from, unsigned long size) {
    u8* d = to;
    const u8* s = from;

    if (to == from) return to; // libs/C3 copies a bone to itself
    if (size >= WHOLE_MODEL) DCStoreRange(to, size);
    while (((u32)d & 3) && size) *d++ = *s++, size--;
    if (((u32)s & 3) == 0) {
        for (; size >= 32; size -= 32, d += 32, s += 32) {
            __asm__ volatile("ldmia %0, {r3-r8, r10, r12}\n stmia %1, {r3-r8, r10, r12}" : : "r"(s), "r"(d)
                             : "r3", "r4", "r5", "r6", "r7", "r8", "r10", "r12", "memory");
        }
    }
    for (; size >= 4; size -= 4, d += 4, s += 4) { // the processor reads words from any address
        u32 word;
        __asm__ volatile("ldr %0, [%1]" : "=r"(word) : "r"(s) : "memory");
        *(u32*)d = word;
    }
    while (size--) *d++ = *s++;
    return to;
}
void* __memcpy(void* to, const void* from, unsigned long size) { return memcpy(to, from, size); }

NO_LOOP_CALLS void* memmove(void* to, const void* from, unsigned long size) {
    u8* d = to;
    const u8* s = from;

    if (d <= s || d >= s + size) return memcpy(to, from, size);
    while (size--) d[size] = s[size];
    return to;
}

NO_LOOP_CALLS void* memset(void* to, int value, unsigned long size) {
    u8* d = to;
    u32 word = (u8)value * 0x01010101u;

    while (((u32)d & 3) && size) *d++ = value, size--;
    for (; size >= 16; size -= 16, d += 16) ((u32*)d)[0] = ((u32*)d)[1] = ((u32*)d)[2] = ((u32*)d)[3] = word;
    while (size--) *d++ = value;
    return to;
}

NO_LOOP_CALLS unsigned long strlen(const char* s) { const char* p = s; while (*p) p++; return p - s; }
char* strcpy(char* to, const char* from) { char* d = to; while ((*d++ = *from++)) {} return to; }
char* strncpy(char* to, const char* from, unsigned long n) { char* d = to; while (n && (*d = *from)) d++, from++, n--; while (n--) *d++ = 0; return to; }
char* strcat(char* to, const char* from) { strcpy(to + strlen(to), from); return to; }
int strncmp(const char* a, const char* b, unsigned long n) { for (; n; n--, a++, b++) { if (*a != *b) return (u8)*a - (u8)*b; if (!*a) break; } return 0; }
int strcmp(const char* a, const char* b) { return strncmp(a, b, ~0ul); }

// The processor can't divide.
static inline u32 divide(u32 a, u32 b, u32* rest) {
    u32 q = 0;
    int shift;

    if (b == 0 || a < b) { *rest = a; return 0; }
    for (shift = __builtin_clz(b) - __builtin_clz(a); shift >= 0; shift--) {
        q <<= 1;
        if (a >= b << shift) a -= b << shift, q |= 1;
    }
    *rest = a;
    return q;
}
u32 __aeabi_uidiv(u32 a, u32 b) { u32 rest; return divide(a, b, &rest); }
int __aeabi_idiv(int a, int b) { u32 rest, q = divide(a < 0 ? -(u32)a : a, b < 0 ? -(u32)b : b, &rest); return (a ^ b) < 0 ? -q : q; }
// The result goes in r0 and the rest in r1, as the two halves of a big-endian u64 do.
u64 __aeabi_uidivmod(u32 a, u32 b) { u32 rest, q = divide(a, b, &rest); return (u64)q << 32 | rest; }
u64 __aeabi_idivmod(int a, int b) {
    u32 rest, q = divide(a < 0 ? -(u32)a : a, b < 0 ? -(u32)b : b, &rest);
    return (u64)((a ^ b) < 0 ? -q : q) << 32 | (a < 0 ? -rest : rest);
}

static u32 randNext = 1;
int rand(void) { randNext = randNext * 1103515245 + 12345; return randNext >> 16 & 0x7FFF; }
void srand(u32 seed) { randNext = seed; }

double sqrt(double x) { return __builtin_sqrt(x); }
double __frsqrte(double x) { return 1.0 / __builtin_sqrt(x); }
float __fabsf(float x) { return __builtin_fabsf(x); }

static inline float reduce(float x, int* quarter) {
    *quarter = (int)(x * 0.63661977f + (x < 0 ? -0.5f : 0.5f));
    return x - *quarter * 1.5703125f - *quarter * 4.8382679e-4f;
}
static inline float sinPart(float r) { float s = r * r; return r + r * s * (-1.6666654e-1f + s * (8.3321609e-3f - s * 1.9515296e-4f)); }
static inline float cosPart(float r) { float s = r * r; return 1.0f - 0.5f * s + s * s * (4.1666646e-2f + s * (-1.3887316e-3f + s * 2.4433157e-5f)); }
float sinf(float x) {
    int q;
    float r = reduce(x, &q), v = q & 1 ? cosPart(r) : sinPart(r);
    return q & 2 ? -v : v;
}
float cosf(float x) {
    int q;
    float r = reduce(x, &q), v = q & 1 ? sinPart(r) : cosPart(r);
    return (q + 1) & 2 ? -v : v;
}
float tanf(float x) { return sinf(x) / cosf(x); }
double acos(double);
float acosf(float x) { return acos(x); }
