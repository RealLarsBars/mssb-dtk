#include "game/mods/match_sides.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/batter_types.h"
#include "game/fielding/fielder_types.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/at_bat_setup.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/pause_menu.h"
#include "game/mods/match_cards.h"
#include "game/mods/match_mods.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "main/frontend/game_settings_types.h"
#include "main/mods/practice_lab.h"
#include "main/mods/side_switch.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "string.h"

#define PAGE_LAYER 2 // that of the pause menu, which gets drawn before
#define HINT_X 320.0f
#define HINT_BESIDE_CARDS_X 430.0f
#define HINT_Y 424.0f
#define HUMAN_AI_LEVEL 1 // what the game gives to a team that a person plays

typedef enum _STATE { STATE_CLOSED, STATE_OPEN, STATE_CLOSING } STATE;

static STATE state;
static BOOL isGoingOn; // with other sides, once the page is closed
static BOOL isDrawing;
static PageFade pageFade;

BOOL matchSides_isUsed(void) {
    return mods_isMatch() && g_d_GameSettings.exhibitionMatchInd &&
           g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME && !practiceLab_isOn();
}

BOOL matchSides_isOpen(void) {
    return state != STATE_CLOSED;
}

static BOOL isChoosing(void) {
    return (pauseControl.screen == PAUSE_SCREEN_FIELDING_MENU || pauseControl.screen == PAUSE_SCREEN_BATTING_MENU) &&
           pauseControl.state == PAUSE_MENU_STATE_CHOOSE && !pauseControl.cpuInControl && !matchCards_isOpen();
}

static void open(void) {
    SideSwitchPage page;
    s8 teams[PAD_MAX_CONTROLLERS];
    int team;

    page.leftTeam = g_GameLogic.team0IsHome;
    page.battingTeam = g_GameLogic.teamBatting;
    page.done = "Play";
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        page.captains[team] = Static_Stats_Tables.captainSelectedID[team];
    }
    sideSwitch_getCurrent(teams);
    sideSwitch_open(&page, teams);
    memset(&pageFade, 0, sizeof(pageFade));
    isGoingOn = FALSE;
    state = STATE_OPEN;
}

// As the start of a match sets it
static void setPlayers(int team) {
    int side = team ^ g_GameLogic.team0IsHome;
    const GameControlOptions* options;
    BOOL isCPU = g_d_GameSettings.p2_CPU_match_code ==
                 (team == 0 ? P2_CPU_CODE_CPU_VS_1_PLAYER : P2_CPU_CODE_1_PLAYER_GAME);

    g_GameLogic.teamPort[team] = g_d_GameSettings.PlayerPorts[team] % PAD_MAX_CONTROLLERS;
    g_GameLogic.teamIsCPU[team] = isCPU;
    options = &TEAM_CONTROL_OPTIONS(team);
    g_GameLogic.batterAIInd[side] = isCPU || options->autoBatting;
    g_GameLogic.pitcherAIInd[side] = isCPU || options->autoPitching;
    g_GameLogic.autoRunningInd[side] = isCPU || options->autoRunning;
    g_GameLogic.fieldingAIInd[side] = g_GameLogic.autoFielding[side] = isCPU || options->autoFielding;
    g_GameLogic.runnerAIInd[side] = isCPU;
    g_GameLogic.AIDifficulty0Special3Weak[side] = isCPU ? inningSetting.aiDifficulty : HUMAN_AI_LEVEL;
}

static void useSides(void) {
    s8 teams[PAD_MAX_CONTROLLERS];
    int batting;
    int fielding;
    int i;

    sideSwitch_getChoice(teams);
    sideSwitch_use(teams);
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        setPlayers(i);
    }
    initializeAIConstants();

    // The players on the field got these when they came on it.
    batting = g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.battingTeamIsHome];
    fielding = g_GameLogic.AIDifficulty0Special3Weak[g_GameLogic.fieldingTeamIsHome];
    g_Batter.aiLevel = batting;
    g_Batter.easyBatting = TEAM_CONTROL_OPTIONS(g_GameLogic.teamBatting).easyBatting;
    for (i = 0; i < ARRAY_COUNT(g_Runners); i++) {
        g_Runners[i].aIStrength0Special3Weak = batting;
    }
    g_Pitcher.aiLevel = fielding;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        g_Fielders[i].AILevel3Weak0Powerful = fielding;
    }
}

// As START in the pause menu. The player who opened it may be on the other team now.
static void resume(void) {
    pauseControl.cursor = 0; // PAUSE_OPTION_RESUME
    pauseControl.stateFrames = 0;
    pauseControl.state = PAUSE_MENU_STATE_RESUME_FADE;
}

BOOL matchSides_updatePause(void) {
    switch (state) {
        case STATE_CLOSED:
            if (!matchSides_isUsed() || !isChoosing() || !(pauseControl.input[PAUSE_INPUT_NEW] & INPUT_BUTTON_X)) {
                return FALSE;
            }
            open();
            break;
        case STATE_OPEN:
            switch (sideSwitch_update()) {
                case SIDE_SWITCH_DONE:
                    isGoingOn = sideSwitch_hasChanged();
                case SIDE_SWITCH_BACK:
                    state = STATE_CLOSING;
                    break;
            }
            break;
        case STATE_CLOSING:
            if (pageFade.background == 0) {
                state = STATE_CLOSED;
                if (isGoingOn) {
                    useSides();
                    resume();
                }
            }
            break;
    }
    return TRUE;
}

static void drawTask(void) {
    if (!pauseControl.isPaused || g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        isDrawing = FALSE;
        state = STATE_CLOSED;
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(PAGE_LAYER);
    if (state != STATE_CLOSED) {
        if (menuFrame_drawPage(&pageFade, state == STATE_OPEN, PAGE_LAYER)) {
            sideSwitch_draw();
        }
    } else if (isChoosing()) {
        menuDraw_text("X  Switch Sides", matchCards_isUsed() ? HINT_BESIDE_CARDS_X : HINT_X, HINT_Y, 11.0f,
                      &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
}

void matchSides_startPause(void) {
    if (!isDrawing && matchSides_isUsed()) {
        isDrawing = TRUE;
        menuDraw_init();
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
    }
}
