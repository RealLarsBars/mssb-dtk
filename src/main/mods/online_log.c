#include "main/mods/online_log.h"

#if ONLINE_TEST
#include "Dolphin/card.h"
#include "Dolphin/os.h"
#include "main/mcard/mcard.h"
#include "main/mods/card_sector.h"
#include "main/graphics/graphic_state.h"
#include "main/mods/new_parks.h"
#include "main/mods/stadium_names.h"
#include "main/system/memory_stack.h"
#include "main/team_management/character_tables.h"
#include "stdarg.h"
#include "stdio.h"
#include "string.h"

#define SLOT_A 0
#define LOG_FILE "OnlineTestLog"
#define LOG_BYTES CARD_SECTOR_BYTES // one block
#define END_MARK "---- Earlier session ----\n"

// The card's menu shows the first 64 bytes: two lines of 32.
#define TITLE "Mario Superstar Baseball"
#define TITLE_LINE "Online test log"

#define EVENTS 24
#define WRITE_TICKS OSSecondsToTicks(120)
#define EVENT_TICKS OSSecondsToTicks(3) // after an event, for what comes with it

typedef struct Event {
    const char* text;
    u32 time; // in seconds since the first event
    u32 tick;
    s32 error;
} Event;

static const char* const partNames[ONLINE_PARTS] = {
    "random", "pads", "memory", "loads", "ball 1", "ball 2", "ball 3", "pitcher", "batter", "fielders", "runners",
    "fielding", "running", "cpu", "match", "score", "count", "simulation", "-", "-",
};

static u8 log[LOG_BYTES] __attribute__((aligned(32)));
static u8 earlier[LOG_BYTES] __attribute__((aligned(32))); // what was on the card when this session started
static BOOL hasEarlier;
static int length;
static int writes;
static int failures;
static Event events[EVENTS];
static int eventCount;
static OSTime startTime; // of this session
static u32 lastWrite;
static u32 lastEvent;
static BOOL isEventNew;
static u8 lastRel;

static void add(const char* format, ...) {
    char line[200];
    va_list args;
    int size;

    va_start(args, format);
    vsprintf(line, format, args);
    va_end(args);
    size = strlen(line);
    if (length + size <= LOG_BYTES) {
        memcpy(log + length, line, size);
        length += size;
    }
}

static f32 getMilliseconds(u32 ticks) {
    return ticks / (f32)(OS_TIMER_CLOCK / 1000);
}

static void writeStats(void) {
    const OnlineStats* stats = &online.stats;
    int i;

    add("me %08x, other %08x, side %d, delay %d, seed %08x\n", netSockets_getAddress(), online.other, online.side,
        online.delay, online.seed);
    add("frames %u, late %u, waited %.1f ms, longest %.1f\n", online.tick, stats->waits, getMilliseconds(stats->waitTotal),
        getMilliseconds(stats->waitWorst));
    add("round trip %.2f ms, longest %.2f, last %.2f\n",
        stats->roundTrips == 0 ? 0.0f : stats->roundTripTotal / 1000.0f / stats->roundTrips,
        stats->roundTripWorst / 1000.0f, stats->roundTripLast / 1000.0f);
    add("packets from other %u, seen %u, longest silence %.1f ms\n", stats->packets, stats->packetsSeen,
        getMilliseconds(stats->silenceWorst));
    add("net state %d, error %d in %d, ready after %.0f ms\n", netSockets_getState(), netStats.error, netStats.errorStep,
        getMilliseconds(netStats.startTicks));
    add("sent %u, errors %u, dropped %u, stuck %u, %.2f ms each, slowest %.2f\n", netStats.sent, netStats.sendErrors,
        netStats.sendDrops, netStats.sendsStuck,
        netStats.sent == 0 ? 0.0f : netStats.sendTotal / 1000.0f / netStats.sent,
        getMilliseconds(netStats.sendWorst));
    add("received %u, errors %u\n", netStats.received, netStats.receiveErrors);
    add("checked %u, different %u, first %u, parts %x, place %x\n", stats->checked, stats->different,
        stats->firstDifferent, stats->firstParts, stats->firstPlace);
    for (i = 0; i < ONLINE_PARTS; i++) {
        if (stats->partCounts[i] != 0) {
            add("  %s: %u\n", partNames[i], stats->partCounts[i]);
        }
    }
}

static void writeText(void) {
    int i;

    memset(log, 0, sizeof(log));
    strcpy((char*)log, TITLE);
    strcpy((char*)log + CARD_COMMENT_SIZE / 2, TITLE_LINE);
    length = CARD_COMMENT_SIZE;
    add("\nONLINE TEST 2, write %d, failed %d, state %d, rel %d, park %s\n", writes + 1, failures, online.state,
        g_d_GameSettings.activeRel, stadiumNames_get(newParks_getStadium()));
    add("bus %u, console %08x, free memory %d, heap %08x to %08x\n", OS_BUS_CLOCK, OSGetConsoleType(),
        g_MemoryStack.freeSize, (u32)g_Graphic.stackStart, (u32)g_Graphic.stackEnd);
    writeStats();
    for (i = eventCount > EVENTS ? eventCount - EVENTS : 0; i < eventCount; i++) {
        const Event* event = &events[i % EVENTS];

        add("%u s, frame %u: %s, net error %d\n", event->time, event->tick, event->text, event->error);
    }
    add("\n");
    if (hasEarlier) {
        int rest;

        add(END_MARK);
        rest = LOG_BYTES - length;
        if (rest > LOG_BYTES - CARD_COMMENT_SIZE) {
            rest = LOG_BYTES - CARD_COMMENT_SIZE;
        }
        memcpy(log + length, earlier + CARD_COMMENT_SIZE, rest);
    }
}

// The card is mounted. Only ever touches the log's own file.
static s32 writeFile(void) {
    CARDFileInfo file;
    CARDStat status;
    s32 result = CARDCheck(SLOT_A);

    if (result != CARD_RESULT_READY) {
        return result;
    }
    result = CARDOpen(SLOT_A, LOG_FILE, &file);
    if (result == CARD_RESULT_READY && writes == 0) {
        hasEarlier = CARDRead(&file, earlier, LOG_BYTES, 0) == CARD_RESULT_READY;
    } else if (result == CARD_RESULT_NOFILE) {
        result = CARDCreate(SLOT_A, LOG_FILE, LOG_BYTES, &file);
    }
    if (result != CARD_RESULT_READY) {
        return result;
    }
    writeText();
    DCFlushRange(log, LOG_BYTES);
    result = CARDWrite(&file, log, LOG_BYTES, 0);
    if (result == CARD_RESULT_READY && writes == 0 && CARDGetStatus(SLOT_A, file.fileNo, &status) == CARD_RESULT_READY) {
        CARDSetCommentAddress(&status, 0);
        CARDSetStatus(SLOT_A, file.fileNo, &status);
    }
    CARDClose(&file);
    return result;
}

static BOOL write(void) {
    s32 result;
    s32 sectorSize;

    // The game takes the card off after each thing that it does with it.
    if (cardSector_isWriting() || CARDGetResultCode(SLOT_A) != CARD_RESULT_NOCARD) {
        return FALSE;
    }
    result = CARDProbeEx(SLOT_A, NULL, &sectorSize);
    if (result == CARD_RESULT_BUSY) {
        return FALSE;
    }
    if (result == CARD_RESULT_READY && sectorSize != CARD_SECTOR_BYTES) {
        result = CARD_RESULT_WRONGDEVICE;
    }
    if (result == CARD_RESULT_READY) {
        result = CARDMount(SLOT_A, (CARDMemoryCard*)mcardGetWorkArea(), NULL);
        if (result == CARD_RESULT_READY) {
            result = writeFile();
        }
        CARDUnmount(SLOT_A);
    }
    if (result == CARD_RESULT_READY) {
        writes++;
    } else {
        failures++;
    }
    return TRUE;
}

void onlineLog_note(const char* text) {
    BOOL enabled = OSDisableInterrupts();
    Event* event = &events[eventCount++ % EVENTS];

    if (eventCount == 1) {
        startTime = OSGetTime();
    }
    event->text = text;
    event->time = OSTicksToSeconds(OSGetTime() - startTime);
    event->tick = online.tick;
    event->error = netStats.error;
    isEventNew = TRUE;
    lastEvent = OSGetTick();
    OSRestoreInterrupts(enabled);
}

void onlineLog_update(void) {
    static const char* const relNames[] = { "loading", "menus", "match", "?" };
    u32 now = OSGetTick();
    u8 rel = g_d_GameSettings.activeRel;

    if (online.state == ONLINE_STATE_OFF) {
        return;
    }
    if (rel != lastRel) {
        lastRel = rel;
        onlineLog_note(relNames[rel < 3 ? rel : 3]);
    }
    if (isEventNew ? now - lastEvent > EVENT_TICKS : now - lastWrite > WRITE_TICKS) {
        if (write()) {
            lastWrite = now;
            isEventNew = FALSE;
        }
    }
}
#endif
