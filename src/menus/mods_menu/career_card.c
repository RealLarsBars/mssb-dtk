#include "menus/mods_menu/career_card.h"
#include "main/mods/career_stats.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "menus/character_select/scene_anim.h"
#include "menus/mods_menu/menu_draw.h"
#include "string.h"

// The records of the team panels, one for each team
#define REC_PANEL 0
#define REC_STAT_CARD 0x97
#define REC_NAME_STRIP 0xAE

#define ELEMENT_STAT_CARD_CAPTAIN 120 // in character select it's another one, at the left of the panel
#define ELEMENT_NAME_STRIP 123        // its frame is the color of the variant
#define NAME_STRIP_Y -47.0f           // its middle, from its own origin

#define PANEL_SHOWN_FRAME 20 // the panels move in before this frame, and out after it
#define FADE_FRAMES 10

#define TEAM_PITCH 315.0f
#define CAPTAIN_X 248.0f
#define CAPTAIN_Y 269.0f
#define LINEUP_X 72.0f
#define LINEUP_Y 273.0f
#define STRIP_SCALE_Y 0.8f
#define LABEL_X -45.0f
#define VALUE_X 45.0f
#define TEXT_SIZE 9.0f

static const MenuTextStyle cardText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };

static MenuScene* panels; // NULL: closed
static BOOL isDrawing;    // drawTask is running
static s8 characters[TEAMS_PER_GAME];

static int getShownAmount(int frames) {
    return frames <= 0 ? 0 : frames >= FADE_FRAMES ? 255 : 255 * frames / FADE_FRAMES;
}

// The strip fades with the stat card, and with the panel around it.
static int getAlpha(int team) {
    const UIRecord* card = CHANNEL_RECORD(panels, team, REC_STAT_CARD);
    int offset = UI_FRAME_NUMBER(CHANNEL_RECORD(panels, team, REC_PANEL)->frame) - PANEL_SHOWN_FRAME;

    if (!(card->flags & UI_FLAG_VISIBLE) || characters[team] < 0 || characters[team] >= NUM_CHOOSABLE_CHARACTERS) {
        return 0;
    }
    return getShownAmount(UI_FRAME_NUMBER(card->frame)) * getShownAmount(FADE_FRAMES - (offset < 0 ? -offset : offset)) / 255;
}

// An average is written like .312, and a perfect one is 1.000.
static void writeAverage(int average, char* text) {
    int divisor;

    if (average < 0) {
        strcpy(text, ".---");
        return;
    }
    if (average >= 1000) {
        *text++ = '1';
    }
    *text++ = '.';
    for (divisor = 100; divisor > 0; divisor /= 10) {
        *text++ = '0' + average / divisor % 10;
    }
    *text = '\0';
}

static void drawStrip(int team) {
    const UIRecord* nameStrip = CHANNEL_RECORD(panels, team, REC_NAME_STRIP);
    BOOL isCaptainSelect = CHANNEL_RECORD(panels, team, REC_STAT_CARD)->elementIndex == ELEMENT_STAT_CARD_CAPTAIN;
    f32 x = (isCaptainSelect ? CAPTAIN_X : LINEUP_X) + TEAM_PITCH * team;
    f32 y = isCaptainSelect ? CAPTAIN_Y : LINEUP_Y;
    int color = nameStrip->flags & UI_FLAG_VISIBLE ? UI_FRAME_NUMBER(nameStrip->frame) : 0;
    char average[8];

    writeAverage(careerStats_getAverage(characters[team]), average);
    screenDraw_element(UI_TAG_GLYPH_SHEETS, ELEMENT_NAME_STRIP, color, x, y - NAME_STRIP_Y * STRIP_SCALE_Y, 1.0f,
                       STRIP_SCALE_Y, COLOR_WHITE);
    menuDraw_text("AVG", x + LABEL_X, y, TEXT_SIZE, &cardText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(average, x + VALUE_X, y, TEXT_SIZE, &cardText, MENU_TEXT_RIGHT, 0.0f);
}

static void drawTask(void) {
    int team;

    if (panels == NULL) {
        isDrawing = FALSE;
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        int alpha = getAlpha(team);

        if (alpha != 0) {
            screenDraw_setAlpha(alpha);
            drawStrip(team);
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
    characters[team] = character;
}
