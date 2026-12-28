#ifndef __MENUS_MODS_MENU_MAIN_MENU_BUTTON_H_
#define __MENUS_MODS_MENU_MAIN_MENU_BUTTON_H_

#include "mssbTypes.h"
#include "main/ui/ui_records.h"

// The main menu's Play Ball button, which was Exhibition Game, and its new Tournament and Mods buttons. The game has no pictures for their
// names and previews, so its own ones are made invisible and these draw over them, following their animation.

#define MAIN_MENU_BUTTON_FIRST_Y 80.0f
#define MAIN_MENU_BUTTON_PITCH 36.8f
#define MAIN_MENU_PLAY_BALL_ROW 0
#define MAIN_MENU_TOURNAMENT_ROW 1
#define MAIN_MENU_MODS_ROW 8

// The records of mainMenuButtonLayout
enum {
    REC_MAIN_MENU_BUTTONS = 2,  // fades the buttons in
    REC_MAIN_MENU_BAR = 3,      // + row: the selected button's moving bar
    REC_MAIN_MENU_GLOW = 21,    // + row: the bar's picture
    REC_MAIN_MENU_LABEL = 30,   // + row
    REC_MAIN_MENU_FRAME = 39,
    REC_MAIN_MENU_PICTURE = 40,
    REC_MAIN_MENU_OLD_PICTURE = 41, // fades out while the new one fades in
};

void mainMenuMods_start(MenuScene* scene);
void mainMenuMods_stop(void);

// The row that the pictures of a row have in the original game.
int mainMenuMods_getGameRow(int row);

// Call it whenever the records' pictures change.
void mainMenuMods_setPictures(MenuScene* scene, int row, int oldRow);

#endif // !__MENUS_MODS_MENU_MAIN_MENU_BUTTON_H_
