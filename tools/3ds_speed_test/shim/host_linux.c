// The program around the game for a test on a PC: qemu-armeb WORK/speedtest FOLDER_WITH_THE_GAME'S_FILES [FRAMES] [STADIUM] [STEPS_A_PICTURE] [MEMORY_FILE]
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
extern int speedTest_stadium;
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
static int number(const char* s) { int n = 0, minus = *s == '-'; for (s += minus; *s; s++) n = n * 10 + *s - '0'; return minus ? -n : n; }
static unsigned now(void) { int t[2]; call(263, 1, (long)t, 0, 0, 0, 0); return t[0] * 1000000u + t[1] / 1000; }

// For profile.py: the counters of a build with --count
extern char __data_start[] __attribute__((weak)), _end[];
void __gcov_init(void* file) {}
void __gcov_exit(void) {}
void __gcov_merge_add(void) {}
static void saveMemory(const char* path) {
    int file = call(5, (long)path, 01101, 0644, 0, 0, 0);

    call(4, file, (long)__data_start, _end - __data_start, 0, 0, 0);
}

void speedTest_report(int frame);
void speedTest_addToHash(void);

__attribute__((used)) static void start(long* stack) {
    static const char* names[3] = { "/aaaa.dat", "/ZZZZ.dat", "/own_files.bin" };
    char path[512];
    int frames = stack[0] > 2 ? number((char*)stack[3]) : 600, i;
    int steps = stack[0] > 4 ? number((char*)stack[5]) : 1;
    unsigned at = 0, update = 0, draw = 0;
    int first = -1; // the step of the first pitch; before it each step has a picture, as in the app

    if (stack[0] > 3) speedTest_stadium = number((char*)stack[4]);
    for (i = 0; i < 3; i++) {
        strcat(strcpy(path, (char*)stack[2]), names[i]);
        files[i] = call(5, (long)path, 0, 0, 0, 0, 0);
    }
    game_boot();
    for (i = 0; i < frames; i++) {
        if (first < 0 && game_getState(0) && game_getState(6) == 1) {
            first = i;
            OSReport("first pitch after %d steps\n", i);
        }
        noPicture = first >= 0 && (i - first) % steps != steps - 1;
        at = now();
        game_update();
        update += now() - at;
        at = now();
        if (!noPicture) game_draw();
        draw += now() - at;
        speedTest_addToHash();
        if (i % 60 == 59) {
            speedTest_report(i + 1);
            OSReport("   update %d us, draw %d us\n", update / 60, draw / 60);
            update = draw = 0;
        }
    }
    if (stack[0] > 5) saveMemory((char*)stack[6]);
    call(1, 0, 0, 0, 0, 0, 0);
}
__asm__(".global _start\n.type _start, %function\n_start:\n mov r0, sp\n bic sp, sp, #15\n b start\n");
#endif
