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

// The numbers of one game
void cardStats_add(int profile, const Card* card, const CardStats* game);

void cardStats_erase(int profile);

// The stats of every card are in the ExtraSave. The save file has those of the cards that played last, in case the card
// has no room for the other file. `padding` is the one of the SaveImage. A change is saved along with the profiles.
void cardStats_store(u8* padding);
void cardStats_load(u8* padding);

// After cardStats_load, once the ExtraSave was read or couldn't be
void cardStats_finishLoad(BOOL isRead);
struct ExtraSave;
void cardStats_stampExtra(struct ExtraSave* save); // whose save file it is

#endif // !__MODS_CARD_STATS_H_
