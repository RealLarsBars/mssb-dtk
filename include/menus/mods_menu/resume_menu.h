#ifndef __MENUS_MODS_MENU_RESUME_MENU_H_
#define __MENUS_MODS_MENU_RESUME_MENU_H_

#include "mssbTypes.h"

// The Unfinished Game page, which Play Ball opens with if a game wasn't played to its end (main/mods/resume_game.h).

typedef enum _RESUME_CHOICE { RESUME_CHOICE_NONE, RESUME_CHOICE_RESUME, RESUME_CHOICE_NEW_GAME, RESUME_CHOICE_BACK } RESUME_CHOICE;

void resumeMenu_open(void);
RESUME_CHOICE resumeMenu_update(void);
void resumeMenu_draw(void);
BOOL resumeMenu_isSwitchingSides(void); // the page of main/mods/side_switch.h is open

// What captain select, stadium select and the match settings leave for a match. Call it while the screen is covered.
void resumeMenu_prepareMatch(void);

#endif // !__MENUS_MODS_MENU_RESUME_MENU_H_
