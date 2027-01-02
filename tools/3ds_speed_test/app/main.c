// Times a match of Mario Superstar Baseball without graphics or sound on a 3DS, to see what is left for those.
#define PICTURES_PER_PART 300 // 10 seconds of play
#define PARTS 18
#define NAME "Baseball speed test"
#define VERSION "4"
#define LOG_FOLDER "sdmc:/baseball-speed-test"
#define APP_FILE "baseball-speed-test"
#include "common.h"

u32 __stacksize__ = 0x40000;
u32 __ctru_heap_size = 0x800000;
u32 __ctru_linear_heap_size = 0x400000;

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
    printf(NAME " " VERSION "\n\nThe computer plays a match against\nitself with no picture or sound. The\ntest times the rules, the players'\n"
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
