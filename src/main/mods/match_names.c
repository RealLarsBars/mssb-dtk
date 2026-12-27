#include "main/mods/match_names.h"
#include "main/frontend/game_settings_screen.h"
#include "main/mods/doubles.h"
#include "main/mods/menu_draw.h"
#include "main/mods/profiles.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/ui/spani_default.h"
#include "main/text/text.h"
#include "string.h"

// Records of gameSetupUIRecords
enum {
    REC_FIRST_BAT = 0xC,    // + team: its choice in the First Bat row
    REC_PLAYER_TAG = 0x27,  // + team: P1 to P4, on the control options
    REC_CAPTAIN_FACE = 0x3D, // + team: next to that
};

// An element whose frames are pictures, one of them empty
#define ELEMENT_PLAYER_PICTURES DEMO_VALUE(0x45, 0x46)
#define EMPTY_PICTURE_FRAME 8

// From the place where the game puts the record
#define CHOICE_NAME_X 57.0f
#define CHOICE_NAME_Y 9.0f
#define CHOICE_NAME_WIDTH 112.0f
#define FACE_MOVE -64.0f // to where the player tag was
#define TAG_NAME_X 43.0f
#define TAG_NAME_Y -4.0f
#define TAG_NAME_WIDTH 240.0f

// Names that are this much too wide get too small to read.
#define MOST_SQUEEZE 1.5f

#define NAMES_LENGTH (PAD_MAX_CONTROLLERS * (PROFILE_NAME_LENGTH + 2) + 1)

static const MenuTextStyle nameText = { 0xFFFFFFFF, 0xF0F0F0FF, FALSE, TRUE };
static const MenuTextStyle otherText = { 0xC8C6C6FF, 0xB9B7B7FF, FALSE, TRUE };

static MenuScene* settingsScene; // NULL: the drawing task ends
static BOOL hasNames[TEAMS_PER_GAME];

// The point on the 640x448 screen where the game puts a record that has a parent
static f32 getRecordX(const UIRecord* record) {
    return 320.0f - 1280.0f * record->anchor[0][3] / record->anchor[2][3];
}

static f32 getRecordY(const UIRecord* record) {
    return 224.0f - 1280.0f * record->anchor[1][3] / record->anchor[2][3];
}

static int getPlayerCount(int team) {
    return doubles_isOn() ? doubles_getPlayerCount(team) : 1;
}

static int getPort(int team, int player) {
    return doubles_isOn() ? doubles_getPort(team, player) : Static_Stats_Tables.playerNumberByPort[team];
}

static void appendPlayer(char* text, int port) {
    if (profiles_getPicked(port) != PROFILE_NONE) {
        strcat(text, profiles_getName(profiles_getPicked(port)));
    } else {
        char tag[] = "P1";

        tag[1] += port;
        strcat(text, tag);
    }
}

static BOOL findNames(int team) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_EXHIBITION_GAME ||
        (team != 0 && g_d_GameSettings.p2_CPU_match_code == P2_CPU_CODE_1_PLAYER_GAME)) {
        return FALSE;
    }
    if (doubles_isOn()) {
        return doubles_getPlayerCount(team) != 0;
    }
    return getPort(team, 0) >= 0 && getPort(team, 0) < PAD_MAX_CONTROLLERS && profiles_getPicked(getPort(team, 0)) != PROFILE_NONE;
}

static void drawNames(int team, f32 x, f32 y, f32 size, const MenuTextStyle* style, MENU_TEXT_ALIGN align, f32 width) {
    char text[NAMES_LENGTH];
    int count = getPlayerCount(team);
    int i;

    text[0] = '\0';
    for (i = 0; i < count; i++) {
        if (i != 0) {
            strcat(text, ", ");
        }
        appendPlayer(text, getPort(team, i));
    }
    if (count > 1 && menuDraw_textWidth(text, size, style) > MOST_SQUEEZE * width) {
        char more[] = ", 1 MORE";

        more[2] = '0' + count - 1;
        text[0] = '\0';
        appendPlayer(text, getPort(team, 0));
        strcat(text, more);
    }
    menuDraw_text(text, x, y, size, style, align, width);
}

// The names move and fade with the records that they stand for.
static void drawTask(void) {
    int team;

    if (settingsScene == NULL) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        const UIRecord* choice = UI_RECORD_AT(settingsScene, REC_FIRST_BAT, team);
        const UIRecord* tag = UI_RECORD_AT(settingsScene, REC_PLAYER_TAG, team);

        if (!hasNames[team]) {
            continue;
        }
        screenDraw_setAlpha(choice->drawColor.channels[3]);
        drawNames(team, getRecordX(choice) + CHOICE_NAME_X, getRecordY(choice) + CHOICE_NAME_Y, 11.0f,
                  team == gameSettings.value[GAME_SETTING_BATTING_ORDER] ? &nameText : &otherText, MENU_TEXT_CENTER,
                  CHOICE_NAME_WIDTH);
        screenDraw_setAlpha(tag->drawColor.channels[3]);
        drawNames(team, getRecordX(tag) + TAG_NAME_X, getRecordY(tag) + TAG_NAME_Y, 14.0f, &nameText,
                  MENU_TEXT_LEFT, TAG_NAME_WIDTH);
    }
}

void matchNames_start(MenuScene* scene) {
    int team;

    settingsScene = scene;
    menuDraw_init();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        hasNames[team] = findNames(team);
        if (hasNames[team]) {
            overrideUIPartTexture(scene, REC_FIRST_BAT + team, 1, ELEMENT_PLAYER_PICTURES, EMPTY_PICTURE_FRAME);
            overrideUIPartTexture(scene, REC_PLAYER_TAG + team, 1, ELEMENT_PLAYER_PICTURES, EMPTY_PICTURE_FRAME);
            UI_RECORD_AT(scene, REC_CAPTAIN_FACE, team)->pos.x += FACE_MOVE;
        }
    }
    insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
}

void matchNames_stop(void) {
    settingsScene = NULL;
}
