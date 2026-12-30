#ifndef __MODS_MENU_DRAW_H_
#define __MODS_MENU_DRAW_H_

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

// The window of the pause menu, with room for a title at the top. What goes in it stays clear of its frame by these.
#define MENU_WINDOW_TOP 30.0f
#define MENU_WINDOW_BOTTOM 20.0f
#define MENU_WINDOW_SIDE 12.0f
#define MENU_WINDOW_STRIPE 0xFFFFFF14 // behind every other row
void menuDraw_window(f32 x, f32 y, f32 width, f32 height);

// Text around the line centerY. `size` is the height of its capitals. Text wider than maxWidth is squeezed; 0 is no
// limit. Returns the width.
f32 menuDraw_text(const char* text, f32 x, f32 centerY, f32 size, const MenuTextStyle* style, MENU_TEXT_ALIGN align,
                  f32 maxWidth);
f32 menuDraw_textWidth(const char* text, f32 size, const MenuTextStyle* style);

// ---- For letters that are drawn in another way, see big_letters.h ----

#define LETTER_ROWS 29 // of a letter's picture
#define LETTER_ABOVE 4 // the rows over the capitals
#define LETTER_CAPITAL 17

// The x, y and width of a letter in the font's picture, how much of it is margin on each side, and how far it is to the
// next letter. NULL if the font doesn't have it.
const u16* menuDraw_getLetter(char character, BOOL isSlanted);
int menuDraw_getLetterLevel(int x, int y); // a pixel of that picture: 0 is clear, 5 the outline and 15 the letter

// The color at a row of the letter picture. The colors of the style are those of the capitals' top and foot.
u32 menuDraw_getRowColor(const MenuTextStyle* style, int row);

#endif // !__MODS_MENU_DRAW_H_
