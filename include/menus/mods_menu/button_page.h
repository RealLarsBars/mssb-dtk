#ifndef __MENUS_MODS_MENU_BUTTON_PAGE_H_
#define __MENUS_MODS_MENU_BUTTON_PAGE_H_

#include "main/ui/ui_records.h"
#include "mssbTypes.h"

// A page like the main menu: a column of buttons on the left, and a picture of what the selected one opens on the right.

typedef struct ButtonPicture {
    const char* name;
    const char* about[2]; // two short lines below the picture
    u32 topColor;         // of the title
    u32 bottomColor;
    u16 icon;      // in UI_TAG_GLYPH_SHEETS
    u16 backdrop;  // in MENU_UI_TAG_COMMON_TEXTURES, like the character. One of the game's own previews shows its scene
    u16 character; // NO_CHARACTER for none
    s16 characterX;
} ButtonPicture;

#define NO_CHARACTER 0xFFFF

// The previews of the original game's buttons, in MENU_UI_TAG_COMMON_TEXTURES
enum {
    PREVIEW_EXHIBITION = 61,
    PREVIEW_CHALLENGE,
    PREVIEW_TOY_FIELD,
    PREVIEW_MINIGAMES,
    PREVIEW_PRACTICE,
    PREVIEW_RECORDS,
    PREVIEW_OPTIONS,
};

#define ORANGE_TITLE 0xFFB246FF, 0xF08214FF
#define PURPLE_TITLE 0xE196FFFF, 0xB45AEBFF
#define RED_TITLE 0xFF6E6EFF, 0xF03C3CFF
#define GREEN_TITLE 0x96F082FF, 0x46BE46FF
#define BLUE_TITLE 0x82D2FFFF, 0x3C96F0FF
#define YELLOW_TITLE 0xFFF08CFF, 0xF0C832FF

#define BUTTON_PAGE_MOST 8

extern UIRecordDescriptor buttonPage_background[];

typedef struct ButtonPage {
    const char* title;
    const ButtonPicture* const* buttons;
    int count;
    int selected;
    int buttonFrame;  // of the selected button's animation
    int nameFrame;    // of its name
    int previewFrame; // since the picture changed
} ButtonPage;

void buttonPage_open(ButtonPage* page, const char* title, const ButtonPicture* const* buttons, int count, int selected);
void buttonPage_move(ButtonPage* page, int step);
void buttonPage_press(ButtonPage* page); // shows that the selected button was pressed

// Call it once a frame. `tag` is empty or a few words over the picture.
void buttonPage_draw(ButtonPage* page, const char* tag);

// A button's name, the way layout element 53 of MENU_UI_TAG_COMMON_TEXTURES shows the game's own. `frame` is that element's: 0
// until the button is selected, then it counts up. y: of the button's top.
void buttonPage_drawName(const char* name, f32 y, int frame, u8 alpha);

// The picture beside the buttons. `alpha` doesn't fade its frame, which isn't drawn here.
void buttonPage_drawPreview(const ButtonPicture* picture, u8 alpha);

#endif // !__MENUS_MODS_MENU_BUTTON_PAGE_H_
