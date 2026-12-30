#ifndef __MAIN_FILE_ARAM_STACK_H_
#define __MAIN_FILE_ARAM_STACK_H_

#include "types.h"

// The end of the audio memory is for the stats of the cards (main/mods/card_stats.h), the season (season_store.h) and the
// last games (recent_games.h).
#define ARAM_CARD_STATS_BYTES 0x11400
#define ARAM_CARD_STATS (0x01000000 - ARAM_CARD_STATS_BYTES)
#define ARAM_SEASON_BYTES 0x1EA0
#define ARAM_SEASON (ARAM_CARD_STATS - ARAM_SEASON_BYTES)
#define ARAM_RECENT_GAMES_BYTES 0x580
#define ARAM_RECENT_GAMES (ARAM_SEASON - ARAM_RECENT_GAMES_BYTES)

typedef struct
{
    u32 addr; // 00
    u32 size; // 04
} AramBlock;

// size 0x20C
typedef struct
{
    u32 freeBytes;  // 000
    u32 lowCount;     // 004
    u32 highCount;     // 008
    AramBlock low[0x20]; // 00C
    AramBlock high[0x20]; // 10C
} AramStack;

extern AramStack aramStack;

void initAramStack(void);
u32 allocAramHigh(u32 size);
void freeAramHigh(void);
u32 allocAramLow(u32 size);
void freeAramLow(void);

#endif // !__MAIN_FILE_ARAM_STACK_H_
