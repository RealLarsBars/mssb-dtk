#ifndef __MAIN_MODS_NET_SOCKETS_H_
#define __MAIN_MODS_NET_SOCKETS_H_

#include "mssbTypes.h"

// 1 for a build with online play between two consoles. It needs the Nintendont of tools/nintendont_online.
#define ONLINE_TEST 0

#if ONLINE_TEST

// One UDP socket, through the socket interface that Nintendont made for the games with a LAN mode. Its kernel passes what
// the game asks for on to the Wii's own network code. Nothing here waits: netSockets_update has to run often.

#define NET_MAX_BYTES 512 // of a packet, a multiple of 4
#define NET_BROADCAST 0xFFFFFFFF

typedef enum NET_STATE {
    NET_STATE_OFF,
    NET_STATE_MISSING, // not the right Nintendont
    NET_STATE_STARTUP, // the Wii connects to the network
    NET_STATE_ADDRESS,
    NET_STATE_SOCKET,
    NET_STATE_BIND,
    NET_STATE_READY,
    NET_STATE_FAILED, // `error` says why. It doesn't try again
} NET_STATE;

typedef struct NetStats {
    s32 error;       // the last one of anything
    u32 errorStep;   // the NET_STATE it came in, or the command
    u32 sent;
    u32 sendErrors;
    u32 sendDrops;   // more packets than the Wii could send
    u32 sendsStuck;  // never came back
    u32 sendWorst;   // in ticks
    u32 sendTotal;   // in microseconds
    u32 received;
    u32 receiveErrors;
    u32 startTicks;  // until the socket was ready
} NetStats;

extern NetStats netStats;

// Gets each packet, in an interrupt or in netSockets_update. `data` is aligned to 4.
typedef void (*NetHandler)(u32 address, const void* data, int size);

void netSockets_start(u16 port, NetHandler handler);
void netSockets_stop(void); // waits until the socket is closed, a second at most
void netSockets_update(void); // with interrupts off
NET_STATE netSockets_getState(void);
u32 netSockets_getAddress(void); // this console's

// Queues a packet for the same port of another console. With interrupts off.
void netSockets_send(u32 address, const void* data, int size);

// A word that stays when the game restarts, 0 without the right Nintendont.
u32 netSockets_getKept(void);
void netSockets_setKept(u32 value);

#endif

#endif // !__MAIN_MODS_NET_SOCKETS_H_
