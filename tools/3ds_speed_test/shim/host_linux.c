// The program around the game for a test on a PC: qemu-armeb WORK/speedtest FOLDER_WITH_THE_GAME'S_FILES [FRAMES] [STADIUM] [STEPS_A_PICTURE]
#ifndef SPEED_TEST_3DS
#include "host.h"

static long call(long number, long a, long b, long c, long d, long e, long f) {
    register long r7 __asm__("r7") = number, r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c,
                  r3 __asm__("r3") = d, r4 __asm__("r4") = e, r5 __asm__("r5") = f;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7) : "memory");
    return r0;
}
unsigned long strlen(const char*);
char* strcpy(char*, const char*);
char* strcat(char*, const char*);
void OSReport(const char*, ...);
extern int speedTest_stadium, speedTest_isPlayed;
extern unsigned speedTest_pad;
static int files[3];

void host_print(const char* text) { call(4, 1, (long)text, strlen(text), 0, 0, 0); }
void host_stop(const char* text) {
    host_print("\nStopped: ");
    host_print(text);
    host_print("\n");
    *(volatile int*)0 = 0; // so that a debugger or a core file shows where
    call(1, 1, 0, 0, 0, 0, 0);
}
int host_read(int file, unsigned offset, unsigned size, void* to) {
    OSReport("read %d %x %x\n", file, offset, size);
    call(19, files[file], offset, 0, 0, 0, 0);
    return call(3, files[file], (long)to, size, 0, 0, 0) == size;
}
unsigned* host_split(unsigned count) { return 0; }
static int number(const char* s) { int n = 0, minus = *s == '-'; for (s += minus; *s; s++) n = n * 10 + *s - '0'; return minus ? -n : n; }
static unsigned now(void) { int t[2]; call(263, 1, (long)t, 0, 0, 0, 0); return t[0] * 1000000u + t[1] / 1000; }

#ifdef GRAPHICS // the words for the 3DS's graphics chip are made, but nobody draws
void gfx_setMemory(unsigned which, unsigned value);
void gfx_startPicture(unsigned* words, unsigned count);
unsigned gfx_endPicture(void);
unsigned gfx_getCount(unsigned which);
extern unsigned gfx_wrongs;
static int keepNothing; // the words are copied
void checkWords(const unsigned* words, unsigned count, unsigned start, unsigned end, unsigned width, unsigned height); // host_linux_check.c
// The words in the order in which the chip reads them, with the jumps followed as it does
static unsigned flat[0x100000];
static int jumpCount;
static unsigned followJumps(unsigned* words, unsigned count) {
    unsigned *at = words, *end, *fill = (unsigned*)gfx_getCount(61), to = 0, size[2] = { 0 }, address[2] = { 0 }, steps = 0;

    if ((end = (unsigned*)gfx_getCount(60)) == 0) end = words + count;
    else { // as the SDK ends them
        do words[count++] = 0x78563412, words[count++] = 0x10000F00; while (count & 3);
        *fill = __builtin_bswap32((unsigned)(words + count - (unsigned*)gfx_getCount(62)) / 2);
    }
    while (at < end) {
        unsigned value = at[0], head = at[1], name = __builtin_bswap32(head) & 0xFFFF, more = __builtin_bswap32(head) >> 20 & 255;

        if (name == 0x238 || name == 0x239) size[name & 1] = __builtin_bswap32(value) << 3;
        if (name == 0x23A || name == 0x23B) address[name & 1] = __builtin_bswap32(value) << 3;
        if (name == 0x23C || name == 0x23D) {
            if (at + 2 != end) host_stop("a jump that isn't the last");
            at = (unsigned*)address[name & 1], end = at + size[name & 1] / 4;
            if (((unsigned)at | size[name & 1]) & 15 || size[name & 1] == 0 || ++steps > 2000) host_stop("a jump to an odd place");
            jumpCount++;
            continue;
        }
        for (more += 2 + (more & 1); more != 0; more--) {
            if (name >= 0x238 && name < 0x23C) at++;
            else flat[to++] = *at++;
        }
    }
    if (at != end) host_stop("a stretch that doesn't end with a command");
    if (fill != 0 && gfx_getCount(60) != 0 && end != words + count) host_stop("the words don't end where they should");
    return to;
}
static void drawPicture(void) {
    static unsigned char memory[0x1500000] __attribute__((aligned(128)));
    static const unsigned sizes[6] = { 0x600000, 0xC0000, 0xC0000, 2560 << 10, 2688 << 10, 0x5A0000 }; // about as on the 3DS
    static unsigned places[7];
    static unsigned words[0x80000] __attribute__((aligned(16))), kept[0x50000] __attribute__((aligned(16)));
    static int count;
    unsigned i;

    if (count++ == 0) {
        places[0] = (unsigned)memory;
        for (i = 0; i < 6; i++) places[i + 1] = places[i] + sizes[i];
        for (i = 0; i < 18; i++) gfx_setMemory(i, i % 3 == 2 ? sizes[i / 3] : places[i / 3]);
        gfx_setMemory(100, places[0]);
        gfx_setMemory(101, places[6]);
        gfx_setMemory(104, 0);
        gfx_setMemory(105, (unsigned)kept), gfx_setMemory(106, (unsigned)kept), gfx_setMemory(107, sizeof(kept));
        gfx_setMemory(108, !keepNothing);
    }
    gfx_startPicture(words, sizeof(words) / 4);
    game_draw(1);
    checkWords(words, gfx_endPicture(), (unsigned)memory, (unsigned)memory + sizeof(memory), 256, 256);
    gfx_setMemory(102, sizeof(words) / 4);
    gfx_setMemory(103, (unsigned)words);
    game_draw(0);
    checkWords(flat, followJumps(words, gfx_endPicture()), (unsigned)memory, (unsigned)memory + sizeof(memory), 240, 400);
    if (count % 60 == 0) {
        static const char* names[] = { "draws", "triangles", "new meshes", "changed meshes", "new textures", "texture bytes", "words", "lost", "unknown", "changed corners", "loose shapes", "states", "kept objects", "thrown out", "pictures not there yet" };
        OSReport("jumps %d, kept words %d, ", jumpCount, gfx_getCount(63) / 4);
        for (i = 0; i < 15; i++) OSReport("%s %d, ", names[i], gfx_getCount(i));
        OSReport("meshes %d bytes, picture %d, wrong so far %d\n", gfx_getCount(32), gfx_getCount(33), gfx_wrongs);
    }
}
#endif

void speedTest_report(int frame);
void speedTest_addToHash(void);

__attribute__((used)) static void start(long* stack) {
    static const char* names[3] = { "/aaaa.dat", "/ZZZZ.dat", "/own_files.bin" };
    char path[512];
    int frames = stack[0] > 2 ? number((char*)stack[3]) : 600, i;
    int steps = stack[0] > 4 ? number((char*)stack[5]) : 1;
    unsigned random = 1, at = 0, update = 0, draw = 0;
    int first = -1; // the step of the first pitch; before it each step has a picture, as in the app

    if (stack[0] > 3) speedTest_stadium = number((char*)stack[4]);
    if (speedTest_stadium >= 10) random = speedTest_stadium / 10, speedTest_stadium %= 10, speedTest_isPlayed = 1; // by somebody who presses anything
    for (i = 0; i < 3; i++) {
        strcat(strcpy(path, (char*)stack[2]), names[i]);
        files[i] = call(5, (long)path, 0, 0, 0, 0, 0);
    }
    game_boot();
    for (i = 0; i < frames && !game_getState(7); i++) {
        if (first < 0 && game_getState(0) && game_getState(6) == 1) {
            first = i;
            OSReport("first pitch after %d steps\n", i);
        }
        noPicture = first >= 0 && (i - first) % steps != steps - 1;
        at = now();
        if (i % 12 == 0) {
            random = random * 1103515245 + 12345;
            speedTest_pad = (random >> 28 & 3 ? 0x100 : 0) << 16 | (random >> 27 & 7 ? 0 : 1u << (16 + 5 + (random >> 20 & 7))) | (random >> 12 & 0xFFFF);
        }
        game_update();
        update += now() - at;
        at = now();
#ifdef GRAPHICS
        if (!noPicture) drawPicture();
#else
        if (!noPicture) game_draw(0);
#endif
        draw += now() - at;
        speedTest_addToHash();
        if (i % 60 == 59) {
            speedTest_report(i + 1);
            OSReport("   update %d us, draw %d us\n", update / 60, draw / 60);
            update = draw = 0;
        }
    }
    call(1, 0, 0, 0, 0, 0, 0);
}
__asm__(".global _start\n.type _start, %function\n_start:\n mov r0, sp\n bic sp, sp, #15\n b start\n");
#endif
