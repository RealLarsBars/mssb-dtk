#include "game/mods/homer_distance.h"
#include "game/ball/ball_types.h"
#include "game/batting/batter_types.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_loading.h"
#include "game/math/vec_math.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/mod_settings.h"
#include "main/mods/screen_draw.h"
#include "main/system/scene_task_list.h"

#define FEET_PER_UNIT (90.0f / 26.9f) // the bases are 26.9 apart, and 90 feet on a real field
#define MOST_FLIGHT_FRAMES 1200

#define DIGITS 3
#define MOST_FEET 999

// The banner's own words are in by the first of these frames.
#define FRAME_START 60
#define FRAME_COUNTED 105 // the number counts up to here
#define FRAME_FADE 285
#define FRAME_END 300

#define PICTURE_DIGIT_0 94
#define PICTURE_F 216
#define PICTURE_T 218
#define CENTER_X 320.0f
#define CENTER_Y 376.0f
#define DIGIT_WIDTH 34.0f
#define DIGIT_HEIGHT 54.0f
#define DIGIT_PITCH 33.0f
#define LETTER_SIZE 42.0f
#define LETTER_PITCH 34.0f
#define LETTER_GAP 10.0f

static int hitFeet;
static int shownFrames;
static u16 longestHomers[TEAMS_PER_GAME][PLAYERS_PER_TEAM];

void mods_measureHit(void) {
    f32 kept = 1.0f - (f32)g_Ball.airResistance / 10000.0f;
    VecXYZ position = g_Ball.ballPosition;
    VecXYZ velocity = g_Ball.physicsSubstruct.velocity;
    VecXYZ* push = &g_Ball.physicsSubstruct.acceleration;
    int i;

    for (i = 0; i < MOST_FLIGHT_FRAMES && (position.y > 0.0f || velocity.y > 0.0f); i++) {
        velocity.x = velocity.x * kept + push->x;
        velocity.y = (velocity.y - g_Ball.physicsSubstruct.gravity) * kept + push->y;
        velocity.z = velocity.z * kept + push->z;
        position.x += velocity.x;
        position.y += velocity.y;
        position.z += velocity.z;
    }
    hitFeet = FEET_PER_UNIT * VEC_LENGTH_XZ(&position);
    if (hitFeet > MOST_FEET) {
        hitFeet = MOST_FEET;
    }
}

static BOOL isHomerOnScreen(void) {
    return g_MatchHudState[MATCH_HUD_REMOVE_ALL] == 0 && g_Stats.replayInd == 0 &&
           (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL || g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP);
}

static void drawDistance(void) {
    int feet = hitFeet;
    f32 x = CENTER_X - 0.5f * (DIGITS * DIGIT_PITCH + LETTER_GAP + 2.0f * LETTER_PITCH);
    int divisor;

    if (!isHomerOnScreen() || shownFrames >= FRAME_END) {
        removeCurrentDrawingItem();
        return;
    }
    shownFrames++;
    if (shownFrames < FRAME_START) {
        return;
    }
    if (shownFrames < FRAME_COUNTED) {
        feet = hitFeet * (shownFrames - FRAME_START) / (FRAME_COUNTED - FRAME_START);
    }
    screenDraw_begin(4);
    if (shownFrames > FRAME_FADE) {
        screenDraw_setAlpha((FRAME_END - shownFrames) * 255 / (FRAME_END - FRAME_FADE));
    }
    for (divisor = 100; divisor > 0; divisor /= 10, x += DIGIT_PITCH) {
        if (feet >= divisor || divisor == 1) {
            screenDraw_picture(MATCH_UI_TAG_TEXT, PICTURE_DIGIT_0 + feet / divisor % 10, x,
                               CENTER_Y - 0.5f * DIGIT_HEIGHT, DIGIT_WIDTH, DIGIT_HEIGHT, COLOR_WHITE);
        }
    }
    x += LETTER_GAP;
    screenDraw_picture(MATCH_UI_TAG_TEXT, PICTURE_F, x, CENTER_Y - 0.5f * LETTER_SIZE, LETTER_SIZE, LETTER_SIZE,
                       COLOR_WHITE);
    screenDraw_picture(MATCH_UI_TAG_TEXT, PICTURE_T, x + LETTER_PITCH, CENTER_Y - 0.5f * LETTER_SIZE, LETTER_SIZE,
                       LETTER_SIZE, COLOR_WHITE);
}

int mods_takeLongestHomer(int team, int player) {
    int feet = longestHomers[team][player];

    longestHomers[team][player] = 0;
    return feet;
}

void mods_showHomerDistance(void) {
    u16* longest = &longestHomers[g_GameLogic.teamBatting][g_Batter.rosterID];

    if (!mods_isMatch() || g_Stats.replayInd != 0) {
        return;
    }
    if (hitFeet > *longest) {
        *longest = hitFeet;
    }
    if (MOD_ON(MOD_HOMER_DISTANCE)) {
        shownFrames = 0;
        insertSceneTask(drawDistance, SCREEN_DRAW_PRIORITY);
    }
}
