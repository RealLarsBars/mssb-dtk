// Times a match of Mario Superstar Baseball without graphics or sound on a 3DS, to see what is left for those.
#include <3ds.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GAME_CODE 0x00102000u // as in game.ld
#define GAME_DATA 0x0A000000u
#define TICKS_PER_SECOND 268111856.0
#define PICTURES_PER_PART 300 // 10 seconds of play
#define PARTS 18
#define RESULT_PATH "sdmc:/baseball-speed-test.txt"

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
static FILE* result;

static void waitForStart(void) {
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gspWaitForVBlank();
    }
}
static void stop(const char* text) {
    consoleSelect(&bottom);
    printf("\x1b[31mStopped: %s\x1b[0m\n\nPress START to leave.\n", text);
    if (result) {
        fprintf(result, "Stopped: %s\n", text);
        fclose(result);
        result = NULL;
    }
    waitForStart();
    gfxExit();
    exit(0);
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

// ---- What the game's side asks for
typedef struct Piece {
    u32 file, offset, size, at;
} Piece;
static Piece* pieces;
static u32 pieceCount;

static void hostPrint(const char* text) {}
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

static void loadGame(void) {
    u32 size = gameDataEnd - gameData, address, i;
    u32 total = (size + 0xFFF) & ~0xFFF;
    Result error;
    void (*table[3])() = { (void (*)())hostPrint, (void (*)())hostStop, (void (*)())hostRead };

    // size of data and bss together, which the build writes after the data
    memcpy(&i, gameDataEnd - 4, 4);
    total = i;
    error = svcControlMemory(&address, GAME_DATA, 0, total, MEMOP_ALLOC, MEMPERM_READWRITE);
    if (R_FAILED(error)) {
        char text[64];
        snprintf(text, sizeof(text), "no memory for the game (%08lx)", error);
        stop(text);
    }
    memset((void*)GAME_DATA, 0, total);
    memcpy((void*)GAME_DATA, gameData, size - 4);
    for (i = 0; i < 3; i++) ((u32*)GAME_DATA)[i] = (u32)table[i];
}

// ---- Timing
typedef struct Times {
    double update, draw, worst;
    int pictures, slow, loads;
} Times;
#define MS(ticks) ((ticks) * 1000.0 / TICKS_PER_SECOND)

// Two steps of the rules and one picture, which have 1/30 s: 60 steps and 30 pictures a second
static void addPicture(Times* t) {
    int files = GAME(GAME_GET_STATE, STATE_FILES, 0);
    u64 a, b, c;
    double update, draw;

    GAME(GAME_SET_OPTION, OPTION_NO_PICTURE, 1); // it leaves out what only shows
    a = svcGetSystemTick();
    GAME(GAME_UPDATE, 0, 0);
    b = svcGetSystemTick();
    update = MS(b - a);
    GAME(GAME_SET_OPTION, OPTION_NO_PICTURE, 0);
    a = svcGetSystemTick();
    GAME(GAME_UPDATE, 0, 0);
    b = svcGetSystemTick();
    GAME(GAME_DRAW, 0, 0);
    c = svcGetSystemTick();
    if (GAME(GAME_GET_STATE, STATE_FILES, 0) != files) { // reading from the SD card isn't what this is about
        t->loads++;
        return;
    }
    update += MS(b - a), draw = MS(c - b);
    t->update += update;
    t->draw += draw;
    if (update + draw > t->worst) t->worst = update + draw;
    if (update + draw > 1000.0 / 30) t->slow++;
    t->pictures++;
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
    printf("Baseball speed test 2\n\nThe computer plays a match against\nitself with no picture or sound. The\ntest times the rules, the players'\n"
           "movements and the work before drawing.\n\nIt takes a few minutes. Every third\npart is \"light\": the bodies don't bend,\nwhich the graphics chip could do.\n\n");
    if ((u32)&callGame < 0x00100000 || *(u32*)GAME_CODE >> 24 != 0xEA) stop("the code isn't where it should be");
    openPack();
    loadGame();

    printf("A: Mario Stadium\nB: Peach Garden\nSTART: leave\n\n");
    while (aptMainLoop()) {
        hidScanInput();
        u32 keys = hidKeysDown();
        if (keys & KEY_START) {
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
    result = fopen(RESULT_PATH, "w");
    GAME(GAME_SET_OPTION, OPTION_STADIUM, stadium);
    GAME(GAME_BOOT, 0, 0);
    for (i = 0; GAME(GAME_GET_STATE, STATE_STATUS, 0) != 1 || !GAME(GAME_GET_STATE, STATE_RUNNING, 0); i++) { // until the first pitch
        GAME(GAME_UPDATE, 0, 0);
        GAME(GAME_DRAW, 0, 0);
        if (i > 6000) stop("the match didn't start");
    }
    consoleSelect(&top);
    say("%s 3DS, %s, milliseconds a picture\n", isNew ? "New" : "Old", stadium ? "Peach Garden" : "Mario Stadium");
    say("Part      rules  draw total  worst  >33.3ms\n");
    for (part = 0; part < PARTS && aptMainLoop(); part++) {
        Times t = { 0 };
        bool skip = part % 3 == 2; // every third part without bending the bodies, which the graphics chip could do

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
                    i = PICTURES_PER_PART;
                    part = PARTS;
                }
            }
        }
        if (t.pictures == 0) continue;
        snprintf(name, sizeof(name), "%d%s", part >= PARTS ? 0 : part + 1, skip ? " light" : "");
        showPart(name, &t);
        join(&all[skip], &t);
        if (result) fflush(result);
    }
    if (all[0].pictures) showPart("All", &all[0]);
    if (all[1].pictures) showPart("Light", &all[1]);
    say("60 steps and 30 pictures a second take\n");
    if (all[0].pictures) showSummary("as it is: ", &all[0]);
    if (all[1].pictures) showSummary("light:    ", &all[1]);
    if (result) {
        fclose(result);
        result = NULL;
    }
    consoleSelect(&bottom);
    printf("\n\nDone. The result is on the SD card:\n/baseball-speed-test.txt\n\nPress START to leave.\n");
    waitForStart();
    gfxExit();
    return 0;
}
