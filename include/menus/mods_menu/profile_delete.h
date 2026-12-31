#ifndef __MENUS_MODS_MENU_PROFILE_DELETE_H_
#define __MENUS_MODS_MENU_PROFILE_DELETE_H_

#include "main/team_management/roster_data.h"

// Deletes a profile. Years of games can be in it, so it asks in four steps: what gets deleted, whether they are sure, its name
// on the keyboard, and A held down. B goes back at each of them.

typedef enum _PROFILE_DELETE {
    PROFILE_DELETE_OPEN,
    PROFILE_DELETE_KEPT,
    PROFILE_DELETE_DONE,
} PROFILE_DELETE;

void profileDelete_open(int profile);
PROFILE_DELETE profileDelete_update(const controllerInputStruct* input);
BOOL profileDelete_isWholePage(void); // nothing else is drawn
void profileDelete_draw(void);

#endif // !__MENUS_MODS_MENU_PROFILE_DELETE_H_
