#ifndef __MENUS_MODS_MENU_MAIN_MENU_BUTTON_H_
#define __MENUS_MODS_MENU_MAIN_MENU_BUTTON_H_

#include "mssbTypes.h"
#include "main/ui/ui_records.h"

// The main menu's buttons. The game only has pictures for the name and preview of its own, so those of the others are made
// invisible and these draw over them, following their animation.

#define MAIN_MENU_BUTTON_FIRST_Y 100.0f
#define MAIN_MENU_BUTTON_PITCH 37.6f

typedef enum _MAIN_MENU_ROW {
    MAIN_MENU_ROW_PLAY_BALL,
    MAIN_MENU_ROW_SEASON,
    MAIN_MENU_ROW_TOURNAMENT,
    MAIN_MENU_ROW_ULTIMATE,
    MAIN_MENU_ROW_MORE_MODES, // hub_menu.h
    MAIN_MENU_ROW_PROFILES,   // hub_menu.h
    MAIN_MENU_ROW_MODS,
    MAIN_MENU_ROW_OPTIONS,
    MAIN_MENU_ROW_COUNT
} MAIN_MENU_ROW;

// The records of mainMenuButtonLayout
enum {
    REC_MAIN_MENU_BUTTONS = 2, // fades the buttons in
    REC_MAIN_MENU_BAR = 3,     // + row: the selected button's moving bar
    REC_MAIN_MENU_GLOW = REC_MAIN_MENU_BAR + 2 * MAIN_MENU_ROW_COUNT, // + row: the bar's picture
    REC_MAIN_MENU_LABEL = REC_MAIN_MENU_GLOW + MAIN_MENU_ROW_COUNT,   // + row
    REC_MAIN_MENU_FRAME = REC_MAIN_MENU_LABEL + MAIN_MENU_ROW_COUNT,
    REC_MAIN_MENU_PICTURE,
    REC_MAIN_MENU_OLD_PICTURE, // fades out while the new one fades in
};

void mainMenuMods_start(MenuScene* scene);
void mainMenuMods_stop(void);

// The row that the pictures of a row have in the original game. The new ones hide theirs.
int mainMenuMods_getGameRow(int row);

// Call it whenever the records' pictures change.
void mainMenuMods_setPictures(MenuScene* scene, int row, int oldRow);

#endif // !__MENUS_MODS_MENU_MAIN_MENU_BUTTON_H_
