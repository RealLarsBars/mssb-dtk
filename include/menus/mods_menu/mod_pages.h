#ifndef __MENUS_MODS_MENU_MOD_PAGES_H_
#define __MENUS_MODS_MENU_MOD_PAGES_H_

#include "main/mods/menu_frame.h"
#include "mssbTypes.h"
#include "main/mods/mod_settings.h"
#include "menus/mods_menu/button_page.h"

#define MOD_MOST_CHOICES MENU_MOST_CHOICES

// What the menu says about a mod. A mod without choice names is a slider.
typedef struct ModText {
    const char* name;
    const char* choices[MOD_MOST_CHOICES];
    const char* help[MOD_MOST_CHOICES];
} ModText;

#define MOD_IS_SLIDER(mod) (modTexts[mod].choices[0] == NULL)

// The categories, in the order of the menu's buttons.
typedef enum _MOD_PAGE {
    MOD_PAGE_PRESETS,
    MOD_PAGE_RULES,
    MOD_PAGE_STARS,
    MOD_PAGE_GAMEPLAY,
    MOD_PAGE_PLAYERS,
    MOD_PAGE_STADIUMS,
    MOD_PAGE_SHOW,
    MOD_PAGE_COUNT
} MOD_PAGE;

#define MOD_PAGE_MOST_MODS 8

typedef struct ModPage {
    ButtonPicture picture;
    u8 count;
    u8 mods[MOD_PAGE_MOST_MODS]; // MOD, one for each row
} ModPage;

extern const ModText modTexts[MOD_COUNT];
extern const ModPage modPages[MOD_PAGE_COUNT];

#endif // !__MENUS_MODS_MENU_MOD_PAGES_H_
