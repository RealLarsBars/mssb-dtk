#include "menus/system/yd_step.h"
#include "menus/mods_menu/profiles_screen.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/saved_teams_menu.h"
#include "menus/mods_menu/side_select.h"
#include "menus/mods_menu/start_point_menu.h"
#include "menus/mods_menu/tournament_menu.h"
#include "menus/mods_menu/card_packs_menu.h"
#include "menus/mods_menu/lab_setup.h"
#include "menus/mods_menu/season_menu.h"
#include "menus/mods_menu/hub_menu.h"
#include "menus/mods_menu/team_browser.h"
#include "header_rep_data.h"
#include "main/system/scene_task_list.h"
#include "Dolphin/os.h"
#include "menus/main_menu/title_screen.h"
#include "menus/main_menu/main_menu.h"
#include "menus/options/options_screen.h"
#include "menus/dictionary/dictionary.h"
#include "menus/records/records_screen.h"
#include "menus/captain_select/teamselect.h"
#include "menus/character_select/character_select.h"
#include "menus/stadium_select/stadium_select.h"
#include "menus/system/after_match.h"
#include "menus/challenge/challenge_save_select.h"
#include "menus/challenge/challenge_screen.h"
#include "menus/stadium_select/stadium_select_ui.h"
#include "menus/main_menu/progressive_scan.h"
#include "main/sound/sound_setup.h"
#include "static/menu_control.h"

void (*pCurrentScreenControlFunction[])(void) = {
    emptyStep,
    titleScreen,
    modsMenuScreen,
    sideSelectScreen,
    endStep,
    mainMenuScreen,
    optionsScreen,
    dictionaryScreen,
    recordsScreen,
    captainSelectScreen_manager,
    teamSelectScreenMain,
    savedTeamsMenu_lineupScreen,
    selectStadiumScreen,
    startPointMenu_settingsScreen,
    afterMatchScreen,
    challengeSaveSelectScreen,
    challengeModeScreen,
    progressiveScanScreen,
    profilesScreen,
    tournamentScreen,
    cardPacksScreen,
    labSetupScreen,
    seasonScreen,
    hubMenuScreen,
    savedTeamsScreen,
};

// NOTE: -inline deferred makes MWCC emit functions in REVERSE source order,
// so definitions below are written in reverse of their final .text addresses.

// .text:0x0000121C size:0x38 mapped:0x806402B0
void removedStep(void) {
    OSPanic("yd_step.c", 76, "Removed step was called.\n");
}

// .text:0x000011D8 size:0x44 mapped:0x8064026C
void currentScreenFunctionChooser(void) {
    pCurrentScreenControlFunction[menuControlVariables->currentScreen]();
}

// .text:0x000011A0 size:0x38 mapped:0x80640234
void changeScreenVariables(u16 screen) {
    menuControlVariables->previousScreen = menuControlVariables->currentScreen;
    menuControlVariables->previousState = menuControlVariables->currentState;
    menuControlVariables->currentScreen = screen;
    menuControlVariables->currentState = 0;
}

// .text:0x0000119C size:0x4 mapped:0x8064022C
void emptyStep(void) {
}

// .text:0x00001164 size:0x38 mapped:0x806401F8
void endStep(void) {
    currentDrawingItem->currentDrawingItem->state = 1;
    removeCurrentDrawingItem();
}

// .text:0x00001130 size:0x34 mapped:0x806401C4
void endStepWithState(s16 state) {
    currentDrawingItem->currentDrawingItem->state = state;
    removeCurrentDrawingItem();
}

// .text:0x000010FC size:0x34 mapped:0x80640190
int pushMenuSongsSoundGroup(void) {
    pushSoundGroup(SOUND_GROUP_MENU_SONGS, audioFileDescriptors.files[SOUND_FILE_MENU_SONGS]);
    return 0;
}
