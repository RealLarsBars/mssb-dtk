#ifndef __MENUS_MODS_MENU_MAIN_MENU_BUTTON_H_
#define __MENUS_MODS_MENU_MAIN_MENU_BUTTON_H_

#include "mssbTypes.h"
#include "main/ui/ui_records.h"

// The main menu's Play Ball button, which was Exhibition Game, and its Mods button. The game has no pictures for their
// names and previews, so its own ones are made invisible and these draw over them, following their animation.

#define MAIN_MENU_BUTTON_PITCH 37.6f
#define MAIN_MENU_PLAY_BALL_ROW 0
#define MAIN_MENU_MODS_ROW 7

// The records of mainMenuButtonLayout
enum {
    REC_MAIN_MENU_BUTTONS = 2,  // fades the buttons in
    REC_MAIN_MENU_BAR = 3,      // + row: the selected button's moving bar
    REC_MAIN_MENU_GLOW = 0x13,  // + row: the bar's picture
    REC_MAIN_MENU_LABEL = 0x1B, // + row
    REC_MAIN_MENU_PICTURE = 0x24,
    REC_MAIN_MENU_OLD_PICTURE = 0x25, // fades out while the new one fades in
};

void mainMenuMods_start(MenuScene* scene);
void mainMenuMods_stop(void);

// Call it whenever the records' pictures change.
void mainMenuMods_setPictures(MenuScene* scene, int row, int oldRow);

#endif // !__MENUS_MODS_MENU_MAIN_MENU_BUTTON_H_
