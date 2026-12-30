#include "menus/mods_menu/main_menu_button.h"
#include "main/mods/variant_chemistry.h"
#include "main/system/scene_task_list.h"
#include "main/ui/spani_default.h"
#include "main/text/text.h"
#include "menus/mods_menu/auto_share.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/profile_switch.h"

// REC_MAIN_MENU_BUTTONS starts to fade a button in at these frames.
#define PLAY_BALL_FADE_START 15
#define TOURNAMENT_FADE_START 16
#define ULTIMATE_FADE_START 17
#define MODS_FADE_START 21
#define FADE_FRAMES 20

// The picture records reach full view here and are gone at twice this.
#define PICTURE_FULL_FRAME 10

static MenuScene* mainMenuScene; // NULL: the drawing task ends

// The rows that the picture records show
static int shownRow;
static int shownOldRow;

static int getPictureAlpha(int record) {
    int frame = UI_FRAME_NUMBER(UI_RECORD(mainMenuScene, record)->frame);

    if (frame > PICTURE_FULL_FRAME) {
        frame = 2 * PICTURE_FULL_FRAME - frame;
    }
    return frame > 0 ? frame * 255 / PICTURE_FULL_FRAME : 0;
}

// The page that stands for a row of the main menu, or NULL: the game's own pictures show it.
static const ModPage* getPage(int row) {
    switch (row) {
    case MAIN_MENU_PLAY_BALL_ROW:
        return &playBallMainMenuPage;
    case MAIN_MENU_TOURNAMENT_ROW:
        return &tournamentMainMenuPage;
    case MAIN_MENU_ULTIMATE_ROW:
        return &ultimateTeamMainMenuPage;
    case MAIN_MENU_MODS_ROW:
        return &modsMainMenuPage;
    default:
        return NULL;
    }
}

static void drawName(int row, int fadeStart) {
    int fade = UI_FRAME_NUMBER(UI_RECORD(mainMenuScene, REC_MAIN_MENU_BUTTONS)->frame) - fadeStart;

    fade = fade <= 0 ? 0 : fade >= FADE_FRAMES ? 255 : fade * 255 / FADE_FRAMES;
    modsMenu_drawButtonName(getPage(row)->name, MAIN_MENU_BUTTON_FIRST_Y + row * MAIN_MENU_BUTTON_PITCH,
                            UI_FRAME_NUMBER(UI_RECORD(mainMenuScene, REC_MAIN_MENU_LABEL + row)->frame), fade);
}

static void drawPreview(int row, int record) {
    if (getPage(row) != NULL) {
        modsMenu_drawPreview(getPage(row), getPictureAlpha(record));
    }
}

// The game's own picture is hidden where a page is drawn over it.
static void hideIfDrawn(MenuScene* scene, int record, int row) {
    UI_RECORD(scene, record)->rgba = COLOR_ALPHA(COLOR_WHITE, getPage(row) != NULL ? 0 : 255);
}

static void drawTask(void) {
    if (mainMenuScene == NULL) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    drawName(MAIN_MENU_MODS_ROW, MODS_FADE_START);
    drawName(MAIN_MENU_PLAY_BALL_ROW, PLAY_BALL_FADE_START);
    drawName(MAIN_MENU_TOURNAMENT_ROW, TOURNAMENT_FADE_START);
    drawName(MAIN_MENU_ULTIMATE_ROW, ULTIMATE_FADE_START);
    drawPreview(shownOldRow, REC_MAIN_MENU_OLD_PICTURE);
    drawPreview(shownRow, REC_MAIN_MENU_PICTURE);
    profileSwitch_drawHint();
    autoShare_draw();
}

void mainMenuMods_start(MenuScene* scene) {
    mainMenuScene = scene;
    mods_updateVariantChemistry();
    menuDraw_init();
    hideIfDrawn(scene, REC_MAIN_MENU_LABEL + MAIN_MENU_MODS_ROW, MAIN_MENU_MODS_ROW);
    hideIfDrawn(scene, REC_MAIN_MENU_LABEL + MAIN_MENU_PLAY_BALL_ROW, MAIN_MENU_PLAY_BALL_ROW);
    hideIfDrawn(scene, REC_MAIN_MENU_LABEL + MAIN_MENU_TOURNAMENT_ROW, MAIN_MENU_TOURNAMENT_ROW);
    hideIfDrawn(scene, REC_MAIN_MENU_LABEL + MAIN_MENU_ULTIMATE_ROW, MAIN_MENU_ULTIMATE_ROW);
    mainMenuMods_setPictures(scene, 0, 0);
    insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
}

int mainMenuMods_getGameRow(int row) {
    return row <= MAIN_MENU_ULTIMATE_ROW ? 0 : row - MAIN_MENU_ULTIMATE_ROW;
}

void mainMenuMods_stop(void) {
    mainMenuScene = NULL;
}

void mainMenuMods_setPictures(MenuScene* scene, int row, int oldRow) {
    shownRow = row;
    shownOldRow = oldRow;
    hideIfDrawn(scene, REC_MAIN_MENU_PICTURE, row);
    hideIfDrawn(scene, REC_MAIN_MENU_OLD_PICTURE, oldRow);
}
