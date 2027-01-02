#ifndef __MAIN_MODS_ONLINE_H_
#define __MAIN_MODS_ONLINE_H_

#include "main/mods/net_sockets.h"
#include "main/system/controller.h"

#if ONLINE_TEST
#include "Dolphin/pad.h"

// Two consoles play the same game: each runs all of it, menus and match, from the same start, and only the controllers'
// inputs go over the network. An input counts a few frames after it was made, the same number on both sides, so that it is
// there in time. When it isn't, the game waits for it.
//
// That only works if nothing else makes a difference. So on both sides a file counts as loaded in the same frame, nothing
// is read from or saved to a memory card, and random numbers never come from the clock.
//
// The game restarts for it, without the save: then both have the same memory. It looks for the other console then, and
// from there on the two are one (online_isTogether).

#define ONLINE_PARTS 20 // of the game's state, each with a checksum of its own

typedef enum ONLINE_STATE {
    ONLINE_STATE_OFF,
    ONLINE_STATE_SEARCH,
    ONLINE_STATE_OFFER,  // this console decides how to play, and has found the other one
    ONLINE_STATE_ACCEPT, // the other one decides
    ONLINE_STATE_BEGIN,  // with the next frame
    ONLINE_STATE_TOGETHER,
    ONLINE_STATE_LOST,
} ONLINE_STATE;

typedef struct OnlineStats {
    u32 waits;       // frames that the other side's input came too late for
    u32 waitTotal;   // in ticks
    u32 waitWorst;
    u32 roundTrips;
    u32 roundTripTotal; // in microseconds
    u32 roundTripWorst;
    u32 roundTripLast;
    u32 silenceWorst; // in ticks, between two packets
    u32 packets;      // that the other side sent, by its numbers
    u32 packetsSeen;
    u32 checked;      // frames
    u32 different;
    u32 firstDifferent;  // a frame
    u32 firstParts;      // a bit for each part
    u32 firstPlace;      // ACTIVE_REL << 16 | the match's status
    u32 partCounts[ONLINE_PARTS];
} OnlineStats;

typedef struct Online {
    volatile ONLINE_STATE state;
    u32 other;     // its address
    u32 seed;
    int delay;     // in frames
    int side;      // the controller port that this console's player has in the game, 0 or 1
    int realPort;  // the one that it is plugged in to
    u32 tick;
    u32 startTime;
    int matchStatus;
    OnlineStats stats;
} Online;

extern Online online;

// Fills in what each part is now.
typedef void (*OnlineCheck)(u32* sums, u32 tick);
extern OnlineCheck online_matchCheck; // parts from ONLINE_MATCH_PARTS on. NULL outside the match
#define ONLINE_MATCH_PARTS 4
u32 online_getSum(const void* start, u32 size);

u32 rand_getSeed(void); // in rand.c

void online_init(void);
void online_shutDown(void); // before the game restarts

// The start of the game that looks for the other console in place of loading the save.
BOOL online_isStart(void);
void online_openLobby(void);
BOOL online_isTogether(void);

// Each frame, with the controllers as they were just read. Gives back those of the players.
void online_exchangePads(PADStatus* pads);
int online_getMotor(int port); // the real controller to shake for a player, or -1

void online_draw(void);

// ---- For what depends on the time or on how fast a console is ----

// A file load has started. Its end only shows at the same frame on both.
void online_noteLoad(void);
void online_noteLoadEnd(void);

// TRUE once isReady has been on both consoles. Ask each frame until then, for one thing at a time.
BOOL online_areBothReady(BOOL isReady);

u32 online_getTick(void); // for random seeds, in place of OSGetTick

#define RANDOM_TICK() online_getTick()
#else
#define RANDOM_TICK() OSGetTick()
#endif

#endif // !__MAIN_MODS_ONLINE_H_
