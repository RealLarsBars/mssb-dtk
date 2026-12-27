#include "game/mods/mod_hud.h"
#include "game/batting/batter_types.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/match_loading.h"
#include "game/mods/hot_streaks.h"
#include "game/mods/live_stats.h"
#include "game/mods/wind.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/screen_draw.h"
#include "main/system/scene_task_list.h"

#define TEXT_PICTURES MATCH_UI_TAG_TEXT

#define FRONT_LAYER 7 // the at bat display
#define BACK_LAYER 8  // behind it

// Flames of the game's own Star Chance animation, which burns out. Two that take turns burn on.
#define ELEMENT_FLAMES 0x52
#define FLAME_FRAMES 36
#define FLAMES 2
#define HEAD_BOTTOM 404.0f
#define HEAD_RIGHTY_X 547.0f // the batter's picture is on the side they don't stand on
#define HEAD_LEFTY_X 91.0f

#define PICTURE_OVAL 92 // behind the numbers of the at bat display
#define PICTURE_DIGIT_0 80
#define DIGIT_WIDTH 18.0f
#define DIGIT_HEIGHT 25.0f
#define DIGIT_PITCH 17.0f
#define OVAL_COLOR 0xFFFFFF80
#define WIND_X 572.0f
#define WIND_Y 28.0f
#define ARROW_X 551.0f
#define ARROW_COLOR 0xFFC814FF
#define ARROW_EDGE_COLOR 0x14100AFF

static int hudFrame;
static BOOL hasLiveStats;

static void drawFlames(void) {
    f32 x = g_Batter.batterHand == BATTING_HAND_RIGHT ? HEAD_RIGHTY_X : HEAD_LEFTY_X;
    f32 scale = g_Batter.hotLevel == HOT_LEVEL_ON_FIRE ? 0.6f : 0.42f;
    u32 color = g_Batter.hotLevel == HOT_LEVEL_ON_FIRE ? 0xFFFFFFFF : 0xFFB08CFF;
    int i;

    for (i = 0; i < FLAMES; i++) {
        int frame = (hudFrame + i * (FLAME_FRAMES / FLAMES)) % FLAME_FRAMES;

        screenDraw_element(TEXT_PICTURES, ELEMENT_FLAMES, frame, x, HEAD_BOTTOM, scale, scale, color);
    }
}

// An arrow around a point, `grow` pixels larger on every side. (rightX, upY) is where it points, with a length of 1.
static void drawArrow(f32 x, f32 y, f32 rightX, f32 upY, f32 grow, u32 color) {
    static const Vec2f shaft[4] = { { -12.0f, -3.0f }, { -12.0f, 3.0f }, { 2.0f, 3.0f }, { 2.0f, -3.0f } };
    static const Vec2f head[4] = { { 0.0f, -9.0f }, { 0.0f, 9.0f }, { 13.0f, 0.0f }, { 13.0f, 0.0f } };
    Vec2f points[4];
    int part;
    int i;

    for (part = 0; part < 2; part++) {
        const Vec2f* shape = part == 0 ? shaft : head;

        for (i = 0; i < 4; i++) {
            f32 along = shape[i].x;
            f32 across = shape[i].y;

            if (part == 1) {
                along += along > 0.0f ? 1.8f * grow : -grow;
                across += across > 0.0f ? 1.9f * grow : across < 0.0f ? -1.9f * grow : 0.0f;
            } else {
                along += along > 0.0f ? grow : -grow;
                across += across > 0.0f ? grow : -grow;
            }
            points[i].x = x + along * rightX + across * upY;
            points[i].y = y - along * upY + across * rightX;
        }
        screenDraw_quad(points, color);
    }
}

static void drawWind(const Wind* wind) {
    int digits = wind->mph < 10 ? 1 : 2;
    f32 x = WIND_X + (digits == 1 ? 0.5f * DIGIT_PITCH : 0.0f);
    int divisor = digits == 1 ? 1 : 10;

    for (; divisor > 0; divisor /= 10, x += DIGIT_PITCH) {
        screenDraw_picture(TEXT_PICTURES, PICTURE_DIGIT_0 + wind->mph / divisor % 10, x, WIND_Y - 0.5f * DIGIT_HEIGHT,
                           DIGIT_WIDTH, DIGIT_HEIGHT, COLOR_WHITE);
    }
    // The camera looks from home plate to center field.
    drawArrow(ARROW_X, WIND_Y, wind->towardsX, wind->towardsZ, 2.0f, ARROW_EDGE_COLOR);
    drawArrow(ARROW_X, WIND_Y, wind->towardsX, wind->towardsZ, 0.0f, ARROW_COLOR);
}

static u8 getHudAlpha(void) {
    u8 fadeIn = g_MatchHudState[MATCH_HUD_AT_BAT_FADE_IN];
    u8 fadeOut = g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT];

    return fadeIn < fadeOut ? fadeIn : fadeOut;
}

static void drawHud(void) {
    Wind wind;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_MatchHudState[MATCH_HUD_AT_BAT_FADE_OUT] == 0) {
        removeCurrentDrawingItem();
        return;
    }
    hudFrame++;
    if (g_Batter.hotLevel != 0) {
        screenDraw_begin(BACK_LAYER);
        screenDraw_setAlpha(getHudAlpha());
        drawFlames();
    }
    mods_getWind(&wind);
    if (wind.mph != 0) {
        screenDraw_begin(BACK_LAYER);
        screenDraw_setAlpha(getHudAlpha());
        screenDraw_picture(TEXT_PICTURES, PICTURE_OVAL, 526.0f, 5.0f, 92.0f, 46.0f, OVAL_COLOR);
        screenDraw_begin(FRONT_LAYER);
        screenDraw_setAlpha(getHudAlpha());
        drawWind(&wind);
    }
    if (hasLiveStats) {
        liveStats_draw(getHudAlpha());
    }
}

void mods_showHud(void) {
    Wind wind;

    mods_getWind(&wind);
    hasLiveStats = liveStats_open();
    if (g_Batter.hotLevel != 0 || wind.mph != 0 || hasLiveStats) {
        hudFrame = 0;
        insertSceneTask(drawHud, SCREEN_DRAW_PRIORITY);
    }
}
