#include "menus/mods_menu/color_picker.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_draw.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/ui/ui_records.h"

#define PICTURE_FACES 153 // of UI_TAG_GLYPH_SHEETS, + CHAR_ID

#define PICKER_LAYER 3 // in front of the panels
#define OPEN_STEP 48   // of 255 a frame

#define TEAM_PITCH 315.0f
#define WINDOW_X 124.0f // right of the stat card
#define WINDOW_Y 166.0f
#define WINDOW_WIDTH 194.0f
#define WINDOW_HEIGHT 106.0f
#define TITLE_Y (WINDOW_Y + 15.0f)
#define TITLE_SIZE 10.5f
#define FACES_Y (WINDOW_Y + MENU_WINDOW_TOP + 0.5f * (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM))
#define FACE_PITCH 34.0f
#define FACE_SIZE 26.0f
#define CHOSEN_FACE_SIZE 33.0f

typedef struct ColorPicker {
    BOOL isOpen;
    int group; // of variantPairs
    int choice;
    int shown; // 0 to 255
} ColorPicker;

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static ColorPicker pickers[TEAMS_PER_GAME];
static BOOL isRunning;
static BOOL isDrawing; // drawTask is running

static int countColors(int group) {
    int count = 0;

    while (count < CSS_VARIANTS_PER_GROUP && variantPairs[group][count] != CHAR_ID_NONE) {
        count++;
    }
    return count;
}

static void drawPicker(int team) {
    const ColorPicker* picker = &pickers[team];
    f32 x = WINDOW_X + TEAM_PITCH * team;
    f32 centerX = x + 0.5f * WINDOW_WIDTH;
    int count = countColors(picker->group);
    int i;

    screenDraw_setAlpha(picker->shown);
    menuDraw_window(x, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(characterNames[colorPicker_getColor(team)], centerX, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_CENTER,
                  WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE);
    for (i = 0; i < count; i++) {
        BOOL isChosen = i == picker->choice;
        f32 faceX = centerX + FACE_PITCH * (i - 0.5f * (count - 1));

        if (isChosen) {
            menuDraw_orangePill(faceX - 0.5f * FACE_PITCH - 2.0f, FACES_Y, FACE_PITCH + 4.0f, CHOSEN_FACE_SIZE + 6.0f);
        }
        screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_FACES + variantPairs[picker->group][i], faceX, FACES_Y,
                        isChosen ? CHOSEN_FACE_SIZE : FACE_SIZE, 0, COLOR_WHITE);
    }
}

static void drawTask(void) {
    int team;

    if (!isRunning) {
        isDrawing = FALSE;
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(PICKER_LAYER);
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        ColorPicker* picker = &pickers[team];

        picker->shown += picker->isOpen ? OPEN_STEP : -OPEN_STEP;
        if (picker->shown > 255) {
            picker->shown = 255;
        } else if (picker->shown < 0) {
            picker->shown = 0;
        }
        if (picker->shown != 0) {
            drawPicker(team);
        }
    }
}

void colorPicker_start(void) {
    int team;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        pickers[team].isOpen = FALSE;
        pickers[team].shown = 0;
    }
    isRunning = TRUE;
    if (!isDrawing) {
        isDrawing = TRUE;
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
    }
}

void colorPicker_stop(void) {
    pickers[0].isOpen = pickers[1].isOpen = FALSE;
    isRunning = FALSE;
}

BOOL colorPicker_open(int team, int charID) {
    int group;
    int i;

    for (group = 0; group < CSS_VARIANT_GROUPS && charID != CHAR_ID_NONE; group++) {
        for (i = 0; i < CSS_VARIANTS_PER_GROUP; i++) {
            if (variantPairs[group][i] == charID) {
                pickers[team].group = group;
                pickers[team].choice = i;
                pickers[team].isOpen = TRUE;
                return TRUE;
            }
        }
    }
    return FALSE;
}

BOOL colorPicker_isOpen(int team) {
    return pickers[team].isOpen;
}

int colorPicker_getColor(int team) {
    return variantPairs[pickers[team].group][pickers[team].choice];
}

COLOR_PICKER_RESULT colorPicker_update(int team, u16 pressed, u16 repeated) {
    ColorPicker* picker = &pickers[team];
    int count = countColors(picker->group);

    if (pressed & INPUT_BUTTON_A) {
        picker->isOpen = FALSE;
        return COLOR_PICKER_PICKED;
    }
    if (pressed & INPUT_BUTTON_B) {
        picker->isOpen = FALSE;
        return COLOR_PICKER_CLOSED;
    }
    if (repeated & INPUT_BUTTON_LEFT) {
        picker->choice = (picker->choice + count - 1) % count;
        return COLOR_PICKER_MOVED;
    }
    if (repeated & INPUT_BUTTON_RIGHT) {
        picker->choice = (picker->choice + 1) % count;
        return COLOR_PICKER_MOVED;
    }
    return COLOR_PICKER_OPEN;
}
