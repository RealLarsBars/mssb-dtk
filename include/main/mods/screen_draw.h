#ifndef __MODS_SCREEN_DRAW_H_
#define __MODS_SCREEN_DRAW_H_

#include "main/graphics/sprt.h"
#include "main/ui/bezier.h"
#include "mssbTypes.h"

// Draws the game's own menu and match pictures at any place, a frame at a time. Every position is a point on the 640x448
// screen. Call these from a scene task with SCREEN_DRAW_PRIORITY; what is drawn later covers what was drawn before.

#define SCREEN_DRAW_PRIORITY 0x7100 // just after the game's own menu pictures (uiDrawTask)

#define COLOR_WHITE 0xFFFFFFFF
#define COLOR_ALPHA(rgba, alpha) (((rgba) & 0xFFFFFF00) | (alpha))
#define PICTURE_PIXELS 0x400 // makes the texture coordinates of renderSprite count pixels

// A part of a picture, in its pixels.
typedef struct PicturePart {
    u16 left;
    u16 top;
    u16 right;
    u16 bottom;
} PicturePart;

// Call it before the first picture of a frame. A higher layer is further back, in front of or behind the game's own.
void screenDraw_begin(int layer);

// How much of everything after it shows, 0 to 255. screenDraw_begin sets it to 255.
void screenDraw_setAlpha(u8 alpha);

// Whether everything after it is light, which makes what is behind it brighter instead of covering it. screenDraw_begin turns
// it off.
void screenDraw_setLight(BOOL isLight);

void screenDraw_rect(f32 x, f32 y, f32 width, f32 height, u32 rgba);

// Any shape with four corners, in order around it. Two equal corners make a triangle.
void screenDraw_quad(const Vec2f* points, u32 rgba);

// The same with depth, for something that turns: z is how far each corner is in front of the screen, in its pixels. Every
// corner has its own color. `texture` is a SpriteTexObj that shows whole, or NULL.
void screenDraw_shape(const Vec* points, const u32* colors, const SpriteTexObj* texture);

// The same with a part of the texture. The points go down the left side and up the right side.
void screenDraw_shapePart(const Vec* points, const u32* colors, const SpriteTexObj* texture, const PicturePart* part);

// A picture of a loaded UI container. `tag` is its UI_TAG_*, MENU_UI_TAG_* or MATCH_UI_TAG_*.
void screenDraw_picture(int tag, int texture, f32 x, f32 y, f32 width, f32 height, u32 rgba);
void screenDraw_picturePart(int tag, int texture, const PicturePart* part, f32 x, f32 y, f32 width, f32 height,
                            u32 rgba);

// A picture around a point, with its own proportions, and turned by quarters.
void screenDraw_icon(int tag, int texture, f32 centerX, f32 centerY, f32 height, int quarterTurns, u32 rgba);

// The same upside down.
void screenDraw_flippedIcon(int tag, int texture, f32 centerX, f32 centerY, f32 height, u32 rgba);

// A picture or animation from the container's layout. `frame` past the end shows the last one.
void screenDraw_element(int tag, int element, int frame, f32 x, f32 y, f32 scaleX, f32 scaleY, u32 rgba);

// The corners of a rectangle for renderSprite, and the part of the texture that they show.
void screenDraw_setCorners(SpriteVertex* corners, f32 x, f32 y, f32 width, f32 height, u32 top, u32 bottom);
void screenDraw_setPart(SpriteVertex* corners, int left, int top, int right, int bottom);

#endif // !__MODS_SCREEN_DRAW_H_
