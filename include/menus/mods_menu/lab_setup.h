#ifndef __MENUS_MODS_MENU_LAB_SETUP_H_
#define __MENUS_MODS_MENU_LAB_SETUP_H_

#include "mssbTypes.h"

typedef enum _LAB_RESULT {
    LAB_RESULT_NONE,    // the players went back, or never were there
    LAB_RESULT_LAB,     // the match of the lab is ready (main/mods/practice_lab.h)
    LAB_RESULT_LESSONS, // the game's own practice
} LAB_RESULT;

// The page that PRACTICE on the main menu opens: the lab with its batter, pitcher and stadium, or the lessons of the
// game.
void labSetupScreen(void);
LAB_RESULT labSetup_takeResult(void); // once

#endif // !__MENUS_MODS_MENU_LAB_SETUP_H_
