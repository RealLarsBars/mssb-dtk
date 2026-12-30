#ifndef __MENUS_MODS_MENU_PROFILES_SCREEN_H_
#define __MENUS_MODS_MENU_PROFILES_SCREEN_H_

#include "mssbTypes.h"

// The sections of the player profiles, each opened by its own button on the main menu's Profiles page (hub_menu.h).
typedef enum _PROFILES_SECTION {
    PROFILES_SECTION_LIST,  // who plays as whom, making, renaming and erasing
    PROFILES_SECTION_STATS, // the lifetime stats, and the records against the others
    PROFILES_SECTION_ACHIEVEMENTS,
    PROFILES_SECTION_MEMORY_CARDS, // sharing with the card in Slot B
} PROFILES_SECTION;

void profilesScreen(void); // MENU_SCREEN_PROFILES
void profilesScreen_open(PROFILES_SECTION opened); // before that

// For profile_switch.h: whether the controllers may change their profiles now, and that one did.
BOOL profilesScreen_canChangeProfile(void);
void profilesScreen_changeProfile(int port, int picked);

#endif // !__MENUS_MODS_MENU_PROFILES_SCREEN_H_
