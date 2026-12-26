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
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mod_codes.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define PICTURES MENU_UI_TAG_COMMON_TEXTURES
#define LAST_FRAME 9999 // of a layout element: its final state

// Pictures in GLYPHS
enum {
    ICON_A = 147,
    ICON_B = 148,
    ICON_R = 149,
    ICON_L = 150,
    ICON_DISC = 232,
    ICON_ARROW_UP = 346,
};

// Layout elements of GLYPHS, and pictures and layout elements of PICTURES
enum {
    ELEMENT_HEADER_BAR = 0xE8,
    ELEMENT_FOOTER = 0xEA,
    ELEMENT_RULES_PANEL = 0x10D,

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

#define PANEL_X 60.0f
#define PANEL_Y 50.0f
#define HELP_LENGTH 128
#define HELP_LINE_PITCH 17.0f
#define HELP_WIDTH 560.0f
#define PANEL_ELEMENT_HEIGHT 130.0f
#define ROW_PITCH 30.0f
#define OPTIONS_X 197.0f
#define OPTIONS_WIDTH 346.0f

#define TRACK_X 218.0f
#define TRACK_WIDTH 230.0f
#define SLIDER_VALUE_X 474.0f
#define SLIDER_VALUE_WIDTH 60.0f

static const MenuTextStyle buttonText = { 0xDCC9B7FF, 0xC2B1A6FF, TRUE, TRUE };
const MenuTextStyle menuValueText = { 0xFFFFFFFF, 0xE1E1E8FF, FALSE, TRUE };
static const MenuTextStyle emptyValueText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle tabText = { 0xFAE1AAFF, 0xEBCD96FF, TRUE, FALSE };
static const MenuTextStyle aboutText = { 0xE4DED2FF, 0xC8C3B9FF, FALSE, TRUE };
static const MenuTextStyle pageTitleText = { 0xFFFAEBFF, 0xFFF0CDFF, TRUE, TRUE };
static const MenuTextStyle labelText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };
static const MenuTextStyle selectedLabelText = { 0xFFB03CFF, 0xEC7808FF, FALSE, TRUE };
static const MenuTextStyle helpTitleText = { 0xEBCDEBFF, 0xCDA5CDFF, FALSE, TRUE };
static const MenuTextStyle helpText = { 0xEBEBEBFF, 0xCDCDCDFF, FALSE, TRUE };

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

static UIRecordDescriptor pageBackground[] = {
    UI_DESC(301, UI_DESC_PLAYING, 22, UI_NO_PARENT, UI_TAG_GLYPH_SHEETS, 0),
    UI_DESC(291, UI_DESC_PLAYING, 22, 0, UI_TAG_GLYPH_SHEETS, 0),
    UI_DESC(302, UI_DESC_PLAYING, 21, UI_NO_PARENT, UI_TAG_GLYPH_SHEETS, 0),
    { UI_DESC_END },
};

// ---- Text ----

static char* append(char* end, const char* text) {
    while (*text != '\0') {
        *end++ = *text++;
    }
    *end = '\0';
    return end;
}

static char* appendNumber(char* end, int number) {
    if (number >= 10) {
        end = appendNumber(end, number / 10);
    }
    *end++ = '0' + number % 10;
    *end = '\0';
    return end;
}

static char* appendInnings(char* end, const u8* settings) {
    int innings = settings[MOD_INNINGS] + 1;

    end = appendNumber(end, innings);
    return append(end, innings == 1 ? " inning" : " innings");
}

static char* appendRuns(char* end, const u8* settings) {
    end = appendNumber(end, settings[MOD_MERCY]);
    return append(end, settings[MOD_MERCY] == 1 ? " run" : " runs");
}

static void describeSettings(char* out, const u8* settings) {
    int changed = 0;
    int i;

    for (i = 0; i < MOD_COUNT; i++) {
        if (i != MOD_INNINGS && i != MOD_MERCY && settings[i] != mods_getNormalChoice((MOD)i)) {
            changed++;
        }
    }
    out = appendInnings(out, settings);
    if (settings[MOD_MERCY] != 0) {
        out = append(out, ", mercy at ");
        out = appendRuns(out, settings);
    } else {
        out = append(out, ", no mercy rule");
    }
    out = append(out, ", ");
    if (changed != 0) {
        out = appendNumber(out, changed);
    } else {
        out = append(out, "no");
    }
    append(out, changed == 1 ? " mod on." : " mods on.");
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
    end = append(end, "This put ");
    end = append(end, modTexts[reset[0]].name);
    if (count == 2) {
        end = append(end, " and ");
        end = append(end, modTexts[reset[1]].name);
    } else if (count > 2) {
        end = append(end, " and ");
        end = appendNumber(end, count - 1);
        end = append(end, " more mods");
    }
    append(end, " back to normal.");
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
        append(menu.note, "There was no memory card to save on.");
    }
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static void finishCode(void) {
    u8 settings[MOD_COUNT];

    if (!modCodes_read(menuKeyboard_getText(), settings)) {
        append(menu.note, "That code doesn't work. Check it for mistakes.");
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
    result = menuKeyboard_update();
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

static void drawHeader(const char* title, int icon) {
    f32 width = menuDraw_textWidth(title, 13.0f, &pageTitleText);

    screenDraw_element(GLYPHS, ELEMENT_HEADER_BAR, 0, 0.0f, 11.0f, 1.0f, 1.0f, COLOR_WHITE);
    screenDraw_icon(GLYPHS, icon, 312.0f - 0.5f * width, 13.0f, 17.0f, 0, COLOR_WHITE);
    menuDraw_text(title, 330.0f, 13.0f, 13.0f, &pageTitleText, MENU_TEXT_CENTER, 0.0f);
}

typedef struct FooterItem {
    int icon; // 0: the arrows, -1: START
    const char* text;
} FooterItem;

static void drawFooter(const FooterItem* items) {
    f32 x = 196.0f;
    int i;

    screenDraw_element(GLYPHS, ELEMENT_FOOTER, LAST_FRAME, 0.0f, 0.0f, 1.0f, 1.0f, COLOR_WHITE);
    for (i = 0; i < 3; i++) {
        if (items[i].icon == 0) {
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - 24.0f, 425.0f, 16.0f, 3, COLOR_WHITE);
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - 9.0f, 425.0f, 16.0f, 1, COLOR_WHITE);
            x += 5.0f;
        } else if (items[i].icon < 0) {
            x += menuDraw_text("START", x - 8.0f, 425.0f, 9.0f, &selectedLabelText, MENU_TEXT_LEFT, 0.0f);
        } else {
            screenDraw_icon(GLYPHS, items[i].icon, x, 425.0f, 17.0f, 0, COLOR_WHITE);
            x += 13.0f;
        }
        x += menuDraw_text(items[i].text, x, 425.0f, 9.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f) + 22.0f;
    }
}

// The help has one or two lines. An orange note below it moves them up.
static void drawHelp(const char* title, const char* help) {
    char line[HELP_LENGTH];
    int lines = 1;
    int i;
    f32 y;

    for (i = 0; help[i] != '\0'; i++) {
        if (help[i] == '\n') {
            lines++;
        }
    }
    y = (menu.note[0] != '\0' ? 366.0f : 374.0f) - 0.5f * HELP_LINE_PITCH * (lines - 1);
    screenDraw_rect(193.0f, 316.0f, 250.0f, 30.0f, 0x969BB980);
    menuDraw_text(title, 320.0f, 331.0f, 12.0f, &helpTitleText, MENU_TEXT_CENTER, 230.0f);
    for (; lines > 0; lines--) {
        for (i = 0; *help != '\0' && *help != '\n'; i++) {
            line[i] = *help++;
        }
        line[i] = '\0';
        help++;
        menuDraw_text(line, 320.0f, y, 11.0f, &helpText, MENU_TEXT_CENTER, HELP_WIDTH);
        y += HELP_LINE_PITCH;
    }
    if (menu.note[0] != '\0') {
        menuDraw_text(menu.note, 320.0f, 391.0f, 10.0f, &selectedLabelText, MENU_TEXT_CENTER, HELP_WIDTH);
    }
}

static void drawChoices(f32 y, const char* const* names, int count, int chosen, BOOL isEmpty) {
    static const f32 pillWidths[MOD_MOST_CHOICES + 1] = { 0.0f, 200.0f, 124.0f, 106.0f, 78.0f, 62.0f, 44.0f, 44.0f };
    f32 slotWidth = OPTIONS_WIDTH / count;
    f32 pillWidth = pillWidths[count];
    int i;

    for (i = 0; i < count; i++) {
        f32 centerX = OPTIONS_X + slotWidth * (i + 0.5f);

        if (i == chosen) {
            menuDraw_orangePill(centerX - 0.5f * pillWidth, y, pillWidth, 22.0f);
        }
        menuDraw_text(names[i], centerX, y, 9.5f, isEmpty && i == PRESET_LOAD ? &emptyValueText : &menuValueText,
                      MENU_TEXT_CENTER, pillWidth - 10.0f);
    }
}

static void drawSlider(f32 y, int mod) {
    int last = mods_getChoiceCount((MOD)mod) - 1;
    f32 knobX = TRACK_X + TRACK_WIDTH * modSettings[mod] / last;
    char value[4];

    menuDraw_pill(TRACK_X - 5.0f, y, TRACK_WIDTH + 10.0f, 10.0f, 0x0A2250FF);
    menuDraw_orangePill(TRACK_X - 4.0f, y, knobX - TRACK_X + 8.0f, 8.0f);
    screenDraw_icon(GLYPHS, ICON_DISC, knobX, y, 20.0f, 0, 0x14161EFF);
    screenDraw_icon(GLYPHS, ICON_DISC, knobX, y, 17.0f, 0, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_DISC, knobX, y, 9.0f, 0, 0xF08C1EFF);

    if (mod == MOD_INNINGS) {
        appendNumber(value, modSettings[mod] + 1);
    } else if (modSettings[mod] == 0) {
        append(value, "OFF");
    } else {
        appendNumber(value, modSettings[mod]);
    }
    menuDraw_orangePill(SLIDER_VALUE_X, y, SLIDER_VALUE_WIDTH, 22.0f);
    menuDraw_text(value, SLIDER_VALUE_X + 0.5f * SLIDER_VALUE_WIDTH, y, 10.5f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

static void drawPresetsRow(int row, f32 y) {
    static const char* const presetChoices[] = { "LOAD", "SAVE" };
    static const char* const codeChoices[] = { "ENTER A CODE" };
    BOOL isSelected = row == menu.row;

    if (row == PRESETS_ROW_CODE) {
        drawChoices(y, codeChoices, 1, isSelected ? 0 : -1, FALSE);
    } else if (row < MOD_PRESET_SLOT_1) {
        drawChoices(y, presetChoices, 1, isSelected ? 0 : -1, FALSE);
    } else {
        drawChoices(y, presetChoices, 2, isSelected ? menu.column : -1, !mods_isPresetSaved((MOD_PRESET)row));
    }
}

static void drawRow(int row) {
    f32 y = PANEL_Y + 20.0f + row * ROW_PITCH;
    int mod = modPages[menu.page].firstMod + row;
    BOOL isSelected = row == menu.row;
    const char* name;

    if (isSelected) {
        screenDraw_rect(OPTIONS_X, y - 13.0f, OPTIONS_WIDTH, 26.0f, 0xFFFFFF6B);
    } else if (row != 0) {
        screenDraw_rect(OPTIONS_X, y - 15.5f, OPTIONS_WIDTH, 1.0f, 0x14285A59);
    }
    if (menu.page != MOD_PAGE_PRESETS) {
        name = modTexts[mod].name;
    } else if (row == PRESETS_ROW_CODE) {
        name = "Share Code";
    } else {
        name = getPresetName(row);
    }
    menuDraw_text(name, 72.0f, y, 11.5f, isSelected ? &selectedLabelText : &labelText, MENU_TEXT_LEFT, 118.0f);

    if (menu.page == MOD_PAGE_PRESETS) {
        drawPresetsRow(row, y);
    } else if (MOD_IS_SLIDER(mod)) {
        drawSlider(y, mod);
    } else {
        drawChoices(y, modTexts[mod].choices, mods_getChoiceCount((MOD)mod), modSettings[mod], FALSE);
    }
}

static void drawPresetsHelp(void) {
    char help[80];
    const u8* settings = modSettings;
    const char* title = "Share Code";

    if (menu.row == PRESETS_ROW_CODE) {
        append(help, "Your setup's code is below. Enter one to load it.");
    } else {
        title = getPresetName(menu.row);
        if (!mods_isPresetSaved((MOD_PRESET)menu.row)) {
            menu.note[0] = '\0';
            drawHelp(title, "Empty. Pick SAVE to keep your setup here.");
            return;
        }
        settings = mods_getPreset((MOD_PRESET)menu.row);
        describeSettings(help, settings);
    }
    modCodes_make(settings, append(menu.note, "Code  "));
    drawHelp(title, menu.message != NULL ? menu.message : help);
}

static void drawModHelp(void) {
    int mod = modPages[menu.page].firstMod + menu.row;
    char help[HELP_LENGTH];
    char* end;

    if (mod == MOD_INNINGS) {
        end = appendInnings(append(help, "A game has "), modSettings);
        append(end, ".\nIf it's tied after that, it goes to extra innings.");
    } else if (mod == MOD_MERCY && modSettings[mod] != 0) {
        end = appendRuns(append(help, "The game ends early when a team is ahead by "), modSettings);
        append(end, "\nat the end of an inning, or when the home team gets there.");
    } else if (mod == MOD_MERCY) {
        append(help, "The game never ends early,\nno matter how many runs a team is ahead by.");
    } else {
        append(help, modTexts[mod].help[modSettings[mod]]);
    }
    drawHelp(modTexts[mod].name, help);
}

static void drawPage(void) {
    static const FooterItem footer[] = { { 0, "Change" }, { ICON_A, "Select" }, { ICON_B, "Back" } };
    int rows = getRowCount();
    int i;

    drawHeader(modPages[menu.page].name, modPages[menu.page].icon);
    screenDraw_icon(GLYPHS, ICON_L, 40.0f, 15.0f, 24.0f, 0, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_R, 600.0f, 15.0f, 24.0f, 0, COLOR_WHITE);
    screenDraw_element(GLYPHS, ELEMENT_RULES_PANEL, LAST_FRAME, PANEL_X, PANEL_Y, 1.0f, (rows * ROW_PITCH + 10.0f) / PANEL_ELEMENT_HEIGHT, COLOR_WHITE);
    for (i = 0; i < rows; i++) {
        drawRow(i);
    }
    drawFooter(footer);
    if (menu.page == MOD_PAGE_PRESETS) {
        drawPresetsHelp();
    } else {
        drawModHelp();
    }
}

static void drawKeyboardView(void) {
    static const FooterItem footer[] = { { ICON_A, "Type" }, { ICON_B, "Delete" }, { -1, "Done" } };

    drawHeader(menu.keyboard == MENU_KEYBOARD_NAME ? "Name Your Preset" : "Enter a Code", modPages[MOD_PAGE_PRESETS].icon);
    menuKeyboard_draw();
    drawFooter(footer);
    if (menu.keyboard == MENU_KEYBOARD_NAME) {
        drawHelp("Name", "Your setup is saved under this name.");
    } else {
        drawHelp("Code", "Type a code to load the setup behind it.");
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
        addGraphicsElementToScene(currentDrawingItem, currentDrawingItem->state ? homeBackground : pageBackground);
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
