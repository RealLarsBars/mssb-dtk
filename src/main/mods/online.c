#include "main/mods/online.h"

#if ONLINE_TEST
#include "Dolphin/OS/OSAlarm.h"
#include "Dolphin/os.h"
#include "Dolphin/vi.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"
#include "main/file/dvd_cancel.h"
#include "main/file/dvdsys.h"
#include "main/mods/menu_draw.h"
#include "main/mods/online_log.h"
#include "menus/system/menu_screen.h"
#include "main/system/main.h"
#include "main/system/memory_stack.h"
#include "main/system/rel_loader.h"
#include "main/system/scene_task_list.h"
#include "main/system/system_state.h"
#include "main/team_management/character_tables.h"
#include "stdio.h"
#include "string.h"

#define PORT 29317
#define MAGIC 'MSBO'
#define VERSION_NUMBER 2 // of the packets and of everything that both sides have to do the same way

#define RECORDS 64      // kept of each side, a power of two
#define MOST_DELAY 12

#define HELLO_TICKS OSMillisecondsToTicks(200)
#define OFFER_TICKS OSMillisecondsToTicks(50)
#define RESEND_TICKS OSMillisecondsToTicks(10) // while the game waits
#define REPEAT_TICKS OSMillisecondsToTicks(25) // of what the other side hasn't confirmed
#define KEEP_ALIVE_TICKS OSMillisecondsToTicks(50)
#define LOST_TICKS OSSecondsToTicks(10)
#define MEASURES 20 // round trips before the start

#define QUIET_FRAMES 30 // without a load, before the search starts

#define ONLINE_RESET 'ONLN' // the kept word: the next start is the online one
#define COMBO (PAD_BUTTON_X | PAD_BUTTON_Y | PAD_BUTTON_START)
#define COMBO_FRAMES 30
#define RESET_COMBO (PAD_BUTTON_START | PAD_BUTTON_X | PAD_BUTTON_B)
#define LOST_FRAMES 300

typedef enum PACKET_TYPE {
    PACKET_HELLO, // to everyone: I'm looking for someone
    PACKET_OFFER, // from the one that decides
    PACKET_ANSWER,
    PACKET_START,
    PACKET_INPUT,
    PACKET_BYE,
} PACKET_TYPE;

// What one side adds to a frame
typedef struct Record {
    u16 buttons;
    s8 sticks[4];
    u8 triggers[2];
    u8 loads; // finished
    u8 ready; // online_areBothReady
    u8 _A[2];
} Record;

typedef struct Packet {
    u32 magic;
    u8 version;
    u8 type;
    u16 number;
    u32 session;
    u32 time;     // the sender's, in microseconds
    u32 echo;     // the last one that it got
    u32 echoHeld; // and how long ago
    // PACKET_HELLO, PACKET_OFFER, PACKET_START
    u32 searchTime; // in milliseconds
    u8 side;        // for the one that gets it
    u8 delay;
    u16 recordCount;
    // PACKET_INPUT
    u32 acknowledged; // frames that the sender has from the other side
    u32 firstRecord;
    u32 sumTick;
    u32 sums[ONLINE_PARTS];
    Record records[24];
} Packet;

#define HEADER_BYTES ((int)&((Packet*)0)->records)

typedef struct Sums {
    u32 tick;
    u32 sums[ONLINE_PARTS];
} Sums;

extern u8 resetComboTriggered; // in main.c

Online online;
OnlineCheck online_matchCheck;

static BOOL isStart;
static OSAlarm alarm;
static Packet outgoing;
static u16 packetNumber;
static u32 session;
static u32 searchStart;
static u32 lastSent;
static u32 lastReceived;
static u32 otherTime;
static u32 otherTimeAt;
static u16 otherNumber;
static u32 measures;
static u32 measuredWorst;
static u32 comparedTick;
static u8* memoryLow; // at the start: the two consoles can have other addresses
static u8* memoryHigh;
static int comboFrames;
static int restartFrames;
static BOOL isWaiting;
static int lostFrames;
static int quietFrames;

static Record mine[RECORDS];
static volatile u32 mineCount;
static volatile u32 mineAcknowledged;
static Record others[RECORDS];
static volatile u32 otherCount;
static Sums mySums[RECORDS];
static Sums otherSums[RECORDS];

static u8 loadsStarted;
static volatile BOOL isLoadDone;
static u8 readyPassed; // online_areBothReady has been TRUE so often
static u8 readyHere;
static Record now[2]; // this frame's

// For Dolphin: a program outside can compare the memory of both while they stop at the same frame.
volatile u32 onlineStopTick = 0xFFFFFFFF;
volatile u32 onlineStopped;

static const MenuTextStyle titleText = { 0xFFF27AFF, 0xF2A01EFF, FALSE, TRUE };
static const MenuTextStyle rowText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };

static u32 getMicroseconds(void) {
    return OSTicksToMicroseconds(OSGetTime());
}

// ---- Packets ----

static void sendPacket(PACKET_TYPE type, u32 address) {
    int size = HEADER_BYTES;

    outgoing.magic = MAGIC;
    outgoing.version = VERSION_NUMBER;
    outgoing.type = type;
    outgoing.number = packetNumber++;
    outgoing.session = session;
    outgoing.time = getMicroseconds();
    outgoing.echo = otherTime;
    outgoing.echoHeld = outgoing.time - otherTimeAt;
    outgoing.searchTime = OSTicksToMilliseconds(OSGetTick() - searchStart);
    outgoing.side = online.side ^ 1;
    outgoing.delay = online.delay;
    outgoing.recordCount = 0;
    if (type == PACKET_INPUT) {
        u32 first = mineAcknowledged;
        u32 count = mineCount - first;
        u32 i;

        if (count > ARRAY_COUNT(outgoing.records)) {
            count = ARRAY_COUNT(outgoing.records);
        }
        outgoing.acknowledged = otherCount;
        outgoing.firstRecord = first;
        outgoing.recordCount = count;
        for (i = 0; i < count; i++) {
            outgoing.records[i] = mine[(first + i) % RECORDS];
        }
        size += count * sizeof(Record);
    }
    netSockets_send(address, &outgoing, size);
    lastSent = OSGetTick();
}

static void noteRoundTrip(const Packet* packet) {
    u32 micros;

    if (packet->echo == 0) {
        return;
    }
    micros = getMicroseconds() - packet->echo - packet->echoHeld;
    if ((s32)micros < 0) {
        return;
    }
    online.stats.roundTrips++;
    online.stats.roundTripTotal += micros;
    online.stats.roundTripLast = micros;
    if (micros > online.stats.roundTripWorst) {
        online.stats.roundTripWorst = micros;
    }
    if (online.state == ONLINE_STATE_OFFER) {
        measures++;
        if (micros > measuredWorst) {
            measuredWorst = micros;
        }
    }
}

static void lose(const char* why) {
    online.state = ONLINE_STATE_LOST;
    onlineLog_note(why);
}

static void takeRecords(const Packet* packet) {
    u32 i;

    if ((s32)(packet->acknowledged - mineAcknowledged) > 0 && (s32)(packet->acknowledged - mineCount) <= 0) {
        mineAcknowledged = packet->acknowledged;
    }
    for (i = 0; i < packet->recordCount; i++) {
        u32 tick = packet->firstRecord + i;

        if (tick == otherCount && tick - online.tick < RECORDS - 1) {
            others[tick % RECORDS] = packet->records[i];
            otherCount = tick + 1;
        }
    }
    if (packet->sumTick != 0) {
        Sums* sums = &otherSums[packet->sumTick % RECORDS];

        if (sums->tick != packet->sumTick) {
            memcpy(sums->sums, packet->sums, sizeof(sums->sums));
            sums->tick = packet->sumTick;
        }
    }
}

// The round trip is there and back. A packet needs half of it, and up to a frame more until the game looks.
static int chooseDelay(void) {
    int delay = 2 + measuredWorst / 2 / 12000;

    return delay > MOST_DELAY ? MOST_DELAY : delay;
}

static void startTogether(void) {
    online.tick = 0;
    memset(mine, 0, sizeof(mine)); // nobody has pressed anything yet
    memset(others, 0, sizeof(others));
    mineCount = mineAcknowledged = otherCount = online.delay;
    memset(mySums, 0, sizeof(mySums));
    memset(otherSums, 0, sizeof(otherSums));
    outgoing.sumTick = 0;
    online.state = ONLINE_STATE_BEGIN;
    onlineLog_note("start");
}

static void handlePacket(u32 address, const void* data, int size) {
    const Packet* packet = data;
    u32 ticks;

    if (size < HEADER_BYTES || packet->magic != MAGIC || address == netSockets_getAddress()) {
        return;
    }
    if (packet->version != VERSION_NUMBER) {
        onlineLog_note("other version");
        return;
    }
    if (online.state == ONLINE_STATE_SEARCH) {
        if (packet->type == PACKET_HELLO && netSockets_getAddress() < address) {
            online.other = address;
            online.side = OSTicksToMilliseconds(OSGetTick() - searchStart) >= packet->searchTime ? 0 : 1;
            session = OSGetTick() | 1;
            measures = 0;
            measuredWorst = 0;
            online.state = ONLINE_STATE_OFFER;
            onlineLog_note("found, I decide");
        } else if (packet->type == PACKET_OFFER) {
            online.other = address;
            online.side = packet->side;
            session = packet->session;
            online.state = ONLINE_STATE_ACCEPT;
            onlineLog_note("found, other decides");
        } else {
            return;
        }
        lastReceived = OSGetTick();
    } else if (online.state == ONLINE_STATE_OFF || online.state == ONLINE_STATE_LOST || address != online.other ||
               packet->type == PACKET_HELLO || packet->session != session) {
        return;
    }
    ticks = OSGetTick() - lastReceived;
    lastReceived = OSGetTick();
    noteRoundTrip(packet);
    otherTime = packet->time;
    otherTimeAt = getMicroseconds();
    if (online.state == ONLINE_STATE_TOGETHER) {
        u16 step = packet->number - otherNumber;

        if (ticks > online.stats.silenceWorst) {
            online.stats.silenceWorst = ticks;
        }
        if (step < 0x8000) {
            online.stats.packets += step;
        }
        online.stats.packetsSeen++;
    }
    otherNumber = packet->number;
    switch (packet->type) {
        case PACKET_OFFER:
            if (online.state == ONLINE_STATE_ACCEPT) {
                sendPacket(PACKET_ANSWER, online.other);
            }
            break;
        case PACKET_ANSWER:
            if (online.state == ONLINE_STATE_OFFER && measures >= MEASURES && online.delay == 0) {
                online.delay = chooseDelay();
            }
            break;
        case PACKET_START:
            if (online.state == ONLINE_STATE_ACCEPT) {
                online.delay = packet->delay;
                startTogether();
            }
            break;
        case PACKET_INPUT:
            if (online.state == ONLINE_STATE_OFFER) {
                startTogether();
            }
            takeRecords(packet);
            break;
        case PACKET_BYE:
            lose("other left");
            break;
    }
}

#define ALARM_TICKS OSMillisecondsToTicks(1)

// Every millisecond, whatever the game does.
static void onAlarm(OSAlarm* timer, OSContext* context) {
    u32 ticks;

    netSockets_update();
    ticks = OSGetTick() - lastSent;
    switch (online.state) {
        case ONLINE_STATE_SEARCH:
            if (netSockets_getState() == NET_STATE_READY && quietFrames >= QUIET_FRAMES && ticks > HELLO_TICKS) {
                sendPacket(PACKET_HELLO, NET_BROADCAST);
            }
            break;
        case ONLINE_STATE_OFFER:
            if (ticks > OFFER_TICKS) {
                sendPacket(online.delay == 0 ? PACKET_OFFER : PACKET_START, online.other);
            }
            break;
        case ONLINE_STATE_BEGIN:
        case ONLINE_STATE_TOGETHER:
            if (ticks > (isWaiting                         ? RESEND_TICKS
                         : mineAcknowledged < mineCount ? REPEAT_TICKS
                                                        : KEEP_ALIVE_TICKS)) {
                sendPacket(PACKET_INPUT, online.other);
            }
            break;
    }
    if (online.state >= ONLINE_STATE_OFFER && online.state <= ONLINE_STATE_TOGETHER &&
        OSGetTick() - lastReceived > LOST_TICKS) {
        lose("no answer");
    }
    OSSetAlarm(timer, ALARM_TICKS, onAlarm);
}

// ---- The same state on both sides ----

u32 online_getSum(const void* start, u32 size) {
    const u32* word = start;
    u32 sum = 0x811C9DC5;
    u32 i;

    for (i = size / 4; i > 0; i--) {
        sum = sum * 31 + *word++;
    }
    return sum;
}

static void addSums(void) {
    Sums* sums = &mySums[online.tick % RECORDS];
    BOOL enabled;
    u32 i;

    memset(sums->sums, 0, sizeof(sums->sums));
    sums->sums[0] = rand_getSeed();
    sums->sums[1] = online_getSum(g_RealPads, sizeof(g_RealPads));
    sums->sums[2] = (g_MemoryStack.lo - memoryLow) * 31 + (g_MemoryStack.hi - memoryHigh);
    sums->sums[3] = loadsStarted | ((RelLoaderNode*)&relLoaderNode)->loaderState << 8 | DrawingStructArray_Count1 << 16;
    if (online_matchCheck != NULL) {
        online_matchCheck(sums->sums, online.tick);
    }
    enabled = OSDisableInterrupts();
    sums->tick = online.tick;
    outgoing.sumTick = online.tick;
    memcpy(outgoing.sums, sums->sums, sizeof(outgoing.sums));
    OSRestoreInterrupts(enabled);
}

static void compareSums(void) {
    u32 tick;

    for (tick = comparedTick + 1; tick <= online.tick; tick++) {
        const Sums* here = &mySums[tick % RECORDS];
        const Sums* there = &otherSums[tick % RECORDS];
        u32 parts = 0;
        int i;

        if (there->tick != tick) {
            if (online.tick - tick < RECORDS / 2) {
                break; // it can still come
            }
            comparedTick = tick;
            continue;
        }
        comparedTick = tick;
        if (here->tick != tick) {
            continue;
        }
        for (i = 0; i < ONLINE_PARTS; i++) {
            if (here->sums[i] != there->sums[i]) {
                parts |= 1 << i;
                online.stats.partCounts[i]++;
            }
        }
        online.stats.checked++;
        if (parts != 0) {
            online.stats.different++;
            if (online.stats.different == 1) {
                online.stats.firstDifferent = tick;
                online.stats.firstParts = parts;
                online.stats.firstPlace = g_d_GameSettings.activeRel << 16 | ((RelLoaderNode*)&relLoaderNode)->loaderState;
                onlineLog_note("out of step");
                OSReport("Online: different from frame %d on, parts %x\n", tick, parts);
            }
        }
    }
}

void online_noteLoad(void) {
    loadsStarted++;
    isLoadDone = FALSE;
}

void online_noteLoadEnd(void) {
    isLoadDone = TRUE;
}

static BOOL isLoading(void) {
    return g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING;
}

static void showLoad(void) {
    if (isLoading() && (s8)(now[0].loads - loadsStarted) >= 0 && (s8)(now[1].loads - loadsStarted) >= 0) {
        dvdsys_finishLoad();
    }
}

BOOL online_areBothReady(BOOL isReady) {
    u8 next = readyPassed + 1;

    if (online.state != ONLINE_STATE_TOGETHER) {
        return isReady;
    }
    if (isReady) {
        readyHere = next;
    }
    if ((s8)(now[0].ready - next) >= 0 && (s8)(now[1].ready - next) >= 0) {
        readyPassed = next;
        return TRUE;
    }
    return FALSE;
}

u32 online_getTick(void) {
    return online.state == ONLINE_STATE_TOGETHER ? online.seed + online.tick * 40503 : OSGetTick();
}

static void begin(void) {
    BOOL enabled;

    if (isLoading()) {
        handleDVDCancelAndARQRemoval();
        while (isLoading()) {
        }
    }
    enabled = OSDisableInterrupts();
    comparedTick = 0;
    restartFrames = 0;
    loadsStarted = 0;
    isLoadDone = TRUE;
    readyPassed = readyHere = 0;
    online.seed = session;
    online.startTime = OSGetTick();
    memset(&online.stats, 0, sizeof(online.stats));
    online.state = ONLINE_STATE_TOGETHER;
    OSRestoreInterrupts(enabled);

    memoryLow = g_MemoryStack.lo;
    memoryHigh = g_MemoryStack.hi;
    srand(online.seed);
    menuRandomSeed = online.seed;
    memset(g_RealPads, 0, sizeof(g_RealPads));
    memset(g_PadInput, 0, sizeof(g_PadInput));
    g_System.menuEntry = MENU_ENTRY_BOOT;
    ((RelLoaderNode*)&relLoaderNode)->childResult = REL_RESULT_RESTART;
}

// ---- Each frame ----

static void findRealPort(const PADStatus* pads) {
    int i;

    if (pads[online.realPort].err != PAD_ERR_NO_CONTROLLER) {
        return;
    }
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (pads[i].err != PAD_ERR_NO_CONTROLLER) {
            online.realPort = i;
            return;
        }
    }
}

static void addRecord(const PADStatus* pads) {
    const PADStatus* pad = &pads[online.realPort];
    Record record;
    BOOL enabled;

    memset(&record, 0, sizeof(record));
    if (pad->err == PAD_ERR_NONE) {
        record.buttons = pad->button;
        memcpy(record.sticks, &pad->stickX, 4);
        record.triggers[0] = pad->triggerLeft;
        record.triggers[1] = pad->triggerRight;
    }
    record.loads = isLoadDone ? loadsStarted : loadsStarted - 1;
    record.ready = readyHere;
    enabled = OSDisableInterrupts();
    mine[mineCount % RECORDS] = record;
    mineCount++;
    sendPacket(PACKET_INPUT, online.other);
    OSRestoreInterrupts(enabled);
}

static void waitForOther(void) {
    u32 start;
    u32 ticks;

    if (otherCount > online.tick) {
        return;
    }
    start = OSGetTick();
    isWaiting = TRUE;
    while (otherCount <= online.tick && online.state == ONLINE_STATE_TOGETHER) {
    }
    isWaiting = FALSE;
    ticks = OSGetTick() - start;
    online.stats.waits++;
    online.stats.waitTotal += ticks;
    if (ticks > online.stats.waitWorst) {
        online.stats.waitWorst = ticks;
    }
}

static void setPad(PADStatus* pad, const Record* record) {
    pad->button = record->buttons;
    memcpy(&pad->stickX, record->sticks, 4);
    pad->triggerLeft = record->triggers[0];
    pad->triggerRight = record->triggers[1];
    pad->err = PAD_ERR_NONE;
}

static BOOL isRestartAsked(const PADStatus* pads) {
    int i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (pads[i].err == PAD_ERR_NONE && (pads[i].button & COMBO) == COMBO) {
            return TRUE;
        }
    }
    return FALSE;
}

static void restart(void) {
    resetComboTriggered = TRUE;
}

static void watchCombo(const PADStatus* pads) {
    if (isStart || g_d_GameSettings.activeRel != ACTIVE_REL_MENU || !isRestartAsked(pads)) {
        comboFrames = 0;
        return;
    }
    if (++comboFrames == COMBO_FRAMES) {
        netSockets_setKept(ONLINE_RESET);
        restart();
    }
}

void online_exchangePads(PADStatus* pads) {
    int i;

    findRealPort(pads);
    if (online.state == ONLINE_STATE_BEGIN) {
        begin();
    }
    if (online.state == ONLINE_STATE_TOGETHER) {
        if (online.tick == onlineStopTick) {
            onlineStopped = TRUE;
            while (online.tick == onlineStopTick) {
            }
            onlineStopped = FALSE;
        }
        addSums();
        compareSums();
        addRecord(pads);
        waitForOther();
    }
    if (online.state == ONLINE_STATE_TOGETHER) {
        u32 place = online.tick % RECORDS;

        now[online.side] = mine[place];
        now[online.side ^ 1] = others[place];
        memset(pads, 0, sizeof(PADStatus) * PAD_MAX_CONTROLLERS);
        setPad(&pads[0], &now[0]);
        setPad(&pads[1], &now[1]);
        pads[2].err = pads[3].err = PAD_ERR_NO_CONTROLLER;
        showLoad();
        srand(online.seed + online.tick * 0x5D588B65);
        online.tick++;
        restartFrames = (now[1].buttons & RESET_COMBO) == RESET_COMBO ? restartFrames + 1 : 0;
        if (restartFrames == COMBO_FRAMES) { // the game only looks at the first controller
            restart();
        }
    } else if (online.state == ONLINE_STATE_LOST) {
        for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
            pads[i].button = 0;
        }
        if (++lostFrames == LOST_FRAMES) {
            restart();
        }
    } else {
        watchCombo(pads);
    }
    onlineLog_update();
}

int online_getMotor(int port) {
    if (online.state != ONLINE_STATE_TOGETHER) {
        return port;
    }
    return port == online.side ? online.realPort : -1;
}

// ---- The start ----

void online_init(void) {
    OSCreateAlarm(&alarm);
}

void online_shutDown(void) {
    if (online.state == ONLINE_STATE_OFF) {
        return;
    }
    if (online.state == ONLINE_STATE_TOGETHER) {
        int i;

        onlineLog_note("restart");
        for (i = 0; i < 3; i++) {
            sendPacket(PACKET_BYE, online.other);
            VIWaitForRetrace();
        }
    }
    OSCancelAlarm(&alarm);
    netSockets_stop();
    online.state = ONLINE_STATE_OFF;
}

BOOL online_isStart(void) {
    int i;

    if (isStart) {
        return TRUE;
    }
    isStart = netSockets_getKept() == ONLINE_RESET;
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        isStart |= (g_RealPads[i].hold & PAD_TRIGGER_Z) != 0;
    }
    netSockets_setKept(0);
    return isStart;
}

BOOL online_isTogether(void) {
    return online.state == ONLINE_STATE_TOGETHER;
}

static void getStateText(char* text) {
    static const char* const steps[] = {
        "", "This needs the Nintendont that came with the test.", "Connecting to the network", "Waiting for an address",
        "Opening the connection", "Opening the connection", "Looking for the other console", "No network",
    };

    if (online.state == ONLINE_STATE_SEARCH) {
        strcpy(text, steps[netSockets_getState()]);
    } else {
        strcpy(text, "Found it, starting");
    }
}

static void drawRow(const char* text, f32 y) {
    menuDraw_text(text, 320.0f, y, 17.0f, &rowText, MENU_TEXT_CENTER, 560.0f);
}

static void lobbyTask(void) {
    char text[80];
    u32 address = netSockets_getAddress();
    int i;

    if (isLoading()) {
        quietFrames = 0;
    } else {
        quietFrames++;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    menuDraw_text("Online Test 2", 320.0f, 110.0f, 30.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    getStateText(text);
    drawRow(text, 200.0f);
    if (address != 0) {
        sprintf(text, "This console  %d.%d.%d.%d", address >> 24, address >> 16 & 0xFF, address >> 8 & 0xFF, address & 0xFF);
        drawRow(text, 240.0f);
    }
    if (netStats.error != 0) {
        sprintf(text, "Last error %d in step %d", netStats.error, netStats.errorStep);
        drawRow(text, 280.0f);
    }
    drawRow("Press B for the normal game", 360.0f);
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (g_RealPads[i].trg & PAD_BUTTON_B) {
            restart();
        }
    }
}

void online_openLobby(void) {
    menuDraw_init();
    insertSceneTask(lobbyTask, SCREEN_DRAW_PRIORITY);
    g_System.resetAllowed = TRUE;
    enableReset();
    searchStart = OSGetTick();
    online.state = ONLINE_STATE_SEARCH;
    online.delay = 0;
    onlineLog_note("lobby");
    netSockets_start(PORT, handlePacket);
    OSSetAlarm(&alarm, ALARM_TICKS, onAlarm);
}

// ---- The readout ----

void online_draw(void) {
    char text[80];

    if (online.state != ONLINE_STATE_TOGETHER && online.state != ONLINE_STATE_LOST) {
        return;
    }
    screenDraw_begin(0);
    if (online.state == ONLINE_STATE_LOST) {
        drawRow("The connection is lost. The game restarts.", 224.0f);
        return;
    }
    if (g_d_GameSettings.activeRel != ACTIVE_REL_GAME && online.stats.different == 0) {
        return; // the menus have their own text there
    }
    sprintf(text, online.stats.different != 0 ? "OUT OF STEP  Delay %d  Late %d" : "Delay %d  Late %d", online.delay,
            online.stats.waits);
    menuDraw_text(text, 30.0f, 428.0f, 11.0f, &rowText, MENU_TEXT_LEFT, 0.0f);
}
#endif
