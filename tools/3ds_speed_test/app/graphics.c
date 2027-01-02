// Draws a match of Mario Superstar Baseball that the computer plays against itself on a 3DS, and times it.
#define PICTURES_PER_PART 300 // 10 seconds of play
#define PARTS 18
#define NAME "Baseball graphics test"
#define VERSION "7"
#define LOG_FOLDER "sdmc:/baseball-graphics-test"
#define COPY_FILE LOG_FOLDER "/copy-words-" VERSION ".txt" // there if the chip stopped once: then it does without jumps (gfx/draw.c)
#define APP_FILE "baseball-graphics-test"
#include <citro3d.h>
#include "common.h"

u32 __stacksize__ = 0x40000;
u32 __ctru_heap_size = 0x300000;
u32 __ctru_linear_heap_size = 0x1100000;

// ---- Timing
typedef struct Picture {
    float rules, wait, draw, send, chip, whole; // ms; whole: from the picture before to this one
    u16 draws, corners;
    u32 triangles, words;
    u8 loaded, lost, unknown, blanks, gone, newThings, inning, outs, status;
} Picture;
static Picture pictures[PICTURES_PER_PART];
static int pictureCount;
typedef struct Sums {
    double rules, wait, draw, send, chip, whole, worst, worstChip, triangles, draws;
    int pictures, late;
} Sums;
static u64 shownAt;
static u32 shownFrame;

static u32 picturesDrawn;
static void drawPicture(PictureTimes* times) {
    if (picture_draw(times)) {
        picturesDrawn++;
        return;
    }
    char path[64];
    snprintf(path, sizeof(path), LOG_FOLDER "/stopped-%03d.bin", logNumber);
    note("The graphics chip stopped at picture %lu: %d shapes, %d words, %d unknown, %d lost\n", picturesDrawn, GAME(GAME_GET_COUNT, COUNT_DRAWS, 0),
         GAME(GAME_GET_COUNT, COUNT_WORDS, 0), GAME(GAME_GET_COUNT, COUNT_UNKNOWN, 0), GAME(GAME_GET_COUNT, COUNT_LOST, 0));
    picture_saveStop(path);
    FILE* file = fopen(COPY_FILE, "w");
    if (file) fclose(file);
    stop("the graphics chip stopped.\nHold the power button to turn off\nthe 3DS after this");
}

// Two steps of the rules and one picture. 30 pictures a second is the game's speed. If isFree, the next one starts as soon
// as it can, which shows how much room there is.
static void addPicture(Sums* sums, bool isFree) {
    Picture* picture = &pictures[pictureCount++];
    PictureTimes times;
    int files = GAME(GAME_GET_STATE, STATE_FILES, 0);
    u64 start, ruled, now;

    isTiming = true;
    start = svcGetSystemTick();
    GAME(GAME_SET_OPTION, OPTION_NO_PICTURE, 1);
    GAME(GAME_UPDATE, 0, 0);
    GAME(GAME_SET_OPTION, OPTION_NO_PICTURE, 0);
    GAME(GAME_UPDATE, 0, 0);
    ruled = svcGetSystemTick();
    drawPicture(&times);
    if (!isFree) {
        while (C3D_FrameCounter(0) - shownFrame < 2) gspWaitForVBlank();
        shownFrame = C3D_FrameCounter(0);
    }
    now = svcGetSystemTick();
    isTiming = false;
    *picture = (Picture){ MS(ruled - start), MS(times.waited - ruled), MS(times.made - times.waited), MS(times.sent - times.made), times.chip, MS(now - shownAt),
                          GAME(GAME_GET_COUNT, COUNT_DRAWS, 0), GAME(GAME_GET_COUNT, COUNT_CORNERS, 0), GAME(GAME_GET_COUNT, COUNT_TRIANGLES, 0),
                          GAME(GAME_GET_COUNT, COUNT_WORDS, 0), GAME(GAME_GET_STATE, STATE_FILES, 0) - files, GAME(GAME_GET_COUNT, COUNT_LOST, 0),
                          GAME(GAME_GET_COUNT, COUNT_UNKNOWN, 0), GAME(GAME_GET_COUNT, COUNT_BLANKS, 0), GAME(GAME_GET_COUNT, COUNT_GONE, 0), GAME(GAME_GET_COUNT, COUNT_NEW_MESHES, 0) + GAME(GAME_GET_COUNT, COUNT_NEW_TEXTURES, 0),
                          GAME(GAME_GET_STATE, STATE_INNING, 0), GAME(GAME_GET_STATE, STATE_OUTS, 0), GAME(GAME_GET_STATE, STATE_STATUS, 0) };
    shownAt = now;
    if (picture->loaded) return; // reading from the SD card isn't what this is about
    sums->rules += picture->rules, sums->wait += picture->wait, sums->draw += picture->draw, sums->send += picture->send;
    sums->chip += picture->chip, sums->whole += picture->whole, sums->triangles += picture->triangles, sums->draws += picture->draws;
    if (picture->whole > sums->worst) sums->worst = picture->whole;
    if (picture->chip > sums->worstChip) sums->worstChip = picture->chip;
    if (picture->whole > 1000.0 / 30 + 2) sums->late++;
    sums->pictures++;
}
static void showSums(const char* name, const Sums* s) {
    double n = s->pictures ? s->pictures : 1;

    say("%-6s%5.1f%6.1f%6.1f%6.1f%5d%%\n", name, 1000 * n / s->whole, (s->rules) / n, (s->draw + s->send) / n, s->chip / n, (int)(s->late * 100 / n));
    note("  ms a picture: rules %.2f, waiting for the chip %.2f, making the drawing %.2f, sending %.2f, chip %.2f (most %.2f), from one to the next %.2f (most %.2f)\n"
         "  a picture: %.0f shapes, %.0f triangles; %d of %d late\n", s->rules / n, s->wait / n, s->draw / n, s->send / n, s->chip / n, s->worstChip, s->whole / n, s->worst,
         s->draws / n, s->triangles / n, s->late, s->pictures);
}
static void join(Sums* all, const Sums* s) {
    all->rules += s->rules, all->wait += s->wait, all->draw += s->draw, all->send += s->send, all->chip += s->chip, all->whole += s->whole;
    all->triangles += s->triangles, all->draws += s->draws, all->pictures += s->pictures, all->late += s->late;
    if (s->worst > all->worst) all->worst = s->worst;
    if (s->worstChip > all->worstChip) all->worstChip = s->worstChip;
}
static void savePictures(int part, bool isFree) {
    FILE* file = result ? fopen(picturesPath, "a") : NULL;
    int i, k;

    note("  inning %d, %d out, score %d:%d, status %d; memory used in KB:", GAME(GAME_GET_STATE, STATE_INNING, 0), GAME(GAME_GET_STATE, STATE_OUTS, 0),
         GAME(GAME_GET_STATE, STATE_AWAY, 0), GAME(GAME_GET_STATE, STATE_HOME, 0), GAME(GAME_GET_STATE, STATE_STATUS, 0));
    for (i = 0; i < 6; i++) note(" %d", GAME(GAME_GET_COUNT, COUNT_MEMORY + i, 0) / 1024);
    note("\n");
    if (!file) return;
    if (part == 0) fprintf(file, "part,picture,free,rules ms,wait ms,draw ms,send ms,chip ms,whole ms,shapes,triangles,words,changed corners,new things,lost,unknown,pictures not there yet,thrown out,files,inning,outs,status\n");
    for (k = 0; k < pictureCount; k++) {
        const Picture* p = &pictures[k];
        fprintf(file, "%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%lu,%lu,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", part + 1, k + 1, isFree, p->rules, p->wait, p->draw, p->send, p->chip, p->whole, p->draws,
                p->triangles, p->words, p->corners, p->newThings, p->lost, p->unknown, p->blanks, p->gone, p->loaded, p->inning, p->outs, p->status);
    }
    fclose(file);
}

int main(int argc, char** argv) {
    static Sums all[2];
    PictureTimes times;
    bool isNew = false, left = false, isSaid = false;
    int part, i, stadium = 0;
    const char* error;
    char text[160];

    gfxInitDefault();
    consoleInit(GFX_BOTTOM, &bottom);
    osSetSpeedupEnable(false); // a New 3DS runs at the old one's speed
    APT_CheckNew3DS(&isNew);
    printf(NAME " " VERSION "\n\nThe computer plays a match against\nitself. There is no sound.\n\n");
    openLog();
    describeConsole(isNew);
    saveLog();
    if ((u32)&callGame < 0x00100000 || *(u32*)GAME_CODE >> 24 != 0xEA) stop("the code isn't where it should be");
    openPack();
    loadGame();
    error = picture_init();
    if (error) stop(error);
    FILE* copy = fopen(COPY_FILE, "r");
    if (copy) fclose(copy);
    GAME(GAME_SET_MEMORY, 108, copy == NULL);
    note("The chip jumps to words that stay: %s\n", copy ? "no, it stopped once" : "yes");
    picture_describe(text, sizeof(text));
    note("%s\n", text);
    saveLog();

    printf("A: Mario Stadium\nB: Peach Garden\nSTART: leave\n\n");
    if (argc > 0 && strncmp(argv[0], "sdmc:/", 6) == 0) snprintf(appPath, sizeof(appPath), "%s", argv[0]);
    printf(link_open() ? "Looking for your PC...\n\n" : "No Wi-Fi yet.\n\n");
    if (linkError) note("No network: step %d, %08lx\n", linkError, linkReason);
    saveLog();
    while (aptMainLoop()) {
        int done = link_poll();

        if (done == LINK_DONE && !isSaid) printf("Your PC has the logs.\n"), isSaid = true;
        if (done == LINK_UPDATED) startAgain();
        hidScanInput();
        u32 keys = hidKeysDown();
        if (keys & KEY_START) {
            note("Left before the test\n");
            link_close();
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
    link_close();
    aptSetSleepAllowed(false);
    printf("Loading...\n");
    note("Loading %s\n", stadium ? "Peach Garden" : "Mario Stadium");
    saveLog();
    u64 began = osGetTime();
    GAME(GAME_SET_OPTION, OPTION_STADIUM, stadium);
    GAME(GAME_BOOT, 0, 0);
    note("The game has started\n");
    saveLog();
    for (i = 0; GAME(GAME_GET_STATE, STATE_STATUS, 0) != 1 || !GAME(GAME_GET_STATE, STATE_RUNNING, 0); i++) { // until the first pitch
        GAME(GAME_UPDATE, 0, 0);
        hidScanInput();
        if (!(hidKeysHeld() & KEY_Y) || i % 32 == 0) drawPicture(&times); // Y: sooner at the first pitch
        if (i % 20 == 0) {
            note("Step %d, %.1f s: %d shapes, %d words\n", i, (osGetTime() - began) / 1000.0, GAME(GAME_GET_COUNT, COUNT_DRAWS, 0), GAME(GAME_GET_COUNT, COUNT_WORDS, 0));
            saveLog();
            consoleSelect(&bottom);
            printf("\r%d of about 355", i);
            fflush(stdout);
        }
        if (i > 6000) stop("the match didn't start");
    }
    printf("\r                    \r");
    note("First pitch after %d steps and %.1f s, %lld KB free for the app\n", i, (osGetTime() - began) / 1000.0, (long long)osGetMemRegionFree(MEMREGION_APPLICATION) / 1024);
    saveLog();
    say("%s 3DS, %s\n", isNew ? "New" : "Old", stadium ? "Peach Garden" : "Mario Stadium");
    say("Part  fps  rules  draw  chip  late\n"); // on a screen with 40 letters in a line
    shownAt = svcGetSystemTick(), shownFrame = C3D_FrameCounter(0);
    for (part = 0; part < PARTS && !left; part++) {
        Sums sums = { 0 };
        bool isFree = part % 3 == 2;

        pictureCount = 0;
        for (i = 0; i < PICTURES_PER_PART && !left; i++) {
            addPicture(&sums, isFree);
            if (i % 30 == 0) {
                hidScanInput();
                left = !aptMainLoop() || (hidKeysHeld() & KEY_START); // aptMainLoop also answers the HOME button
            }
        }
        if (sums.pictures) {
            snprintf(text, sizeof(text), "%d%s", part + 1, isFree ? "free" : "");
            showSums(text, &sums);
            join(&all[isFree], &sums);
        }
        savePictures(part, isFree);
        if (left) note("Left early in part %d\n", part + 1);
        saveLog();
        shownAt = svcGetSystemTick(), shownFrame = C3D_FrameCounter(0);
    }
    if (all[0].pictures) showSums("All", &all[0]);
    if (all[1].pictures) showSums("Free", &all[1]);
    note("Done\n");
    if (result) {
        saveLog();
        fclose(result);
        result = NULL;
        printf("\nDone. The logs are on the SD card:\n%s\n%s\n", logPath + 5, picturesPath + 5);
    } else {
        printf("\nDone, but without a log.\n");
    }
    printf("Press START to leave.\n");
    waitForStart();
    C3D_Fini();
    gfxExit();
    return 0;
}
