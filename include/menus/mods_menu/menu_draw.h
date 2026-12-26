#ifndef __MENUS_MODS_MENU_MENU_DRAW_H_
#define __MENUS_MODS_MENU_MENU_DRAW_H_

#include "main/mods/screen_draw.h"

// Draws the lettering and the pills of the Mods menu, along with screen_draw.h.

#define MENU_DRAW_LAYER 7 // where the game draws its menu buttons; the fades between screens are in front of it

typedef enum _MENU_TEXT_ALIGN { MENU_TEXT_LEFT, MENU_TEXT_CENTER, MENU_TEXT_RIGHT } MENU_TEXT_ALIGN;

// The colors of a text fade from top to bottom.
typedef struct MenuTextStyle {
    u32 top;
    u32 bottom;
    u8 isSlanted;
    u8 hasOutline;
} MenuTextStyle;

void menuDraw_init(void);

// A bar with round ends around centerY: orange like the chosen option of the game's Rules panel, or in one color.
void menuDraw_orangePill(f32 x, f32 centerY, f32 width, f32 height);
void menuDraw_pill(f32 x, f32 centerY, f32 width, f32 height, u32 rgba);

// Text around the line centerY. `size` is the height of its capitals. Text wider than maxWidth is squeezed; 0 is no
// limit. Returns the width.
f32 menuDraw_text(const char* text, f32 x, f32 centerY, f32 size, const MenuTextStyle* style, MENU_TEXT_ALIGN align,
                  f32 maxWidth);
f32 menuDraw_textWidth(const char* text, f32 size, const MenuTextStyle* style);

#endif // !__MENUS_MODS_MENU_MENU_DRAW_H_
