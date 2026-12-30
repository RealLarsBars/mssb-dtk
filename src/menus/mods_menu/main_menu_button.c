#include "menus/mods_menu/main_menu_button.h"
#include "main/mods/menu_draw.h"
#include "main/mods/variant_chemistry.h"
#include "main/system/scene_task_list.h"
#include "main/ui/spani_default.h"
#include "main/text/text.h"
#include "menus/mods_menu/auto_share.h"
#include "menus/character_select/menu_cursors.h"
#include "menus/mods_menu/button_page.h"
#include "menus/mods_menu/hub_menu.h"
#include "menus/mods_menu/profile_switch.h"

// REC_MAIN_MENU_BUTTONS starts to fade the first button in at this frame, and each of the others one frame later.
#define FADE_START 15
#define LAST_FADE_ROW 6 // the rows below it start with it
#define FADE_FRAMES 20

// The picture records reach full view here and are gone at twice this.
#define PICTURE_FULL_FRAME 10

#define GAME_ROW_OPTIONS 6 // of the original game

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

static const ButtonPicture playBallPicture = {
    "Play Ball", { "Pick your teams and rules,", "then play a game or a series." }, ORANGE_TITLE, 226, PREVIEW_EXHIBITION, NO_CHARACTER, 0,
};

static const ButtonPicture seasonPicture = {
    "Season", { "Up to 12 teams, a schedule,", "standings and playoffs." }, GREEN_TITLE, 31, 38, NO_CHARACTER, 0,
};

static const ButtonPicture tournamentPicture = {
    "Tournament", { "Win a bracket", "of 4 or 8 teams." }, YELLOW_TITLE, 134, 29, 86, 60,
};

static const ButtonPicture ultimateTeamPicture = {
    "Ultimate Team", { "Open packs, build a team of", "your own cards and play." }, PURPLE_TITLE, 135, 30, 90, 0,
};

static const ButtonPicture modsPicture = {
    "Mods", { "Change the rules, the players", "and the stadiums." }, GREEN_TITLE, 133, 27, 87, 0,
};

static const ButtonPicture optionsPicture = {
    "Options", { "Change the music, the sound", "and the rumble." }, PURPLE_TITLE, 133, PREVIEW_OPTIONS, NO_CHARACTER, 0,
};

// The picture that stands for each row.
static const ButtonPicture* const rowPictures[MAIN_MENU_ROW_COUNT] = {
    &playBallPicture, &seasonPicture, &tournamentPicture, &ultimateTeamPicture, &moreModesPicture, &profilesPicture, &modsPicture, &optionsPicture,
};

static void drawName(int row) {
    int fadeStart = FADE_START + (row < LAST_FADE_ROW ? row : LAST_FADE_ROW);
    int fade = UI_FRAME_NUMBER(UI_RECORD(mainMenuScene, REC_MAIN_MENU_BUTTONS)->frame) - fadeStart;

    fade = fade <= 0 ? 0 : fade >= FADE_FRAMES ? 255 : fade * 255 / FADE_FRAMES;
    buttonPage_drawName(rowPictures[row]->name, MAIN_MENU_BUTTON_FIRST_Y + row * MAIN_MENU_BUTTON_PITCH,
                        UI_FRAME_NUMBER(UI_RECORD(mainMenuScene, REC_MAIN_MENU_LABEL + row)->frame), fade);
}

static void drawPreview(int row, int record) {
    if (rowPictures[row] != NULL) {
        buttonPage_drawPreview(rowPictures[row], getPictureAlpha(record));
    }
}

// The game's own picture is hidden where a page is drawn over it.
static void hideIfDrawn(MenuScene* scene, int record, int row) {
    UI_RECORD(scene, record)->rgba = COLOR_ALPHA(COLOR_WHITE, rowPictures[row] != NULL ? 0 : 255);
}

static void drawTask(void) {
    int row;

    if (mainMenuScene == NULL) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    for (row = 0; row < MAIN_MENU_ROW_COUNT; row++) {
        if (rowPictures[row] != NULL) {
            drawName(row);
        }
    }
    drawPreview(shownOldRow, REC_MAIN_MENU_OLD_PICTURE);
    drawPreview(shownRow, REC_MAIN_MENU_PICTURE);
    profileSwitch_drawPlayers();
    autoShare_draw();
}

void mainMenuMods_start(MenuScene* scene) {
    int row;

    mainMenuScene = scene;
    mods_updateVariantChemistry();
    menuDraw_init();
    for (row = 0; row < MAIN_MENU_ROW_COUNT; row++) {
        hideIfDrawn(scene, REC_MAIN_MENU_LABEL + row, row);
    }
    mainMenuMods_setPictures(scene, menuCursors.mainMenu, menuCursors.mainMenu);
    insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
}

int mainMenuMods_getGameRow(int row) {
    return row == MAIN_MENU_ROW_OPTIONS ? GAME_ROW_OPTIONS : 0;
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
