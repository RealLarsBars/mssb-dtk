#ifndef __MODS_CARD_STATS_H_
#define __MODS_CARD_STATS_H_

#include "main/mods/card_box.h"

// What each card of a profile has done in its Ultimate Team games. Every kind of a card has its own stats. In the save file.

typedef struct CardStats {
    u32 card : 9; // its number and kind plus 1, or 0 for a free place
    u32 games : 10;
    u32 homeRuns : 10;
    u32 atBats : 11;
    u32 hits : 11;
    u32 runsBattedIn : 10;
    u32 outsPitched : 12;
    u32 strikeouts : 10; // as the pitcher
    u32 earnedRuns : 10;
} CardStats;

const CardStats* cardStats_find(int profile, const Card* card); // NULL: it hasn't played yet

// The numbers of one game. If a profile has more cards than there is room for, the one that hasn't played for the longest time makes room.
void cardStats_add(int profile, const Card* card, const CardStats* game);

void cardStats_erase(int profile);

// `padding` is the one of the SaveImage. A change is saved along with the profiles.
void cardStats_store(u8* padding);
void cardStats_load(u8* padding);

#endif // !__MODS_CARD_STATS_H_
