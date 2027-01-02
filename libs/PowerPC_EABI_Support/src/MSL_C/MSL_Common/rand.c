#include "Dolphin/rand.h"
#include "main/mods/net_sockets.h"
#if ONLINE_TEST
#include "main/graphics/graphic_state.h"

static u32 drawNext = 1; // the draw thread runs next to the game, so its numbers would mix in at any time
#endif

static u32 next = 1;

/**
 * @note Address: 0x800C95A0
 * @note Size: 0x20
 */
int rand()
{
#if ONLINE_TEST
	if (OSGetCurrentThread() == &g_Graphic.drawThread) {
		drawNext = drawNext * 1103515245 + 12345;
		return ((drawNext >> 16) & 0x7fff);
	}
#endif
	next = next * 1103515245 + 12345;
	return ((next >> 16) & 0x7fff);
}

/**
 * @note Address: 0x800C9598
 * @note Size: 0x8
 */
void srand(u32 seed) { next = seed; }

#if ONLINE_TEST
u32 rand_getSeed(void) { return next; }
#endif
