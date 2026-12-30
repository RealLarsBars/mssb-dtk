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
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mod_codes.h"
#include "menus/mods_menu/stat_editor.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define ICON_DISC 232 // of GLYPHS

#define HELP_LENGTH 128
#define ROW_PITCH 30.0f
#define CHANGED_MARK_X 65.5f // left of a row's name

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
    ButtonPage home;   // MOD_PAGE_* is selected
    int row;           // of the page
    int column;        // LOAD or SAVE of the Presets page
    const char* message; // instead of the row's help
    char note[80];     // below the help, in orange
} ModsMenu;

static ModsMenu menu;
static BOOL isFromPlayBall;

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

// How many of a page's mods aren't the way they are in a normal game.
static int countChanged(int page) {
    int changed = 0;
    int i;

    for (i = 0; i < modPages[page].count; i++) {
        changed += modSettings[modPages[page].mods[i]] != mods_getNormalChoice((MOD)modPages[page].mods[i]);
    }
    return changed;
}

void modsMenu_describeRules(char* out) {
    int changed = 0;
    int i;

    for (i = 0; i < MOD_COUNT; i++) {
        if (i != MOD_INNINGS && i != MOD_MERCY && i != MOD_SERIES && modSettings[i] != mods_getNormalChoice((MOD)i)) {
            changed++;
        }
    }
    out = appendInnings(out, modSettings);
    if (modSettings[MOD_MERCY] != 0) {
        out = menuFrame_writeNumber(menuFrame_append(out, ", mercy at "), modSettings[MOD_MERCY]);
    } else {
        out = menuFrame_append(out, ", no mercy rule");
    }
    if (changed != 0) {
        menuFrame_append(menuFrame_writeNumber(menuFrame_append(out, ", "), changed), " changed");
    }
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

// The Players page has one more row, which opens the stat editor.
static int getRowCount(void) {
    switch (menu.home.selected) {
    case MOD_PAGE_PRESETS:
        return PRESETS_ROW_COUNT;
    case MOD_PAGE_PLAYERS:
        return modPages[MOD_PAGE_PLAYERS].count + 1;
    default:
        return modPages[menu.home.selected].count;
    }
}

// The mod of a row, or MOD_NONE.
static int getMod(int row) {
    const ModPage* page = &modPages[menu.home.selected];

    return row < page->count ? page->mods[row] : MOD_NONE;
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
    buttonPage_move(&menu.home, step);
    menu.row = 0;
    menu.column = 0;
    clearMessage();
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void openStats(void) {
    statEditor_open();
    playModsMenuSound(MENU_SFX_OPEN);
    goToView(MODS_VIEW_STATS);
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
    } else if (menu.home.selected == MOD_PAGE_PRESETS) {
        if (pressed & INPUT_BUTTON_A) {
            pressPresetsRow();
        } else if (step != 0 && menu.column != (step > 0) && menu.row >= MOD_PRESET_SLOT_1 && menu.row != PRESETS_ROW_CODE) {
            menu.column = step > 0 ? PRESET_SAVE : PRESET_LOAD;
            clearMessage();
            playModsMenuSound(MENU_SFX_CURSOR);
        }
    } else {
        int mod = getMod(menu.row);

        if (mod == MOD_NONE) {
            if (pressed & INPUT_BUTTON_A) {
                openStats();
            }
        } else if (pressed & INPUT_BUTTON_Y) {
            if (modSettings[mod] != mods_getNormalChoice((MOD)mod)) {
                changeMod(mod, mods_getNormalChoice((MOD)mod));
            }
        } else if (pressed & INPUT_BUTTON_A) {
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
        buttonPage_press(&menu.home);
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

static void drawHome(void) {
    int changed = countChanged(menu.home.selected);
    char tag[24];

    tag[0] = '\0';
    if (changed != 0) {
        menuFrame_append(menuFrame_writeNumber(tag, changed), " changed");
    }
    buttonPage_draw(&menu.home, tag);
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
    static const char* const editorChoices[] = { "OPEN" };
    f32 y = MENU_PANEL_Y + 20.0f + row * ROW_PITCH;
    int mod = getMod(row);
    const char* name;

    if (menu.home.selected != MOD_PAGE_PRESETS) {
        name = mod == MOD_NONE ? "Edit Stats" : modTexts[mod].name;
    } else if (row == PRESETS_ROW_CODE) {
        name = "Share Code";
    } else {
        name = getPresetName(row);
    }
    menuFrame_drawRow(name, y, row == 0, row == menu.row);
    if (menu.home.selected == MOD_PAGE_PRESETS) {
        drawPresetsRow(row, y);
        return;
    }
    if (mod == MOD_NONE) {
        menuFrame_drawChoices(y, editorChoices, 1, row == menu.row ? 0 : -1, FALSE);
        return;
    }
    if (modSettings[mod] != mods_getNormalChoice((MOD)mod)) {
        screenDraw_icon(GLYPHS, ICON_DISC, CHANGED_MARK_X, y, 7.0f, 0, 0xF08C1EFF);
    }
    if (MOD_IS_SLIDER(mod)) {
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

// What a changed mod was, and how to get that back.
static void writeNormal(char* note, int mod) {
    int normal = mods_getNormalChoice((MOD)mod);

    note = menuFrame_append(note, "Changed. Y puts it back to ");
    if (!MOD_IS_SLIDER(mod)) {
        note = menuFrame_append(note, modTexts[mod].choices[normal]);
    } else {
        note = menuFrame_writeNumber(note, mod == MOD_INNINGS ? normal + 1 : normal);
    }
    menuFrame_append(note, ".");
}

static void drawModHelp(void) {
    int mod = getMod(menu.row);
    char help[HELP_LENGTH];
    char note[HELP_LENGTH];
    char* end;

    if (mod == MOD_NONE) {
        menuFrame_drawHelp("Edit Stats", "Change how well each character bats, pitches, fields\nand runs, and who they get along with.", "");
        return;
    }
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
    if (menu.note[0] != '\0') {
        strcpy(note, menu.note);
    } else if (modSettings[mod] != mods_getNormalChoice((MOD)mod)) {
        writeNormal(note, mod);
    } else {
        note[0] = '\0';
    }
    menuFrame_drawHelp(modTexts[mod].name, help, note);
}

static void drawPage(void) {
    static const FooterItem footer[] = {
        { FOOTER_UP_DOWN, "Move" }, { FOOTER_ARROWS, "Change" }, { FOOTER_B, "Back" }, { FOOTER_Y, "Normal" },
    };
    static const FooterItem openFooter[] = { { FOOTER_UP_DOWN, "Move" }, { FOOTER_A, "Open" }, { FOOTER_B, "Back" } };
    static const FooterItem presetsFooter[] = {
        { FOOTER_UP_DOWN, "Move" }, { FOOTER_ARROWS, "Load or Save" }, { FOOTER_A, "Select" }, { FOOTER_B, "Back" }
    };
    const ButtonPicture* picture = &modPages[menu.home.selected].picture;
    int mod = getMod(menu.row);
    int rows = getRowCount();
    int i;

    menuFrame_drawHeader(picture->name, picture->icon);
    menuFrame_drawPageArrows();
    menuFrame_drawPanel(rows * ROW_PITCH + 10.0f);
    for (i = 0; i < rows; i++) {
        drawRow(i);
    }
    if (menu.home.selected == MOD_PAGE_PRESETS) {
        menuFrame_drawFooter(presetsFooter, ARRAY_COUNT(presetsFooter));
        drawPresetsHelp();
    } else if (mod == MOD_NONE) {
        menuFrame_drawFooter(openFooter, ARRAY_COUNT(openFooter));
        drawModHelp();
    } else {
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer) - (modSettings[mod] == mods_getNormalChoice((MOD)mod)));
        drawModHelp();
    }
}

static void drawKeyboardView(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    menuFrame_drawHeader(menu.keyboard == MENU_KEYBOARD_NAME ? "Name Your Preset" : "Enter a Code", modPages[MOD_PAGE_PRESETS].picture.icon);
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

static void drawTask(void) {
    if (menu.isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    drawMenu();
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
        addGraphicsElementToScene(currentDrawingItem, currentDrawingItem->state ? buttonPage_background : menuFrame_background);
    }
}

static void openBackgroundTask(void) {
    addGraphicsElementToScene(currentDrawingItem, buttonPage_background);
    currentDrawingItem->state = TRUE;
    currentDrawingItem->func = updateBackgroundTask;
}

// ---- The screen ----

void modsMenu_openForPlayBall(void) {
    isFromPlayBall = TRUE;
}

void modsMenuScreen(void) {
    static const ButtonPicture* pictures[MOD_PAGE_COUNT];
    controllerInputStruct* input = &Static_Stats_Tables.controllerInputs[0];
    int i;

    switch (menu.step) {
    case MODS_STEP_ENTER:
        if (sceneTransition.covered) {
            menu.step = MODS_STEP_OPEN;
        }
        break;
    case MODS_STEP_OPEN:
        memset(&menu, 0, sizeof(menu));
        for (i = 0; i < MOD_PAGE_COUNT; i++) {
            pictures[i] = &modPages[i].picture;
        }
        buttonPage_open(&menu.home, isFromPlayBall ? "Rules" : "Mods", pictures, MOD_PAGE_COUNT, isFromPlayBall ? MOD_PAGE_RULES : 0);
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
            buttonPage_open(&menu.home, menu.home.title, menu.home.buttons, menu.home.count, menu.home.selected);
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
            Static_Stats_Tables.gameSettingsInitialized = 0; // the last page before a game starts with these rules
            changeScreenVariables(isFromPlayBall ? MENU_SCREEN_SIDES : MENU_SCREEN_MAIN_MENU);
            isFromPlayBall = FALSE;
        }
        break;
    }
}
