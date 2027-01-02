// What both tests have: the logs, the game's files, and loading the game's side.
#ifndef COMMON_H
#define COMMON_H
#include <3ds.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "game.h"

#define TICKS_PER_SECOND 268111856.0
#define MS(ticks) ((ticks) * 1000.0 / TICKS_PER_SECOND)
extern const u8 gameData[], gameDataEnd[];
enum { STATE_RUNNING, STATE_FILES, STATE_INNING, STATE_OUTS, STATE_AWAY, STATE_HOME, STATE_STATUS, STATE_OVER }; // game_getState
enum { OPTION_STADIUM, OPTION_SKIP_SKIN, OPTION_NO_PICTURE, OPTION_PLAYED, OPTION_PAD };            // game_setOption

static PrintConsole top, bottom;
static FILE* pack;

// ---- The logs. Each run has its own number: log-001.txt says what the screen says and more, pictures-001.csv has the
// times of each picture. They are closed after each write, so a crash or an empty battery costs at most one part.
static FILE* result;
static char logPath[64], picturesPath[64];
static int logNumber;
static char gameText[0x10000]; // what the game printed since the last save
static u32 gameTextSize, gameTextLost;
static bool isTiming; // writing to the SD card would take time then

static void note(const char* text, ...) { // in the file only
    va_list args;
    if (!result) return;
    va_start(args, text);
    vfprintf(result, text, args);
    va_end(args);
}
static void say(const char* text, ...) { // on the screen and in the file
    va_list args;
    va_start(args, text);
    vprintf(text, args);
    va_end(args);
    if (result) {
        va_start(args, text);
        vfprintf(result, text, args);
        va_end(args);
    }
}
static void saveLog(void) {
    if (!result) return;
    if (gameTextSize) {
        note("-- The game says:\n");
        fwrite(gameText, 1, gameTextSize, result);
        if (gameText[gameTextSize - 1] != '\n') note("\n");
        if (gameTextLost) note("(and %lu more characters)\n", gameTextLost);
        note("--\n");
        gameTextSize = gameTextLost = 0;
    }
    fclose(result);
    result = fopen(logPath, "a");
}
static void openLog(void) {
    struct stat info;

    mkdir(LOG_FOLDER, 0777);
    for (logNumber = 1; logNumber < 1000; logNumber++) {
        snprintf(logPath, sizeof(logPath), LOG_FOLDER "/log-%03d.txt", logNumber);
        snprintf(picturesPath, sizeof(picturesPath), LOG_FOLDER "/pictures-%03d.csv", logNumber);
        if (stat(logPath, &info) != 0) break;
    }
    if (logNumber < 1000) result = fopen(logPath, "w");
    if (!result) printf("\x1b[31mNo log: the SD card can't be written.\x1b[0m\n\n");
}

static void openPack(void);
#include "link.h"

static void startAgain(void) {
    printf("Starting again...\n");
    if (result) fclose(result);
    link_close();
    link_startAgain();
    gfxExit();
    exit(0);
}
// Until START. A PC with the helper can fetch the logs then, and bring a new version, which starts at once.
static void waitForStart(void) {
    bool isSaid = false;

    link_open();
    printf("Or leave it here: your PC can fetch\nthe logs and bring a new version.\n");
    while (aptMainLoop()) {
        int done = link_poll();

        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        if (done == LINK_DONE && !isSaid) printf("The logs are on your PC.\n"), isSaid = true;
        if (done == LINK_UPDATED) startAgain();
        gspWaitForVBlank();
    }
    link_close();
}
static void stop(const char* text) {
    consoleSelect(&bottom);
    printf("\n\x1b[31mStopped: %s\x1b[0m\n\n", text);
    if (result) {
        note("Stopped: %s\n", text);
        saveLog();
        fclose(result);
        result = NULL;
        printf("The log is on the SD card:\n%s\n\n", logPath + 5);
    }
    printf("Press START to leave.\n");
    waitForStart();
    gfxExit();
    exit(0);
}
static void describeConsole(bool isNew) {
    static const char* models[] = { "3DS", "3DS XL", "New 3DS", "2DS", "New 3DS XL", "New 2DS XL" };
    char version[64] = "unknown";
    u8 model = 255;
    time_t now = time(NULL);

    if (R_SUCCEEDED(cfguInit())) {
        CFGU_GetSystemModel(&model);
        cfguExit();
    }
    osGetSystemVersionDataString(NULL, NULL, version, sizeof(version));
    note(NAME " " VERSION ", run %d, built " __DATE__ " " __TIME__ "\n", logNumber);
    note("Started %s", asctime(localtime(&now)));
    note("%s (%s), system %s, kernel %08lx, %lld KB free for the app, faster clock off\n", model < 6 ? models[model] : "Unknown model", isNew ? "New" : "Old", version,
         osGetKernelVersion(), (long long)osGetMemRegionFree(MEMREGION_APPLICATION) / 1024);
}

// ---- What the game's side asks for
typedef struct Piece {
    u32 file, offset, size, at;
} Piece;
static Piece* pieces;
static u32 pieceCount;

static void hostPrint(const char* text) {
    u32 size = strlen(text), room = sizeof(gameText) - gameTextSize;

    if (size > room) gameTextLost += size - room, size = room;
    memcpy(gameText + gameTextSize, text, size);
    gameTextSize += size;
    if (!isTiming) saveLog();
}
static void hostStop(const char* text) { stop(text); }
static void (*hostSplit)(); // picture_split, with graphics
static int hostRead(u32 file, u32 offset, u32 size, void* to) {
    u32 i;

    for (i = 0; i < pieceCount; i++) {
        if (pieces[i].file == file && pieces[i].offset == offset && pieces[i].size >= size) {
            return fseek(pack, pieces[i].at, SEEK_SET) == 0 && fread(to, 1, size, pack) == size;
        }
    }
    char text[64];
    snprintf(text, sizeof(text), "file %lx %lx %lx isn't packed", file, offset, size);
    stop(text);
    return 0;
}

static void closePack(void) {
    if (pack) fclose(pack);
    pack = NULL;
    free(pieces);
    pieces = NULL;
    romfsUnmount("romfs");
}
// They are in the app's own file, or in the one of a version before, where only the program came over Wi-Fi
static bool openFiles(void) {
    char path[270];
    u32 at = filesIn(appPath);
    Handle file;

    snprintf(path, sizeof(path), at ? "%s" : "%s.files", appPath + 5); // without sdmc:
    if (!at) {
        char whole[270];
        snprintf(whole, sizeof(whole), "sdmc:%s", path);
        at = filesIn(whole);
    }
    if (at == 0) return romfsInit() == 0; // an emulator, or a start from somewhere else
    return R_SUCCEEDED(FSUSER_OpenFileDirectly(&file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, path), FS_OPEN_READ, 0))
        && R_SUCCEEDED(romfsMountFromFile(file, at, "romfs"));
}
static void openPack(void) {
    u32 head[2];

    if (!openFiles() || !(pack = fopen("romfs:/files.bin", "rb")) || fread(head, 4, 2, pack) != 2 || head[0] != 0x4B434150) {
        stop("the game's files can't be read");
    }
    pieceCount = head[1];
    pieces = malloc(pieceCount * sizeof(Piece));
    if (fread(pieces, sizeof(Piece), pieceCount, pack) != pieceCount) stop("the game's files can't be read");
}

// The processor looks up where each page of memory is, and remembers only some of them. Pages are 4 KB, but the system
// may use ones of 64 KB or 1 MB where the real place is a multiple of that too, and then it remembers all of the game.
// So this tries where the game's data lies best. The system gives no address, so the time for reading tells.
#define PAGE 0x1000u
#define PROBE_PAGES 256
#define PAGES_PER_MB 256
#define PADDING 0x09000000u

static double probe(u32 address) { // cycles to read a word from each of many pages; the words themselves are in the cache
    u64 began = 0;
    u32 sum = 0;
    int round, i;

    for (round = 0; round < 9; round++) {
        if (round == 1) began = svcGetSystemTick(); // the first round only fills the cache
        for (i = 0; i < PROBE_PAGES; i++) sum += *(vu32*)(address + i * (PAGE + 32));
    }
    (void)sum;
    return (double)(svcGetSystemTick() - began) / (8 * PROBE_PAGES);
}
static Result allocate(u32 address, u32 size) {
    u32 got;
    return size == 0 ? 0 : svcControlMemory(&got, address, 0, size, MEMOP_ALLOC, MEMPERM_READWRITE);
}
static void release(u32 address, u32 size) {
    u32 got;
    if (size != 0) svcControlMemory(&got, address, 0, size, MEMOP_FREE, 0);
}
static double tryPadding(u32 pages, u32 total) { // what a read costs with that many pages before the game's data
    double cycles = -1;

    if (R_FAILED(allocate(PADDING, pages * PAGE))) return -1;
    if (R_SUCCEEDED(allocate(GAME_DATA, total))) {
        cycles = probe(GAME_DATA);
        release(GAME_DATA, total);
    }
    release(PADDING, pages * PAGE);
    return cycles;
}
#ifndef GRAPHICS
static void placeGame(u32 total) {
    u32 pages, best = 0, linear;
    double none, cycles, least;
    Result error;

    none = least = tryPadding(0, total);
    note("Cycles to read from a page by what lies before the game's data: %.1f with nothing;", none);
    for (pages = 1; pages < 16; pages++) { // for pages of 64 KB
        cycles = tryPadding(pages, total);
        note(" %.1f", cycles);
        if (cycles >= 0 && cycles < least * 0.9) least = cycles, best = pages;
    }
    note("; for 1 MB");
    for (pages = best + 16; pages < PAGES_PER_MB; pages += 16) {
        cycles = tryPadding(pages, total);
        note(" %.1f", cycles);
        if (cycles >= 0 && cycles < least * 0.9) least = cycles, best = pages;
    }
    note("\n");
    if (R_SUCCEEDED(svcControlMemory(&linear, 0, 0, 0x200000, MEMOP_ALLOC_LINEAR, MEMPERM_READWRITE))) {
        u32 start = (linear + 0xFFFFF) & ~0xFFFFF;
        note("In linear memory at %08lx: %.1f\n", linear, probe(start + (PAGE + 32) * PROBE_PAGES <= linear + 0x200000 ? start : linear));
        svcControlMemory(&linear, linear, 0, 0x200000, MEMOP_FREE, 0);
    }
    allocate(PADDING, best * PAGE);
    error = allocate(GAME_DATA, total);
    if (R_FAILED(error)) {
        char text[64];
        snprintf(text, sizeof(text), "no memory for the game (%08lx)", error);
        stop(text);
    }
    note("The game's %lu KB lie behind %lu pages: %.1f\n", total / 1024, best, probe(GAME_DATA));
}

#else
static void placeGame(u32 total) { // the speed test found that its place makes no difference
    Result error = allocate(GAME_DATA, total);

    if (R_FAILED(error)) stop("no memory for the game");
}
#endif

static void loadGame(void) {
    u32 size = gameDataEnd - gameData, i;
    u32 total;
    void (*table[4])() = { (void (*)())hostPrint, (void (*)())hostStop, (void (*)())hostRead, hostSplit };

    // size of data and bss together, which the build writes after the data
    memcpy(&total, gameDataEnd - 4, 4);
    placeGame((total + 0xFFFFF) & ~0xFFFFF);
    memset((void*)GAME_DATA, 0, total);
    memcpy((void*)GAME_DATA, gameData, size - 4);
    for (i = 0; i < 4; i++) ((u32*)GAME_DATA)[i] = (u32)table[i];
}

#endif
