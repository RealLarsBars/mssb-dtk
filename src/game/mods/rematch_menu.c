#include "game/mods/rematch_menu.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "game/match_setup/match_end.h"
#include "game/match_setup/pause_menu.h"
#include "game/mods/series_card.h"
#include "main/frontend/game_settings_types.h"
#include "main/mods/menu_draw.h"
#include "main/mods/new_parks.h"
#include "main/mods/rematch.h"
#include "main/mods/series.h"
#include "main/mods/stadium_names.h"
#include "main/mods/tournament.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "musyx/musyx.h"

// The parts of the game's button, without its words.
#define ELEMENT_BUTTON 11
#define ELEMENT_FRAME 12
#define PICTURE_ARROW_UP 346

#define BUTTON_Y 403.0f
#define BUTTONS_LEFT_BY 97.0f // the game's two buttons make room for the third
#define REMATCH_X 510.0f
#define SAME_TEAMS_X 227.0f // where the game has its two
#define RANDOM_TEAMS_X 417.0f
#define STADIUM_X 320.0f
#define ARROW_X 108.0f
#define ARROW_SIZE 20.0f
#define TEXT_SIZE 15.0f
#define TEXT_WIDTH 140.0f

#define SLIDE_FRAMES 10
#define SLIDE_DISTANCE 50.0f
#define GLOW_FRAMES 140
#define RING_FRAMES 70

static BOOL isOpen; // Same Teams and Random Teams are shown, or the stadium of the next game
static int stadium;
static BOOL isRandomChosen;
static int glowFrame;
static UIRecord* menuRecord;
static UIRecord* gameButtons[2];

BOOL rematchMenu_isOffered(void) {
    return g_d_GameSettings.exhibitionMatchInd && g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME &&
           g_GameLogic.championshipTeam < 0;
}

static BOOL hasNextGame(void) {
    return series_isOn() && series_getWinner() < 0;
}

static const char* getButtonText(void) {
    return hasNextGame() ? "Next Game" : tournament_isPlaying() ? (tournament_isSeason() ? "Standings" : "Bracket") : "Rematch";
}

static u8 mix(int from, int to, f32 share) {
    return from + (to - from) * share;
}

static void drawButton(const char* text, f32 x, BOOL isSelected) {
    MenuTextStyle style = { 0x32323280, 0x32323280, FALSE, FALSE };
    MenuTextStyle shadow = { 0x00000040, 0x00000040, FALSE, FALSE };
    f32 scale = 0.9f;
    f32 textScale = 0.9f;
    f32 dim;

    if (!isSelected) {
        screenDraw_element(UI_TAG_GLYPH_SHEETS, ELEMENT_BUTTON, 0, x, BUTTON_Y, scale, scale, 0xFFFFFFA6);
        screenDraw_element(UI_TAG_GLYPH_SHEETS, ELEMENT_FRAME, 0, x, BUTTON_Y, scale, scale, 0x646464FF);
    } else {
        // Brightest at the start and the end of a glow, dimmest halfway.
        dim = 1.0f - __fabs(glowFrame - GLOW_FRAMES / 2) / (GLOW_FRAMES / 2);
        textScale = 1.1f - 0.1f * dim;
        style.top = style.bottom = COLOR_ALPHA(0xFFFF9600, mix(255, 204, dim));
        if (glowFrame < RING_FRAMES) {
            f32 grown = (f32)glowFrame / RING_FRAMES;

            screenDraw_element(UI_TAG_GLYPH_SHEETS, ELEMENT_FRAME, 0, x, BUTTON_Y, 1.0f + 0.15f * grown,
                               1.0f + 0.35f * grown, COLOR_ALPHA(COLOR_WHITE, mix(166, 0, grown)));
        }
        screenDraw_element(UI_TAG_GLYPH_SHEETS, ELEMENT_BUTTON, 0, x, BUTTON_Y, 1.0f, 1.0f,
                           COLOR_ALPHA(0xFF840000, mix(204, 128, dim)));
        screenDraw_element(UI_TAG_GLYPH_SHEETS, ELEMENT_FRAME, 0, x, BUTTON_Y, 1.0f, 1.0f,
                           COLOR_ALPHA(COLOR_WHITE, mix(166, 128, dim)));
    }
    menuDraw_text(text, x + 1.0f, BUTTON_Y + 1.0f, TEXT_SIZE * textScale, &shadow, MENU_TEXT_CENTER,
                  TEXT_WIDTH * textScale);
    // Twice, as the game's own words on these buttons are bolder than the menu font.
    menuDraw_text(text, x - 0.6f, BUTTON_Y, TEXT_SIZE * textScale, &style, MENU_TEXT_CENTER, TEXT_WIDTH * textScale);
    menuDraw_text(text, x + 0.6f, BUTTON_Y, TEXT_SIZE * textScale, &style, MENU_TEXT_CENTER, TEXT_WIDTH * textScale);
}

static void drawButtons(void) {
    int frame;
    f32 shown;
    f32 slide;

    if (menuRecord == NULL || g_GameLogic.gameStatusStep == MVP_END_GAME_STEP_DONE) {
        menuRecord = NULL;
        removeCurrentDrawingItem();
        return;
    }
    frame = UI_FRAME_NUMBER(menuRecord->frame);
    if (frame > SLIDE_FRAMES) {
        frame = SLIDE_FRAMES;
    }
    if (frame == 0) {
        return;
    }
    shown = (f32)frame / SLIDE_FRAMES;
    slide = SLIDE_DISTANCE * (1.0f - shown);
    screenDraw_begin(MENU_DRAW_LAYER);
    screenDraw_setAlpha(255 * shown);
    seriesCard_draw();
    glowFrame = (glowFrame + 1) % GLOW_FRAMES;
    if (isOpen && hasNextGame()) {
        drawButton(stadiumNames_get(stadium), STADIUM_X + slide, TRUE);
        screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_ARROW_UP, STADIUM_X - ARROW_X + slide, BUTTON_Y, ARROW_SIZE, 3, COLOR_WHITE);
        screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_ARROW_UP, STADIUM_X + ARROW_X + slide, BUTTON_Y, ARROW_SIZE, 1, COLOR_WHITE);
    } else if (isOpen) {
        drawButton("Same Teams", SAME_TEAMS_X + slide, !isRandomChosen);
        drawButton("Random Teams", RANDOM_TEAMS_X + slide, isRandomChosen);
    } else {
        drawButton(getButtonText(), REMATCH_X + slide, pauseControl.cursor == REMATCH_CURSOR);
    }
}

void rematchMenu_start(UIRecord* menu, UIRecord* toMainMenu, UIRecord* scoreBook) {
    menuRecord = NULL;
    if (!rematchMenu_isOffered()) {
        return;
    }
    menuDraw_init();
    menuRecord = menu;
    gameButtons[0] = toMainMenu;
    gameButtons[1] = scoreBook;
    toMainMenu->pos.x -= BUTTONS_LEFT_BY;
    scoreBook->pos.x -= BUTTONS_LEFT_BY;
    isOpen = FALSE;
    if ((hasNextGame() || tournament_isPlaying()) && pauseControl.cursor == 0) {
        pauseControl.cursor = REMATCH_CURSOR; // To Main Menu would end the series
    }
    glowFrame = 0;
    insertSceneTask(drawButtons, SCREEN_DRAW_PRIORITY);
}

void rematchMenu_stop(void) {
    menuRecord = NULL; // drawButtons ends itself, as the records are gone
}

static void playSound(int sound, int volume) {
    sndFXStartEx(sound, menuFxVolumes[volume], SOUND_PAN_CENTER, 0);
}

static void setOpen(BOOL open) {
    int i;

    isOpen = open;
    glowFrame = 0;
    for (i = 0; i < 2; i++) {
        if (open) {
            gameButtons[i]->flags &= ~UI_FLAG_VISIBLE;
        } else {
            gameButtons[i]->flags |= UI_FLAG_VISIBLE;
        }
    }
}

BOOL rematchMenu_hasCursor(void) {
    return menuRecord != NULL && pauseControl.cursor == REMATCH_CURSOR;
}

BOOL rematchMenu_control(u32 newButtons) {
    if (newButtons & INPUT_BUTTON_A) {
        playSound(MENU_SFX_CONFIRM, 1);
        if (isOpen && hasNextGame()) {
            rematch_setStadium(stadium);
            rematch_request(REMATCH_NEXT_GAME);
            return TRUE;
        }
        if (tournament_isPlaying() && !hasNextGame()) {
            rematch_request(REMATCH_BRACKET);
            return TRUE;
        }
        if (isOpen) {
            rematch_request(isRandomChosen ? REMATCH_RANDOM_TEAMS : REMATCH_SAME_TEAMS);
            return TRUE;
        }
        isRandomChosen = FALSE;
        stadium = newParks_getStadium();
        setOpen(TRUE);
    } else if (isOpen) {
        if (newButtons & INPUT_BUTTON_B) {
            playSound(MENU_SFX_CANCEL, 2);
            setOpen(FALSE);
        } else if (hasNextGame()) {
            if (newButtons & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
                playSound(MENU_SFX_CURSOR, 0);
                stadium = stadiumNames_getNext(stadium, (newButtons & INPUT_BUTTON_LEFT) ? -1 : 1);
                glowFrame = 0;
            }
        } else if (((newButtons & INPUT_BUTTON_RIGHT) && !isRandomChosen) ||
                   ((newButtons & INPUT_BUTTON_LEFT) && isRandomChosen)) {
            playSound(MENU_SFX_CURSOR, 0);
            isRandomChosen ^= TRUE;
            glowFrame = 0;
        }
    } else if (newButtons & INPUT_BUTTON_LEFT) {
        playSound(MENU_SFX_CURSOR, 0);
        pauseControl.cursor--;
    }
    return FALSE;
}
