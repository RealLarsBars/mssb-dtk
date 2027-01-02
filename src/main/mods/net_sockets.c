#include "main/mods/net_sockets.h"

#if ONLINE_TEST
#include "Dolphin/os.h"
#include "string.h"

#define WII_BUS_CLOCK 243000000 // Nintendont sets it, and a GameCube or Dolphin has another

// What Nintendont's kernel reads and writes (its sock.c). The game sees the Wii's own memory twice: through the cache and,
// as here, past it.
#define KERNEL_MARK (*(vu32*)0xD3026C9C)  // tools/nintendont_online puts it there
#define KEPT_WORD (*(vu32*)0xD3026CC0)    // nothing else uses it
#define MARK 'GYQ1'
#define WII_SHARED ((Shared*)0xD30E0000)
#define WII_BUFFERS 0xD3060000
#define CACHED_ALIAS(address) ((address) - 0x40000000) // what the kernel expects

#define SLOTS 8
#define BUFFER_BYTES 0x800

typedef struct Slot {
    vu32 words[6];
    vs32 isBusy;
    vs32 result;
} Slot;

typedef struct Shared {
    vu32 asked[16];    // a byte for each slot: the command, or 0
    vu32 answered[16]; // the kernel's copy of it
    Slot slots[SLOTS];
} Shared;

enum {
    COMMAND_BIND = 0x02,
    COMMAND_CLOSE = 0x03,
    COMMAND_RECEIVE = 0x0C,
    COMMAND_SEND = 0x0D,
    COMMAND_SOCKET = 0x0F,
    COMMAND_GET_OPTION = 0x1C,
    COMMAND_STARTUP = 0x26,
};

#define OPTION_ADDRESS 0x4003 // three words: the address, the netmask and the network's broadcast address
#define OPTION_ADDRESS_BYTES 12
#define SOCKET_ADDRESS(port) (0x08020000 | (port)) // its size, AF_INET and the port
#define AF_INET 2
#define SOCK_DGRAM 2

// A slot takes a moment to be free again, so receiving and sending both have some to take turns. Only one of each group is
// with the Wii at a time.
enum { SLOT_CONTROL, SLOT_RECEIVE, SLOT_SEND = SLOT_RECEIVE + 3, SLOT_END = SLOT_SEND + 4 };

typedef enum SLOT_STATE { SLOT_FREE, SLOT_RUNNING, SLOT_DONE, SLOT_CLEARING, SLOT_LOST } SLOT_STATE;

#define STARTUP_TRIES 20
#define ADDRESS_TRIES 80
#define RETRY_TICKS OSMillisecondsToTicks(250)
#define STUCK_TICKS OSSecondsToTicks(2)
#define QUEUE 8

typedef struct Packet {
    u32 address;
    int size;
    u32 data[NET_MAX_BYTES / 4];
} Packet;

// For a test in Dolphin: a program outside plays the kernel's part on this memory.
typedef struct Host {
    char magic[16];
    volatile u32 isThere;
    volatile u32 kept;
    u32 pad[2];
    Shared shared;
    u8 buffers[SLOTS][BUFFER_BYTES];
} Host;

NetStats netStats;
Host netHost = { "ONLINETESTHOST1" };
static Shared* shared;
static u32 buffers;
static NET_STATE state;
static NetHandler handler;
static u16 socketPort;
static u32 ownAddress;
static u32 networkBroadcast;
static BOOL isNetworkNext;
static s32 socket;
static SLOT_STATE slotStates[SLOTS];
static u32 slotTimes[SLOTS];
static int tries;
static u32 waitStart;
static u32 waitTicks;
static u32 startTime;
static int receiveSlot;
static int sendSlot;
static Packet queue[QUEUE];
static int queueStart;
static int queueCount;
static u32 received[NET_MAX_BYTES / 4];

static BOOL isOnWii(void) {
    return OS_BUS_CLOCK == WII_BUS_CLOCK && KERNEL_MARK == MARK;
}

static u8* getBuffer(int slot) {
    return (u8*)(buffers + slot * BUFFER_BYTES);
}

static u32 getKernelAddress(int slot) {
    u32 address = (u32)getBuffer(slot);

    return shared == WII_SHARED ? CACHED_ALIAS(address) : address;
}

static int getByte(const vu32* words, int slot) {
    return words[slot / 4] >> (24 - slot % 4 * 8) & 0xFF;
}

// The Wii's memory only takes whole words safely when the cache isn't used.
static void ask(int slot, u32 command) {
    int shift = 24 - slot % 4 * 8;
    vu32* word = &shared->asked[slot / 4];

    *word = (*word & ~(0xFF << shift)) | command << shift;
}

static void noteError(s32 error, u32 step) {
    netStats.error = error;
    netStats.errorStep = step;
}

static void start(int slot, u32 command, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f) {
    Slot* entry = &shared->slots[slot];

    entry->words[0] = a;
    entry->words[1] = b;
    entry->words[2] = c;
    entry->words[3] = d;
    entry->words[4] = e;
    entry->words[5] = f;
    entry->result = 0;
    entry->isBusy = TRUE;
    __sync();
    ask(slot, command);
    __sync();
    slotStates[slot] = SLOT_RUNNING;
    slotTimes[slot] = OSGetTick();
}

static void updateSlots(void) {
    int i;

    for (i = 0; i < SLOTS; i++) {
        if (slotStates[i] == SLOT_RUNNING && !shared->slots[i].isBusy) {
            slotStates[i] = SLOT_DONE;
        } else if (slotStates[i] == SLOT_CLEARING && getByte(shared->answered, i) == 0) {
            slotStates[i] = SLOT_FREE;
        }
    }
}

static s32 finish(int slot) {
    s32 result = shared->slots[slot].result;

    ask(slot, 0);
    __sync();
    slotStates[slot] = SLOT_CLEARING;
    return result;
}

// Word by word, as past the cache
static void copyWords(void* to, const void* from, int size) {
    vu32* out = to;
    const vu32* in = from;
    int i;

    for (i = 0; i < (size + 3) / 4; i++) {
        out[i] = in[i];
    }
}

static void waitAWhile(void) {
    waitStart = OSGetTick();
    waitTicks = RETRY_TICKS;
}

static void enter(NET_STATE next) {
    state = next;
    tries = 0;
    waitTicks = 0;
}

static void retry(s32 error, int most) {
    noteError(error, state);
    if (++tries >= most) {
        state = NET_STATE_FAILED;
    } else {
        waitAWhile();
    }
}

// The steps until there is a socket, each a command in the same slot.
static void updateStart(void) {
    s32 result;

    if (slotStates[SLOT_CONTROL] == SLOT_DONE) {
        result = finish(SLOT_CONTROL);
        switch (state) {
            case NET_STATE_STARTUP:
                if (result < 0) {
                    retry(result, STARTUP_TRIES);
                }
                if (result >= 0 || state == NET_STATE_FAILED) { // it may be on already, and the address tells
                    enter(NET_STATE_ADDRESS);
                }
                break;
            case NET_STATE_ADDRESS:
                ownAddress = ((vu32*)getBuffer(SLOT_CONTROL))[0];
                networkBroadcast = ((vu32*)getBuffer(SLOT_CONTROL))[2];
                if (result < 0 || ownAddress == 0) {
                    retry(result, ADDRESS_TRIES);
                } else {
                    enter(NET_STATE_SOCKET);
                }
                break;
            case NET_STATE_SOCKET:
                if (result < 0) {
                    retry(result, STARTUP_TRIES);
                } else {
                    socket = result;
                    enter(NET_STATE_BIND);
                }
                break;
            case NET_STATE_BIND:
                if (result < 0) {
                    retry(result, STARTUP_TRIES);
                } else {
                    netStats.startTicks = OSGetTick() - startTime;
                    enter(NET_STATE_READY);
                }
                break;
        }
    }
    if (slotStates[SLOT_CONTROL] != SLOT_FREE || OSGetTick() - waitStart < waitTicks) {
        return;
    }
    switch (state) {
        case NET_STATE_STARTUP:
            start(SLOT_CONTROL, COMMAND_STARTUP, 0, 0, 0, 0, 0, 0);
            break;
        case NET_STATE_ADDRESS:
            start(SLOT_CONTROL, COMMAND_GET_OPTION, OPTION_ADDRESS, getKernelAddress(SLOT_CONTROL), OPTION_ADDRESS_BYTES, 0,
                  0, 0);
            break;
        case NET_STATE_SOCKET:
            start(SLOT_CONTROL, COMMAND_SOCKET, AF_INET, SOCK_DGRAM, 0, 0, 0, 0);
            break;
        case NET_STATE_BIND:
            start(SLOT_CONTROL, COMMAND_BIND, socket, SOCKET_ADDRESS(socketPort), 0, 0, 0, 0);
            break;
    }
}

static int findFree(int first, int end) {
    int i;

    for (i = first; i < end; i++) {
        if (slotStates[i] == SLOT_FREE) {
            return i;
        }
    }
    return 0;
}

static void startReceive(void) {
    receiveSlot = findFree(SLOT_RECEIVE, SLOT_SEND);
    if (receiveSlot != 0) {
        start(receiveSlot, COMMAND_RECEIVE, socket, getKernelAddress(receiveSlot), NET_MAX_BYTES, 0, SOCKET_ADDRESS(0), 0);
    }
}

static void updateReceive(void) {
    if (receiveSlot != 0 && slotStates[receiveSlot] == SLOT_DONE) {
        u32 address = shared->slots[receiveSlot].words[5];
        s32 size = finish(receiveSlot);

        if (size < 0) {
            netStats.receiveErrors++;
            noteError(size, COMMAND_RECEIVE);
        } else if (size > 0 && size <= NET_MAX_BYTES) { // 0: this console's own broadcast
            netStats.received++;
            copyWords(received, getBuffer(receiveSlot), size);
        } else {
            size = 0;
        }
        receiveSlot = 0;
        startReceive();
        if (size > 0) {
            handler(address, received, size);
        }
    }
    if (receiveSlot == 0) {
        startReceive();
    }
}

static void updateSend(void) {
    if (sendSlot != 0) {
        u32 ticks = OSGetTick() - slotTimes[sendSlot];

        if (slotStates[sendSlot] == SLOT_DONE) {
            s32 result = finish(sendSlot);

            netStats.sendTotal += OSTicksToMicroseconds(ticks);
            if (ticks > netStats.sendWorst) {
                netStats.sendWorst = ticks;
            }
            if (result < 0) {
                netStats.sendErrors++;
                noteError(result, COMMAND_SEND);
            } else {
                netStats.sent++;
            }
            sendSlot = 0;
        } else if (ticks > STUCK_TICKS) {
            netStats.sendsStuck++;
            slotStates[sendSlot] = SLOT_LOST;
            sendSlot = 0;
        }
    }
    if (sendSlot == 0 && queueCount > 0) {
        const Packet* packet = &queue[queueStart];
        u32 address = packet->address;

        sendSlot = findFree(SLOT_SEND, SLOT_END);
        if (sendSlot == 0) {
            return;
        }
        if (address == NET_BROADCAST && networkBroadcast != 0) { // some routers only pass one of the two on
            isNetworkNext ^= TRUE;
            if (isNetworkNext) {
                address = networkBroadcast;
            }
        }
        copyWords(getBuffer(sendSlot), packet->data, packet->size);
        start(sendSlot, COMMAND_SEND, socket, getKernelAddress(sendSlot), packet->size, 0, SOCKET_ADDRESS(socketPort),
              address);
        queueStart = (queueStart + 1) % QUEUE;
        queueCount--;
    }
}

void netSockets_start(u16 port, NetHandler newHandler) {
    int i;

    if (isOnWii()) {
        shared = WII_SHARED;
        buffers = WII_BUFFERS;
    } else if (netHost.isThere) {
        shared = &netHost.shared;
        buffers = (u32)netHost.buffers;
    } else {
        state = NET_STATE_MISSING;
        return;
    }
    // A restarted game can find answers to questions of its last run.
    for (i = 0; i < SLOTS; i++) {
        ask(i, 0);
        slotStates[i] = SLOT_CLEARING;
    }
    handler = newHandler;
    socketPort = port;
    receiveSlot = sendSlot = 0;
    queueCount = 0;
    startTime = OSGetTick();
    enter(NET_STATE_STARTUP);
}

void netSockets_stop(void) {
    u32 begin = OSGetTick();

    if (state != NET_STATE_READY && state != NET_STATE_FAILED) {
        return;
    }
    if (state == NET_STATE_READY) {
        state = NET_STATE_OFF;
        while (slotStates[SLOT_CONTROL] != SLOT_FREE && OSGetTick() - begin < OSSecondsToTicks(1)) {
            updateSlots();
        }
        start(SLOT_CONTROL, COMMAND_CLOSE, socket, 0, 0, 0, 0, 0);
        while (slotStates[SLOT_CONTROL] != SLOT_DONE && OSGetTick() - begin < OSSecondsToTicks(1)) {
            updateSlots();
        }
    }
    state = NET_STATE_OFF;
}

void netSockets_update(void) {
    if (state == NET_STATE_OFF || state == NET_STATE_MISSING || state == NET_STATE_FAILED) {
        return;
    }
    updateSlots();
    if (state == NET_STATE_READY) {
        updateReceive();
        updateSend();
    } else {
        updateStart();
    }
}

NET_STATE netSockets_getState(void) {
    return state;
}

u32 netSockets_getAddress(void) {
    return ownAddress;
}

void netSockets_send(u32 address, const void* data, int size) {
    Packet* packet;

    if (state != NET_STATE_READY) {
        return;
    }
    if (queueCount == QUEUE) { // the oldest one says the least
        queueStart = (queueStart + 1) % QUEUE;
        queueCount--;
        netStats.sendDrops++;
    }
    packet = &queue[(queueStart + queueCount) % QUEUE];
    packet->address = address;
    packet->size = size;
    memcpy(packet->data, data, size);
    queueCount++;
    updateSlots();
    updateSend();
}

u32 netSockets_getKept(void) {
    return isOnWii() ? KEPT_WORD : netHost.isThere ? netHost.kept : 0;
}

void netSockets_setKept(u32 value) {
    if (isOnWii()) {
        KEPT_WORD = value;
    } else {
        netHost.kept = value;
    }
}
#endif
