#ifndef __MENUS_MODS_MENU_BIG_LETTERS_H_
#define __MENUS_MODS_MENU_BIG_LETTERS_H_

#include "main/mods/menu_draw.h"

// Slanted lettering for titles across the screen. The letters of menuDraw_text are 17 pixels high and get blurry at more
// than twice that, so bigLetters_init makes sharp ones of three times the size.

void bigLetters_init(void); // after menuDraw_init

// In the middle of x and centerY. `size` is the height of the capitals. Only has the letters of BIG_LETTERS.
void bigLetters_draw(const char* text, f32 x, f32 centerY, f32 size, const MenuTextStyle* style);

#endif // !__MENUS_MODS_MENU_BIG_LETTERS_H_
