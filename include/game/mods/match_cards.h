#ifndef __GAME_MODS_MATCH_CARDS_H_
#define __GAME_MODS_MATCH_CARDS_H_

#include "mssbTypes.h"

// In games with cards, a page with both teams' batting orders, from which each card can be looked at. Y opens it on the
// starting lineups and in the pause menu.

BOOL matchCards_isUsed(void);

// Every frame. TRUE while the page is open, so that the buttons are for it. canOpen: Y opens it.
BOOL matchCards_update(u16 pressed, u16 repeated, BOOL canOpen);
BOOL matchCards_isOpen(void);
BOOL matchCards_isCovering(void); // nothing behind it shows
void matchCards_draw(void);       // from a scene task

// The pause menu
void matchCards_startPause(void); // when its list of options comes in
BOOL matchCards_updatePause(void);

#endif // !__GAME_MODS_MATCH_CARDS_H_
