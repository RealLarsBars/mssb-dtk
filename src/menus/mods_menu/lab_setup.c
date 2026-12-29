#include "menus/mods_menu/lab_setup.h"
#include "main/frontend/game_settings_init.h"
#include "main/frontend/game_settings_screen.h"
#include "main/frontend/mb_subfunc.h"
#include "main/frontend/start_game.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/new_parks.h"
#include "main/mods/practice_lab.h"
#include "main/mods/saved_teams.h"
#include "main/mods/stadium_names.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/rematch_teams.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

enum {
    ICON_FIELDING = 31,
    PICTURE_FACES = 153, // + CHAR_ID
    ICON_ARROW_UP = 346,
};

#define ROW_PITCH 44.0f
#define FIRST_ROW_Y (MENU_PANEL_Y + 34.0f)
#define VALUE_X 370.0f
#define ARROW_DISTANCE 130.0f
#define FACE_DISTANCE 98.0f

typedef enum _ROW { ROW_KIND, ROW_BATTER, ROW_PITCHER, ROW_STADIUM, ROW_COUNT } ROW;

typedef enum _STEP { STEP_ENTER, STEP_OPEN, STEP_INPUT, STEP_LEAVE } STEP;

static STEP step;
static LAB_RESULT result;
static BOOL isClosing;
static BOOL isLessons;
static int row;

// ---- The match ----

static SavedPlayer* findAt(SavedTeam* team, int position) {
    int i = 0;

    while (i < PLAYERS_PER_TEAM - 1 && team->players[i].position != position) {
        i++;
    }
    return &team->players[i];
}

static SavedPlayer* findCharacter(SavedTeam* team, int character) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (team->players[i].character == character) {
            return &team->players[i];
        }
    }
    return NULL;
}

// Puts a character in the place of `player`, who takes theirs if they are on the team already.
static void putCharacter(SavedTeam* team, SavedPlayer* player, int character) {
    const CharacterStats* stats =
        &Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW];
    SavedPlayer* other = findCharacter(team, character);
    int captain = SAVED_TEAM_CAPTAIN(team);
    int i;

    if (other != NULL) {
        SavedPlayer copy = *player;

        player->character = other->character;
        player->hands = other->hands;
        player->isSuperstar = other->isSuperstar;
        other->character = copy.character;
        other->hands = copy.hands;
        other->isSuperstar = copy.isSuperstar;
    } else {
        player->character = character;
        player->hands = stats->stats.BattingStance + stats->stats.FieldingArm * 2;
        player->isSuperstar = FALSE;
    }
    team->captain = SAVED_TEAM_WITHOUT + captain;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (team->players[i].character == captain) {
            team->captain = i;
        }
    }
}

static void prepareMatch(void) {
    SavedTeam teams[TEAMS_PER_GAME];
    int team;

    practiceLab.batter = 1;
    matchTeams_draftAnyone();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        savedTeams_copyFromLineup(&teams[team], team, "");
    }
    putCharacter(&teams[0], &teams[0].players[0], practiceLab.batterCharacter);
    putCharacter(&teams[1], findAt(&teams[1], FIELDING_POSITION_PITCHER), practiceLab.pitcherCharacter);
    matchTeams_use(&teams[0], &teams[1]);
    g_d_GameSettings.GameModeSelected = GAME_TYPE_EXHIBITION_GAME;
    g_d_GameSettings.p2_CPU_match_code = P2_CPU_CODE_1_PLAYER_GAME;
    Static_Stats_Tables.playerNumberByPort[0] = 0;
    setPortOfEachPlayer();
    if (practiceLab.stadium == (u8)STADIUM_RANDOM) {
        selectRandomStadium();
    } else {
        newParks_choose(practiceLab.stadium);
    }
    // The rules of the Mods menu
    Static_Stats_Tables.gameSettingsInitialized = FALSE;
    initGameSettingsScreenState();
    gameSettings.step = GAME_SETTINGS_STEP_STADIUM_SELECT; // that screen isn't open
    applyGameSettings();
    g_d_GameSettings.home_AwaySetting = 0;
}

// ---- Input ----

static void leave(LAB_RESULT newResult) {
    result = newResult;
    step = STEP_LEAVE;
    playModsMenuSound(newResult == LAB_RESULT_NONE ? MENU_SFX_CANCEL : MENU_SFX_CONFIRM);
    changeScene(newResult == LAB_RESULT_NONE ? SCENE_TRANSITION_FADE_OUT : SCENE_TRANSITION_TO_MATCH,
                MENU_SCENE_DURATION);
}

static void changeCharacter(u8* character, int direction) {
    *character = (*character + NUM_CHOOSABLE_CHARACTERS + direction) % NUM_CHOOSABLE_CHARACTERS;
}

static void changeRow(int direction) {
    switch (row) {
        case ROW_KIND:
            if (isLessons == (direction > 0)) {
                return;
            }
            isLessons = direction > 0;
            break;
        case ROW_BATTER:
            changeCharacter(&practiceLab.batterCharacter, direction);
            break;
        case ROW_PITCHER:
            changeCharacter(&practiceLab.pitcherCharacter, direction);
            break;
        case ROW_STADIUM:
            practiceLab.stadium = stadiumNames_getNext((s8)practiceLab.stadium, direction);
            break;
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void updateInput(void) {
    u16 pressed = Static_Stats_Tables.controllerInputs[0].newInput;
    u16 repeated = Static_Stats_Tables.controllerInputs[0].processedInput;
    int count = isLessons ? 1 : ROW_COUNT;

    if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        leave(isLessons ? LAB_RESULT_LESSONS : LAB_RESULT_LAB);
    } else if (pressed & INPUT_BUTTON_B) {
        leave(LAB_RESULT_NONE);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        if (count > 1) {
            row = (row + ((repeated & INPUT_BUTTON_UP) ? count - 1 : 1)) % count;
            playModsMenuSound(MENU_SFX_CURSOR);
        }
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        changeRow((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
    }
}

// ---- Drawing ----

static void drawPicked(f32 y, const char* name, int character, BOOL isSelected) {
    if (isSelected) {
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, VALUE_X - ARROW_DISTANCE, y, 16.0f, 3, COLOR_WHITE);
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, VALUE_X + ARROW_DISTANCE, y, 16.0f, 1, COLOR_WHITE);
    }
    if (character != CHAR_ID_NONE) {
        screenDraw_icon(GLYPHS, PICTURE_FACES + character, VALUE_X - FACE_DISTANCE, y, 30.0f, 0, COLOR_WHITE);
        menuDraw_text(name, VALUE_X + 10.0f, y, 10.5f, &menuValueText, MENU_TEXT_CENTER, 170.0f);
    } else {
        menuDraw_text(name, VALUE_X, y, 10.5f, &menuValueText, MENU_TEXT_CENTER, 230.0f);
    }
}

static void drawRow(int i) {
    static const char* const names[ROW_COUNT] = { "Practice", "Batter", "Pitcher", "Stadium" };
    static const char* const kinds[] = { "THE LAB", "LESSONS" };
    f32 y = FIRST_ROW_Y + ROW_PITCH * i;
    BOOL isSelected = i == row;

    menuFrame_drawRow(names[i], y, i == 0, isSelected);
    switch (i) {
        case ROW_KIND:
            menuFrame_drawChoices(y, kinds, ARRAY_COUNT(kinds), isLessons, FALSE);
            break;
        case ROW_BATTER:
            drawPicked(y, characterNames[practiceLab.batterCharacter], practiceLab.batterCharacter, isSelected);
            break;
        case ROW_PITCHER:
            drawPicked(y, characterNames[practiceLab.pitcherCharacter], practiceLab.pitcherCharacter, isSelected);
            break;
        default:
            drawPicked(y, stadiumNames_get((s8)practiceLab.stadium), CHAR_ID_NONE, isSelected);
            break;
    }
}

static void drawHelp(void) {
    switch (row) {
        case ROW_BATTER:
            menuFrame_drawHelp("Batter", "Bats first. The rest of the team is random.", "");
            break;
        case ROW_PITCHER:
            menuFrame_drawHelp("Pitcher",
                               "Pitches the whole time and never gets tired.\nThe rest of the team is random.", "");
            break;
        case ROW_STADIUM:
            menuFrame_drawHelp("Stadium", "Where you practice.", "");
            break;
        default:
            if (isLessons) {
                menuFrame_drawHelp(
                    "Lessons",
                    "The game's own practice, which teaches batting, pitching,\nfielding and running step by step.",
                    "");
            } else {
                menuFrame_drawHelp("The Lab",
                                   "Bat, pitch or field one play again and again. START sets the\nrunners, the count, "
                                   "and how the computer pitches and hits.",
                                   "");
            }
            break;
    }
}

static void drawTask(void) {
    static const FooterItem footer[] = {
        { FOOTER_UP_DOWN, "Move" }, { FOOTER_ARROWS, "Change" }, { FOOTER_A, "Start" }, { FOOTER_B, "Back" }
    };
    int count = isLessons ? 1 : ROW_COUNT;
    int i;

    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    menuFrame_drawHeader("Practice", ICON_FIELDING);
    menuFrame_drawPanel(count * ROW_PITCH + 22.0f);
    for (i = 0; i < count; i++) {
        drawRow(i);
    }
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    drawHelp();
}

static void updateBackgroundTask(void) {
    if (isClosing) {
        removeGraphicsElementFromScene(currentDrawingItem);
        removeCurrentDrawingItem();
    }
}

static void openBackgroundTask(void) {
    addGraphicsElementToScene(currentDrawingItem, menuFrame_background);
    currentDrawingItem->func = updateBackgroundTask;
}

// ---- The screen ----

void labSetupScreen(void) {
    switch (step) {
        case STEP_ENTER:
            if (sceneTransition.covered) {
                step = STEP_OPEN;
            }
            break;
        case STEP_OPEN:
            isClosing = FALSE;
            result = LAB_RESULT_NONE;
            row = ROW_KIND;
            menuDraw_init();
            insertSceneTask(openBackgroundTask, 0x3000);
            insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            step = STEP_INPUT;
            break;
        case STEP_INPUT:
            if (sceneTransition.state == SCENE_TRANSITION_NONE) {
                updateInput();
            }
            break;
        case STEP_LEAVE:
            if (sceneTransition.covered) {
                if (result == LAB_RESULT_LAB) {
                    prepareMatch();
                }
                isClosing = TRUE;
                step = STEP_ENTER;
                changeScreenVariables(MENU_SCREEN_MAIN_MENU);
            }
            break;
    }
}

LAB_RESULT labSetup_takeResult(void) {
    LAB_RESULT taken = result;

    result = LAB_RESULT_NONE;
    return taken;
}
