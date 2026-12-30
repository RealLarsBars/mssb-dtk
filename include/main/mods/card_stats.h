#ifndef __MODS_CARD_STATS_H_
#define __MODS_CARD_STATS_H_

#include "main/mods/card_box.h"

// What each card has done for a profile, in all games with cards. The profile doesn't need to own the card. Every kind
// of a card has its own stats. They are saved with the profile.

typedef struct CardStats {
    u32 card : 9; // its number and kind plus 1, or 0 if it hasn't played yet
    u32 games : 10;
    u32 homeRuns : 10;
    u32 atBats : 11;
    u32 hits : 11;
    u32 runsBattedIn : 10;
    u32 outsPitched : 12;
    u32 strikeouts : 10; // as the pitcher
    u32 earnedRuns : 10;
} CardStats;

// They take a lot of room and are rarely needed, so they are in the audio memory. Here are only those of the two
// profiles that were asked for last, so a pointer is good until two others are.
const CardStats* cardStats_find(int profile, const Card* card); // NULL: it hasn't played yet
CardStats* cardStats_getAll(int profile); // ALL_CARDS, by CARD_KIND, then by number. To change them

// The numbers of one game
void cardStats_add(int profile, const Card* card, const CardStats* game);

void cardStats_erase(int profile);

#endif // !__MODS_CARD_STATS_H_
