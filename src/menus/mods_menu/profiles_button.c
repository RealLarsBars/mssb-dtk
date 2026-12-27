#include "menus/mods_menu/profiles_button.h"
#include "main/mods/screen_draw.h"
#include "main/system/scene_task_list.h"
#include "main/text/text.h"
#include "main/ui/ui_records.h"
#include "menus/system/menu_work_buffer.h"

#define RECORDS_PICTURES 10 // the container that records_screen.c loads

// The two places with the options: the menu itself, and the popup that B opens on its pages.
typedef struct OptionList {
    u8 panel; // of recordsUIRecords: it moves the options in, one after the other
    u8 layer; // the options' own
} OptionList;

static const OptionList optionLists[] = { { 3, 6 }, { 13, 4 } };

// The last option of the game fades in between these frames of the panel, and this one with it.
#define FADE_START 20
#define FADE_END 25

#define SELECT_FRAMES 5
#define UNSELECTED_GRAY 0x7C
#define SELECTED_RED 0xE3
#define SELECTED_GREEN 0x8A
#define SELECTED_BLUE 0x15

#define BUTTON_X 194.0f
#define BUTTON_Y 320.0f // its middle
#define BUTTON_WIDTH 249.0f
#define BUTTON_HEIGHT 34.0f
#define DOT_X 210.0f
#define DOT_SIZE 12.0f
#define NAME_CENTER_X 332.5f
#define NAME_HEIGHT 24.0f

enum {
    PICTURE_BAR = 6,
    PICTURE_DOT = 7,
    PICTURE_EXHIBITION_GAME = 20,
    PICTURE_CHALLENGE = 21,
    PICTURE_TOY_FIELD = 22,
    PICTURE_MINIGAMES = 29,
};

// A piece of a name picture.
typedef struct NamePiece {
    u8 picture;
    PicturePart part;
    s8 advance; // to the next piece
    s8 top;     // where it goes, if that isn't where it is in the picture
    s8 height;
} NamePiece;

// "Profiles", in letters of the other options. There is no P, so it is made from an F and the right side of an o. The r is
// the start of an n, and the f is a t upside down.
static const NamePiece name[] = {
    { PICTURE_TOY_FIELD, { 76, 0, 84, 24 }, 8 },
    { PICTURE_EXHIBITION_GAME, { 78, 9, 82, 18 }, 5, 5, 8 },
    { PICTURE_EXHIBITION_GAME, { 82, 0, 90, 24 }, 8 },
    { PICTURE_EXHIBITION_GAME, { 71, 0, 83, 24 }, 12 },
    { PICTURE_EXHIBITION_GAME, { 59, 22, 67, 2 }, 8 }, // upside down
    { PICTURE_EXHIBITION_GAME, { 37, 0, 42, 24 }, 5 },
    { PICTURE_CHALLENGE, { 67, 0, 73, 24 }, 5 },
    { PICTURE_EXHIBITION_GAME, { 143, 0, 154, 24 }, 11 },
    { PICTURE_MINIGAMES, { 119, 0, 132, 24 }, 12 },
};

static const MenuTableTask* recordsTask; // NULL: the drawing task ends
static int selectFrame;

static void drawName(u32 color) {
    f32 x = NAME_CENTER_X;
    int i;

    for (i = 0; i < ARRAY_COUNT(name); i++) {
        x -= 0.5f * name[i].advance;
    }
    for (i = 0; i < ARRAY_COUNT(name); i++) {
        const NamePiece* piece = &name[i];
        const PicturePart* part = &piece->part;
        BOOL isTurned = part->top > part->bottom;
        f32 top = isTurned ? part->bottom : part->top;
        f32 height = isTurned ? part->top - part->bottom : part->bottom - part->top;

        if (piece->height != 0) {
            top = piece->top;
            height = piece->height;
        }
        screenDraw_picturePart(RECORDS_PICTURES, piece->picture, part, x, BUTTON_Y - 0.5f * NAME_HEIGHT + top,
                               part->right - part->left, height, color);
        x += piece->advance;
    }
}

static u32 mixColor(int gray, int selected) {
    return gray + (selected - gray) * selectFrame / SELECT_FRAMES;
}

static void drawOption(const OptionList* list) {
    const UIRecord* panel = UI_RECORD(recordsTask, list->panel);
    int fade = UI_FRAME_NUMBER(panel->frame) - FADE_START;
    u32 color = mixColor(UNSELECTED_GRAY, SELECTED_RED) << 24 | mixColor(UNSELECTED_GRAY, SELECTED_GREEN) << 16 |
                mixColor(UNSELECTED_GRAY, SELECTED_BLUE) << 8 | 0xFF;

    if (!(panel->flags & UI_FLAG_VISIBLE) || fade <= 0) {
        return;
    }
    screenDraw_begin(list->layer);
    screenDraw_setAlpha(fade >= FADE_END - FADE_START ? 255 : 255 * fade / (FADE_END - FADE_START));
    screenDraw_picture(RECORDS_PICTURES, PICTURE_BAR, BUTTON_X, BUTTON_Y - 0.5f * BUTTON_HEIGHT, BUTTON_WIDTH, BUTTON_HEIGHT,
                       COLOR_WHITE);
    screenDraw_picture(RECORDS_PICTURES, PICTURE_DOT, DOT_X - 0.5f * DOT_SIZE, BUTTON_Y - 0.5f * DOT_SIZE, DOT_SIZE, DOT_SIZE,
                       color);
    drawName(color);
}

static void drawTask(void) {
    int i;

    if (recordsTask == NULL) {
        removeCurrentDrawingItem();
        return;
    }
    if (recordsTask->state == 0) {
        return;
    }
    if (menuWork->listFirstEntry != RECORDS_OPTION_PROFILES) {
        selectFrame -= selectFrame > 0;
    } else {
        selectFrame += selectFrame < SELECT_FRAMES;
    }
    for (i = 0; i < ARRAY_COUNT(optionLists); i++) {
        drawOption(&optionLists[i]);
    }
}

void profilesButton_start(const MenuTableTask* records) {
    recordsTask = records;
    selectFrame = 0;
    insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
}

void profilesButton_stop(void) {
    recordsTask = NULL;
}
