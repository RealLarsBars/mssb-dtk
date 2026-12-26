#include "menus/mods_menu/main_menu_button.h"
#include "main/mods/variant_chemistry.h"
#include "main/system/scene_task_list.h"
#include "main/ui/spani_default.h"
#include "main/text/text.h"
#include "menus/mods_menu/mods_menu.h"

// REC_MAIN_MENU_BUTTONS fades the last button in between these frames.
#define FADE_START 21
#define FADE_END 41

// The picture records reach full view here and are gone at twice this.
#define PICTURE_FULL_FRAME 10

static MenuScene* mainMenuScene; // NULL: the drawing task ends

static int getPictureAlpha(int record) {
    int frame = UI_FRAME_NUMBER(UI_RECORD(mainMenuScene, record)->frame);

    if (frame > PICTURE_FULL_FRAME) {
        frame = 2 * PICTURE_FULL_FRAME - frame;
    }
    return frame > 0 ? frame * 255 / PICTURE_FULL_FRAME : 0;
}

static BOOL isHidden(UIRecord* record) {
    return (record->rgba & 0xFF) == 0;
}

static void drawTask(void) {
    int fade;

    if (mainMenuScene == NULL) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);

    fade = UI_FRAME_NUMBER(UI_RECORD(mainMenuScene, REC_MAIN_MENU_BUTTONS)->frame);
    fade = fade <= FADE_START ? 0 : fade >= FADE_END ? 255 : (fade - FADE_START) * 255 / (FADE_END - FADE_START);
    modsMenu_drawButtonName(modsMainMenuPage.name, MAIN_MENU_MODS_ROW,
                            UI_FRAME_NUMBER(UI_RECORD(mainMenuScene, REC_MAIN_MENU_LABEL + MAIN_MENU_MODS_ROW)->frame), fade);

    if (isHidden(UI_RECORD(mainMenuScene, REC_MAIN_MENU_OLD_PICTURE))) {
        modsMenu_drawPreview(&modsMainMenuPage, getPictureAlpha(REC_MAIN_MENU_OLD_PICTURE));
    }
    if (isHidden(UI_RECORD(mainMenuScene, REC_MAIN_MENU_PICTURE))) {
        modsMenu_drawPreview(&modsMainMenuPage, getPictureAlpha(REC_MAIN_MENU_PICTURE));
    }
}

void mainMenuMods_start(MenuScene* scene) {
    mainMenuScene = scene;
    mods_updateVariantChemistry();
    menuDraw_init();
    UI_RECORD(scene, REC_MAIN_MENU_LABEL + MAIN_MENU_MODS_ROW)->rgba = COLOR_ALPHA(COLOR_WHITE, 0);
    insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
}

void mainMenuMods_stop(void) {
    mainMenuScene = NULL;
}

void mainMenuMods_setPictures(MenuScene* scene, int row, int oldRow) {
    UI_RECORD(scene, REC_MAIN_MENU_PICTURE)->rgba = COLOR_ALPHA(COLOR_WHITE, row == MAIN_MENU_MODS_ROW ? 0 : 255);
    UI_RECORD(scene, REC_MAIN_MENU_OLD_PICTURE)->rgba = COLOR_ALPHA(COLOR_WHITE, oldRow == MAIN_MENU_MODS_ROW ? 0 : 255);
}
