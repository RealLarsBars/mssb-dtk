#include "game/mods/book_draw.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_loading.h"
#include "game/replay/replay_inputs.h"

#define PICTURE_BAR 28
#define PICTURE_FACES 30
#define PICTURE_CPU 91 // one per port, then one per player
#define PICTURE_PLAYER 95
#define BAR_WIDTH 145
#define BAR_HEIGHT 23
#define BAR_CORNER 8

// The bar for a player of the stat book, stretched without its corners.
void bookDraw_frame(f32 x, f32 y, f32 width, f32 height) {
    static const u16 columns[4] = { 0, BAR_CORNER, BAR_WIDTH - BAR_CORNER, BAR_WIDTH };
    static const u16 rows[4] = { 0, BAR_CORNER, BAR_HEIGHT - BAR_CORNER, BAR_HEIGHT };
    f32 xs[4];
    f32 ys[4];
    int i;
    int j;

    xs[0] = x;
    xs[1] = x + BAR_CORNER;
    xs[2] = x + width - BAR_CORNER;
    xs[3] = x + width;
    ys[0] = y;
    ys[1] = y + BAR_CORNER;
    ys[2] = y + height - BAR_CORNER;
    ys[3] = y + height;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            PicturePart part;

            part.left = columns[j];
            part.top = rows[i];
            part.right = columns[j + 1];
            part.bottom = rows[i + 1];
            screenDraw_picturePart(MATCH_UI_TAG_STAT_BOOK, PICTURE_BAR, &part, xs[j], ys[i], xs[j + 1] - xs[j],
                                   ys[i + 1] - ys[i], COLOR_WHITE);
        }
    }
}

void bookDraw_face(int character, f32 centerX, f32 centerY, f32 height) {
    screenDraw_icon(MATCH_UI_TAG_STAT_BOOK, PICTURE_FACES + character, centerX, centerY, height, 0, COLOR_WHITE);
}

void bookDraw_port(int team, f32 centerX, f32 centerY, f32 height) {
    int first = g_GameLogic.teamIsCPU[team] ? PICTURE_CPU : PICTURE_PLAYER;

    screenDraw_icon(MATCH_UI_TAG_STAT_BOOK, first + g_GameLogic.teamPort[team], centerX, centerY, height, 0, COLOR_WHITE);
}
