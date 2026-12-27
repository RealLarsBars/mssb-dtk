#include "game/mods/replay_show.h"
#include "game/baserunning/runner.h"
#include "game/camera/camera.h"
#include "game/camera/camera_script.h"
#include "game/hud/hud_scoreboard.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_loading.h"
#include "game/mods/hit_log.h"
#include "game/mods/homer_distance.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/menu_draw.h"
#include "main/mods/screen_draw.h"
#include "main/system/controller.h"
#include "main/system/scene_task_list.h"
#include "string.h"

#define FRONT_LAYER 4 // the replay banner is on 5

// The banner's stars and stripes cover the screen around its 30th frame, which is when the replay starts.
#define WIPE_FRAMES 30
#define LOGO_IN 20
#define LOGO_LANDED 28
#define LOGO_OUT 44
#define LOGO_GONE 54
#define LOGO_SIZE 1.25f
#define LOGO_EXTRA_SIZE 1.5f // how much larger it is when it comes in
#define LOGO_X 320.0f
#define LOGO_Y 224.0f

// The black bar under the picture, to the left of the word REPLAY
#define NUMBERS_X 28.0f
#define NUMBERS_Y 427.0f
#define NUMBERS_GAP 12.0f
#define LABEL_GAP 5.0f
#define TEXT_SIZE 10.5f
#define NUMBERS_AFTER_CONTACT 15
#define NUMBERS_FADE_FRAMES 15
#define FLATTEST_WITH_DISTANCE 10 // degrees; a ball on the ground doesn't come down anywhere
#define TEXT_LENGTH 16

static const MenuTextStyle labelText = { 0xC8CED6FF, 0xB4BAC4FF, FALSE, FALSE };
static const MenuTextStyle numberText = { 0xFFDC3CFF, 0xFFB414FF, FALSE, FALSE };

static int shownFrames; // since the wipe began
static int numbersFrames;
static u8 shownTeam;
static E(u8, BOOL) isSecondAngle;
static E(u8, BOOL) isBannerRestarted;
static E(u8, BOOL) isFrameHeld;

// ---- Slow motion ----

// The play frames around `frame` that are slow. A frame of 0 didn't happen.
static BOOL isAround(int frame, int before, int after) {
    int now = g_Stats.playFrameCounter;

    return frame != 0 && now >= frame - before && now < frame + after;
}

static BOOL isBigMoment(void) {
    const CamScript* marks = &g_pCamera->scripts[0];

    switch (g_Stats.replayReason) {
        case REPLAY_REASON_HOME_RUN:
        case REPLAY_REASON_LONG_HOME_RUN:
            return isAround(marks->contactFrame, 10, 18);
        case REPLAY_REASON_RBI_HIT:
        case REPLAY_REASON_RBI_HIT_BATTER_SAFE:
            return isAround(marks->contactFrame, 6, 10) || isAround(marks->runnerScoredFrame, 24, 6);
        case REPLAY_REASON_SAC_FLY:
        case REPLAY_REASON_WALK_OFF_SAC_FLY:
            return isAround(marks->ballHeldFrame, 14, 6) || isAround(marks->runnerScoredFrame, 24, 6);
        case REPLAY_REASON_STRIKEOUT:
            return isAround(marks->strikeoutFrame, 14, 8);
        case REPLAY_REASON_BIG_CATCH:
            return isAround(marks->ballHeldFrame, 24, 10);
        default:
            return FALSE;
    }
}

BOOL replayShow_holdsFrame(void) {
    int pad;

    if (g_Stats.replayInd == 0 || !mods_isMatch() || !isBigMoment()) {
        isFrameHeld = FALSE;
        return FALSE;
    }
    // Half speed. A press that skips the replay is only noticed in a frame that isn't held.
    isFrameHeld = !isFrameHeld;
    for (pad = 0; pad < PAD_MAX_CONTROLLERS; pad++) {
        if (g_PadInput[pad].trg & (PAD_BUTTON_A | PAD_BUTTON_START)) {
            isFrameHeld = FALSE;
        }
    }
    return isFrameHeld;
}

// ---- Second angle ----

static BOOL hasSecondAngle(void) {
    return !isSecondAngle && mods_isMatch() && g_Stats.replayPending == REPLAY_PENDING_PLAYING &&
           (g_Stats.replayReason == REPLAY_REASON_LONG_HOME_RUN ||
            (g_Stats.replayReason == REPLAY_REASON_HOME_RUN && storedInningInfo.walkOffInning != 0));
}

BOOL replayShow_takesBannerRestart(void) {
    BOOL isRestarted = isBannerRestarted;

    isBannerRestarted = FALSE;
    return isRestarted;
}

BOOL replayShow_startsSecondAngle(void) {
    if (!hasSecondAngle()) {
        return FALSE;
    }
    if (g_Stats.playFrameCounter + WIPE_FRAMES == g_Stats.recordedFrames) {
        isBannerRestarted = TRUE;
        shownFrames = 0;
    }
    if (g_Stats.playFrameCounter + 1 < g_Stats.recordedFrames) {
        return FALSE;
    }
    isSecondAngle = TRUE;
    replay_start(TRUE);
    camera_switchScene(CAM_SCENE_REPLAY_SECOND_ANGLE);
    return TRUE;
}

// ---- Logo and numbers ----

static void drawLogo(void) {
    const LogoInfoStruct* logo = &g_GameLogic.logo[shownTeam];
    f32 size = LOGO_SIZE;
    int alpha = 255;

    if (shownFrames < LOGO_IN || shownFrames >= LOGO_GONE) {
        return;
    }
    if (shownFrames < LOGO_LANDED) {
        alpha = 255 * (shownFrames - LOGO_IN) / (LOGO_LANDED - LOGO_IN);
        size += LOGO_EXTRA_SIZE * (LOGO_LANDED - shownFrames) / (LOGO_LANDED - LOGO_IN);
    } else if (shownFrames >= LOGO_OUT) {
        alpha = 255 * (LOGO_GONE - shownFrames) / (LOGO_GONE - LOGO_OUT);
    }
    screenDraw_setAlpha(alpha);
    screenDraw_element(shownTeam == 0 ? MATCH_UI_TAG_LOGO_TEAM_0 : MATCH_UI_TAG_LOGO_TEAM_1,
                       teamLogoElements[logo->captain][0], logo->variationID, LOGO_X, LOGO_Y, size, size, COLOR_WHITE);
}

static char* appendNumber(char* end, int number) {
    if (number < 0) {
        *end++ = '-';
        number = -number;
    }
    if (number >= 10) {
        end = appendNumber(end, number / 10);
    }
    *end++ = '0' + number % 10;
    *end = '\0';
    return end;
}

// Returns where the next one starts.
static f32 drawNumber(f32 x, const char* label, const char* number) {
    x += menuDraw_text(label, x, NUMBERS_Y, TEXT_SIZE, &labelText, MENU_TEXT_LEFT, 0.0f) + LABEL_GAP;
    return x + menuDraw_text(number, x, NUMBERS_Y, TEXT_SIZE, &numberText, MENU_TEXT_LEFT, 0.0f) + NUMBERS_GAP;
}

static BOOL hasNumbers(void) {
    int contactFrame = g_pCamera->scripts[0].contactFrame;

    return g_Stats.replayInd != 0 && g_Stats.replayReason != REPLAY_REASON_STRIKEOUT && contactFrame != 0 &&
           g_Stats.playFrameCounter >= contactFrame + NUMBERS_AFTER_CONTACT;
}

static void drawNumbers(void) {
    char number[TEXT_LENGTH];
    int speed = hitLog_getSpeed();
    int angle = hitLog_getAngle();
    f32 x = NUMBERS_X;
    char* end;

    if (!hasNumbers()) {
        numbersFrames = 0;
        return;
    }
    if (numbersFrames < NUMBERS_FADE_FRAMES) {
        numbersFrames++;
    }
    screenDraw_setAlpha(255 * numbersFrames / NUMBERS_FADE_FRAMES);
    end = appendNumber(number, speed / 10);
    *end++ = '.';
    strcpy(appendNumber(end, speed % 10), " mph");
    x = drawNumber(x, "Exit speed", number);
    appendNumber(number, angle);
    x = drawNumber(x, "Launch angle", number);
    if (angle >= FLATTEST_WITH_DISTANCE) {
        strcpy(appendNumber(number, mods_getHitFeet()), " ft");
        drawNumber(x, "Distance", number);
    }
}

static void drawShow(void) {
    // The banner marks itself as shown until it closes.
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_MatchHudState[MATCH_HUD_REPLAY_SHOWN] == 0) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(FRONT_LAYER);
    drawNumbers();
    drawLogo();
    shownFrames++;
}

void replayShow_open(void) {
    if (!mods_isMatch()) {
        return;
    }
    // The team that made the play
    shownTeam = g_GameLogic.battingTeamIsHome;
    if (g_Stats.replayReason == REPLAY_REASON_STRIKEOUT || g_Stats.replayReason == REPLAY_REASON_BIG_CATCH ||
        (g_Stats.replayReason == REPLAY_REASON_OTHER && g_Stats.replayArg == REPLAY_REASON_NONE)) {
        shownTeam ^= 1;
    }
    shownFrames = 0;
    numbersFrames = 0;
    isSecondAngle = FALSE;
    isBannerRestarted = FALSE;
    menuDraw_init();
    insertSceneTask(drawShow, SCREEN_DRAW_PRIORITY);
}
