#include "game/mods/starting_lineups.h"
#include "game/hud/hud_scoreboard.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_loading.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "main/mods/career_stats.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_draw.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"

#define SLIDE_FRAMES 14
#define SLIDE_DISTANCE 330.0f

// The window of the pause menu, of the glyph sheets
#define PICTURE_SIDE 84
#define PICTURE_BOTTOM_CORNER 85
#define PICTURE_TOP_CORNER 86
#define PICTURE_BOTTOM 87
#define PICTURE_TOP 88
#define CORNER_WIDTH 20
#define CORNER_HEIGHT 30
#define SIDE_WIDTH 12.0f // of the 20 pixels of its picture
#define BOTTOM_HEIGHT 20.0f
#define GLASS_COLOR 0x04060CC8
#define STRIPE_COLOR 0xFFFFFF14

#define PICTURE_FACES 153
#define PICTURE_VS 171 // of the HUD's text

#define LOGO_Y 48.0f
#define LOGO_SCALE 0.8f
#define VS_HEIGHT 44.0f
#define PANEL_X 14.0f
#define PANEL_Y 94.0f
#define PANEL_WIDTH 300.0f
#define PANEL_PITCH 312.0f
#define PANEL_HEIGHT 336.0f
#define ROW_HEIGHT ((PANEL_HEIGHT - CORNER_HEIGHT - BOTTOM_HEIGHT) / PLAYERS_PER_TEAM)
#define FACE_SIZE 27.0f
#define NUMBER_X 27.0f
#define FACE_X 55.0f
#define NAME_X 77.0f
#define NAME_WIDTH 118.0f
#define POSITION_X 213.0f
#define LONE_POSITION_X 262.0f // when nobody has an average yet
#define AVERAGE_X 281.0f
#define TEXT_SIZE 10.5f

static const MenuTextStyle headerText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle numberText = { 0xFFE9A0FF, 0xF2A02CFF, FALSE, TRUE };
static const MenuTextStyle nameText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0xC8D2DEFF, 0xB0BCCCFF, FALSE, TRUE };

static int shownFrames;
static E(u8, BOOL) isAverageShown;

BOOL startingLineups_isUsed(void) {
    return mods_isMatch() && g_d_GameSettings.GameModeSelected != GAME_TYPE_DEMO;
}

static int getCharacter(int side, int slot) {
    int player = g_GameLogic.battingOrderAndPositionMapping[side][slot][0];
    int character = player >= 0 && player < PLAYERS_PER_TEAM
                        ? inMemRoster[side ^ g_GameLogic.team0IsHome][player].stats.CharID
                        : -1;

    return character < NUM_CHOOSABLE_CHARACTERS ? character : -1;
}

static BOOL hasAverages(void) {
    int side;
    int slot;

    for (side = 0; side < TEAMS_PER_GAME; side++) {
        for (slot = 1; slot <= PLAYERS_PER_TEAM; slot++) {
            int character = getCharacter(side, slot);

            if (character >= 0 && careerStats_getAverage(character) >= 0) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

static void drawPiece(int picture, BOOL isMirrored, f32 x, f32 y, f32 width, f32 height) {
    PicturePart part;

    part.left = isMirrored ? CORNER_WIDTH : 0;
    part.right = isMirrored ? 0 : CORNER_WIDTH;
    part.top = 0;
    part.bottom = CORNER_HEIGHT;
    screenDraw_picturePart(UI_TAG_GLYPH_SHEETS, picture, &part, x, y, width, height, COLOR_WHITE);
}

static void drawWindow(f32 x, f32 y) {
    f32 right = x + PANEL_WIDTH;
    f32 middleWidth = PANEL_WIDTH - 2.0f * CORNER_WIDTH;
    f32 bottom = y + PANEL_HEIGHT - CORNER_HEIGHT;
    f32 sideHeight = bottom - y - CORNER_HEIGHT;

    screenDraw_rect(x + SIDE_WIDTH, y + CORNER_HEIGHT - 3.0f, PANEL_WIDTH - 2.0f * SIDE_WIDTH,
                    PANEL_HEIGHT - CORNER_HEIGHT - BOTTOM_HEIGHT + 6.0f, GLASS_COLOR);
    drawPiece(PICTURE_TOP_CORNER, FALSE, x, y, CORNER_WIDTH, CORNER_HEIGHT);
    drawPiece(PICTURE_TOP, FALSE, x + CORNER_WIDTH, y, middleWidth, CORNER_HEIGHT);
    drawPiece(PICTURE_TOP_CORNER, TRUE, right - CORNER_WIDTH, y, CORNER_WIDTH, CORNER_HEIGHT);
    drawPiece(PICTURE_SIDE, FALSE, x, y + CORNER_HEIGHT, CORNER_WIDTH, sideHeight);
    drawPiece(PICTURE_SIDE, TRUE, right - CORNER_WIDTH, y + CORNER_HEIGHT, CORNER_WIDTH, sideHeight);
    drawPiece(PICTURE_BOTTOM_CORNER, FALSE, x, bottom, CORNER_WIDTH, CORNER_HEIGHT);
    drawPiece(PICTURE_BOTTOM, FALSE, x + CORNER_WIDTH, bottom, middleWidth, CORNER_HEIGHT);
    drawPiece(PICTURE_BOTTOM_CORNER, TRUE, right - CORNER_WIDTH, bottom, CORNER_WIDTH, CORNER_HEIGHT);
}

static void drawPlayer(int side, int slot, f32 x, f32 y) {
    int character = getCharacter(side, slot);
    int position = g_GameLogic.battingOrderAndPositionMapping[side][slot][1];
    char text[8];

    if (character < 0) {
        return;
    }
    text[0] = '0' + slot;
    text[1] = '\0';
    menuDraw_text(text, x + NUMBER_X, y, TEXT_SIZE + 1.0f, &numberText, MENU_TEXT_CENTER, 0.0f);
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_FACES + character, x + FACE_X, y, FACE_SIZE, 0, COLOR_WHITE);
    menuDraw_text(characterNames[character], x + NAME_X, y, TEXT_SIZE, &nameText, MENU_TEXT_LEFT, NAME_WIDTH);
    if (position >= 0 && position < PLAYERS_PER_TEAM) {
        menuDraw_text(positionNames[position], x + (isAverageShown ? POSITION_X : LONE_POSITION_X), y, TEXT_SIZE, &numberText, MENU_TEXT_CENTER, 0.0f);
    }
    if (careerStats_getAverage(character) >= 0) {
        careerStats_writeAverage(careerStats_getAverage(character), text);
        menuDraw_text(text, x + AVERAGE_X, y, TEXT_SIZE, &quietText, MENU_TEXT_RIGHT, 0.0f);
    }
}

static void drawSide(int side, f32 x) {
    const LogoInfoStruct* logo = &g_GameLogic.logo[side];
    f32 y = PANEL_Y + CORNER_HEIGHT;
    int slot;

    screenDraw_element(side == 0 ? MATCH_UI_TAG_LOGO_TEAM_0 : MATCH_UI_TAG_LOGO_TEAM_1, teamLogoElements[logo->captain][0],
                       logo->variationID, x + 0.5f * PANEL_WIDTH, LOGO_Y, LOGO_SCALE, LOGO_SCALE, COLOR_WHITE);
    drawWindow(x, PANEL_Y);
    menuDraw_text(side == 0 ? "Visitors" : "Home Team", x + NUMBER_X - 5.0f, PANEL_Y + 15.0f, 11.0f, &headerText,
                  MENU_TEXT_LEFT, 0.0f);
    if (isAverageShown) {
        menuDraw_text("AVG", x + AVERAGE_X, PANEL_Y + 15.0f, 10.0f, &headerText, MENU_TEXT_RIGHT, 0.0f);
    }
    for (slot = 1; slot <= PLAYERS_PER_TEAM; slot++, y += ROW_HEIGHT) {
        if (slot & 1) {
            screenDraw_rect(x + SIDE_WIDTH, y, PANEL_WIDTH - 2.0f * SIDE_WIDTH, ROW_HEIGHT, STRIPE_COLOR);
        }
        drawPlayer(side, slot, x, y + 0.5f * ROW_HEIGHT);
    }
}

static void drawLineups(void) {
    f32 away;

    // The same end as the logos: when the match goes on to its first batter.
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_GAME_START_MOVIE ||
        g_GameLogic.gameStatusStep > 9) {
        removeCurrentDrawingItem();
        return;
    }
    if (sceneTransition.covered != 0 && shownFrames == 0) {
        return;
    }
    if (shownFrames < SLIDE_FRAMES) {
        shownFrames++;
    }
    away = 1.0f - (f32)shownFrames / SLIDE_FRAMES;
    away = SLIDE_DISTANCE * away * away;
    screenDraw_begin(MENU_DRAW_LAYER);
    drawSide(0, PANEL_X - away);
    drawSide(1, PANEL_X + PANEL_PITCH + away);
    if (shownFrames >= SLIDE_FRAMES) {
        screenDraw_icon(MATCH_UI_TAG_TEXT, PICTURE_VS, 320.0f, LOGO_Y, VS_HEIGHT, 0, COLOR_WHITE);
    }
}

void startingLineups_show(void) {
    shownFrames = 0;
    isAverageShown = hasAverages();
    menuDraw_init();
    insertSceneTask(drawLineups, SCREEN_DRAW_PRIORITY);
}
