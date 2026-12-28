#ifndef __MODS_SMART_BATTING_ORDER_H_
#define __MODS_SMART_BATTING_ORDER_H_

#include "game/character_stats.h"

// Arranges a team that was just picked in a strong batting order: whoever gets on base best and hits the most home runs
// bats early, and chemistry only decides close calls. The players can still change it.
void mods_arrangeBattingOrder(u8 team);

// The same for nine players who aren't on a team yet: order[place] is the one who bats there.
void mods_chooseBattingOrder(const CharacterStats* players, u8* order);

#endif // !__MODS_SMART_BATTING_ORDER_H_
