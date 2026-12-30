#ifndef __MENUS_MODS_MENU_MOD_PAGES_H_
#define __MENUS_MODS_MENU_MOD_PAGES_H_

#include "main/mods/menu_frame.h"
#include "mssbTypes.h"
#include "main/mods/mod_settings.h"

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
    MOD_PAGE_BATTING,
    MOD_PAGE_PITCHING,
    MOD_PAGE_FIELDING,
    MOD_PAGE_TEAMS,
    MOD_PAGE_STADIUMS,
    MOD_PAGE_EXTRAS,
    MOD_PAGE_COUNT
} MOD_PAGE;

typedef struct ModPage {
    const char* name;
    const char* about[2]; // what the button's picture says
    u32 topColor;         // of the picture's title
    u32 bottomColor;
    u16 icon;      // in UI_TAG_GLYPH_SHEETS
    u16 backdrop;  // in MENU_UI_TAG_COMMON_TEXTURES, like the character
    u16 character; // MOD_PAGE_NO_CHARACTER for none
    s16 characterX;
    u8 firstMod; // its rows are the mods from here
    u8 modCount;
} ModPage;

#define MOD_PAGE_NO_CHARACTER 0xFFFF

extern const ModText modTexts[MOD_COUNT];
extern const ModPage modPages[MOD_PAGE_COUNT];

// The pictures of the main menu's own buttons
extern const ModPage modsMainMenuPage;
extern const ModPage playBallMainMenuPage;
extern const ModPage tournamentMainMenuPage;
extern const ModPage ultimateTeamMainMenuPage;

#endif // !__MENUS_MODS_MENU_MOD_PAGES_H_
