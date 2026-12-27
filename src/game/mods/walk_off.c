#include "game/mods/walk_off.h"
#include "game/animation/scene_effects.h"
#include "game/baserunning/runner.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_loading.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "game/stats/at_bat_types.h"
#include "main/graphics/camera_projection.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_draw.h"
#include "main/sound/sound_ids.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "stl/stdlib.h"

#define TITLE_X 320.0f
#define TITLE_Y 72.0f
#define TITLE_WIDTH 470.0f
#define LETTER_FRAMES 8 // each letter lands in these
#define FRAMES_BETWEEN 4
#define LANDING_SIZE 1.6f // how much larger a letter is when it comes in
#define TEXT_Y 122.0f
#define TEXT_SIZE 17.0f
#define TEXT_FRAMES 12
#define TEXT_LENGTH 64

#define FIRST_FIREWORK 20
#define FIREWORK_DISTANCE 200.0f
#define FIREWORK_HEIGHT 55.0f // clears the stands
#define FIREWORK_SPREAD 40.0f // to either side of where the camera looks

typedef struct TitleLetter {
    s16 texture;
    E(u8, BOOL) isUpsideDown;
    s16 x; // its middle
    u8 height;
} TitleLetter;

// Letters of the game's own calls: SAFE, FOUL, STRIKE and the like have all but the W, which is the M of HOMER.
static const TitleLetter letters[] = {
    { 121, TRUE, 30, 66 },  { 313, FALSE, 86, 60 },  { 8, FALSE, 140, 60 },  { 22, FALSE, 194, 60 },
    { 58, FALSE, 241, 56 }, { 6, FALSE, 291, 60 },   { 5, FALSE, 346, 60 },  { 5, FALSE, 398, 60 },
    { 29, FALSE, 445, 66 },
};

static const MenuTextStyle howText = { 0xFFFFFFFF, 0xFFE27AFF, FALSE, TRUE };

static char how[TEXT_LENGTH];
static u8 shownStatus; // the GAME_STATUS that the title is in
static E(u8, BOOL) isCelebrated;
static int shownFrames;
static int framesToFirework;

// ---- Who did what ----

static char* writeText(char* out, const char* text) {
    while (*text != '\0') {
        *out++ = *text++;
    }
    *out = '\0';
    return out;
}

static const char* getName(int player) {
    int character = player >= 0 ? inMemRoster[g_GameLogic.teamBatting][player].stats.CharID : -1;

    return character >= 0 && character < NUM_CHOOSABLE_CHARACTERS ? characterNames[character] : NULL;
}

static const char* getHit(void) {
    switch (storedInningInfo.abResultTemporary) {
        case DETAILED_RESULT_GRAND_SLAM:
            return "Grand Slam";
        case DETAILED_RESULT_THREE_RUN_HOME_RUN:
        case DETAILED_RESULT_TWO_RUN_HOME_RUN:
        case DETAILED_RESULT_SOLO_HOME_RUN:
            return "Home Run";
        case DETAILED_RESULT_INSIDE_THE_PARK_HOME_RUN:
            return "Inside-the-Park Home Run";
        case DETAILED_RESULT_RBI_TRIPLE:
            return "Triple";
        case DETAILED_RESULT_RBI_DOUBLE:
            return "Double";
        case DETAILED_RESULT_RBI_SINGLE:
        case DETAILED_RESULT_RBI_INFIELD_SINGLE:
            return "Single";
        case DETAILED_RESULT_RBI_HIT_BASE_PENDING:
            return storedInningInfo.batterResultBase == 3   ? "Triple"
                   : storedInningInfo.batterResultBase == 2 ? "Double"
                                                            : "Single";
        case DETAILED_RESULT_SAC_FLY:
            return "Sacrifice Fly";
        case DETAILED_RESULT_SQUEEZE_BUNT_SCORED:
            return "Squeeze Bunt";
        case DETAILED_RESULT_WALK:
            return "Walk";
        default:
            return NULL;
    }
}

void walkOff_start(void) {
    const char* batter = getName(StatsScreenScores.walkOffBatter);
    const char* runner = getName(StatsScreenScores.walkOffRunner);
    const char* hit = getHit();

    isCelebrated = FALSE;
    shownStatus = GAME_STATUS_DEFAULT;
    how[0] = '\0';
    if (hit != NULL && batter != NULL) {
        writeText(writeText(writeText(how, batter), "'s "), hit);
    } else if (runner != NULL) {
        writeText(writeText(how, runner), " scores the winning run");
    }
}

// ---- Title ----

static void drawLetter(const TitleLetter* letter, int frame) {
    f32 landed = (f32)frame / LETTER_FRAMES;
    f32 size;
    f32 x = TITLE_X - 0.5f * TITLE_WIDTH + letter->x;

    if (landed <= 0.0f) {
        return;
    }
    if (landed > 1.0f) {
        landed = 1.0f;
    }
    size = letter->height * (LANDING_SIZE + (1.0f - LANDING_SIZE) * landed);
    screenDraw_setAlpha(255.0f * landed);
    if (letter->isUpsideDown) {
        screenDraw_flippedIcon(MATCH_UI_TAG_TEXT, letter->texture, x, TITLE_Y, size, COLOR_WHITE);
    } else {
        screenDraw_icon(MATCH_UI_TAG_TEXT, letter->texture, x, TITLE_Y, size, 0, COLOR_WHITE);
    }
}

static void drawTitle(void) {
    int frame = shownFrames;
    int i;

    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != shownStatus) {
        removeCurrentDrawingItem();
        return;
    }
    shownFrames++;
    screenDraw_begin(MENU_DRAW_LAYER);
    for (i = 0; i < ARRAY_COUNT(letters); i++, frame -= FRAMES_BETWEEN) {
        drawLetter(&letters[i], frame);
    }
    if (frame > 0 && how[0] != '\0') {
        screenDraw_setAlpha(frame < TEXT_FRAMES ? 255 * frame / TEXT_FRAMES : 255);
        menuDraw_text(how, TITLE_X, TEXT_Y, TEXT_SIZE, &howText, MENU_TEXT_CENTER, 560.0f);
    }
}

// ---- Fireworks ----

static f32 getRandom(f32 most) {
    return most * (f32)rand() / 32767.0f;
}

// Up is negative in the space that these are drawn in.
static void launch(void) {
    camera_803c639c_s* camera = getDrawCamera(0);
    Vec forward;
    Vec position;

    PSVECSubtract(&camera->target, &camera->eye, &forward);
    forward.y = 0.0f;
    if (PSVECMag(&forward) < 0.01f) {
        return; // straight down
    }
    PSVECNormalize(&forward, &forward);
    PSVECScale(&forward, FIREWORK_DISTANCE, &position);
    PSVECAdd(&camera->eye, &position, &position);
    {
        f32 side = getRandom(2.0f * FIREWORK_SPREAD) - FIREWORK_SPREAD;

        position.x -= side * forward.z;
        position.z += side * forward.x;
    }
    position.y = -FIREWORK_HEIGHT - getRandom(15.0f);
    launchMatchFirework(&position, &camera->eye, rand() % FIREWORK_MATCH_SHAPES);
}

void walkOff_update(void) {
    u8 status = g_GameLogic.gameStatus;

    if (storedInningInfo.walkOffInning == 0 || !mods_isMatch() || g_Stats.replayInd != 0 ||
        (status != GAME_STATUS_HOMERUN_END && status != GAME_STATUS_BATTER_CELEBRATION &&
         status != GAME_STATUS_END_OF_GAME)) {
        return;
    }
    if (status != shownStatus) {
        shownStatus = status;
        shownFrames = 0;
        framesToFirework = FIRST_FIREWORK;
        if (!isCelebrated) {
            isCelebrated = TRUE;
            playSoundEffect(SFX_CROWD_CHEER_EXTRA);
            menuDraw_init();
            insertSceneTask(drawTitle, SCREEN_DRAW_PRIORITY);
        }
    }
    if (--framesToFirework <= 0) {
        launch();
        framesToFirework = 25 + rand() % 30;
    }
}
