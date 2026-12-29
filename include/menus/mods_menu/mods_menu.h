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

// A button's name, the way layout element 53 of MENU_UI_TAG_COMMON_TEXTURES shows the game's own. `frame` is that element's: 0
// until the button is selected, then it counts up. y: of the button's top.
void modsMenu_drawButtonName(const char* name, f32 y, int frame, u8 alpha);

// The picture beside the buttons. `alpha` doesn't fade its frame, which isn't drawn here.
void modsMenu_drawPreview(const ModPage* page, u8 alpha);

#endif // !__MENUS_MODS_MENU_MODS_MENU_H_
