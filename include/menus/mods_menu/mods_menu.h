#ifndef __MENUS_MODS_MENU_MODS_MENU_H_
#define __MENUS_MODS_MENU_MODS_MENU_H_

#include "mssbTypes.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"
#include "musyx/musyx.h"
#include "menus/mods_menu/mod_pages.h"
#include "main/mods/menu_draw.h"
#include "main/mods/menu_frame.h"

#define playModsMenuSound(id) sndFXStartEx(id, menuFxVolumes[(id) - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0)

// The Mods screen (MENU_SCREEN_MODS).
void modsMenuScreen(void);

// Call it before the screen opens from the Play Ball page, to go back there.
void modsMenu_openForPlayBall(void);

// The rules in a few words, such as "9 innings, mercy at 10, 2 changed".
#define MODS_MENU_SUMMARY_LENGTH 64
void modsMenu_describeRules(char* out);

#endif // !__MENUS_MODS_MENU_MODS_MENU_H_
