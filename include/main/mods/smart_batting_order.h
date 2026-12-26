#ifndef __MODS_SMART_BATTING_ORDER_H_
#define __MODS_SMART_BATTING_ORDER_H_

#include "mssbTypes.h"

// Arranges a team that was just picked in a strong batting order: good hitters early, and characters who get on base
// right before the power hitters they have good chemistry with. The players can still change it.
void mods_arrangeBattingOrder(u8 team);

#endif // !__MODS_SMART_BATTING_ORDER_H_
