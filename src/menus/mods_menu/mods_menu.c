#include "menus/mods_menu/mods_menu.h"
#include "main/mcard/mcard_scene.h"
#include "main/mods/mod_save.h"
#include "main/mods/mod_settings.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "menus/mods_menu/menu_frame.h"
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mod_codes.h"
#include "menus/mods_menu/stat_editor.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define PICTURES MENU_UI_TAG_COMMON_TEXTURES
#define LAST_FRAME 9999 // of a layout element: its final state

// Pictures and layout elements of PICTURES
enum {
    PICTURE_SIDE_TITLE = 45,
    PICTURE_TAB = 48,
    PICTURE_FRAME = 60,
    ELEMENT_BUTTON_SHADE = 41,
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

#define BUTTON_FIRST_Y 100.0f
#define BUTTON_PITCH 37.6f
#define BUTTON_CENTER_X 143.0f
#define PREVIEW_X 262.0f
#define PREVIEW_Y 94.0f
#define PREVIEW_FADE_FRAMES 10

#define HELP_LENGTH 128
#define ROW_PITCH 30.0f

static const MenuTextStyle buttonText = { 0xDCC9B7FF, 0xC2B1A6FF, TRUE, TRUE };
static const MenuTextStyle tabText = { 0xFAE1AAFF, 0xEBCD96FF, TRUE, FALSE };
static const MenuTextStyle aboutText = { 0xE4DED2FF, 0xC8C3B9FF, FALSE, TRUE };

// The rows of the Presets page: one per MOD_PRESET, then the code.
enum {
    PRESETS_ROW_CODE = MOD_PRESET_COUNT,
    PRESETS_ROW_COUNT,
};

enum { PRESET_LOAD, PRESET_SAVE };

typedef enum _MODS_STEP {
    MODS_STEP_ENTER,
    MODS_STEP_OPEN,
    MODS_STEP_INPUT,
    MODS_STEP_CHANGE_VIEW, // waits for the screen to be dark
    MODS_STEP_SAVE,
    MODS_STEP_WAIT_SAVE,
    MODS_STEP_LEAVE,
} MODS_STEP;

typedef enum _MODS_VIEW {
    MODS_VIEW_HOME, // the categories
    MODS_VIEW_PAGE,
    MODS_VIEW_KEYBOARD,
    MODS_VIEW_STATS, // stat_editor.h
} MODS_VIEW;

typedef struct ModsMenu {
    MODS_STEP step;
    MODS_VIEW view;
    MODS_VIEW nextView;
    MENU_KEYBOARD keyboard;
    BOOL isLeaving;    // for the main menu, once the save is done
    BOOL isClosing;    // tells the drawing task to end
    int page;          // MOD_PAGE_*
    int row;           // of the page
    int column;        // LOAD or SAVE of the Presets page
    int buttonFrame;   // of ELEMENT_SELECTED_BUTTON
    int nameFrame;     // of its name
    int previewFrame;  // since the picture changed
    const char* message; // instead of the row's help
    char note[80];     // below the help, in orange
} ModsMenu;

static ModsMenu menu;

static UIRecordDescriptor homeBackground[] = {
    UI_DESC(52, UI_DESC_PLAYING, 20, UI_NO_PARENT, MENU_UI_TAG_COMMON_TEXTURES, 0),
    { UI_DESC_END },
};

// ---- Text ----

static char* appendInnings(char* end, const u8* settings) {
    int innings = settings[MOD_INNINGS] + 1;

    end = menuFrame_writeNumber(end, innings);
    return menuFrame_append(end, innings == 1 ? " inning" : " innings");
}

static char* appendRuns(char* end, const u8* settings) {
    end = menuFrame_writeNumber(end, settings[MOD_MERCY]);
    return menuFrame_append(end, settings[MOD_MERCY] == 1 ? " run" : " runs");
}

static void describeSettings(char* out, const u8* settings) {
    int changed = 0;
    int i;

    for (i = 0; i < MOD_COUNT; i++) {
        if (i != MOD_INNINGS && i != MOD_MERCY && i != MOD_SERIES && settings[i] != mods_getOriginalChoice((MOD)i)) {
            changed++;
        }
    }
    out = appendInnings(out, settings);
    if (settings[MOD_MERCY] != 0) {
        out = menuFrame_append(out, ", mercy at ");
        out = appendRuns(out, settings);
    } else {
        out = menuFrame_append(out, ", no mercy rule");
    }
    if (settings[MOD_SERIES] != 0) {
        out = menuFrame_append(out, ", best of ");
        out = menuFrame_writeNumber(out, 1 + 2 * settings[MOD_SERIES]);
    }
    out = menuFrame_append(out, ", ");
    if (changed != 0) {
        out = menuFrame_writeNumber(out, changed);
    } else {
        out = menuFrame_append(out, "no");
    }
    menuFrame_append(out, changed == 1 ? " mod on." : " mods on.");
}

static const char* getPresetName(int preset) {
    static const char* const names[MOD_PRESET_COUNT] = {
        "Normal Game", "Competitive", "Preset 1", "Preset 2", "Preset 3", "Preset 4",
    };

    if (preset >= MOD_PRESET_SLOT_1 && mods_isPresetSaved((MOD_PRESET)preset)) {
        return mods_getPresetName((MOD_PRESET)preset);
    }
    return names[preset];
}

// ---- Changing things ----

static int getRowCount(void) {
    return menu.page == MOD_PAGE_PRESETS ? PRESETS_ROW_COUNT : modPages[menu.page].modCount;
}

static void clearMessage(void) {
    menu.message = NULL;
    menu.note[0] = '\0';
}

// Names the mods that a change put back to normal.
static void noteResets(const u8* before, int changedMod) {
    int reset[MOD_COUNT];
    int count = 0;
    int i;
    char* end = menu.note;

    menu.note[0] = '\0';
    for (i = 0; i < MOD_COUNT; i++) {
        if (i != changedMod && modSettings[i] != before[i]) {
            reset[count++] = i;
        }
    }
    if (count == 0) {
        return;
    }
    end = menuFrame_append(end, "This put ");
    end = menuFrame_append(end, modTexts[reset[0]].name);
    if (count == 2) {
        end = menuFrame_append(end, " and ");
        end = menuFrame_append(end, modTexts[reset[1]].name);
    } else if (count > 2) {
        end = menuFrame_append(end, " and ");
        end = menuFrame_writeNumber(end, count - 1);
        end = menuFrame_append(end, " more mods");
    }
    menuFrame_append(end, " back to normal.");
}

static void changeMod(int mod, int choice) {
    u8 before[MOD_COUNT];

    if (choice < 0 || choice >= mods_getChoiceCount((MOD)mod)) {
        return;
    }
    memcpy(before, modSettings, sizeof(before));
    mods_set((MOD)mod, choice);
    noteResets(before, mod);
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void goToView(MODS_VIEW view) {
    menu.nextView = view;
    menu.step = MODS_STEP_CHANGE_VIEW;
    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

static void openKeyboard(MENU_KEYBOARD type) {
    BOOL isRename = type == MENU_KEYBOARD_NAME && mods_isPresetSaved((MOD_PRESET)menu.row);

    menuKeyboard_open(type, isRename ? mods_getPresetName((MOD_PRESET)menu.row) : "");
    menu.keyboard = type;
    menu.view = MODS_VIEW_KEYBOARD;
    clearMessage();
    playModsMenuSound(MENU_SFX_OPEN);
}

static void pressPresetsRow(void) {
    if (menu.row == PRESETS_ROW_CODE) {
        openKeyboard(MENU_KEYBOARD_CODE);
    } else if (menu.row >= MOD_PRESET_SLOT_1 && menu.column == PRESET_SAVE) {
        openKeyboard(MENU_KEYBOARD_NAME);
    } else if (mods_isPresetSaved((MOD_PRESET)menu.row)) {
        mods_loadPreset((MOD_PRESET)menu.row);
        menu.message = "Loaded. Your next game uses this setup.";
        playModsMenuSound(MENU_SFX_CONFIRM);
    } else {
        playModsMenuSound(MENU_SFX_DENIED);
    }
}

static void moveRow(int step) {
    menu.row = (menu.row + getRowCount() + step) % getRowCount();
    clearMessage();
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void movePage(int step) {
    menu.page = (menu.page + MOD_PAGE_COUNT + step) % MOD_PAGE_COUNT;
    menu.row = 0;
    menu.column = 0;
    menu.buttonFrame = BUTTON_GLOW_START;
    menu.nameFrame = 0;
    menu.previewFrame = 0;
    clearMessage();
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void updatePage(u16 pressed, u16 repeated) {
    int step = (repeated & INPUT_BUTTON_RIGHT) ? 1 : (repeated & INPUT_BUTTON_LEFT) ? -1 : 0;

    if (pressed & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        goToView(MODS_VIEW_HOME);
    } else if (pressed & INPUT_TRIGGER_L) {
        movePage(-1);
    } else if (pressed & INPUT_TRIGGER_R) {
        movePage(1);
    } else if (repeated & INPUT_BUTTON_UP) {
        moveRow(-1);
    } else if (repeated & INPUT_BUTTON_DOWN) {
        moveRow(1);
    } else if (menu.page == MOD_PAGE_TEAMS && (pressed & INPUT_BUTTON_Y)) {
        statEditor_open();
        playModsMenuSound(MENU_SFX_OPEN);
        goToView(MODS_VIEW_STATS);
    } else if (menu.page == MOD_PAGE_PRESETS) {
        if (pressed & INPUT_BUTTON_A) {
            pressPresetsRow();
        } else if (step != 0 && menu.column != (step > 0) && menu.row >= MOD_PRESET_SLOT_1 && menu.row != PRESETS_ROW_CODE) {
            menu.column = step > 0 ? PRESET_SAVE : PRESET_LOAD;
            clearMessage();
            playModsMenuSound(MENU_SFX_CURSOR);
        }
    } else {
        int mod = modPages[menu.page].firstMod + menu.row;

        if (pressed & INPUT_BUTTON_A) {
            changeMod(mod, (modSettings[mod] + 1) % mods_getChoiceCount((MOD)mod));
        } else if (step != 0) {
            changeMod(mod, modSettings[mod] + step);
        }
    }
}

static void startLeaving(void) {
    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
    menu.step = MODS_STEP_LEAVE;
}

static void updateHome(u16 pressed, u16 repeated) {
    if (pressed & INPUT_BUTTON_A) {
        menu.row = 0;
        menu.column = 0;
        menu.buttonFrame = BUTTON_PRESS_START;
        clearMessage();
        playModsMenuSound(MENU_SFX_CONFIRM);
        goToView(MODS_VIEW_PAGE);
    } else if (pressed & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        if (modSave_isNeeded()) {
            menu.isLeaving = TRUE;
            menu.step = MODS_STEP_SAVE;
        } else {
            startLeaving();
        }
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        movePage((repeated & INPUT_BUTTON_UP) ? -1 : 1);
        menu.buttonFrame = 0;
    }
}

static void finishName(void) {
    const char* name = menuKeyboard_getText();
    static const char* const unnamed[] = { "PRESET 1", "PRESET 2", "PRESET 3", "PRESET 4" };

    if (name[0] == '\0') {
        name = unnamed[menu.row - MOD_PRESET_SLOT_1];
    }
    mods_savePreset((MOD_PRESET)menu.row, name);
    menu.view = MODS_VIEW_PAGE;
    if (modSave_isPossible()) {
        menu.message = "Saved.";
        menu.step = MODS_STEP_SAVE;
    } else {
        menu.message = "Kept until you turn the console off.";
        menuFrame_append(menu.note, "There was no memory card to save on.");
    }
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static void finishCode(void) {
    u8 settings[MOD_COUNT];

    if (!modCodes_read(menuKeyboard_getText(), settings)) {
        menuFrame_append(menu.note, "That code doesn't work. Check it for mistakes.");
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    mods_loadSettings(settings);
    menu.message = "Loaded. Your next game uses this setup.";
    menu.view = MODS_VIEW_PAGE;
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static void updateKeyboard(u16 pressed) {
    MENU_KEYBOARD_RESULT result;

    if (pressed != 0) {
        clearMessage();
    }
    result = menuKeyboard_update(0);
    if (result == MENU_KEYBOARD_CANCELLED) {
        menu.view = MODS_VIEW_PAGE;
    } else if (result == MENU_KEYBOARD_DONE) {
        if (menu.keyboard == MENU_KEYBOARD_NAME) {
            finishName();
        } else {
            finishCode();
        }
    }
}

// ---- Drawing ----

void modsMenu_drawButtonName(const char* name, int row, int frame, u8 alpha) {
    f32 y = BUTTON_FIRST_Y + row * BUTTON_PITCH + 16.0f;
    f32 growth = 1.0f;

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
    menuDraw_text(name, BUTTON_CENTER_X, y, 12.5f * (1.0f + 0.15f * growth), &buttonText, MENU_TEXT_CENTER, 0.0f);
    screenDraw_setAlpha(255);
}

static void drawButton(int i, const char* name) {
    f32 y = BUTTON_FIRST_Y + i * BUTTON_PITCH;
    BOOL isSelected = i == menu.page;

    if (isSelected) {
        screenDraw_element(PICTURES, ELEMENT_SELECTED_BUTTON, menu.buttonFrame, 34.0f, y + 1.0f, 1.0f, 1.0f, COLOR_WHITE);
    } else {
        screenDraw_element(PICTURES, ELEMENT_BUTTON, 0, 41.0f, y, 1.0f, 1.0f, COLOR_WHITE);
    }
    modsMenu_drawButtonName(name, i, isSelected ? menu.nameFrame : 0, 255);
}

void modsMenu_drawPreview(const ModPage* page, u8 alpha) {
    static const PicturePart backdropPart = { 90, 0, 498, 209 };
    MenuTextStyle titleText;
    int i;

    titleText.top = page->topColor;
    titleText.bottom = page->bottomColor;
    titleText.isSlanted = titleText.hasOutline = TRUE;

    screenDraw_setAlpha(alpha);
    screenDraw_icon(GLYPHS, page->icon, PREVIEW_X + 27.0f, PREVIEW_Y + 20.0f, 18.0f, 0, page->bottomColor);
    menuDraw_text(page->name, PREVIEW_X + 182.0f, PREVIEW_Y + 20.0f, 14.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    screenDraw_picturePart(PICTURES, page->backdrop, &backdropPart, PREVIEW_X + 14.0f, PREVIEW_Y + 40.0f, 326.0f, 167.0f,
                         COLOR_WHITE);
    if (page->character != MOD_PAGE_NO_CHARACTER) {
        screenDraw_picture(PICTURES, page->character, PREVIEW_X + 14.0f + page->characterX, PREVIEW_Y + 40.0f, 218.0f, 167.0f,
                         COLOR_WHITE);
    }
    for (i = 0; i < ARRAY_COUNT(page->about); i++) {
        menuDraw_text(page->about[i], PREVIEW_X + 178.0f, PREVIEW_Y + 246.0f + 18.0f * i, 10.5f, &aboutText,
                      MENU_TEXT_CENTER, 310.0f);
    }
    screenDraw_setAlpha(255);
}

static void drawHome(void) {
    int i;

    screenDraw_rect(623.0f, 0.0f, 1.0f, 448.0f, 0xFFFFFF80);
    screenDraw_rect(0.0f, 35.0f, 640.0f, 1.0f, 0xFFFFFF80);
    screenDraw_rect(4.0f, 0.0f, 1.0f, 448.0f, 0xFFFFFF80);
    screenDraw_element(PICTURES, ELEMENT_BUTTON_SHADE, LAST_FRAME, 5.0f, 77.0f, 1.0f, 1.0f, 0x000000FF);
    screenDraw_rect(5.0f, 77.0f, 25.0f, 333.0f, 0xFFFFFF33);
    screenDraw_picture(PICTURES, PICTURE_FRAME, 262.0f, 93.0f, 357.0f, 302.0f, 0xFFFFFFBF);
    screenDraw_picture(PICTURES, PICTURE_SIDE_TITLE, 8.0f, 109.0f, 20.0f, 270.0f, COLOR_WHITE);
    screenDraw_picture(PICTURES, PICTURE_TAB, 462.0f, 16.0f, 185.0f, 30.0f, COLOR_WHITE);
    menuDraw_text("Mods", 482.0f, 30.0f, 12.0f, &tabText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < MOD_PAGE_COUNT; i++) {
        drawButton(i, modPages[i].name);
    }
    modsMenu_drawPreview(&modPages[menu.page],
                         menu.previewFrame < PREVIEW_FADE_FRAMES ? menu.previewFrame * 255 / PREVIEW_FADE_FRAMES : 255);
}

static void drawModSlider(f32 y, int mod) {
    f32 last = mods_getChoiceCount((MOD)mod) - 1;
    char value[4];

    if (mod == MOD_INNINGS) {
        menuFrame_writeNumber(value, modSettings[mod] + 1);
    } else if (modSettings[mod] == 0) {
        menuFrame_append(value, "OFF");
    } else {
        menuFrame_writeNumber(value, modSettings[mod]);
    }
    menuFrame_drawSlider(y, modSettings[mod] / last, modSettings[mod] / last, value, TRUE);
}

static void drawPresetsRow(int row, f32 y) {
    static const char* const presetChoices[] = { "LOAD", "SAVE" };
    static const char* const codeChoices[] = { "ENTER A CODE" };
    BOOL isSelected = row == menu.row;

    if (row == PRESETS_ROW_CODE) {
        menuFrame_drawChoices(y, codeChoices, 1, isSelected ? 0 : -1, FALSE);
    } else if (row < MOD_PRESET_SLOT_1) {
        menuFrame_drawChoices(y, presetChoices, 1, isSelected ? 0 : -1, FALSE);
    } else {
        menuFrame_drawChoices(y, presetChoices, 2, isSelected ? menu.column : -1, !mods_isPresetSaved((MOD_PRESET)row));
    }
}

static void drawRow(int row) {
    f32 y = MENU_PANEL_Y + 20.0f + row * ROW_PITCH;
    int mod = modPages[menu.page].firstMod + row;
    const char* name;

    if (menu.page != MOD_PAGE_PRESETS) {
        name = modTexts[mod].name;
    } else if (row == PRESETS_ROW_CODE) {
        name = "Share Code";
    } else {
        name = getPresetName(row);
    }
    menuFrame_drawRow(name, y, row == 0, row == menu.row);
    if (menu.page == MOD_PAGE_PRESETS) {
        drawPresetsRow(row, y);
    } else if (MOD_IS_SLIDER(mod)) {
        drawModSlider(y, mod);
    } else {
        menuFrame_drawChoices(y, modTexts[mod].choices, mods_getChoiceCount((MOD)mod), modSettings[mod], FALSE);
    }
}

static void drawPresetsHelp(void) {
    char help[80];
    const u8* settings = modSettings;
    const char* title = "Share Code";

    if (menu.row == PRESETS_ROW_CODE) {
        menuFrame_append(help, "Your setup's code is below. Enter one to load it.");
    } else {
        title = getPresetName(menu.row);
        if (!mods_isPresetSaved((MOD_PRESET)menu.row)) {
            menu.note[0] = '\0';
            menuFrame_drawHelp(title, "Empty. Pick SAVE to keep your setup here.", menu.note);
            return;
        }
        settings = mods_getPreset((MOD_PRESET)menu.row);
        describeSettings(help, settings);
    }
    modCodes_make(settings, menuFrame_append(menu.note, "Code  "));
    menuFrame_drawHelp(title, menu.message != NULL ? menu.message : help, menu.note);
}

static void drawModHelp(void) {
    int mod = modPages[menu.page].firstMod + menu.row;
    char help[HELP_LENGTH];
    char* end;

    if (mod == MOD_INNINGS) {
        end = appendInnings(menuFrame_append(help, "A game has "), modSettings);
        menuFrame_append(end, ".\nIf it's tied after that, it goes to extra innings.");
    } else if (mod == MOD_MERCY && modSettings[mod] != 0) {
        end = appendRuns(menuFrame_append(help, "The game ends early when a team is ahead by "), modSettings);
        menuFrame_append(end, "\nat the end of an inning, or when the home team gets there.");
    } else if (mod == MOD_MERCY) {
        menuFrame_append(help, "The game never ends early,\nno matter how many runs a team is ahead by.");
    } else {
        menuFrame_append(help, modTexts[mod].help[modSettings[mod]]);
    }
    menuFrame_drawHelp(modTexts[mod].name, help, menu.note);
}

static void drawPage(void) {
    static const FooterItem footer[] = {
        { FOOTER_ARROWS, "Change" }, { FOOTER_A, "Select" }, { FOOTER_B, "Back" }, { FOOTER_Y, "Edit Stats" },
    };
    int rows = getRowCount();
    int i;

    menuFrame_drawHeader(modPages[menu.page].name, modPages[menu.page].icon);
    menuFrame_drawPageArrows();
    menuFrame_drawPanel(rows * ROW_PITCH + 10.0f);
    for (i = 0; i < rows; i++) {
        drawRow(i);
    }
    menuFrame_drawFooter(footer, menu.page == MOD_PAGE_TEAMS ? ARRAY_COUNT(footer) : ARRAY_COUNT(footer) - 1);
    if (menu.page == MOD_PAGE_PRESETS) {
        drawPresetsHelp();
    } else {
        drawModHelp();
    }
}

static void drawKeyboardView(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    menuFrame_drawHeader(menu.keyboard == MENU_KEYBOARD_NAME ? "Name Your Preset" : "Enter a Code", modPages[MOD_PAGE_PRESETS].icon);
    menuKeyboard_draw();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    if (menu.keyboard == MENU_KEYBOARD_NAME) {
        menuFrame_drawHelp("Name", "Your setup is saved under this name.", menu.note);
    } else {
        menuFrame_drawHelp("Code", "Type a code to load the setup behind it.", menu.note);
    }
}

static void drawMenu(void) {
    screenDraw_begin(MENU_DRAW_LAYER);
    switch (menu.view) {
    case MODS_VIEW_HOME:
        drawHome();
        break;
    case MODS_VIEW_PAGE:
        drawPage();
        break;
    case MODS_VIEW_KEYBOARD:
        drawKeyboardView();
        break;
    case MODS_VIEW_STATS:
        statEditor_draw();
        break;
    }
}

static void advanceFrames(void) {
    menu.previewFrame++;
    if (++menu.nameFrame == NAME_LOOP_FRAMES) {
        menu.nameFrame = NAME_GROW_FRAMES;
    }
    menu.buttonFrame++;
    if (menu.buttonFrame == BUTTON_PRESS_START && menu.step == MODS_STEP_INPUT) {
        menu.buttonFrame = BUTTON_GLOW_START;
    } else if (menu.buttonFrame > BUTTON_LAST_FRAME) {
        menu.buttonFrame = BUTTON_LAST_FRAME;
    }
}

static void drawTask(void) {
    if (menu.isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    drawMenu();
    advanceFrames();
}

static void updateBackgroundTask(void) {
    if (menu.isClosing) {
        removeGraphicsElementFromScene(currentDrawingItem);
        removeCurrentDrawingItem();
        return;
    }
    if (currentDrawingItem->state != (menu.view == MODS_VIEW_HOME)) {
        removeGraphicsElementFromScene(currentDrawingItem);
        currentDrawingItem->state = menu.view == MODS_VIEW_HOME;
        addGraphicsElementToScene(currentDrawingItem, currentDrawingItem->state ? homeBackground : menuFrame_background);
    }
}

static void openBackgroundTask(void) {
    addGraphicsElementToScene(currentDrawingItem, homeBackground);
    currentDrawingItem->state = TRUE;
    currentDrawingItem->func = updateBackgroundTask;
}

// ---- The screen ----

void modsMenuScreen(void) {
    controllerInputStruct* input = &Static_Stats_Tables.controllerInputs[0];

    switch (menu.step) {
    case MODS_STEP_ENTER:
        if (sceneTransition.covered) {
            menu.step = MODS_STEP_OPEN;
        }
        break;
    case MODS_STEP_OPEN:
        memset(&menu, 0, sizeof(menu));
        menuDraw_init();
        insertSceneTask(openBackgroundTask, 0x3000);
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        menu.step = MODS_STEP_INPUT;
        break;
    case MODS_STEP_INPUT:
        if (sceneTransition.state != SCENE_TRANSITION_NONE) {
            break;
        }
        switch (menu.view) {
        case MODS_VIEW_HOME:
            updateHome(input->newInput, input->processedInput);
            break;
        case MODS_VIEW_PAGE:
            updatePage(input->newInput, input->processedInput);
            break;
        case MODS_VIEW_KEYBOARD:
            updateKeyboard(input->newInput);
            break;
        case MODS_VIEW_STATS:
            if (!statEditor_update(input->newInput, input->processedInput)) {
                goToView(MODS_VIEW_PAGE);
            }
            break;
        }
        break;
    case MODS_STEP_CHANGE_VIEW:
        if (sceneTransition.covered) {
            menu.view = menu.nextView;
            menu.buttonFrame = BUTTON_GLOW_START;
            clearMessage();
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            menu.step = MODS_STEP_INPUT;
        }
        break;
    case MODS_STEP_SAVE:
        startMemoryCardTask(0, 0, 0, 0, 1, MCARD_OPERATION_SAVE_OPTIONS, 1, 0, MCARD_DIALOG_OPTIONS);
        currentDrawingItem->state = 0;
        menu.step = MODS_STEP_WAIT_SAVE;
        break;
    case MODS_STEP_WAIT_SAVE:
        switch (currentDrawingItem->state) {
        case 0:
            break;
        case MCARD_RESULT_DECLINED:
            menu.message = NULL; // the player chose to go on without saving
            /* fall through */
        case MCARD_RESULT_OK:
            if (menu.isLeaving) {
                startLeaving();
            } else {
                menu.step = MODS_STEP_INPUT;
            }
            break;
        default:
            menu.step = MODS_STEP_SAVE;
            break;
        }
        break;
    case MODS_STEP_LEAVE:
        if (sceneTransition.covered) {
            menu.isClosing = TRUE;
            menu.step = MODS_STEP_ENTER;
            changeScreenVariables(MENU_SCREEN_MAIN_MENU);
        }
        break;
    }
}
