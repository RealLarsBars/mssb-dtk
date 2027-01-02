// Times a match of Mario Superstar Baseball without graphics or sound on a 3DS, to see what is left for those.
#include <3ds.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define GAME_CODE 0x00102000u // as in game.ld
#define GAME_DATA 0x0A000000u
#define TICKS_PER_SECOND 268111856.0
#define PICTURES_PER_PART 300 // 10 seconds of play
#define PARTS 18
#define VERSION "4"
#define LOG_FOLDER "sdmc:/baseball-speed-test"

u32 __stacksize__ = 0x40000;
u32 __ctru_heap_size = 0x800000;
u32 __ctru_linear_heap_size = 0x400000;

extern const u8 gameData[], gameDataEnd[];
int callGame(int a, int b, u32 entry);
enum { GAME_BOOT, GAME_UPDATE, GAME_DRAW, GAME_GET_STATE, GAME_SET_OPTION };
#define GAME(entry, a, b) callGame(a, b, GAME_CODE + (entry) * 4)
enum { STATE_RUNNING, STATE_FILES, STATE_INNING, STATE_OUTS, STATE_AWAY, STATE_HOME, STATE_STATUS }; // game_getState
enum { OPTION_STADIUM, OPTION_SKIP_SKIN, OPTION_NO_PICTURE };                                       // game_setOption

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

static void waitForStart(void) {
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gspWaitForVBlank();
    }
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
    note("Baseball speed test " VERSION ", run %d, built " __DATE__ " " __TIME__ "\n", logNumber);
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

static void openPack(void) {
    u32 head[2];

    if (romfsInit() || !(pack = fopen("romfs:/files.bin", "rb")) || fread(head, 4, 2, pack) != 2 || head[0] != 0x4B434150) {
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

static void loadGame(void) {
    u32 size = gameDataEnd - gameData, i;
    u32 total;
    void (*table[3])() = { (void (*)())hostPrint, (void (*)())hostStop, (void (*)())hostRead };

    // size of data and bss together, which the build writes after the data
    memcpy(&total, gameDataEnd - 4, 4);
    placeGame((total + 0xFFFFF) & ~0xFFFFF);
    memset((void*)GAME_DATA, 0, total);
    memcpy((void*)GAME_DATA, gameData, size - 4);
    for (i = 0; i < 3; i++) ((u32*)GAME_DATA)[i] = (u32)table[i];
}

// ---- Timing
typedef struct Times {
    double update, draw, worst;
    int pictures, slow, loads;
    double loading, longestLoad;
} Times;
typedef struct Picture {
    float first, second, draw;
    u8 loaded, inning, outs, status;
} Picture;
static Picture pictures[PICTURES_PER_PART];
static int pictureCount;
static const int limits[] = { 10, 15, 20, 25, 33, 50, 100 }; // ms
#define LIMITS (int)(sizeof(limits) / sizeof(limits[0]))
static int spread[2][LIMITS + 1]; // how many pictures took up to each, and more
#define MS(ticks) ((ticks) * 1000.0 / TICKS_PER_SECOND)

// Two steps of the rules and one picture, which have 1/30 s: 60 steps and 30 pictures a second
static void addPicture(Times* t) {
    int files = GAME(GAME_GET_STATE, STATE_FILES, 0);
    u64 a, b, c;
    double first, second, update, draw;
    Picture* picture = &pictures[pictureCount++];

    isTiming = true;
    GAME(GAME_SET_OPTION, OPTION_NO_PICTURE, 1); // it leaves out what only shows
    a = svcGetSystemTick();
    GAME(GAME_UPDATE, 0, 0);
    b = svcGetSystemTick();
    first = MS(b - a);
    GAME(GAME_SET_OPTION, OPTION_NO_PICTURE, 0);
    a = svcGetSystemTick();
    GAME(GAME_UPDATE, 0, 0);
    b = svcGetSystemTick();
    GAME(GAME_DRAW, 0, 0);
    c = svcGetSystemTick();
    isTiming = false;
    second = MS(b - a), draw = MS(c - b), update = first + second;
    *picture = (Picture){ first, second, draw, GAME(GAME_GET_STATE, STATE_FILES, 0) - files, GAME(GAME_GET_STATE, STATE_INNING, 0),
                          GAME(GAME_GET_STATE, STATE_OUTS, 0), GAME(GAME_GET_STATE, STATE_STATUS, 0) };
    if (picture->loaded) { // reading from the SD card isn't what this is about
        t->loads += picture->loaded;
        t->loading += update + draw;
        if (update + draw > t->longestLoad) t->longestLoad = update + draw;
        return;
    }
    t->update += update;
    t->draw += draw;
    if (update + draw > t->worst) t->worst = update + draw;
    if (update + draw > 1000.0 / 30) t->slow++;
    t->pictures++;
}

static void notePart(int part, bool skip, const Times* t, double seconds) {
    FILE* file;
    bool noted[PICTURES_PER_PART] = { false };
    int i, j, k;

    note("  %d pictures in %.1f s; inning %d, %d out, score %d:%d, status %d\n", pictureCount, seconds, GAME(GAME_GET_STATE, STATE_INNING, 0),
         GAME(GAME_GET_STATE, STATE_OUTS, 0), GAME(GAME_GET_STATE, STATE_AWAY, 0), GAME(GAME_GET_STATE, STATE_HOME, 0), GAME(GAME_GET_STATE, STATE_STATUS, 0));
    if (t->loads) note("  %d files loaded in %.0f ms, longest wait %.0f ms (not counted above)\n", t->loads, t->loading, t->longestLoad);
    note("  slowest (picture: step + step + draw):");
    for (k = 0; k < 5; k++) {
        float most = 0;

        for (i = 0, j = -1; i < pictureCount; i++) {
            float time = pictures[i].first + pictures[i].second + pictures[i].draw;
            if (!pictures[i].loaded && !noted[i] && time > most) most = time, j = i;
        }
        if (j < 0) break;
        noted[j] = true;
        note(" %d: %.1f+%.1f+%.1f", j + 1, pictures[j].first, pictures[j].second, pictures[j].draw);
    }
    note("\n");
    for (i = 0; i < pictureCount; i++) {
        float time = pictures[i].first + pictures[i].second + pictures[i].draw;

        if (pictures[i].loaded) continue;
        for (j = 0; j < LIMITS && time > limits[j]; j++) {}
        spread[skip][j]++;
    }
    if (result && (file = fopen(picturesPath, "a"))) {
        if (part == 0) fprintf(file, "part,picture,light,first step ms,second step ms,draw ms,files loaded,inning,outs,status\n");
        for (i = 0; i < pictureCount; i++) {
            const Picture* p = &pictures[i];
            fprintf(file, "%d,%d,%d,%.3f,%.3f,%.3f,%d,%d,%d,%d\n", part + 1, i + 1, skip, p->first, p->second, p->draw, p->loaded, p->inning, p->outs, p->status);
        }
        fclose(file);
    }
}
static void noteSpread(const char* name, const int* counts) {
    int i;

    note("%s pictures by time:", name);
    for (i = 0; i < LIMITS; i++) note(" up to %d ms %d,", limits[i], counts[i]);
    note(" longer %d\n", counts[LIMITS]);
}

static void showPart(const char* name, const Times* t) {
    double update = t->update / t->pictures, draw = t->draw / t->pictures;

    say("%-9s %5.1f %5.1f %5.1f %6.1f %5d%%\n", name, update, draw, update + draw, t->worst, t->slow * 100 / t->pictures);
}
static void join(Times* all, const Times* t) {
    all->update += t->update, all->draw += t->draw, all->pictures += t->pictures, all->slow += t->slow;
    if (t->worst > all->worst) all->worst = t->worst;
}
static void showSummary(const char* name, const Times* t) {
    say("%s%.0f%% of the processor\n", name, (t->update + t->draw) / t->pictures / (1000.0 / 30) * 100);
}

// ---- What the processor waits for, by its own counters. They count two things at a time. Some systems may refuse them or
// even end the app, so this comes last, when all else is saved.
typedef struct Event {
    PerfCounterEvent event;
    const char* name;
} Event;
static const Event events[][2] = {
    { { PERFCOUNTEREVT_CORE_INST_EXECUTED, "instructions" }, { PERFCOUNTEREVT_CORE_INST_CACHE_MISS, "code cache misses" } },
    { { PERFCOUNTEREVT_CORE_STALL_BY_LACK_OF_INST, "cycles waiting for code" }, { PERFCOUNTEREVT_CORE_STALL_BY_DATA_HAZARD, "cycles waiting for data" } },
    { { PERFCOUNTEREVT_CORE_DATA_CACHE_READ_MISS, "data cache read misses" }, { PERFCOUNTEREVT_CORE_DATA_CACHE_WRITE_MISS, "data cache write misses" } },
    { { PERFCOUNTEREVT_CORE_DATA_MICRO_TLB_MISS, "data page lookups" }, { PERFCOUNTEREVT_CORE_INST_MICRO_TLB_MISS, "code page lookups" } },
    { { PERFCOUNTEREVT_CORE_MAIN_TLB_MISS, "slow page lookups" }, { PERFCOUNTEREVT_CORE_STALL_BY_LSU_FULL, "cycles waiting for stores" } },
    { { PERFCOUNTEREVT_CORE_BRANCH_MISS_PREDICTED, "wrong branch guesses" }, { PERFCOUNTEREVT_CORE_DATA_CACHE_LINE_EVICTION, "data cache lines written back" } },
};
#define PICTURES_PER_COUNT 60

static void countEvents(void) {
    u64 out, counts[3];
    Result error;
    int i, j;

    note("The processor's counters, averages a picture (if the log ends here, the system doesn't allow them):\n");
    saveLog();
    error = svcControlPerformanceCounter(&out, PERFCOUNTEROP_ENABLE, 0, 0);
    if (R_FAILED(error)) {
        note("  not available (%08lx)\n", error);
        return;
    }
    svcControlPerformanceCounter(&out, PERFCOUNTEROP_SET_VIRTUAL_COUNTER_ENABLED, 1, 0);
    for (i = 0; i < (int)(sizeof(events) / sizeof(events[0])) && aptMainLoop(); i++) {
        Times t = { 0 };

        for (j = 0; j < 2; j++) svcControlPerformanceCounter(&out, PERFCOUNTEROP_SET_EVENT, PERFCOUNTERREG_CORE_COUNT_REG_0 + j, events[i][j].event);
        for (j = 0; j < 3; j++) svcControlPerformanceCounter(&out, PERFCOUNTEROP_SET_VALUE, PERFCOUNTERREG_CORE_BASE + j, 0);
        pictureCount = 0;
        for (j = 0; j < PICTURES_PER_COUNT; j++) addPicture(&t);
        for (j = 0; j < 3; j++) {
            counts[j] = 0;
            svcControlPerformanceCounter(&counts[j], PERFCOUNTEROP_GET_VALUE, PERFCOUNTERREG_CORE_BASE + j, 0);
        }
        note("  %s %.0f, %s %.0f, all cycles %.0f, %.1f ms, %d files loaded\n", events[i][0].name, (double)counts[0] / PICTURES_PER_COUNT, events[i][1].name,
             (double)counts[1] / PICTURES_PER_COUNT, (double)counts[2] / PICTURES_PER_COUNT, t.pictures ? (t.update + t.draw) / t.pictures : 0, t.loads);
        saveLog();
    }
    svcControlPerformanceCounter(&out, PERFCOUNTEROP_DISABLE, 0, 0);
}

int main(void) {
    static Times all[2];
    bool isNew = false;
    int part, i, stadium = 0;
    char name[16];

    gfxInitDefault();
    consoleInit(GFX_TOP, &top);
    consoleInit(GFX_BOTTOM, &bottom);
    consoleSelect(&bottom);
    osSetSpeedupEnable(false); // a New 3DS runs at the old one's speed
    APT_CheckNew3DS(&isNew);
    printf("Baseball speed test " VERSION "\n\nThe computer plays a match against\nitself with no picture or sound. The\ntest times the rules, the players'\n"
           "movements and the work before drawing.\n\nIt takes a few minutes. Every third\npart is \"light\": the bodies don't bend,\nwhich the graphics chip could do.\n\n");
    openLog();
    describeConsole(isNew);
    saveLog();
    if ((u32)&callGame < 0x00100000 || *(u32*)GAME_CODE >> 24 != 0xEA) stop("the code isn't where it should be");
    openPack();
    loadGame();

    printf("A: Mario Stadium\nB: Peach Garden\nSTART: leave\n\n");
    while (aptMainLoop()) {
        hidScanInput();
        u32 keys = hidKeysDown();
        if (keys & KEY_START) {
            note("Left before the test\n");
            if (result) fclose(result);
            gfxExit();
            return 0;
        }
        if (keys & (KEY_A | KEY_B)) {
            stadium = keys & KEY_A ? 0 : 4;
            break;
        }
        gspWaitForVBlank();
    }
    aptSetSleepAllowed(false);
    printf("Loading...\n");
    gspWaitForVBlank();
    note("Loading %s\n", stadium ? "Peach Garden" : "Mario Stadium");
    saveLog();
    u64 began = osGetTime();
    GAME(GAME_SET_OPTION, OPTION_STADIUM, stadium);
    GAME(GAME_BOOT, 0, 0);
    note("The game has started\n");
    saveLog();
    for (i = 0; GAME(GAME_GET_STATE, STATE_STATUS, 0) != 1 || !GAME(GAME_GET_STATE, STATE_RUNNING, 0); i++) { // until the first pitch
        GAME(GAME_UPDATE, 0, 0);
        GAME(GAME_DRAW, 0, 0);
        if (i > 6000) stop("the match didn't start");
    }
    note("First pitch after %d steps and %.1f s, %lld KB free for the app\n", i, (osGetTime() - began) / 1000.0,
         (long long)osGetMemRegionFree(MEMREGION_APPLICATION) / 1024);
    saveLog();
    consoleSelect(&top);
    say("%s 3DS, %s, milliseconds a picture\n", isNew ? "New" : "Old", stadium ? "Peach Garden" : "Mario Stadium");
    say("Part      rules  draw total  worst  >33.3ms\n");
    for (part = 0; part < PARTS && aptMainLoop(); part++) {
        Times t = { 0 };
        int number = part;
        bool left = false;
        bool skip = part % 3 == 2; // every third part without bending the bodies, which the graphics chip could do

        began = osGetTime();
        pictureCount = 0;
        GAME(GAME_SET_OPTION, OPTION_SKIP_SKIN, skip);
        for (i = 0; i < PICTURES_PER_PART; i++) {
            addPicture(&t);
            if (i % 30 == 0) {
                consoleSelect(&bottom);
                printf("\rInning %d, %d out, score %d:%d  (%d/%d) ", GAME(GAME_GET_STATE, STATE_INNING, 0), GAME(GAME_GET_STATE, STATE_OUTS, 0),
                       GAME(GAME_GET_STATE, STATE_AWAY, 0), GAME(GAME_GET_STATE, STATE_HOME, 0), part + 1, PARTS);
                consoleSelect(&top);
                gfxFlushBuffers();
                hidScanInput();
                if (!aptMainLoop() || (hidKeysHeld() & KEY_START)) { // aptMainLoop also answers the HOME button
                    left = true;
                    i = PICTURES_PER_PART;
                    part = PARTS;
                }
            }
        }
        if (t.pictures != 0) {
            snprintf(name, sizeof(name), "%d%s", number + 1, skip ? " light" : "");
            showPart(name, &t);
            join(&all[skip], &t);
        }
        notePart(number, skip, &t, (osGetTime() - began) / 1000.0);
        if (left) note("Left early in part %d\n", number + 1);
        saveLog();
    }
    if (all[0].pictures) showPart("All", &all[0]);
    if (all[1].pictures) showPart("Light", &all[1]);
    say("60 steps and 30 pictures a second take\n");
    if (all[0].pictures) showSummary("as it is: ", &all[0]);
    if (all[1].pictures) showSummary("light:    ", &all[1]);
    noteSpread("Normal", spread[0]);
    noteSpread("Light", spread[1]);
    consoleSelect(&bottom);
    if (part == PARTS && result) { // not if the player left
        printf("\n\nOne last count, about 10 seconds...\n");
        GAME(GAME_SET_OPTION, OPTION_SKIP_SKIN, 0);
        countEvents();
    }
    note("Done\n");
    if (result) {
        saveLog();
        fclose(result);
        result = NULL;
        printf("\n\nDone. The logs are on the SD card:\n%s\n%s\n\nPress START to leave.\n", logPath + 5, picturesPath + 5);
    } else {
        printf("\n\nDone, but without a log.\n\nPress START to leave.\n");
    }
    waitForStart();
    gfxExit();
    return 0;
}
