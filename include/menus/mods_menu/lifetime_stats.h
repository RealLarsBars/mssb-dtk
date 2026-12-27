#ifndef __MENUS_MODS_MENU_LIFETIME_STATS_H_
#define __MENUS_MODS_MENU_LIFETIME_STATS_H_

#include "mssbTypes.h"

// The pages of a profile that rank its characters by what they did in all finished games. Left and right pick the stat.

int lifetimeStats_getPageCount(void);
const char* lifetimeStats_getName(int page);
int lifetimeStats_getIcon(int page);

void lifetimeStats_open(int profile, int page);
void lifetimeStats_update(u16 pressed);
void lifetimeStats_draw(void); // all of it but the header and the footer

#endif // !__MENUS_MODS_MENU_LIFETIME_STATS_H_
