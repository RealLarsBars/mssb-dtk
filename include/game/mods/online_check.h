#ifndef __GAME_MODS_ONLINE_CHECK_H_
#define __GAME_MODS_ONLINE_CHECK_H_

#include "main/mods/online.h"

#if ONLINE_TEST
// Adds checksums of the match for online play: both consoles have to come to the same ones.
void onlineCheck_add(u32* sums, u32 tick);
#endif

#endif // !__GAME_MODS_ONLINE_CHECK_H_
