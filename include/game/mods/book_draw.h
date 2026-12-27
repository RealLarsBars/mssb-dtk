#ifndef __GAME_MODS_BOOK_DRAW_H_
#define __GAME_MODS_BOOK_DRAW_H_

#include "main/mods/screen_draw.h"

// The look of the game's stat book for other screens. Its pictures (MATCH_UI_TAG_STAT_BOOK) are loaded after a game.

#define BOOK_PAPER 0xB4B9B4FF
#define BOOK_INK 0x1E2828FF

#define BOOK_PICTURE_R 100
#define BOOK_PICTURE_L 101

// A black panel with a light edge and round corners.
void bookDraw_frame(f32 x, f32 y, f32 width, f32 height);

void bookDraw_face(int character, f32 centerX, f32 centerY, f32 height);

// The colored P1 or CPU tag of who plays the team.
void bookDraw_port(int team, f32 centerX, f32 centerY, f32 height);

#endif // !__GAME_MODS_BOOK_DRAW_H_
