// Draws a match of Mario Superstar Baseball on a 3DS, for somebody to play or between two computer teams, and times it.
#define PICTURES_PER_PART 300 // 10 seconds of play
#define PARTS 18
#define LONGEST_PART 3600 // when somebody plays: two minutes, or sooner when the game reads files, as the log takes time too
#define NAME "Baseball graphics test"
#define VERSION "9"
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
    u8 screens, loaded, lost, unknown, blanks, gone, newThings, inning, outs, status;
} Picture;
static Picture pictures[LONGEST_PART];
static int pictureCount;
typedef struct Sums {
    double rules, wait, draw, send, chip, whole, worst, worstChip, triangles, draws;
    int pictures, late, uneven;
} Sums;
static u64 shownAt;
static u32 shownFrame, readyFrame;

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

// ---- The buttons. The console notes them about every 4 ms and keeps the last 8 of them, so each of the two steps of a picture
// gets what was held at its own time.
static bool isPlayed;
static u32 padOf(u32 keys, s32 x, s32 y) { // as shim/pad.c wants it
    static const u32 pairs[][2] = { { KEY_A, 0x100 }, { KEY_B, 0x200 }, { KEY_X, 0x400 }, { KEY_Y, 0x800 }, { KEY_START, 0x1000 }, { KEY_L, 0x40 }, { KEY_R, 0x20 },
                                    { KEY_SELECT, 0x10 }, { KEY_DLEFT, 1 }, { KEY_DRIGHT, 2 }, { KEY_DDOWN, 4 }, { KEY_DUP, 8 } };
    u32 pad = 0, i;

    for (i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
        if (keys & pairs[i][0]) pad |= pairs[i][1];
    }
    x = x * 105 / 155, y = y * 105 / 155; // as far as the GameCube's stick goes
    x = x > 127 ? 127 : x < -127 ? -127 : x, y = y > 127 ? 127 : y < -127 ? -127 : y;
    return pad << 16 | (x & 255) << 8 | (y & 255);
}
static void givePad(bool isSecond) {
    static u32 before;
    u32 last = hidSharedMem[4] & 7, at = (last - (isSecond ? 0 : 4)) & 7, keys = hidSharedMem[10 + at * 4], short_ = 0, i;
    u32 stick = hidSharedMem[13 + at * 4];

    if (!isPlayed) return;
    for (i = 1; i < 4; i++) short_ |= hidSharedMem[10 + ((at - i) & 7) * 4]; // pressed and let go since the step before
    if (GAME(GAME_GET_STATE, STATE_RUNNING, 0)) keys |= short_ & ~before;
    before = keys;
    GAME(GAME_SET_OPTION, OPTION_PAD, padOf(keys, (s16)stick, (s16)(stick >> 16)));
}

// Two steps of the rules and one picture. 30 pictures a second is the game's speed. The chip may be done with a picture before or
// after the screen's second refresh. If each went on the screen when it is ready, some would stay for three refreshes and others for
// one, so none goes there before the third. That leaves room for a picture that takes longer.
static void addPicture(Sums* sums) {
    Picture* picture = &pictures[pictureCount++];
    PictureTimes times;
    int files = GAME(GAME_GET_STATE, STATE_FILES, 0);
    u64 start, ruled, now;

    isTiming = true;
    start = svcGetSystemTick();
    GAME(GAME_SET_OPTION, OPTION_NO_PICTURE, 1);
    givePad(false);
    GAME(GAME_UPDATE, 0, 0);
    GAME(GAME_SET_OPTION, OPTION_NO_PICTURE, 0);
    givePad(true);
    GAME(GAME_UPDATE, 0, 0);
    ruled = svcGetSystemTick();
    drawPicture(&times);
    while (C3D_FrameCounter(0) - shownFrame < 2) gspWaitForVBlank();
    shownFrame = C3D_FrameCounter(0);
    picture_show();
    now = svcGetSystemTick();
    isTiming = false;
    *picture = (Picture){ MS(ruled - start), MS(times.waited - ruled), MS(times.made - times.waited), MS(times.sent - times.made), times.chip, MS(now - shownAt),
                          GAME(GAME_GET_COUNT, COUNT_DRAWS, 0), GAME(GAME_GET_COUNT, COUNT_CORNERS, 0), GAME(GAME_GET_COUNT, COUNT_TRIANGLES, 0),
                          GAME(GAME_GET_COUNT, COUNT_WORDS, 0), times.shown - readyFrame, GAME(GAME_GET_STATE, STATE_FILES, 0) - files, GAME(GAME_GET_COUNT, COUNT_LOST, 0),
                          GAME(GAME_GET_COUNT, COUNT_UNKNOWN, 0), GAME(GAME_GET_COUNT, COUNT_BLANKS, 0), GAME(GAME_GET_COUNT, COUNT_GONE, 0), GAME(GAME_GET_COUNT, COUNT_NEW_MESHES, 0) + GAME(GAME_GET_COUNT, COUNT_NEW_TEXTURES, 0),
                          GAME(GAME_GET_STATE, STATE_INNING, 0), GAME(GAME_GET_STATE, STATE_OUTS, 0), GAME(GAME_GET_STATE, STATE_STATUS, 0) };
    shownAt = now, readyFrame = times.shown;
    if (picture->screens != 2) sums->uneven++;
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
         "  a picture: %.0f shapes, %.0f triangles; %d of %d late, %d not for two refreshes of the screen\n", s->rules / n, s->wait / n, s->draw / n, s->send / n, s->chip / n, s->worstChip, s->whole / n, s->worst,
         s->draws / n, s->triangles / n, s->late, s->pictures, s->uneven);
}
static void join(Sums* all, const Sums* s) {
    all->rules += s->rules, all->wait += s->wait, all->draw += s->draw, all->send += s->send, all->chip += s->chip, all->whole += s->whole;
    all->triangles += s->triangles, all->draws += s->draws, all->pictures += s->pictures, all->late += s->late, all->uneven += s->uneven;
    if (s->worst > all->worst) all->worst = s->worst;
    if (s->worstChip > all->worstChip) all->worstChip = s->worstChip;
}
static void savePictures(int part) {
    FILE* file = result ? fopen(picturesPath, "a") : NULL;
    int i, k;

    note("  inning %d, %d out, score %d:%d, status %d; memory used in KB:", GAME(GAME_GET_STATE, STATE_INNING, 0), GAME(GAME_GET_STATE, STATE_OUTS, 0),
         GAME(GAME_GET_STATE, STATE_AWAY, 0), GAME(GAME_GET_STATE, STATE_HOME, 0), GAME(GAME_GET_STATE, STATE_STATUS, 0));
    for (i = 0; i < 6; i++) note(" %d", GAME(GAME_GET_COUNT, COUNT_MEMORY + i, 0) / 1024);
    note("\n");
    if (!file) return;
    if (part == 0) fprintf(file, "part,picture,refreshes of the one before,rules ms,wait ms,draw ms,send ms,chip ms,whole ms,shapes,triangles,words,changed corners,new things,lost,unknown,pictures not there yet,thrown out,files,inning,outs,status\n");
    for (k = 0; k < pictureCount; k++) {
        const Picture* p = &pictures[k];
        fprintf(file, "%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%lu,%lu,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", part + 1, k + 1, p->screens, p->rules, p->wait, p->draw, p->send, p->chip, p->whole, p->draws,
                p->triangles, p->words, p->corners, p->newThings, p->lost, p->unknown, p->blanks, p->gone, p->loaded, p->inning, p->outs, p->status);
    }
    fclose(file);
}

int main(int argc, char** argv) {
    static Sums all;
    PictureTimes times;
    bool isNew = false, left = false, isSaid = false;
    int part, i, stadium = 0;
    const char* error;
    char text[160];

    gfxInitDefault();
    consoleInit(GFX_BOTTOM, &bottom);
    osSetSpeedupEnable(false); // a New 3DS runs at the old one's speed
    APT_CheckNew3DS(&isNew);
    printf(NAME " " VERSION "\n\nThere is no sound yet.\n\n");
    openLog();
    describeConsole(isNew);
    saveLog();
    if ((u32)&callGame < 0x00100000 || *(u32*)GAME_CODE >> 24 != 0xEA) stop("the code isn't where it should be");
    openPack();
    hostSplit = (void (*)())picture_split;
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

    printf("Play against the computer:\n  A: Mario Stadium\n  B: Peach Garden\n\nWatch two computer teams:\n  X: Mario Stadium\n  Y: Peach Garden\n\nSTART: leave\n\n");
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
        if (keys & (KEY_A | KEY_B | KEY_X | KEY_Y)) {
            stadium = keys & (KEY_A | KEY_X) ? 0 : 4;
            isPlayed = keys & (KEY_A | KEY_B);
            break;
        }
        gspWaitForVBlank();
    }
    link_close();
    aptSetSleepAllowed(false);
    printf("Loading...\n");
    note("Loading %s, %s\n", stadium ? "Peach Garden" : "Mario Stadium", isPlayed ? "to play" : "to watch");
    GAME(GAME_SET_OPTION, OPTION_PLAYED, isPlayed);
    saveLog();
    u64 began = osGetTime();
    GAME(GAME_SET_OPTION, OPTION_STADIUM, stadium);
    GAME(GAME_BOOT, 0, 0);
    note("The game has started\n");
    saveLog();
    for (i = 0; GAME(GAME_GET_STATE, STATE_STATUS, 0) != 1 || !GAME(GAME_GET_STATE, STATE_RUNNING, 0); i++) { // until the first pitch
        GAME(GAME_UPDATE, 0, 0);
        hidScanInput();
        if (!(hidKeysHeld() & KEY_Y) || i % 32 == 0) drawPicture(&times), picture_show(); // Y: sooner at the first pitch
        if (i % 20 == 0) {
            note("Step %d, %.1f s: %d shapes, %d words\n", i, (osGetTime() - began) / 1000.0, GAME(GAME_GET_COUNT, COUNT_DRAWS, 0), GAME(GAME_GET_COUNT, COUNT_WORDS, 0));
            saveLog();
            consoleSelect(&bottom);
            printf("\r%d of about %d", i, isPlayed ? 221 : 355);
            fflush(stdout);
        }
        if (i > 6000) stop("the match didn't start");
    }
    printf("\r                    \r");
    note("First pitch after %d steps and %.1f s, %lld KB free for the app\n", i, (osGetTime() - began) / 1000.0, (long long)osGetMemRegionFree(MEMREGION_APPLICATION) / 1024);
    saveLog();
    say("%s 3DS, %s\n", isNew ? "New" : "Old", stadium ? "Peach Garden" : "Mario Stadium");
    if (isPlayed) printf("The buttons are as on the GameCube,\nSELECT is Z.\nTo leave, hold START and SELECT.\n\n");
    say("Part  fps  rules  draw  chip  late\n"); // on a screen with 40 letters in a line
    shownAt = svcGetSystemTick(), shownFrame = C3D_FrameCounter(0);
    for (part = 0; (isPlayed || part < PARTS) && !left; part++) {
        Sums sums = { 0 };

        pictureCount = 0;
        for (i = 0; i < (isPlayed ? LONGEST_PART : PICTURES_PER_PART) && !left; i++) {
            addPicture(&sums);
            if (GAME(GAME_GET_STATE, STATE_OVER, 0)) {
                note("The match is over\n");
                left = true;
            } else if (i % 30 == 0) {
                hidScanInput();
                left = !aptMainLoop() || (isPlayed ? (hidKeysHeld() & (KEY_START | KEY_SELECT)) == (KEY_START | KEY_SELECT) : (hidKeysHeld() & KEY_START) != 0); // aptMainLoop also answers the HOME button
            }
            if (isPlayed && i >= 3 * PICTURES_PER_PART && pictures[i].loaded) break;
        }
        if (sums.pictures) {
            snprintf(text, sizeof(text), "%d", part + 1);
            showSums(text, &sums);
            join(&all, &sums);
        }
        savePictures(part);
        if (left && !GAME(GAME_GET_STATE, STATE_OVER, 0)) note("Left early in part %d\n", part + 1);
        saveLog();
        shownAt = svcGetSystemTick(), shownFrame = C3D_FrameCounter(0);
    }
    if (all.pictures) showSums("All", &all);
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
