#ifndef __MENUS_MODS_MENU_PLACEMENT_REWARDS_H_
#define __MENUS_MODS_MENU_PLACEMENT_REWARDS_H_

#include "mssbTypes.h"

// What the profiles win in Ultimate Team by their place in a tournament or a season: packs and dust. `games` is how
// many the champion played. A season is worth more than a tournament, and has packs for every place. If it isn't too short,
// everybody also gets a pack with a card of TOP_CARD_RATING or higher.

typedef struct Placement {
    u8 owner; // the profile plus 1, or 0 for a guest and for the CPU
    u8 place; // 0: the champion
    u8 bonus; // more packs, for what the team did on the way
} Placement;

// Only if two people with a profile or more took part, as games against the computer earn nothing either
BOOL placementRewards_arePossible(const Placement* placements, int count);
BOOL placementRewards_hasTopPack(int games); // of a season
void placementRewards_give(const Placement* placements, int count, BOOL isSeason, int games);

// Like "3 packs, 120 dust"
void placementRewards_write(BOOL isSeason, int games, const Placement* placement, char* text);

#endif // !__MENUS_MODS_MENU_PLACEMENT_REWARDS_H_
