#include "menus/mods_menu/profile_delete.h"
#include "main/mods/achievements.h"
#include "main/mods/card_sharing.h"
#include "main/mods/menu_frame.h"
#include "main/mods/profiles.h"
#include "main/mods/resume_game.h"
#include "main/mods/season_store.h"
#include "main/mods/tournament.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/profile_switch.h"
#include "menus/mods_menu/season.h"
#include "string.h"

#define ICON_TEAMS 30

#define WINDOW_WIDTH 330.0f
#define WINDOW_X (320.0f - 0.5f * WINDOW_WIDTH)
#define WINDOW_CENTER_Y 183.0f
#define ROW_PITCH 23.0f
#define ANSWER_PITCH 31.0f
#define ANSWER_WIDTH 220.0f
#define BAR_WIDTH 250.0f

#define HOLD_FRAMES 180 // three seconds
#define TICK_FRAMES 30

#define TEXT_LENGTH 128

typedef enum _DELETE_STEP {
    DELETE_STEP_CONTENTS,
    DELETE_STEP_SURE,
    DELETE_STEP_NAME,
    DELETE_STEP_HOLD,
    DELETE_STEP_COUNT,
} DELETE_STEP;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static DELETE_STEP step;
static int profile;
static BOOL isGoingOn; // the chosen answer. The other one keeps the profile
static BOOL isWrongName;
static BOOL isHolding; // since a press in this step
static int held; // in frames

// ---- The steps ----

static void setStep(DELETE_STEP newStep) {
    step = newStep;
    isGoingOn = FALSE;
    isWrongName = FALSE;
    isHolding = FALSE;
    held = 0;
    if (step == DELETE_STEP_NAME) {
        menuKeyboard_open(MENU_KEYBOARD_NAME, "");
    }
    playModsMenuSound(MENU_SFX_OPEN);
}

void profileDelete_open(int opened) {
    profile = opened;
    setStep(DELETE_STEP_CONTENTS);
}

BOOL profileDelete_isWholePage(void) {
    return step == DELETE_STEP_NAME;
}

// Spaces at the end of a name can't be seen, so they don't count.
static BOOL isSameName(const char* typed, const char* name) {
    int typedLength = strlen(typed);
    int length = strlen(name);

    while (typedLength > 0 && typed[typedLength - 1] == ' ') {
        typedLength--;
    }
    while (length > 0 && name[length - 1] == ' ') {
        length--;
    }
    return typedLength == length && strncmp(typed, name, length) == 0;
}

// Someone new can get its place, and mustn't get its teams and games too.
static void dropFromGames(void) {
    int i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (profiles_getPicked(i) == profile) {
            profiles_pick(i, PROFILE_NONE);
        }
        if (unfinishedGame.pickedProfiles[i] == profile) {
            unfinishedGame.pickedProfiles[i] = PROFILE_NONE;
        }
    }
    for (i = 0; i < tournament.teamCount; i++) {
        if (tournament.teams[i].owner == profile + 1) {
            tournament.teams[i].owner = 0;
            tournament_noteChange();
        }
    }
    season_dropProfile(profile);
}

static PROFILE_DELETE updateAnswer(const controllerInputStruct* input) {
    if (input->processedInput & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        isGoingOn = !isGoingOn;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (input->newInput & INPUT_BUTTON_A) {
        if (!isGoingOn) {
            playModsMenuSound(MENU_SFX_CONFIRM);
            return PROFILE_DELETE_KEPT;
        }
        setStep((DELETE_STEP)(step + 1));
    }
    return PROFILE_DELETE_OPEN;
}

static PROFILE_DELETE updateName(const controllerInputStruct* input) {
    if (input->newInput != 0) {
        isWrongName = FALSE;
    }
    switch (menuKeyboard_updateInput(input->newInput, input->processedInput)) {
        case MENU_KEYBOARD_OPEN:
            break;
        case MENU_KEYBOARD_CANCELLED:
            return PROFILE_DELETE_KEPT;
        case MENU_KEYBOARD_DONE:
            if (isSameName(menuKeyboard_getText(), profiles_getName(profile))) {
                setStep(DELETE_STEP_HOLD);
            } else {
                menuKeyboard_open(MENU_KEYBOARD_NAME, "");
                isWrongName = TRUE;
                playModsMenuSound(MENU_SFX_DENIED);
            }
            break;
    }
    return PROFILE_DELETE_OPEN;
}

static PROFILE_DELETE updateHold(const controllerInputStruct* input) {
    if (input->newInput & INPUT_BUTTON_A) {
        isHolding = TRUE;
    } else if (!(input->currentHeldInput & INPUT_BUTTON_A)) {
        isHolding = FALSE;
    }
    if (!isHolding) {
        held = 0;
        return PROFILE_DELETE_OPEN;
    }
    if (held % TICK_FRAMES == 0) {
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    if (++held < HOLD_FRAMES) {
        return PROFILE_DELETE_OPEN;
    }
    dropFromGames();
    profiles_erase(profile);
    playModsMenuSound(MENU_SFX_CONFIRM);
    return PROFILE_DELETE_DONE;
}

PROFILE_DELETE profileDelete_update(const controllerInputStruct* input) {
    if (step == DELETE_STEP_NAME) {
        return updateName(input); // where B takes away a letter first
    }
    if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        return PROFILE_DELETE_KEPT;
    }
    return step == DELETE_STEP_HOLD ? updateHold(input) : updateAnswer(input);
}

// ---- Drawing ----

static char* writeStep(char* text) {
    text = menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Step "), step + 1), " of ");
    return menuFrame_writeNumber(text, DELETE_STEP_COUNT);
}

// Returns where its contents begin.
static f32 drawWindow(f32 contentHeight) {
    f32 height = MENU_WINDOW_TOP + MENU_WINDOW_BOTTOM + contentHeight;
    f32 top = WINDOW_CENTER_Y - 0.5f * height;
    char text[TEXT_LENGTH];

    screenDraw_rect(0.0f, 38.0f, 640.0f, 376.0f, 0x000A1E90);
    menuDraw_window(WINDOW_X, top, WINDOW_WIDTH, height);
    menuFrame_append(menuFrame_append(text, "Delete "), profiles_getName(profile));
    menuDraw_text(text, WINDOW_X + 22.0f, top + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 200.0f);
    writeStep(text);
    menuDraw_text(text, WINDOW_X + WINDOW_WIDTH - 22.0f, top + 15.0f, 9.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    return top + MENU_WINDOW_TOP;
}

static void drawAnswers(f32 y, const char* goOn) {
    f32 x = 320.0f - 0.5f * ANSWER_WIDTH;

    y += 0.5f * ANSWER_PITCH;
    menuDraw_orangePill(x, y + ANSWER_PITCH * isGoingOn, ANSWER_WIDTH, 25.0f);
    menuDraw_text("Keep", 320.0f, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, ANSWER_WIDTH - 20.0f);
    menuDraw_text(goOn, 320.0f, y + ANSWER_PITCH, 12.0f, &menuValueText, MENU_TEXT_CENTER, ANSWER_WIDTH - 20.0f);
}

static void drawContents(void) {
    static const char* const names[] = { "Won-Lost", "Achievements", "Ultimate Team Cards", "Unopened Packs", "Dust" };
    char values[ARRAY_COUNT(names)][16];
    f32 top = drawWindow(ROW_PITCH * ARRAY_COUNT(names) + 2.0f * ANSWER_PITCH + 10.0f);
    int i;

    menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(values[0], profiles[profile].wins), "-"),
                          profiles[profile].losses);
    menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(values[1], achievements_count(profile)), " of "),
                          ACHIEVEMENT_COUNT);
    menuFrame_writeNumber(values[2], ultimateTeam_countForTeam(profile));
    menuFrame_writeNumber(values[3], ultimateTeam_getPacks(profile));
    menuFrame_writeNumber(values[4], ultimateTeam_getDust(profile));
    for (i = 0; i < ARRAY_COUNT(names); i++) {
        f32 y = top + ROW_PITCH * (i + 0.5f);

        if (i % 2 == 0) {
            screenDraw_rect(WINDOW_X + MENU_WINDOW_SIDE, y - 0.5f * ROW_PITCH, WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE,
                            ROW_PITCH, MENU_WINDOW_STRIPE);
        }
        menuDraw_text(names[i], WINDOW_X + 30.0f, y, 11.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
        menuDraw_text(values[i], WINDOW_X + WINDOW_WIDTH - 30.0f, y, 11.0f, &menuSelectedText, MENU_TEXT_RIGHT, 0.0f);
    }
    drawAnswers(top + ROW_PITCH * ARRAY_COUNT(names) + 6.0f, "Go On");
}

static BOOL isPlayed(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (profileSwitch_isPluggedIn(port) && profiles_getPicked(port) == profile) {
            return TRUE;
        }
    }
    return FALSE;
}

static void drawHold(void) {
    f32 y = drawWindow(56.0f) + 26.0f;
    f32 x = 320.0f - 0.5f * BAR_WIDTH;

    screenDraw_rect(x, y - 9.0f, BAR_WIDTH, 18.0f, 0x0A1C44E0);
    screenDraw_rect(x, y - 9.0f, BAR_WIDTH * held / HOLD_FRAMES, 18.0f, 0xE03A20FF);
    menuDraw_text("Hold A", 320.0f, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

static void drawName(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Back" }, { FOOTER_START, "Done" } };
    char title[TEXT_LENGTH];
    char text[TEXT_LENGTH];

    menuFrame_append(menuFrame_append(menuFrame_append(title, "Delete "), profiles_getName(profile)), " - ");
    writeStep(title + strlen(title));
    menuFrame_drawHeader(title, ICON_TEAMS);
    menuKeyboard_draw();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_append(menuFrame_append(text, "Type "), profiles_getName(profile));
    menuFrame_drawHelp(text, "Type the name of the profile, then press START.",
                       isWrongName ? "That isn't its name. Nothing was deleted." : "");
}

void profileDelete_draw(void) {
    static const FooterItem answerFooter[] = { { FOOTER_UP_DOWN, "Move" }, { FOOTER_A, "Choose" }, { FOOTER_B, "Keep" } };
    static const FooterItem holdFooter[] = { { FOOTER_A, "Hold to Delete" }, { FOOTER_B, "Keep" } };

    switch (step) {
        case DELETE_STEP_CONTENTS:
            drawContents();
            menuFrame_drawHelp("All of This Goes",
                               "The name, all lifetime stats and records and\nthe Ultimate Team get deleted too.",
                               isPlayed() ? "Someone is playing as this profile right now." : "");
            break;
        case DELETE_STEP_SURE:
            drawAnswers(drawWindow(2.0f * ANSWER_PITCH + 4.0f), "Yes, Delete");
            menuFrame_drawHelp("Are You Sure",
                               "Nobody can bring it back. Its team in a season or a\ntournament goes on as a guest's.",
                               cardSharing_isUsed() ? "Its games on other memory cards stay there." : "");
            break;
        case DELETE_STEP_NAME:
            drawName();
            return;
        case DELETE_STEP_HOLD:
            drawHold();
            menuFrame_drawHelp("Last Step", "Hold A for three seconds to delete the profile.\nLet go to stop.", "");
            menuFrame_drawFooter(holdFooter, ARRAY_COUNT(holdFooter));
            return;
    }
    menuFrame_drawFooter(answerFooter, ARRAY_COUNT(answerFooter));
}
