#ifndef __MENUS_MODS_MENU_ACHIEVEMENTS_PAGE_H_
#define __MENUS_MODS_MENU_ACHIEVEMENTS_PAGE_H_

#include "main/mods/achievements.h"

// A page with all achievements of a profile, without the header and the footer. Profiles and Ultimate Team have it.

void achievementsPage_open(int profile);
void achievementsPage_update(u16 repeated);
void achievementsPage_draw(void);

#endif // !__MENUS_MODS_MENU_ACHIEVEMENTS_PAGE_H_
