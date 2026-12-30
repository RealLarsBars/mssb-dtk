#include "menus/mods_menu/button_page.h"
#include "main/mods/menu_draw.h"
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/profile_switch.h"
#include "menus/system/menu_screen.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define PICTURES MENU_UI_TAG_COMMON_TEXTURES
#define LAST_FRAME 9999 // of a layout element: its final state

// Pictures and layout elements of PICTURES
enum {
    PICTURE_SIDE_TITLE = 45,
    PICTURE_TAB = 48,
    PICTURE_FRAME = 60,
    ELEMENT_BUTTON_SHADE = 41,
    ELEMENT_BACKGROUND = 52,
    ELEMENT_SELECTED_BUTTON = 55,
    ELEMENT_BUTTON = 59,
};

// ELEMENT_SELECTED_BUTTON: it flashes on, then glows between these frames, then plays the press.
#define BUTTON_GLOW_START 14
#define BUTTON_PRESS_START 55
#define BUTTON_LAST_FRAME 72

// The name of the selected button grows, then bobs up and down for as long as it is selected.
#define NAME_GROW_FRAMES 6
#define NAME_UP_FRAME 22
#define NAME_LOOP_FRAMES 40

// With fewer buttons than the main menu they are further apart, around the same middle.
#define BUTTONS_CENTER_Y 231.6f // of their tops
#define BUTTON_PITCH 37.6f
#define BUTTON_MORE_PITCH 3.2f // for each button less
#define BUTTON_CENTER_X 143.0f
#define BUTTON_NAME_WIDTH 160.0f

#define PREVIEW_X 262.0f
#define PREVIEW_Y 94.0f
#define PREVIEW_FADE_FRAMES 10
#define SCENE_X (PREVIEW_X + 14.0f)
#define SCENE_Y (PREVIEW_Y + 40.0f)
#define SCENE_WIDTH 326.0f
#define SCENE_HEIGHT 167.0f
#define TAG_WIDTH 150.0f

static const MenuTextStyle buttonText = { 0xDCC9B7FF, 0xC2B1A6FF, TRUE, TRUE };
static const MenuTextStyle tabText = { 0xFAE1AAFF, 0xEBCD96FF, TRUE, FALSE };
static const MenuTextStyle aboutText = { 0xE4DED2FF, 0xC8C3B9FF, FALSE, TRUE };

UIRecordDescriptor buttonPage_background[] = {
    UI_DESC(ELEMENT_BACKGROUND, UI_DESC_PLAYING, 20, UI_NO_PARENT, MENU_UI_TAG_COMMON_TEXTURES, 0),
    { UI_DESC_END },
};

void buttonPage_open(ButtonPage* page, const char* title, const ButtonPicture* const* buttons, int count, int selected) {
    page->title = title;
    page->buttons = buttons;
    page->count = count;
    page->selected = selected;
    page->buttonFrame = BUTTON_GLOW_START;
    page->nameFrame = 0;
    page->previewFrame = PREVIEW_FADE_FRAMES;
}

void buttonPage_move(ButtonPage* page, int step) {
    page->selected = (page->selected + page->count + step) % page->count;
    page->buttonFrame = 0;
    page->nameFrame = 0;
    page->previewFrame = 0;
}

void buttonPage_press(ButtonPage* page) {
    page->buttonFrame = BUTTON_PRESS_START;
}

static void advanceFrames(ButtonPage* page) {
    page->previewFrame++;
    if (++page->nameFrame == NAME_LOOP_FRAMES) {
        page->nameFrame = NAME_GROW_FRAMES;
    }
    if (++page->buttonFrame == BUTTON_PRESS_START) {
        page->buttonFrame = BUTTON_GLOW_START;
    } else if (page->buttonFrame > BUTTON_LAST_FRAME) {
        page->buttonFrame = BUTTON_LAST_FRAME;
    }
}

// ---- Drawing ----

void buttonPage_drawName(const char* name, f32 y, int frame, u8 alpha) {
    f32 growth = 1.0f;

    y += 16.0f; // the middle of the button
    if (frame >= NAME_LOOP_FRAMES) {
        frame = NAME_GROW_FRAMES + (frame - NAME_GROW_FRAMES) % (NAME_LOOP_FRAMES - NAME_GROW_FRAMES);
    }
    if (frame < NAME_GROW_FRAMES) {
        growth = (f32)frame / NAME_GROW_FRAMES;
    } else if (frame < NAME_UP_FRAME) {
        y -= 3.0f * (frame - NAME_GROW_FRAMES) / (NAME_UP_FRAME - NAME_GROW_FRAMES);
    } else {
        y -= 3.0f * (NAME_LOOP_FRAMES - frame) / (NAME_LOOP_FRAMES - NAME_UP_FRAME);
    }
    screenDraw_setAlpha(alpha * (153 + (int)(51.0f * growth)) / 255);
    menuDraw_text(name, BUTTON_CENTER_X, y, 12.5f * (1.0f + 0.15f * growth), &buttonText, MENU_TEXT_CENTER, BUTTON_NAME_WIDTH);
    screenDraw_setAlpha(255);
}

static void drawButton(const ButtonPage* page, int i) {
    f32 pitch = BUTTON_PITCH + BUTTON_MORE_PITCH * (BUTTON_PAGE_MOST - page->count);
    f32 y = BUTTONS_CENTER_Y + pitch * (i - 0.5f * (page->count - 1));
    BOOL isSelected = i == page->selected;

    if (isSelected) {
        screenDraw_element(PICTURES, ELEMENT_SELECTED_BUTTON, page->buttonFrame, 41.0f, y + 1.0f, 1.0f, 1.0f, COLOR_WHITE);
    } else {
        screenDraw_element(PICTURES, ELEMENT_BUTTON, 0, 41.0f, y, 1.0f, 1.0f, COLOR_WHITE);
    }
    buttonPage_drawName(page->buttons[i]->name, y, isSelected ? page->nameFrame : 0, 255);
}

void buttonPage_drawPreview(const ButtonPicture* picture, u8 alpha) {
    static const PicturePart backdropPart = { 90, 0, 498, 209 };
    static const PicturePart previewPart = { 15, 41, 341, 208 }; // the scene of one of the game's previews
    BOOL isPreview = picture->backdrop >= PREVIEW_EXHIBITION && picture->backdrop <= PREVIEW_OPTIONS;
    MenuTextStyle titleText;
    int i;

    titleText.top = picture->topColor;
    titleText.bottom = picture->bottomColor;
    titleText.isSlanted = titleText.hasOutline = TRUE;

    screenDraw_setAlpha(alpha);
    screenDraw_icon(GLYPHS, picture->icon, PREVIEW_X + 27.0f, PREVIEW_Y + 20.0f, 18.0f, 0, picture->bottomColor);
    menuDraw_text(picture->name, PREVIEW_X + 182.0f, PREVIEW_Y + 20.0f, 14.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    screenDraw_picturePart(PICTURES, picture->backdrop, isPreview ? &previewPart : &backdropPart, SCENE_X, SCENE_Y, SCENE_WIDTH,
                           SCENE_HEIGHT, COLOR_WHITE);
    if (picture->character != NO_CHARACTER) {
        screenDraw_picture(PICTURES, picture->character, SCENE_X + picture->characterX, SCENE_Y, 218.0f, SCENE_HEIGHT,
                           COLOR_WHITE);
    }
    for (i = 0; i < ARRAY_COUNT(picture->about); i++) {
        menuDraw_text(picture->about[i], PREVIEW_X + 178.0f, PREVIEW_Y + 246.0f + 18.0f * i, 10.5f, &aboutText,
                      MENU_TEXT_CENTER, 310.0f);
    }
    screenDraw_setAlpha(255);
}

void buttonPage_draw(ButtonPage* page, const char* tag) {
    int alpha = page->previewFrame < PREVIEW_FADE_FRAMES ? page->previewFrame * 255 / PREVIEW_FADE_FRAMES : 255;
    int i;

    screenDraw_rect(623.0f, 0.0f, 1.0f, 448.0f, 0xFFFFFF80);
    screenDraw_rect(0.0f, 35.0f, 640.0f, 1.0f, 0xFFFFFF80);
    screenDraw_rect(4.0f, 0.0f, 1.0f, 448.0f, 0xFFFFFF80);
    screenDraw_element(PICTURES, ELEMENT_BUTTON_SHADE, LAST_FRAME, 5.0f, 77.0f, 1.0f, 1.0f, 0x000000FF);
    screenDraw_rect(5.0f, 77.0f, 25.0f, 333.0f, 0xFFFFFF33);
    screenDraw_picture(PICTURES, PICTURE_FRAME, 262.0f, 93.0f, 357.0f, 302.0f, 0xFFFFFFBF);
    screenDraw_picture(PICTURES, PICTURE_SIDE_TITLE, 8.0f, 109.0f, 20.0f, 270.0f, COLOR_WHITE);
    screenDraw_picture(PICTURES, PICTURE_TAB, 462.0f, 16.0f, 185.0f, 30.0f, COLOR_WHITE);
    menuDraw_text(page->title, 482.0f, 30.0f, 12.0f, &tabText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < page->count; i++) {
        drawButton(page, i);
    }
    buttonPage_drawPreview(page->buttons[page->selected], alpha);
    if (tag[0] != '\0') {
        f32 y = SCENE_Y + SCENE_HEIGHT - 16.0f;

        screenDraw_setAlpha(alpha);
        menuDraw_orangePill(SCENE_X + SCENE_WIDTH - TAG_WIDTH - 8.0f, y, TAG_WIDTH, 20.0f);
        menuDraw_text(tag, SCENE_X + SCENE_WIDTH - 0.5f * TAG_WIDTH - 8.0f, y, 9.5f, &menuValueText, MENU_TEXT_CENTER,
                      TAG_WIDTH - 16.0f);
        screenDraw_setAlpha(255);
    }
    profileSwitch_drawPlayers();
    advanceFrames(page);
}
