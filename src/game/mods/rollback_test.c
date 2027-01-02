#include "game/mods/rollback_test.h"

#if ROLLBACK_TEST
#include "Dolphin/os.h"
#include "HugeAnimStruct.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "game/baserunning/runner.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "game/replay/replay_state.h"
#include "game/stadium/stadium_draw.h"
#include "main/team_management/character_tables.h"
#include "main/file/dvd_cancel.h"
#include "main/mods/menu_draw.h"
#include "main/mods/rollback_log.h"
#include "main/mods/sound_replay.h"
#include "main/model/actor_object.h"
#include "main/model/model.h"
#include "main/system/memory_stack.h"
#include "C3/actor.h"
#include "C3/anim.h"
#include "C3/skinning.h"
#include "main/system/scene_task_list.h"
#include "main/system/system_state.h"
#include "Dolphin/stl.h"
#include "string.h"

#define WAIT_FRAMES 60
#define FIRST_LOG 10 // rewinds
#define REWINDS_PER_LOG 30
#define FREE_MARGIN 0x10000                        // at both ends of the free memory, for loads that come and go

#define TEXT_LAYER 6
#define TEXT_X 30.0f
#define TEXT_Y 205.0f
#define TEXT_PITCH 24.0f
#define TEXT_SIZE 16.0f

// For Dolphin: a program outside can read the memory while the game waits at a mark.
typedef struct Host {
    char magic[16];
    volatile u32 isThere;
    volatile u32 mark;
    u32 gameStatus;
} Host;

// What has to come out the same. Left out are the ball's turning and the height of its shadow: they are only seen,
// and the game takes the second from memory that it never filled when nothing is under the ball.
typedef struct Checked {
    const char* name;
    void* start;
    u32 size;
} Checked;

#define BALL_FLOOR ((u32)&((InMemBallType*)0)->physicsSubstruct.twoFrameLookback[1])
#define BALL_SPIN ((u32)&((InMemBallType*)0)->matchFramesAndBallAngle.ballSpinAngle)
#define BALL_SPIN_END (BALL_SPIN + sizeof(Orientationf))

#define STATS_SPIN (0x44 + (u32)&((PlaySnapshot*)0)->ball + BALL_SPIN) // in the game's own copy of the play's start
#define STATS_SPIN_END (STATS_SPIN + sizeof(Orientationf))

static const Checked checked[] = {
    { "Ball", &g_Ball, BALL_FLOOR },
    { "Ball (middle)", (u8*)&g_Ball + BALL_FLOOR + 4, BALL_SPIN - BALL_FLOOR - 4 },
    { "Ball (end)", (u8*)&g_Ball + BALL_SPIN_END, sizeof(g_Ball) - BALL_SPIN_END },
    { "Pitcher", &g_Pitcher, sizeof(g_Pitcher) },
    { "Batter", &g_Batter, sizeof(g_Batter) },
    { "Fielders", g_Fielders, sizeof(g_Fielders) },
    { "Runners", g_Runners, sizeof(g_Runners) },
    { "Fielding", &g_FieldingLogic, sizeof(g_FieldingLogic) },
    { "Running", &g_RunningLogic, sizeof(g_RunningLogic) },
    { "CPU", &g_AiLogic, sizeof(g_AiLogic) },
    { "Match", &g_GameLogic, sizeof(g_GameLogic) },
    { "Score", &g_Scores, sizeof(g_Scores) },
    { "Count", &g_BallsStrikesOuts, sizeof(g_BallsStrikesOuts) },
    { "Simulation", &g_SimulationControl, sizeof(g_SimulationControl) },
    { "Stats", &g_Stats, STATS_SPIN },
    { "Stats (end)", (u8*)&g_Stats + STATS_SPIN_END, sizeof(g_Stats) - STATS_SPIN_END },
};

static const MenuTextStyle rowText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };
static Host host = { "ROLLBACKTESTHST" };
static DrawingSceneStruct* readout;

static void mark(u32 number) {
    BOOL enabled;

    if (!host.isThere) {
        return;
    }
    enabled = OSDisableInterrupts();
    host.gameStatus = g_GameLogic.gameStatus;
    host.mark = number;
    while (host.mark != 0) {
    }
    OSRestoreInterrupts(enabled);
}

// ---- Memory ----

extern PlaySnapshot g_ReplayCopies;
extern u8 sndEmitter[]; // starts with the 3D sounds, which the sound library changes in interrupts
#define SOUNDS_SIZE 0x1FD0

#define CACHE_LINE 32
#define BUFFER_SIZE(size) (((size) + CACHE_LINE - 1) & ~(CACHE_LINE - 1)) // each region starts a new line in a copy
#define MERGE_GAP 64 // between two blocks of memory that are saved as one

static void addRegion(void* start, u32 size) {
    RollbackRegion* last = &rollback.regions[rollback.regionCount - 1];
    u8* end = (u8*)start + ((size + 3) & ~3);

    if (rollback.regionCount > 0 && (u8*)start >= last->start && (u8*)start <= last->start + last->size + MERGE_GAP) {
        if (end > last->start + last->size) {
            last->size = end - last->start;
        }
        return;
    }
    if (rollback.regionCount < ROLLBACK_MAX_REGIONS) {
        last++;
        last->start = start;
        last->size = end - (u8*)start;
        rollback.regionCount++;
    }
}

// Saves the memory up to a part that stays as it is, and gives what comes after it.
static u8* skipPart(u8* start, u8* end, u8* part, u32 size) {
    if (part < start || part >= end) {
        return start;
    }
    addRegion(start, part - start);
    return part + size;
}

// The variables of game.rel. The copies for the game's own replays are large, and only change when one starts.
static void addGameVariables(void) {
    const OSModuleInfo* module = FIRST_MODULE;
    const OSSectionInfo* sections;
    int count = 0;
    int i;

    while (module->id != GAME_MODULE) {
        module = module->link.next;
    }
    sections = (const OSSectionInfo*)module->sectionInfoOffset;
    for (i = module->numSections - 1; i >= 0 && count < 2; i--) { // .data and .bss are the last two
        u8* start = (u8*)(sections[i].offset & ~1);
        u8* end = start + sections[i].size;

        if (start == NULL || start == end) {
            continue;
        }
        count++;
        start = skipPart(start, end, (u8*)&g_ReplayCopies, sizeof(g_ReplayCopies));
        start = skipPart(start, end, sndEmitter, SOUNDS_SIZE);
        addRegion(start, end - start);
    }
}

// The match goes by how far some animations are and where the hands of the players are, so their bones are saved too, and
// those of everything in the stadium.
static void addBones(const ActorObjectTable* table) {
    int i;

    if (table == NULL) {
        return;
    }
    addRegion((void*)table, (u8*)&table->entries[table->count] - (u8*)table);
    for (i = 0; i < table->count; i++) {
        Actor* actor = table->entries[i].actor;
        int j;

        if (actor == NULL || actor->totalBones == 0) {
            continue;
        }
        addRegion(actor, (u8*)actor->forwardMtxArray + actor->totalBones * sizeof(Mtx) - (u8*)actor);
        for (j = 0; j < actor->totalBones; j++) {
            addRegion(actor->boneArray[j], sizeof(sBone));
        }
        for (j = 0; j < actor->totalBones; j++) {
            if (actor->boneArray[j]->animPipe != NULL) {
                addRegion(actor->boneArray[j]->animPipe, sizeof(struct ANIMPipe));
            }
        }
    }
}

static void findRegions(void) {
    int i;

    rollback.regionCount = 0;
    rollback.savedSize = 0;
    addGameVariables();
    addRegion(&hugeAnimStruct, sizeof(hugeAnimStruct));
    addRegion(&g_d_GameSettings, sizeof(g_d_GameSettings));
    addRegion(&g_System, sizeof(g_System));
    addRegion((void*)highLevelSimulationFlag, 4);
    for (i = 0; i < ARRAY_COUNT(hugeAnimStruct.actorTables); i++) {
        addBones(hugeAnimStruct.actorTables[i]);
    }
    rollback_forgetBlocks(g_MemoryStack.lo);
    for (i = 0; i < rollback.blockCount; i++) {
        addRegion(rollback.blocks[i].start, rollback.blocks[i].size);
    }
    for (i = 0; i < rollback.regionCount; i++) {
        rollback.savedSize += BUFFER_SIZE(rollback.regions[i].size);
    }
}

static void copyState(u8* buffer, BOOL isPutBack) {
    int i;

    for (i = 0; i < rollback.regionCount; i++) {
        const RollbackRegion* region = &rollback.regions[i];

        if (isPutBack) {
            memcpy(region->start, buffer, region->size);
        } else {
            memcpy(buffer, region->start, region->size);
        }
        buffer += BUFFER_SIZE(region->size);
    }
}

// The same as copyState. The cache doesn't read lines that are cleared before they are written.
static void saveFast(u8* buffer) {
    int i;

    for (i = 0; i < rollback.regionCount; i++) {
        const RollbackRegion* region = &rollback.regions[i];
        u32 size = BUFFER_SIZE(region->size);
        const f64* from = (const f64*)region->start;
        f64* to = (f64*)buffer;
        u32 j;

        if ((u32)from % 4 != 0) {
            memcpy(buffer, region->start, region->size);
        } else {
            for (j = 0; j < size; j += CACHE_LINE) {
                __dcbz(to, 0);
                to[0] = from[0];
                to[1] = from[1];
                to[2] = from[2];
                to[3] = from[3];
                to += 4;
                from += 4;
            }
        }
        buffer += size;
    }
}

// How much of the memory changed during the recorded frames, in whole cache lines.
static u32 countChanged(void) {
    const u32* a = (const u32*)rollback.before;
    const u32* b = (const u32*)rollback.after;
    u32 changed = 0;
    u32 i;

    for (i = 0; i < rollback.savedSize; i += CACHE_LINE) {
        if (((a[0] ^ b[0]) | (a[1] ^ b[1]) | (a[2] ^ b[2]) | (a[3] ^ b[3]) | (a[4] ^ b[4]) | (a[5] ^ b[5]) |
             (a[6] ^ b[6]) | (a[7] ^ b[7])) != 0) {
            changed += CACHE_LINE;
        }
        a += 8;
        b += 8;
    }
    return changed;
}

// Two copies fit in the middle of the free memory. Nobody else takes it between two loads.
static BOOL findRoom(void) {
    u32 start;

    findRegions();
    rollback.memoryLo = (u32)g_MemoryStack.lo;
    rollback.memoryHi = (u32)g_MemoryStack.hi;
    start = (rollback.memoryLo + FREE_MARGIN + 31) & ~31;
    rollback.before = (u8*)start;
    rollback.after = (u8*)((start + rollback.savedSize + 31) & ~31);
    return rollback.after + rollback.savedSize + FREE_MARGIN <= (u8*)rollback.memoryHi;
}

static const u8* findSaved(const u8* buffer, const void* address) {
    int i;

    for (i = 0; i < rollback.regionCount; i++) {
        u32 offset = (u32)address - (u32)rollback.regions[i].start;

        if (offset < rollback.regions[i].size) {
            return buffer + offset;
        }
        buffer += BUFFER_SIZE(rollback.regions[i].size);
    }
    return NULL;
}

static BOOL isSame(void) {
    int i;

    for (i = 0; i < ARRAY_COUNT(checked); i++) {
        const u8* now = checked[i].start;
        const u8* first = findSaved(rollback.after, now);
        u32 j;

        for (j = 0; j < checked[i].size; j++) {
            if (now[j] != first[j]) {
                j &= ~3;
                if (rollback.differenceCount < ROLLBACK_MAX_DIFFERENCES) {
                    RollbackDifference* difference = &rollback.differences[rollback.differenceCount++];

                    difference->name = checked[i].name;
                    difference->offset = j;
                    difference->now = *(u32*)(now + j);
                    difference->before = *(u32*)(first + j);
                    difference->rewind = rollback.rewinds;
                    difference->stadium = g_d_GameSettings.StadiumID;
                    difference->gameStatus = g_GameLogic.gameStatus;
                }
                OSReport("Rollback: %s %x differs, %08x was %08x, status %d, stadium %d\n", checked[i].name, j,
                         *(u32*)(now + j), *(u32*)(first + j), g_GameLogic.gameStatus, g_d_GameSettings.StadiumID);
                return FALSE;
            }
        }
    }
    return TRUE;
}

// ---- Frames ----

// Effects in the stadiums use the C library's random numbers, and so do pictures that a repeated frame leaves out. So
// every frame that counts starts from a seed of its own.
static void seedFrame(void) {
    srand(FrameCountOfEntireGame.unused_totalFrameCount * 0x5D588B65 + g_Ball.StaticRandomInt1);
}

static BOOL isRepeating(void) {
    return soundReplayMode == SOUND_REPLAY_REPEAT;
}

static void startUnrecorded(void) {
    rollback.isRecording = soundReplayMode == SOUND_REPLAY_RECORD;
    soundReplayMode = SOUND_REPLAY_OFF;
    srand(OSGetTick());
}

// What happened in each frame of both runs, for the log when they differ.
typedef struct FrameNote {
    u32 frameCount;
    u8 status;
    u8 pause;
    u8 frozen;
    u8 held;
    s16 pitcherFrames;
    s16 batterFrames;
    s32 random;
    f32 ballX;
    f32 pitcherX;
    f32 firstFielderX;
    u8 pitcherState;
    s16 pitcherAnim;
    s16 pitcherAnimFramesLeft;
} FrameNote;

static void noteFrame(int run, int i) {
    FrameNote* note = &((FrameNote(*)[ROLLBACK_FRAMES])rollback.notes)[run][i];
    const AnimObject* pitcher = (const AnimObject*)hugeAnimStruct.objects[FIELDING_POSITION_PITCHER];

    note->frameCount = FrameCountOfEntireGame.frameCount;
    note->status = g_GameLogic.gameStatus;
    note->pause = g_GameLogic.PauseSimulationFrameCount;
    note->frozen = g_System.animationsFrozen;
    note->held = g_SimulationControl.holdInd;
    note->pitcherFrames = g_Pitcher.currentStateFrameCounter;
    note->batterFrames = g_GameLogic.framesInGameStatus;
    note->random = g_Ball.StaticRandomInt1;
    note->ballX = g_Ball.ballPosition.x;
    note->pitcherX = g_Pitcher.pitcherCoord.x;
    note->firstFielderX = g_Fielders[0].pos.x;
    if (pitcher != NULL) {
        note->pitcherAnim = pitcher->animId;
        note->pitcherAnimFramesLeft = pitcher->framesLeft;
    }
}

static void reportNotes(void) {
    int run;
    int i;

    for (run = 0; run < 2; run++) {
        for (i = 0; i < ROLLBACK_FRAMES; i++) {
            const FrameNote* note = &((FrameNote(*)[ROLLBACK_FRAMES])rollback.notes)[run][i];

            OSReport("%d %d: %d s%d p%d f%d h%d pf%d gf%d r%d ball %f pitcher %f %f anim %d %d\n", run, i, note->frameCount,
                     note->status, note->pause, note->frozen, note->held, note->pitcherFrames, note->batterFrames,
                     note->random, note->ballX, note->pitcherX, note->firstFielderX, note->pitcherAnim,
                     note->pitcherAnimFramesLeft);
        }
    }
}

static u32 partStart;
static u32 partTicks;

void rollbackTest_startGraphics(void) {
    if (!isRepeating()) {
        startUnrecorded();
        partTicks = OSGetTick() - partStart;
    }
}

BOOL rollbackTest_skipsGraphics(void) {
    return isRepeating();
}

void rollbackTest_startCamera(void) {
    if (!isRepeating()) {
        if (rollback.isRecording) {
            soundReplayMode = SOUND_REPLAY_RECORD;
        }
        partStart = OSGetTick();
    }
    seedFrame();
}

BOOL rollbackTest_skipsSound(void) {
    if (isRepeating()) {
        return TRUE;
    }
    startUnrecorded();
    if (rollback.isRecording) {
        rollback_addTime(ROLLBACK_TIME_FIRST_RUN, partTicks + OSGetTick() - partStart);
    }
    return FALSE;
}

static void startFrame(GameFrameFunc runFrame) {
    seedFrame();
    partStart = OSGetTick();
    runFrame();
}

static void rewind(GameFrameFunc runFrame) {
    u32 wholeStart;
    u32 changedSize;
    BOOL isGood;
    u32 saveTicks;
    u32 start;
    int i;

    start = OSGetTick();
    saveFast(rollback.after);
    rollback_addTime(ROLLBACK_TIME_FAST_SAVE, OSGetTick() - start);
    start = OSGetTick();
    changedSize = countChanged();
    rollback_addTime(ROLLBACK_TIME_COMPARE, OSGetTick() - start);

    wholeStart = OSGetTick();
    start = OSGetTick();
    copyState(rollback.after, FALSE);
    saveTicks = OSGetTick() - start;
    rollback_addTime(ROLLBACK_TIME_SAVE, saveTicks);
    mark(2);
    start = OSGetTick();
    copyState(rollback.before, TRUE);
    rollback_addTime(ROLLBACK_TIME_PUT_BACK, OSGetTick() - start);

    soundReplay_rewind();
    soundReplayMode = SOUND_REPLAY_REPEAT;
    for (i = 0; i < ROLLBACK_FRAMES; i++) {
        memcpy(g_PadInput, rollback.pads[i][0], sizeof(g_PadInput));
        memcpy(g_RealPads, rollback.pads[i][1], sizeof(g_RealPads));
        g_HudEventQueue.currentEvent = rollback.banners[i];
        start = OSGetTick();
        startFrame(runFrame);
        rollback_addTime(ROLLBACK_TIME_REPEAT, OSGetTick() - start);
        noteFrame(1, i);
        if (i < ROLLBACK_FRAMES - 1) { // the last frame is compared before its animations, as the first time
            start = OSGetTick();
            rollback_advanceAnimations();
            rollback_addTime(ROLLBACK_TIME_ANIMATION, OSGetTick() - start);
        }
    }
    soundReplayMode = SOUND_REPLAY_OFF;
    // Each of these frames would be saved again too.
    rollback_addTime(ROLLBACK_TIME_WHOLE, OSGetTick() - wholeStart + (ROLLBACK_FRAMES - 1) * saveTicks);
    mark(3);

    rollback.rewinds++;
    isGood = isSame();
    rollback.same += isGood;
    if (rollback.entry != NULL) {
        rollback.entry->rewinds++;
        rollback.entry->same += isGood;
        rollback.entry->savedSize = rollback.savedSize;
        rollback.entry->changedSize = changedSize;
        rollback.entry->freeSize = rollback.memoryHi - rollback.memoryLo;
    }
    if (!isGood) {
        reportNotes();
    }
    if (rollback.rewinds % 50 == 0) {
        OSReport("Rollback: %d rewinds, %d same\n", rollback.rewinds, rollback.same);
    }
    copyState(rollback.after, TRUE); // the pictures of the first run, and a match that goes on whatever came out
    rollback.isTestFrame = TRUE;
}

static BOOL isMatchRunning(void) {
    return g_GameLogic.secondaryGameMode == SECONDARY_GAME_MODE_NONE && !g_d_GameSettings.minigamesEnabled &&
           (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) &&
           g_Stats.replayInd == 0;
}

// Changes whenever a character is loaded, and at every step of it.
static u32 getLoadStamp(void) {
    u32 stamp = rollback.loads << 16;
    int i;

    for (i = 0; i < 3; i++) {
        stamp += (hugeAnimStruct.loadSlots[i].state + 8 * highLevelSimulationFlag[i + 1]) << (5 * i);
    }
    return stamp;
}

static BOOL isMemoryQuiet(void) {
    return g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING && g_GameLogic.framesOfExitingToMenu == 0;
}

// ---- The readout ----

static void drawRow(int row, const char* text) {
    menuDraw_text(text, TEXT_X, TEXT_Y + row * TEXT_PITCH, TEXT_SIZE, &rowText, MENU_TEXT_LEFT, 0.0f);
}

// Large and short, for an old TV. The rest is in the log.
static void drawReadout(void) {
    char text[80];

    screenDraw_begin(TEXT_LAYER);
    sprintf(text, "Rewinds %d, wrong %d", rollback.rewinds, rollback.rewinds - rollback.same);
    drawRow(0, text);
    sprintf(text, "%.1f of %.1f ms", rollback_getAverage(&rollback.times[ROLLBACK_TIME_WHOLE]),
            rollback_getAverage(&rollback.times[ROLLBACK_TIME_SPARE]));
    drawRow(1, text);
    drawRow(2, rollback.noRoom != 0 ? "No room in memory" : rollbackLog_getState());
}

void rollbackTest_runFrame(GameFrameFunc runFrame) {
    if (readout == NULL && isMatchRunning()) {
        readout = insertSceneTask(drawReadout, SCREEN_DRAW_PRIORITY + 1);
    }
    rollback.isMatchFrame = isMatchRunning();
    if (rollback.isMatchFrame) {
        rollback_chooseEntry(g_d_GameSettings.StadiumID, g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL);
    }
    if (rollback.frame > 0 && ((u32)g_MemoryStack.lo != rollback.memoryLo ||
                               (u32)g_MemoryStack.hi != rollback.memoryHi || getLoadStamp() != rollback.loadStamp)) {
        rollback.frame = 0;
    }
    if (rollback.wait > 0 || !isMatchRunning() || !isMemoryQuiet()) {
        if (rollback.wait > 0) {
            rollback.wait--;
        }
        if (isMatchRunning() && g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && isMemoryQuiet() &&
            rollback.rewinds >= FIRST_LOG && rollback.rewinds >= rollback.nextLog && rollbackLog_write()) {
            rollback.nextLog = rollback.rewinds + REWINDS_PER_LOG;
            rollback.isTestFrame = TRUE;
        }
        rollback.frame = 0;
        startFrame(runFrame);
        return;
    }
    if (rollback.frame == 0) {
        if (!findRoom()) {
            rollback.noRoom++;
            rollback.wait = WAIT_FRAMES;
            startFrame(runFrame);
            return;
        }
        rollback.loadStamp = getLoadStamp();
        soundReplay_clear();
        mark(1);
        copyState(rollback.before, FALSE);
    }
    memcpy(rollback.pads[rollback.frame][0], g_PadInput, sizeof(g_PadInput));
    memcpy(rollback.pads[rollback.frame][1], g_RealPads, sizeof(g_RealPads));
    rollback.banners[rollback.frame] = g_HudEventQueue.currentEvent;
    soundReplayMode = SOUND_REPLAY_RECORD;
    startFrame(runFrame);
    soundReplayMode = SOUND_REPLAY_OFF;
    noteFrame(0, rollback.frame);
    if (++rollback.frame < ROLLBACK_FRAMES) {
        return;
    }
    rollback.frame = 0;
    rollback.wait = WAIT_FRAMES;
    if (isMemoryQuiet() && getLoadStamp() == rollback.loadStamp) {
        rewind(runFrame);
    }
}
#endif
