#ifndef __MENUS_MODS_MENU_MENU_DRAW_H_
#define __MENUS_MODS_MENU_MENU_DRAW_H_

#include "mssbTypes.h"

// Draws the Mods menu with the game's own menu pictures, a frame at a time. Every position is a point on the 640x448
// screen. Call these from a scene task with MENU_DRAW_PRIORITY; what is drawn later covers what was drawn before.

#define MENU_DRAW_PRIORITY 0x7100 // just after the game's own menu pictures (uiDrawTask)

#define COLOR_WHITE 0xFFFFFFFF
#define COLOR_ALPHA(rgba, alpha) (((rgba) & 0xFFFFFF00) | (alpha))

typedef enum _MENU_TEXT_ALIGN { MENU_TEXT_LEFT, MENU_TEXT_CENTER, MENU_TEXT_RIGHT } MENU_TEXT_ALIGN;

// The colors of a text fade from top to bottom.
typedef struct MenuTextStyle {
    u32 top;
    u32 bottom;
    u8 isSlanted;
    u8 hasOutline;
} MenuTextStyle;

// A filled part of a picture, in its pixels.
typedef struct MenuPicturePart {
    u16 left;
    u16 top;
    u16 right;
    u16 bottom;
} MenuPicturePart;

void menuDraw_init(void);

// Call it before the first picture of a frame.
void menuDraw_begin(void);

// How much of everything after it shows, 0 to 255. menuDraw_begin sets it to 255.
void menuDraw_setAlpha(u8 alpha);

void menuDraw_rect(f32 x, f32 y, f32 width, f32 height, u32 rgba);

// A picture of a loaded UI container. `tag` is its UI_TAG_* or MENU_UI_TAG_*.
void menuDraw_picture(int tag, int texture, f32 x, f32 y, f32 width, f32 height, u32 rgba);
void menuDraw_picturePart(int tag, int texture, const MenuPicturePart* part, f32 x, f32 y, f32 width, f32 height,
                          u32 rgba);

// A picture around a point, with its own proportions, and turned by quarters.
void menuDraw_icon(int tag, int texture, f32 centerX, f32 centerY, f32 height, int quarterTurns, u32 rgba);

// A picture or animation from the container's layout. `frame` past the end shows the last one.
void menuDraw_element(int tag, int element, int frame, f32 x, f32 y, f32 scaleY, u32 rgba);

// A bar with round ends around centerY: orange like the chosen option of the game's Rules panel, or in one color.
void menuDraw_orangePill(f32 x, f32 centerY, f32 width, f32 height);
void menuDraw_pill(f32 x, f32 centerY, f32 width, f32 height, u32 rgba);

// Text around the line centerY. `size` is the height of its capitals. Text wider than maxWidth is squeezed; 0 is no
// limit. Returns the width.
f32 menuDraw_text(const char* text, f32 x, f32 centerY, f32 size, const MenuTextStyle* style, MENU_TEXT_ALIGN align,
                  f32 maxWidth);
f32 menuDraw_textWidth(const char* text, f32 size, const MenuTextStyle* style);

#endif // !__MENUS_MODS_MENU_MENU_DRAW_H_
