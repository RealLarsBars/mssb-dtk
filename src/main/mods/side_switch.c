#include "main/mods/side_switch.h"
#include "main/frontend/game_settings_types.h"
#include "main/mods/character_names.h"
#include "main/mods/doubles.h"
#include "main/mods/profiles.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/ui/spani_default.h"
#include "musyx/musyx.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    PICTURE_FACES = 153, // + CHAR_ID
    ICON_PLAYER_1 = 208, // P1, then P2 to P4
    ICON_ARROW_UP = 346,
};

#define OPTIONS_X 197.0f // the blue part of the panel
#define OPTIONS_WIDTH 346.0f
#define NAME_X 72.0f
#define NAME_WIDTH 118.0f
#define FACE_Y 72.0f
#define CAPTAIN_Y 95.0f
#define STATE_Y 109.0f
#define ROW_FIRST_Y 137.0f
#define ROW_PITCH 36.0f
#define FIRST_COLUMN_X 255.0f
#define COLUMN_WIDTH 115.0f
#define PILL_WIDTH 72.0f
#define ARROW_DISTANCE 47.0f
#define SLIDE_SPEED 0.2f    // how much of the way a player's tag goes each frame
#define MISSING_FRAMES 30   // a controller that is gone for less is still there
#define CPU_PORT 5          // what the game gives to a CPU in a game for one

typedef enum _COLUMN { COLUMN_LEFT, COLUMN_NOBODY, COLUMN_RIGHT } COLUMN;

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static SideSwitchPage page;
static s8 columns[PAD_MAX_CONTROLLERS]; // COLUMN. An unplugged controller keeps its own, but doesn't play
static s8 openedWith[PAD_MAX_CONTROLLERS];
static u8 missingFrames[PAD_MAX_CONTROLLERS];
static f32 tagX[PAD_MAX_CONTROLLERS];

static void playSound(int sound) {
    sndFXStartEx(sound, menuFxVolumes[sound - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
}

static BOOL isShown(int port) {
    return missingFrames[port] < MISSING_FRAMES;
}

static int getColumnTeam(int column) {
    return column == COLUMN_NOBODY ? DOUBLES_NOBODY : column == COLUMN_LEFT ? page.leftTeam : !page.leftTeam;
}

static f32 getColumnX(int column) {
    return FIRST_COLUMN_X + COLUMN_WIDTH * column;
}

static int countPlayers(int column) {
    int count = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        count += isShown(port) && columns[port] == column;
    }
    return count;
}

void sideSwitch_open(const SideSwitchPage* opened, const s8* teams) {
    int port;

    page = *opened;
    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        openedWith[port] = teams[port];
        columns[port] = teams[port] == DOUBLES_NOBODY      ? COLUMN_NOBODY
                        : teams[port] == page.leftTeam ? COLUMN_LEFT
                                                       : COLUMN_RIGHT;
        tagX[port] = getColumnX(columns[port]);
        missingFrames[port] = g_RealPads[port].err == PAD_ERR_NO_CONTROLLER ? MISSING_FRAMES : 0;
    }
    playSound(MENU_SFX_OPEN);
}

void sideSwitch_getChoice(s8* teams) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        teams[port] = isShown(port) ? getColumnTeam(columns[port]) : DOUBLES_NOBODY;
    }
}

BOOL sideSwitch_hasChanged(void) {
    s8 teams[PAD_MAX_CONTROLLERS];

    sideSwitch_getChoice(teams);
    return memcmp(teams, openedWith, sizeof(teams)) != 0;
}

static void swapEveryone(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        columns[port] = COLUMN_RIGHT - columns[port];
    }
    playSound(MENU_SFX_CURSOR);
}

static void move(int port, int by) {
    if (columns[port] + by >= COLUMN_LEFT && columns[port] + by <= COLUMN_RIGHT) {
        columns[port] += by;
        playSound(MENU_SFX_CURSOR);
    }
}

SIDE_SWITCH_RESULT sideSwitch_update(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        const PadInput* pad = &g_RealPads[port];

        if (pad->err == PAD_ERR_NO_CONTROLLER) {
            if (missingFrames[port] < MISSING_FRAMES) {
                missingFrames[port]++;
            }
            continue;
        }
        missingFrames[port] = 0;
        if (pad->trg & INPUT_BUTTON_B) {
            playSound(MENU_SFX_CANCEL);
            return SIDE_SWITCH_BACK;
        }
        if (pad->trg & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
            if (countPlayers(COLUMN_LEFT) + countPlayers(COLUMN_RIGHT) != 0) {
                playSound(MENU_SFX_CONFIRM);
                return SIDE_SWITCH_DONE;
            }
            playSound(MENU_SFX_DENIED);
        } else if (pad->trg & INPUT_BUTTON_X) {
            swapEveryone();
        } else if (pad->rep & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
            move(port, (pad->rep & INPUT_BUTTON_LEFT) ? -1 : 1);
        }
    }
    return SIDE_SWITCH_NONE;
}

// ---- Drawing ----

static void drawTeam(int column) {
    int team = getColumnTeam(column);
    int captain = page.captains[team];
    f32 x = getColumnX(column);

    screenDraw_icon(GLYPHS, PICTURE_FACES + captain, x, FACE_Y, 30.0f, 0, COLOR_WHITE);
    menuDraw_text(characterNames[captain], x, CAPTAIN_Y, 11.0f, &menuValueText, MENU_TEXT_CENTER, COLUMN_WIDTH - 6.0f);
    menuDraw_text(team == page.battingTeam ? "Batting" : "Fielding", x, STATE_Y, 9.0f,
                  team == page.battingTeam ? &menuSelectedText : &titleText, MENU_TEXT_CENTER, 0.0f);
}

static void drawPlayer(int port, f32 y) {
    int column = columns[port];
    f32 x;

    screenDraw_rect(OPTIONS_X, y - 0.5f * ROW_PITCH, OPTIONS_WIDTH, 1.0f, 0x14285A59);
    menuDraw_text(profiles_getName(profiles_getPicked(port)), NAME_X, y, 11.5f,
                  column == COLUMN_NOBODY ? &titleText : &menuValueText, MENU_TEXT_LEFT, NAME_WIDTH);
    tagX[port] += (getColumnX(column) - tagX[port]) * SLIDE_SPEED;
    x = tagX[port];
    if (column != COLUMN_NOBODY) {
        menuDraw_orangePill(x - 0.5f * PILL_WIDTH, y, PILL_WIDTH, 24.0f);
    } else {
        menuDraw_pill(x - 0.5f * PILL_WIDTH, y, PILL_WIDTH, 24.0f, 0x0A2250A0);
    }
    screenDraw_icon(GLYPHS, ICON_PLAYER_1 + port, x, y, 22.0f, 0, COLOR_WHITE);
    if (column != COLUMN_LEFT) {
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - ARROW_DISTANCE, y, 14.0f, 3, COLOR_WHITE);
    }
    if (column != COLUMN_RIGHT) {
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, x + ARROW_DISTANCE, y, 14.0f, 1, COLOR_WHITE);
    }
}

static void drawHelp(void) {
    BOOL isLeftEmpty = countPlayers(COLUMN_LEFT) == 0;
    BOOL isRightEmpty = countPlayers(COLUMN_RIGHT) == 0;
    char note[80];

    note[0] = '\0';
    if (isLeftEmpty && isRightEmpty) {
        strcpy(note, "Somebody has to be on a team.");
    } else if (isLeftEmpty || isRightEmpty) {
        menuFrame_append(
            menuFrame_append(menuFrame_append(note, "The computer plays for "),
                             characterNames[page.captains[getColumnTeam(isLeftEmpty ? COLUMN_LEFT : COLUMN_RIGHT)]]),
            "'s team.");
    }
    menuFrame_drawHelp("Switch Sides", "Left and right move your controller to a team.\nX moves everyone to the other team.",
                       note);
}

void sideSwitch_draw(void) {
    FooterItem footer[] = { { FOOTER_ARROWS, "Move" }, { FOOTER_X, "Swap Teams" }, { FOOTER_A, NULL }, { FOOTER_B, "Back" } };
    f32 y = ROW_FIRST_Y;
    int count = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        count += isShown(port);
    }
    footer[2].text = page.done;
    menuFrame_drawHeader("Switch Sides", ICON_TEAMS);
    menuFrame_drawPanel(ROW_FIRST_Y + ROW_PITCH * (count - 0.5f) + 4.0f - MENU_PANEL_Y);
    drawTeam(COLUMN_LEFT);
    drawTeam(COLUMN_RIGHT);
    menuDraw_text("NOT PLAYING", getColumnX(COLUMN_NOBODY), CAPTAIN_Y, 9.0f, &titleText, MENU_TEXT_CENTER,
                  COLUMN_WIDTH - 10.0f);
    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (isShown(port)) {
            drawPlayer(port, y);
            y += ROW_PITCH;
        }
    }
    drawHelp();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
}

// ---- The match settings ----

static BOOL isHumanTeam(int team) {
    int code = g_d_GameSettings.p2_CPU_match_code;

    return code == P2_CPU_CODE_2_PLAYER_GAME ||
           code == (team == 0 ? P2_CPU_CODE_1_PLAYER_GAME : P2_CPU_CODE_CPU_VS_1_PLAYER);
}

void sideSwitch_getCurrent(s8* teams) {
    int team;
    int i;

    memset(teams, DOUBLES_NOBODY, PAD_MAX_CONTROLLERS);
    for (team = 0; team < DOUBLES_TEAMS; team++) {
        if (doubles_isOn()) {
            for (i = 0; i < doubles_getPlayerCount(team); i++) {
                teams[doubles_getPort(team, i)] = team;
            }
        } else if (isHumanTeam(team)) {
            teams[g_d_GameSettings.PlayerPorts[team] % PAD_MAX_CONTROLLERS] = team;
        }
    }
}

static int getFirstPort(const s8* teams, int team) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (teams[port] == team) {
            return port;
        }
    }
    return -1;
}

void sideSwitch_use(const s8* teams) {
    GameControlOptions options[DOUBLES_TEAMS];
    BOOL hasPlayers[DOUBLES_TEAMS];
    s8 current[PAD_MAX_CONTROLLERS];
    int team;
    int i;

    sideSwitch_getCurrent(current);
    for (team = 0; team < DOUBLES_TEAMS; team++) {
        int first = getFirstPort(teams, team);
        int from = first >= 0 && current[first] != DOUBLES_NOBODY ? current[first] : team;

        hasPlayers[team] = first >= 0;
        options[team] = inningSetting.controlOptions[g_d_GameSettings.PlayerPorts[from] % PAD_MAX_CONTROLLERS];
    }
    doubles_start(teams);
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        Static_Stats_Tables.playerNumberByPort[i] = i == 0 || (i == 1 && hasPlayers[1]) ? i : -1;
    }
    for (team = 0; team < DOUBLES_TEAMS; team++) {
        g_d_GameSettings.PlayerPorts[team] = team;
        inningSetting.controlOptions[team] = options[team];
    }
    if (!hasPlayers[1]) {
        g_d_GameSettings.PlayerPorts[1] = CPU_PORT;
    }
    g_d_GameSettings.p2_CPU_match_code = !hasPlayers[1]   ? P2_CPU_CODE_1_PLAYER_GAME
                                         : !hasPlayers[0] ? P2_CPU_CODE_CPU_VS_1_PLAYER
                                                          : P2_CPU_CODE_2_PLAYER_GAME;
}

void sideSwitch_fillFirstTeam(void) {
    s8 teams[PAD_MAX_CONTROLLERS];
    int port;

    if (!doubles_isOn() || doubles_getPlayerCount(0) != 0) {
        return;
    }
    sideSwitch_getCurrent(teams);
    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (teams[port] == 1) {
            teams[port] = 0;
        }
    }
    sideSwitch_use(teams);
}
