#include "menus/mods_menu/hub_menu.h"
#include "main/mods/menu_draw.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"

const ButtonPicture moreModesPicture = {
    "More Modes", { "Challenge, Toy Field,", "Minigames and Practice." }, RED_TITLE, 151, 28, 88, 108,
};

const ButtonPicture profilesPicture = {
    "Profiles", { "Your name, stats, saved teams,", "memory cards and records." }, BLUE_TITLE, 134, 25, 91, 0,
};

static const ButtonPicture challengePicture = {
    "Challenge", { "Play against rivals and win", "their players for your team." }, RED_TITLE, 135, PREVIEW_CHALLENGE, NO_CHARACTER, 0,
};

static const ButtonPicture toyFieldPicture = {
    "Toy Field", { "Bat, pitch and collect coins", "with up to 4 players." }, BLUE_TITLE, 397, PREVIEW_TOY_FIELD, NO_CHARACTER, 0,
};

static const ButtonPicture minigamesPicture = {
    "Minigames", { "Short games for", "up to 4 players." }, ORANGE_TITLE, 32, PREVIEW_MINIGAMES, NO_CHARACTER, 0,
};

static const ButtonPicture practicePicture = {
    "Practice", { "Try any play in the lab, or", "learn the game in lessons." }, GREEN_TITLE, 226, PREVIEW_PRACTICE, NO_CHARACTER, 0,
};

static const ButtonPicture listPicture = {
    "Players", { "Make a profile, choose who", "you play as, rename or delete." }, BLUE_TITLE, 133, 25, 91, 0,
};

static const ButtonPicture statsPicture = {
    "Stats", { "Lifetime stats, and records", "against the other players." }, RED_TITLE, 226, 38, NO_CHARACTER, 0,
};

static const ButtonPicture achievementsPicture = {
    "Achievements", { "See what you have achieved", "and what is left to do." }, YELLOW_TITLE, 135, 41, 86, 60,
};

static const ButtonPicture savedTeamsPicture = {
    "Saved Teams", { "Look at the teams you saved,", "rename or delete them." }, GREEN_TITLE, 30, 42, 96, 100,
};

static const ButtonPicture memoryCardsPicture = {
    "Memory Cards", { "Share games with a friend's", "card, or move a season." }, PURPLE_TITLE, 50, 27, 87, 0,
};

static const ButtonPicture recordsPicture = {
    "Records", { "The game's own records", "of all players together." }, ORANGE_TITLE, 31, PREVIEW_RECORDS, NO_CHARACTER, 0,
};

static const ButtonPicture* const moreModesButtons[] = {
    &challengePicture,
    &toyFieldPicture,
    &minigamesPicture,
    &practicePicture,
};

static const ButtonPicture* const profilesButtons[] = {
    &listPicture, &statsPicture, &achievementsPicture, &savedTeamsPicture, &memoryCardsPicture, &recordsPicture,
};

typedef struct HubPage {
    const char* title;
    const ButtonPicture* const* buttons;
    u8 count;
    u8 firstResult; // of the first button. The others follow it
} HubPage;

static const HubPage hubPages[HUB_COUNT] = {
    { "More Modes", moreModesButtons, ARRAY_COUNT(moreModesButtons), HUB_RESULT_CHALLENGE },
    { "Profiles", profilesButtons, ARRAY_COUNT(profilesButtons), HUB_RESULT_PROFILES },
};

typedef enum _HUB_STEP { HUB_STEP_ENTER, HUB_STEP_OPEN, HUB_STEP_INPUT, HUB_STEP_LEAVE } HUB_STEP;

static HUB_STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static HUB shownHub;
static u8 selected[HUB_COUNT];
static ButtonPage page;
static HUB_RESULT result;
static BOOL isReturning;

static void updateInput(void) {
    const controllerInputStruct* input = &Static_Stats_Tables.controllerInputs[0];
    BOOL isChosen = (input->newInput & INPUT_BUTTON_A) != 0;

    if (isChosen || (input->newInput & INPUT_BUTTON_B)) {
        if (isChosen) {
            buttonPage_press(&page);
            result = (HUB_RESULT)(hubPages[shownHub].firstResult + page.selected);
        }
        isReturning = isChosen;
        playModsMenuSound(isChosen ? MENU_SFX_CONFIRM : MENU_SFX_CANCEL);
        changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
        step = HUB_STEP_LEAVE;
    } else if (input->processedInput & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        buttonPage_move(&page, (input->processedInput & INPUT_BUTTON_UP) ? -1 : 1);
        selected[shownHub] = page.selected;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void drawTask(void) {
    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    buttonPage_draw(&page, "");
}

static void updateBackgroundTask(void) {
    if (isClosing) {
        removeGraphicsElementFromScene(currentDrawingItem);
        removeCurrentDrawingItem();
    }
}

static void openBackgroundTask(void) {
    addGraphicsElementToScene(currentDrawingItem, buttonPage_background);
    currentDrawingItem->func = updateBackgroundTask;
}

void hubMenuScreen(void) {
    const HubPage* hub = &hubPages[shownHub];

    switch (step) {
        case HUB_STEP_ENTER:
            if (sceneTransition.covered) {
                step = HUB_STEP_OPEN;
            }
            break;
        case HUB_STEP_OPEN:
            isClosing = FALSE;
            buttonPage_open(&page, hub->title, hub->buttons, hub->count, selected[shownHub]);
            menuDraw_init();
            insertSceneTask(openBackgroundTask, 0x3000);
            insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            step = HUB_STEP_INPUT;
            break;
        case HUB_STEP_INPUT:
            if (sceneTransition.state == SCENE_TRANSITION_NONE) {
                updateInput();
            }
            break;
        case HUB_STEP_LEAVE:
            if (sceneTransition.covered) {
                isClosing = TRUE;
                step = HUB_STEP_ENTER;
                changeScreenVariables(MENU_SCREEN_MAIN_MENU);
            }
            break;
    }
}

void hubMenu_open(HUB hub) {
    shownHub = hub;
    result = HUB_RESULT_NONE;
}

HUB_RESULT hubMenu_takeResult(void) {
    HUB_RESULT taken = result;

    result = HUB_RESULT_NONE;
    return taken;
}

BOOL hubMenu_isReturning(void) {
    BOOL isIt = isReturning;

    isReturning = FALSE;
    return isIt;
}
