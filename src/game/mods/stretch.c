#include "game/mods/stretch.h"
#include "HugeAnimStruct.h"
#include "game/animation/anim_object.h"
#include "game/animation/character_anims.h"
#include "game/animation/scene_effects.h"
#include "game/camera/camera.h"
#include "game/camera/camera_script.h"
#include "game/match_setup/character_constants.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_flow.h"
#include "game/match_setup/match_main.h"
#include "game/match_setup/scene_skip.h"
#include "game/math/game_math.h"
#include "game/mods/match_mods.h"
#include "game/math/vec_math.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "main/mods/menu_draw.h"
#include "main/mods/mod_settings.h"
#include "main/mods/own_music.h"
#include "main/mods/practice_lab.h"
#include "main/model/model.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "string.h"

#define STRETCH_INNING 7
#define STRETCH_STEP 20 // of the inning transition; the game's own steps end at 9
#define SONG_VOLUME 127
#define SKIP_BUTTONS (INPUT_BUTTON_START | INPUT_BUTTON_B | INPUT_BUTTON_A)

// make_music.py plays the song at 180 beats a minute, so a beat is 20 frames and a bar of 3 is a second.
#define BEAT 20
#define BAR (3 * BEAT)
#define CHORUS_BEAT 12 // before it, the organ plays the last line once
#define CHORUS_FRAME (CHORUS_BEAT * BEAT)
#define CHORUS_BARS 32
#define LAST_CHORD (CHORUS_FRAME + CHORUS_BARS * BAR)
#define SCENE_FRAMES (LAST_CHORD + 130)
#define MOST_WAIT 180 // for the song to start

// In bars of the chorus
#define LINE_UP_BAR 8 // or later, if the players aren't loaded yet
#define ROOT_BAR 16   // root, root, root
#define STRIKES_BAR 24
#define STRIKES 3
#define OUT_BAR 27

typedef enum _STRETCH_STATE {
    STRETCH_STATE_OFF,
    STRETCH_STATE_ON,
    STRETCH_STATE_FADE_OUT,
    STRETCH_STATE_COVERED
} STRETCH_STATE;

typedef enum _SHOT {
    SHOT_FLIGHT, // over the park, before the players are there
    SHOT_PAN_RIGHT,
    SHOT_PAN_LEFT,
    SHOT_STRIKE_1,
    SHOT_STRIKE_2,
    SHOT_STRIKE_3,
    SHOT_WHOLE_TEAM
} SHOT;

static E(u8, STRETCH_STATE) state;
static E(u8, SHOT) shot;
static E(u8, BOOL) isLoaded;
static E(u8, BOOL) hasRequestedSong;
static E(u8, BOOL) isLinedUp;
static s16 songFrame;  // less than 0 before the song starts
static s16 waitFrames; // for it
static s16 coveredFrames;

BOOL stretch_isOn(void) {
    return state != STRETCH_STATE_OFF;
}

// ---- The words ----

#define MOST_SYLLABLES 9
#define LINES 8

typedef struct Syllable {
    u8 beat;  // of the chorus
    u8 start; // in the line's text
} Syllable;

typedef struct Line {
    const char* text;
    u8 firstBeat; // when it comes up
    u8 count;
    Syllable syllables[MOST_SYLLABLES];
} Line;

// Jack Norworth, 1908
static const Line lines[LINES] = {
    { "Take me out to the ball game,", 0, 7,
      { { 0, 0 }, { 2, 5 }, { 3, 8 }, { 4, 12 }, { 5, 15 }, { 6, 19 }, { 9, 24 } } },
    { "Take me out with the crowd.", 11, 6, { { 12, 0 }, { 14, 5 }, { 15, 8 }, { 16, 12 }, { 17, 17 }, { 18, 21 } } },
    { "Buy me some peanuts and Cracker Jack,", 22, 9,
      { { 24, 0 }, { 25, 4 }, { 26, 7 }, { 27, 12 }, { 28, 15 }, { 29, 20 }, { 30, 24 }, { 32, 28 }, { 33, 32 } } },
    { "I don't care if I never get back.", 35, 9,
      { { 36, 0 }, { 38, 2 }, { 39, 8 }, { 40, 13 }, { 41, 16 }, { 42, 18 }, { 43, 21 }, { 44, 24 }, { 45, 28 } } },
    { "Let me root, root, root for the home team,", 46, 9,
      { { 46, 0 }, { 47, 4 }, { 48, 7 }, { 50, 13 }, { 51, 19 }, { 52, 24 }, { 53, 28 }, { 54, 32 }, { 57, 37 } } },
    { "If they don't win, it's a shame.", 59, 7,
      { { 59, 0 }, { 60, 3 }, { 62, 8 }, { 63, 14 }, { 64, 19 }, { 65, 24 }, { 66, 26 } } },
    { "For it's one, two, three strikes, you're out,", 70, 8,
      { { 70, 0 }, { 71, 4 }, { 72, 9 }, { 75, 14 }, { 78, 19 }, { 79, 25 }, { 80, 34 }, { 81, 41 } } },
    { "At the old ball game", 82, 5, { { 82, 0 }, { 83, 3 }, { 84, 7 }, { 87, 11 }, { 90, 16 } } },
};

static const MenuTextStyle wordsText = { 0xFFFFFFFF, 0xDCE6F0FF, FALSE, TRUE };
static const MenuTextStyle sungText = { 0xFFF08CFF, 0xFFB932FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFF08CFF, 0xFF9628FF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };

#define SCREEN_MIDDLE 320.0f
#define WORDS_Y 392.0f
#define WORDS_SIZE 17.0f
#define TITLE_Y 110.0f
#define TITLE_SIZE 34.0f
#define SONG_NAME_Y 152.0f
#define SONG_NAME_SIZE 16.0f
#define SKIP_X 606.0f
#define SKIP_Y 424.0f
#define SKIP_SIZE 10.5f
#define BALL_REST_Y 368.0f // on a word
#define BALL_HOP 24.0f
#define BALL_LONG_HOP 36.0f // over a gap of more than a beat
#define BALL_RADIUS 8.0f
#define BALL_EDGE 0x5A3214FF
#define BALL_SEAM 0xE63C32FF
#define TEXT_LENGTH 48

static f32 getWidth(const char* text, int length) {
    char part[TEXT_LENGTH];

    memcpy(part, text, length);
    part[length] = '\0';
    return length > 0 ? menuDraw_textWidth(part, WORDS_SIZE, &wordsText) : 0.0f;
}

static int getSyllableEnd(const Line* line, int syllable) {
    return syllable + 1 < line->count ? line->syllables[syllable + 1].start : strlen(line->text);
}

// Where the ball lands on a syllable, from the start of the line.
static f32 getSyllableX(const Line* line, int syllable) {
    return 0.5f * (getWidth(line->text, line->syllables[syllable].start) + getWidth(line->text, getSyllableEnd(line, syllable)));
}

static void drawDisc(f32 x, f32 y, f32 radius, u32 rgba) {
    f32 row;

    for (row = 0.5f - radius; row < radius; row += 1.0f) {
        f32 half = dolsqrtf2(radius * radius - row * row);

        screenDraw_rect(x - half, y + row - 0.5f, 2.0f * half, 1.0f, rgba);
    }
}

static void drawBall(f32 x, f32 y) {
    int row;

    drawDisc(x, y, BALL_RADIUS + 1.5f, BALL_EDGE);
    drawDisc(x, y, BALL_RADIUS, COLOR_WHITE);
    // The two seams bend away from each other.
    for (row = -5; row < 5; row++) {
        f32 bend = 0.09f * (row + 0.5f) * (row + 0.5f);

        screenDraw_rect(x - 3.4f - bend, y + row, 1.4f, 1.0f, BALL_SEAM);
        screenDraw_rect(x + 2.0f + bend, y + row, 1.4f, 1.0f, BALL_SEAM);
    }
}

static void drawWords(int frame) {
    const Line* line = NULL;
    char sung[TEXT_LENGTH];
    int next = 0; // the first syllable that isn't sung yet
    int i;
    f32 x, ballX, share, hop;
    int from, to;

    for (i = 0; i < LINES && frame >= lines[i].firstBeat * BEAT; i++) {
        line = &lines[i];
    }
    if (line == NULL) {
        line = &lines[0]; // ready before the chorus starts
    }
    while (next < line->count && frame >= line->syllables[next].beat * BEAT) {
        next++;
    }
    x = SCREEN_MIDDLE - 0.5f * getWidth(line->text, strlen(line->text));
    menuDraw_text(line->text, x, WORDS_Y, WORDS_SIZE, &wordsText, MENU_TEXT_LEFT, 0.0f);
    if (next > 0) {
        int length = getSyllableEnd(line, next - 1);

        memcpy(sung, line->text, length);
        sung[length] = '\0';
        menuDraw_text(sung, x, WORDS_Y, WORDS_SIZE, &sungText, MENU_TEXT_LEFT, 0.0f);
    }

    // The ball hops from word to word, and up and down on the first and the last one.
    if (next == line->count) {
        ballX = getSyllableX(line, next - 1);
        from = line->syllables[next - 1].beat * BEAT;
        to = from + BAR;
        if (frame > to) {
            to = frame;
        }
    } else if (next == 0) {
        ballX = getSyllableX(line, 0);
        to = line->syllables[0].beat * BEAT;
        from = to - BEAT;
        if (frame < from) {
            to = from;
            from = frame;
        }
    } else {
        from = line->syllables[next - 1].beat * BEAT;
        to = line->syllables[next].beat * BEAT;
        ballX = getSyllableX(line, next - 1);
        ballX += (getSyllableX(line, next) - ballX) * (f32)(frame - from) / (f32)(to - from);
    }
    share = to > from ? (f32)(frame - from) / (f32)(to - from) : 0.0f;
    hop = to - from > BEAT ? BALL_LONG_HOP : BALL_HOP;
    drawBall(x + ballX, BALL_REST_Y - hop * 4.0f * share * (1.0f - share));
}

static void drawStretch(void) {
    int frame = songFrame - CHORUS_FRAME;

    if (state == STRETCH_STATE_OFF) {
        removeCurrentDrawingItem();
        return;
    }
    if (state == STRETCH_STATE_COVERED) {
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    if (frame < -2 * BEAT) {
        menuDraw_text("7th Inning Stretch", SCREEN_MIDDLE, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_CENTER, 0.0f);
        menuDraw_text("Take Me Out to the Ball Game", SCREEN_MIDDLE, SONG_NAME_Y, SONG_NAME_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    } else if (songFrame < LAST_CHORD + BAR) {
        drawWords(frame);
    }
    if (isLoaded) {
        menuDraw_text("Press A to skip", SKIP_X, SKIP_Y, SKIP_SIZE, &quietText, MENU_TEXT_RIGHT, 0.0f);
    }
}

// ---- The players ----

// In meters from home plate, between the mound and 2nd base, where the game lines teams up too
#define LINE_Z 30.0f
#define LINE_PITCH_X 3.0f
#define SWAY_ANGLE 0.13f
#define SWAY_X 0.45f
#define BOUNCE 0.12f
#define HOP_FRAMES 26
#define HOP_HEIGHT 0.9f
#define PI 3.1415927f

// By position. The pitcher and the catcher are in the middle.
static const s8 linePlaces[PLAYERS_PER_TEAM] = { 0, 1, -1, 2, -2, 3, -3, 4, -4 };

// The slots that name whose animations are loaded for the fielders (BANK_CHAR_ID in main/model/model.c)
static void forgetLoadedAnimations(void) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        hugeAnimStruct.slotOwner[HUGE_ANIM_BANK_CHAR_INDEX + i] = -1;
    }
}

// The players again, this time with their animations from the menus.
static void startLoading(void) {
    releaseFielderObjects();
    hugeAnimStruct.loadState = CHAR_LOAD_IDLE;
    hugeAnimStruct.lineupLoadStep = 0;
    hugeAnimStruct.endOfGameLineup = LINEUP_BANKS_EVENT;
}

static void sway(f32 beats, f32* side) {
    f32 cosine;

    getComponentsFromRad(PI / 3.0f * beats, &cosine, side); // one bar to each side
}

// How high everybody is in the air on "one", "two" and "three", and on the last chord.
static f32 getHop(int frame) {
    int bar = frame / BAR;
    int since = frame % BAR;

    if (frame < 0 || since >= HOP_FRAMES || !((bar >= STRIKES_BAR && bar < STRIKES_BAR + STRIKES) || bar == CHORUS_BARS)) {
        return 0.0f;
    }
    return HOP_HEIGHT * 4.0f * since * (HOP_FRAMES - since) / (HOP_FRAMES * HOP_FRAMES);
}

BOOL stretch_poseFielders(void) {
    int frame = songFrame - CHORUS_FRAME;
    f32 side, bounce, hop;
    int i;

    if (state == STRETCH_STATE_OFF) {
        return FALSE;
    }
    sway((f32)frame / BEAT, &side);
    bounce = frame >= 0 ? BOUNCE * (frame % BEAT) * (BEAT - frame % BEAT) * 4.0f / (BEAT * BEAT) : 0.0f;
    hop = getHop(frame);
    if (frame >= CHORUS_BARS * BAR || (frame >= STRIKES_BAR * BAR && frame < OUT_BAR * BAR)) {
        side = 0.0f;
        bounce = 0.0f;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        AnimObject* model = hugeAnimStruct.objects[i];

        if (model == NULL) {
            continue;
        }
        model->displayState = isLinedUp && state != STRETCH_STATE_COVERED ? 1 : 0;
        model->pos.x = linePlaces[i] * LINE_PITCH_X + SWAY_X * side;
        model->pos.y = -bounce - hop; // the models' y is down
        model->pos.z = LINE_Z;
        model->rotation.x = 0.0f;
        model->rotation.y = 0.0f;
        model->rotation.z = SWAY_ANGLE * side;
    }
    return TRUE;
}

BOOL stretch_animate(void) {
    int bar = (songFrame - CHORUS_FRAME) / BAR;
    int animation = CHARACTER_ANIM_MENU_IDLE;
    int i;

    if (state == STRETCH_STATE_OFF) {
        return FALSE;
    }
    if (!isLoaded) {
        return TRUE;
    }
    if (bar >= OUT_BAR) {
        animation = CHARACTER_ANIM_WIN;
    } else if (bar >= ROOT_BAR) {
        animation = CHARACTER_ANIM_MENU_HAPPY;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        AnimateCharacter(i, animation, TRUE, ANIM_START_NOW, TRUE, 0, FALSE, isLinedUp ? -1 : 0);
    }
    return TRUE;
}

// ---- The camera ----

#define SCRIPT (&g_pCamera->scripts[0])
#define DEGREES_TO_RADIANS (PI / 180.0f)

typedef struct ShotView {
    Vec eye;
    Vec eyeMove; // from the start of the shot to its end
    Vec aim;
    Vec aimMove;
    f32 width; // degrees from the left to the right edge of the picture
    s16 start; // in bars of the chorus
    s16 end;
} ShotView;

static const ShotView shotViews[] = {
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 50.0f, 0, 0 }, // SHOT_FLIGHT
    { { -11.0f, 1.9f, 20.0f }, { 14.0f, 0.0f, 0.0f }, { -8.5f, 1.3f, LINE_Z }, { 14.0f, 0.0f, 0.0f }, 50.0f, LINE_UP_BAR, ROOT_BAR },
    { { 11.0f, 1.4f, 20.5f }, { -14.0f, 1.2f, 0.0f }, { 8.5f, 1.4f, LINE_Z }, { -14.0f, 0.0f, 0.0f }, 50.0f, ROOT_BAR, STRIKES_BAR },
    { { -8.0f, 0.8f, 22.0f }, { 0.0f, 0.0f, 0.6f }, { -9.0f, 1.6f, LINE_Z }, { 0.0f, 0.0f, 0.0f }, 48.0f, STRIKES_BAR, STRIKES_BAR + 1 },
    { { 8.0f, 0.8f, 22.0f }, { 0.0f, 0.0f, 0.6f }, { 9.0f, 1.6f, LINE_Z }, { 0.0f, 0.0f, 0.0f }, 48.0f, STRIKES_BAR + 1, STRIKES_BAR + 2 },
    { { 0.0f, 0.8f, 22.0f }, { 0.0f, 0.0f, 0.6f }, { 0.0f, 1.6f, LINE_Z }, { 0.0f, 0.0f, 0.0f }, 48.0f, STRIKES_BAR + 2, OUT_BAR },
    { { 0.0f, 2.5f, 8.0f }, { 0.0f, 2.0f, -4.0f }, { 0.0f, 1.8f, LINE_Z }, { 0.0f, 1.0f, 0.0f }, 62.0f, OUT_BAR, CHORUS_BARS + 2 },
};

static int getShot(void) {
    int bar = (songFrame - CHORUS_FRAME) / BAR;
    int i;

    if (!isLinedUp) {
        return SHOT_FLIGHT;
    }
    for (i = SHOT_WHOLE_TEAM; i > SHOT_PAN_RIGHT && bar < shotViews[i].start; i--) {
    }
    return i;
}

void stretch_updateCamera(void) {
    const ShotView* view = &shotViews[shot];
    f32 share;

    if (state == STRETCH_STATE_OFF || shot == SHOT_FLIGHT) {
        return;
    }
    share = (f32)(songFrame - CHORUS_FRAME - view->start * BAR) / (f32)((view->end - view->start) * BAR);
    if (share > 1.0f) {
        share = 1.0f;
    }
    if (shot != SHOT_PAN_RIGHT && shot != SHOT_PAN_LEFT) {
        share = share * (2.0f - share); // slows down
    }
    g_pCamera->eye.x = view->eye.x + view->eyeMove.x * share;
    g_pCamera->eye.y = view->eye.y + view->eyeMove.y * share;
    g_pCamera->eye.z = view->eye.z + view->eyeMove.z * share;
    g_pCamera->target.x = view->aim.x + view->aimMove.x * share;
    g_pCamera->target.y = view->aim.y + view->aimMove.y * share;
    g_pCamera->target.z = view->aim.z + view->aimMove.z * share;
    SCRIPT->fov = DEGREES_TO_RADIANS * view->width;
}

// ---- The scene ----

void stretch_start(void) {
    if (!MOD_ON(MOD_STRETCH) || !mods_isMatch() || practiceLab_isOn() || g_d_GameSettings.GameModeSelected == GAME_TYPE_DEMO ||
        g_Scores.Inning != STRETCH_INNING || g_Scores.halfInning != 0) {
        return;
    }
    state = STRETCH_STATE_ON;
    shot = SHOT_FLIGHT;
    isLoaded = FALSE;
    isLinedUp = FALSE;
    hasRequestedSong = FALSE;
    songFrame = -1;
    waitFrames = 0;
    coveredFrames = 0;
    g_GameLogic.gameStatusStep = STRETCH_STEP;
    startLoading();
    menuDraw_init();
    insertSceneTask(drawStretch, SCREEN_DRAW_PRIORITY);
}

// Goes on with the song, which takes a moment to start. Without music, the scene goes on by itself.
static void updateSong(void) {
    if (songFrame >= 0) {
        songFrame++;
        return;
    }
    if (!hasRequestedSong && sound_crowd_EffectsStruct.currentTrack == MUSIC_TRACK_NONE &&
        sound_crowd_EffectsStruct.prevTrack == MUSIC_TRACK_NONE && ownMusic_isPacked() && audioFileDescriptors.enableMusic) {
        queueStreamCommand(STREAM_COMMAND_SET_VOLUME_AND_START, OWN_STREAM(OWN_TRACK_STRETCH), SONG_VOLUME);
        hasRequestedSong = TRUE;
    }
    waitFrames++;
    if ((hasRequestedSong && ownMusic_isPlaying()) || waitFrames >= MOST_WAIT) {
        songFrame = 0;
    }
}

static void updateShot(void) {
    int frame = songFrame - CHORUS_FRAME;
    int next;

    if (isLoaded && !isLinedUp && frame >= LINE_UP_BAR * BAR && frame % BAR == 0) {
        isLinedUp = TRUE;
        camera_switchScene(CAM_SCENE_REPLAY_DIRECTED); // a scene that only waits, for stretch_updateCamera
    }
    next = getShot();
    if (next == SHOT_FLIGHT && camScript_isFinished()) {
        camera_switchScene(CAM_SCENE_GAME_START_MARIO_STADIUM + g_d_GameSettings.StadiumID);
    }
    shot = next;
}

static void cheer(void) {
    int frame = songFrame - CHORUS_FRAME;

    if (frame == OUT_BAR * BAR || frame == CHORUS_BARS * BAR) {
        playSoundEffect(SFX_CROWD_CHEER);
    }
    if (frame == CHORUS_BARS * BAR) {
        playSoundEffect(SFX_CROWD_CHEER_EXTRA);
    }
}

void stretch_update(void) {
    if (!isLoaded && loadLineupCharacters(g_GameLogic.teamFielding)) {
        isLoaded = TRUE;
    }
    switch (state) {
    case STRETCH_STATE_ON:
        if (g_GameLogic.framesInGameStatus <= 1) {
            changeScene(SCENE_TRANSITION_FADE_IN, 6);
        }
        updateSong();
        updateShot();
        cheer();
        // Not before the players are loaded: they can't be let go halfway.
        if (isLoaded && (songFrame >= SCENE_FRAMES || checkForButtonPressToSkip(SKIP_INPUT_PRESSED, SKIP_BUTTONS))) {
            changeScene(SCENE_TRANSITION_FADE_OUT, 6);
            stopStreamedMusic();
            state = STRETCH_STATE_FADE_OUT;
        }
        break;
    case STRETCH_STATE_FADE_OUT:
        songFrame++;
        if (sceneTransition.covered != 0) {
            state = STRETCH_STATE_COVERED;
        }
        break;
    case STRETCH_STATE_COVERED:
        if (++coveredFrames >= 2) { // the players are off the screen now
            pauseAnimations();
            camScript_stop();
            camScript_releaseFov();
            forgetLoadedAnimations();
            hugeAnimStruct.endOfGameLineup = LINEUP_BANKS_FIELDING;
            state = STRETCH_STATE_OFF;
            SetGameStatus(GAME_STATUS_INNING_TRANSITION); // now the game's own change of sides
        }
        break;
    }
}
