#include "menus/mods_menu/career_card.h"
#include "main/frontend/process_code.h"
#include "main/mods/profiles.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "menus/character_select/scene_anim.h"
#include "main/mods/menu_draw.h"

// The records of the team panels, one for each team
#define REC_PANEL 0
#define REC_STAT_CARD 0x97
#define REC_NAME_STRIP 0xAE

// The stat card of character select. The one of captain select has the captain's name right under it, and no room for
// more.
#define ELEMENT_STAT_CARD 119
#define ELEMENT_NAME_STRIP 123        // its frame is the color of the variant
#define NAME_STRIP_Y -47.0f           // its middle, from its own origin

#define PANEL_SHOWN_FRAME 20 // the panels move in before this frame, and out after it
#define FADE_FRAMES 10

#define TEAM_PITCH 315.0f
#define STRIP_X 72.0f
#define STRIP_Y 273.0f
#define STRIP_SCALE_Y 0.8f
#define LABEL_X -45.0f
#define VALUE_X 45.0f
#define TEXT_SIZE 9.0f
#define FRAMES_EACH 120 // of the average and the ERA, for a character who has pitched: there is only room for one

static const MenuTextStyle cardText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };

static MenuScene* panels; // NULL: closed
static BOOL isDrawing;    // drawTask is running
static s8 characters[TEAMS_PER_GAME];
static int shownFrames;

static int getShownAmount(int frames) {
    return frames <= 0 ? 0 : frames >= FADE_FRAMES ? 255 : 255 * frames / FADE_FRAMES;
}

// The strip fades with the stat card, and with the panel around it.
static int getAlpha(int team) {
    const UIRecord* card = CHANNEL_RECORD(panels, team, REC_STAT_CARD);
    int offset = UI_FRAME_NUMBER(CHANNEL_RECORD(panels, team, REC_PANEL)->frame) - PANEL_SHOWN_FRAME;

    if (!(card->flags & UI_FLAG_VISIBLE) || card->elementIndex != ELEMENT_STAT_CARD) {
        return 0;
    }
    return getShownAmount(UI_FRAME_NUMBER(card->frame)) * getShownAmount(FADE_FRAMES - (offset < 0 ? -offset : offset)) / 255;
}

// The computer has none.
static int getProfile(int team) {
    if (team != 0 && g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME) {
        return PROFILE_NONE;
    }
    return profiles_getShownForTeam(g_d_GameSettings.PlayerPorts[team] % PAD_MAX_CONTROLLERS);
}

static const CareerStats* getCareer(int team) {
    int profile = getProfile(team);

    if (profile == PROFILE_NONE || characters[team] < 0 || characters[team] >= NUM_CHOOSABLE_CHARACTERS) {
        return NULL;
    }
    return &profiles[profile].stats[characters[team]];
}

static void drawStrip(int team, const CareerStats* career) {
    const UIRecord* nameStrip = CHANNEL_RECORD(panels, team, REC_NAME_STRIP);
    f32 x = STRIP_X + TEAM_PITCH * team;
    int color = nameStrip->flags & UI_FLAG_VISIBLE ? UI_FRAME_NUMBER(nameStrip->frame) : 0;
    int earnedRunAverage = careerStats_getEarnedRunAverage(career);
    BOOL isPitching = earnedRunAverage >= 0 && shownFrames >= FRAMES_EACH;
    char value[16];

    if (isPitching) {
        careerStats_writeHundredths(earnedRunAverage, value);
    } else {
        careerStats_writeAverage(careerStats_getAverage(career), value);
    }
    screenDraw_element(UI_TAG_GLYPH_SHEETS, ELEMENT_NAME_STRIP, color, x, STRIP_Y - NAME_STRIP_Y * STRIP_SCALE_Y, 1.0f,
                       STRIP_SCALE_Y, COLOR_WHITE);
    menuDraw_text(isPitching ? "ERA" : "AVG", x + LABEL_X, STRIP_Y, TEXT_SIZE, &cardText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(value, x + VALUE_X, STRIP_Y, TEXT_SIZE, &cardText, MENU_TEXT_RIGHT, 0.0f);
}

static void drawTask(void) {
    int team;

    if (panels == NULL) {
        isDrawing = FALSE;
        removeCurrentDrawingItem();
        return;
    }
    shownFrames = (shownFrames + 1) % (2 * FRAMES_EACH);
    screenDraw_begin(MENU_DRAW_LAYER);
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        const CareerStats* career = getCareer(team);
        int alpha = getAlpha(team);

        // Nothing shows for a character who hasn't batted yet.
        if (career != NULL && careerStats_getAverage(career) >= 0 && alpha != 0) {
            screenDraw_setAlpha(alpha);
            drawStrip(team, career);
        }
    }
}

void careerCard_open(MenuScene* scene) {
    characters[0] = characters[1] = CHAR_ID_NONE;
    menuDraw_init();
    if (!isDrawing) {
        isDrawing = TRUE;
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
    }
    panels = scene;
}

void careerCard_close(void) {
    panels = NULL;
}

void careerCard_setCharacter(int team, int character) {
    if (characters[team] != character) {
        shownFrames = 0;
    }
    characters[team] = character;
}
