#ifndef __MENUS_MODS_MENU_SEASON_PACKS_H_
#define __MENUS_MODS_MENU_SEASON_PACKS_H_

#include "types.h"

// The window over the pages of a season where the players pick whose season packs to open.

BOOL seasonPacks_areWaiting(void);

// Returns the team when only one has packs, as there is nothing to pick, or TOURNAMENT_NOBODY with the window open.
int seasonPacks_open(void);
void seasonPacks_reopen(int lastTeam); // after its packs, if another team has some too
BOOL seasonPacks_isOpen(void);

// The team that was picked, or TOURNAMENT_NOBODY
int seasonPacks_update(u16 pressed, u16 repeated);
void seasonPacks_draw(void);

#endif // !__MENUS_MODS_MENU_SEASON_PACKS_H_
