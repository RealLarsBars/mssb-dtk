#ifndef __MODS_SMART_BATTING_ORDER_H_
#define __MODS_SMART_BATTING_ORDER_H_

#include "mssbTypes.h"

// Arranges a team that was just picked in a strong batting order: whoever gets on base best and hits the most home runs
// bats early, and chemistry only decides close calls. The players can still change it.
void mods_arrangeBattingOrder(u8 team);

#endif // !__MODS_SMART_BATTING_ORDER_H_
