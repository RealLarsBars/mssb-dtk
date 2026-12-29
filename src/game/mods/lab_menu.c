#include "game/mods/lab_menu.h"
#include "HugeAnimStruct.h"
#include "game/batting/batter_types.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_flow.h"
#include "game/match_setup/match_main.h"
#include "game/mods/hit_log.h"
#include "game/mods/homer_distance.h"
#include "game/mods/lab_game.h"
#include "game/animation/scene_effects.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_draw.h"
#include "main/mods/menu_frame.h"
#include "main/mods/practice_lab.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/ui/scene_transition.h"
#include "musyx/musyx.h"
#include "string.h"

#define PAGE_LAYER 3 // in front of the match and its display
#define FADE_FRAMES 6

#define ICON_FIELDING 31  // of UI_TAG_GLYPH_SHEETS
#define PICTURE_FACES 153 // + CHAR_ID
#define PICTURE_ARROW_UP 346

#define ROW_SPACE 31.0f
#define FIRST_ROW_Y (MENU_PANEL_Y + 21.0f)
#define PANEL_HEIGHT (8 * ROW_SPACE + 10.0f)
#define VALUE_X 370.0f
#define ARROW_DISTANCE 130.0f
#define FACE_DISTANCE 98.0f

#define HINT_Y 424.0f
#define HINT_SIZE 10.0f
#define RESULT_Y 396.0f
#define RESULT_SIZE 12.0f
#define RESULT_PITCH 17.0f

typedef enum _ROW {
    // Scene
    ROW_BATTER,
    ROW_FIRST,
    ROW_SECOND,
    ROW_THIRD,
    ROW_OUTS,
    ROW_BALLS,
    ROW_STRIKES,
    ROW_AFTER,
    // Players
    ROW_BATTING,
    ROW_PITCHING,
    ROW_FIELDING,
    ROW_LEVEL,
    // Pitches
    ROW_PITCH,
    ROW_FROM,
    ROW_TO,
    // Hits
    ROW_SWING,
    ROW_HIT,
    ROW_SIDE,
    ROW_POWER,
    ROW_COUNT
} ROW;

typedef struct Row {
    const char* name;
    u8* value;
    int count;
    const char* choices[MENU_MOST_CHOICES];
    const char* help[MENU_MOST_CHOICES]; // for each choice, or one for all
} Row;

#define SAME_HELP(text) \
    { text }

static const Row rows[ROW_COUNT] = {
    { "Batter", NULL, 0, { NULL }, SAME_HELP("Who bats, with their number in the batting order.") },
    { "On 1st",
      &practiceLab.hasRunner[0],
      2,
      { "EMPTY", "RUNNER" },
      SAME_HELP("Whether a runner starts on 1st base.") },
    { "On 2nd",
      &practiceLab.hasRunner[1],
      2,
      { "EMPTY", "RUNNER" },
      SAME_HELP("Whether a runner starts on 2nd base.") },
    { "On 3rd",
      &practiceLab.hasRunner[2],
      2,
      { "EMPTY", "RUNNER" },
      SAME_HELP("Whether a runner starts on 3rd base.") },
    { "Outs", &practiceLab.outs, 3, { "0", "1", "2" }, SAME_HELP("How many outs there are before the play.") },
    { "Balls", &practiceLab.balls, 4, { "0", "1", "2", "3" }, SAME_HELP("How many balls the batter starts with.") },
    { "Strikes", &practiceLab.strikes, 3, { "0", "1", "2" }, SAME_HELP("How many strikes the batter starts with.") },
    { "After a Play",
      &practiceLab.goesOn,
      2,
      { "SAME AGAIN", "PLAY ON" },
      { "Every turn at bat starts with this batter, these runners\nand this count.",
        "The next batter comes up and the runners stay on base.\nAfter the third out, it all starts again." } },
    { "Batting",
      &practiceLab.batting,
      5,
      { "CPU", "P1", "P2", "P3", "P4" },
      { "The computer bats and runs the bases.", "Controller 1 bats and runs the bases.",
        "Controller 2 bats and runs the bases.", "Controller 3 bats and runs the bases.",
        "Controller 4 bats and runs the bases." } },
    { "Pitching",
      &practiceLab.pitching,
      5,
      { "CPU", "P1", "P2", "P3", "P4" },
      { "The computer pitches.", "Controller 1 pitches.", "Controller 2 pitches.", "Controller 3 pitches.",
        "Controller 4 pitches." } },
    { "Fielding",
      &practiceLab.fielding,
      5,
      { "CPU", "P1", "P2", "P3", "P4" },
      { "The computer fields the ball once it is hit.", "Controller 1 fields the ball once it is hit.",
        "Controller 2 fields the ball once it is hit.", "Controller 3 fields the ball once it is hit.",
        "Controller 4 fields the ball once it is hit." } },
    { "CPU Level",
      &practiceLab.level,
      3,
      { "WEAK", "NORMAL", "STRONG" },
      { "The computer plays like the easiest level of a match.", "The computer plays like the middle level of a match.",
        "The computer plays like the hardest level of a match." } },
    { "Pitch",
      &practiceLab.pitch,
      5,
      { "ANY", "CURVE", "FAST", "SLOW", "STAR" },
      { "The computer mixes its pitches, as in a match.", "Every pitch is a normal one, which can curve the most.",
        "Every pitch is a perfectly charged fastball.", "Every pitch is a slow change-up.",
        "Every pitch is the pitcher's star pitch.\nThe stars never run out." } },
    { "Starts",
      &practiceLab.pitchFrom,
      4,
      { "ANY", "LEFT", "MIDDLE", "RIGHT" },
      { "The pitcher throws from anywhere on the mound.", "The pitcher stands on the left, as the batter sees it.",
        "The pitcher stands in the middle of the mound.", "The pitcher stands on the right, as the batter sees it." } },
    { "Ends",
      &practiceLab.pitchTo,
      4,
      { "ANY", "LEFT", "MIDDLE", "RIGHT" },
      { "The ball can go anywhere over or beside the plate.",
        "The ball curves to the left of the plate,\nas far as the pitcher can bend it.",
        "The ball goes over the middle of the plate.",
        "The ball curves to the right of the plate,\nas far as the pitcher can bend it." } },
    { "Swing",
      &practiceLab.swing,
      3,
      { "ANY", "NEVER", "ALWAYS HITS" },
      { "The computer bats as in a match.", "The computer lets every pitch go by.",
        "The computer hits every pitch, in the way set below.\nGood for practicing in the field." } },
    { "Hit",
      &practiceLab.hit,
      5,
      { "ANY", "GROUND", "LINER", "FLY", "POP-UP" },
      { "The ball leaves the bat as steeply as it happens to.", "Every hit is a ground ball.",
        "Every hit is a line drive.", "Every hit is a fly ball.", "Every hit goes almost straight up." } },
    { "Side",
      &practiceLab.hitSide,
      4,
      { "ANY", "LEFT", "CENTER", "RIGHT" },
      { "The ball can go to any side, foul too.", "Every hit goes to left field, fair.",
        "Every hit goes up the middle.", "Every hit goes to right field, fair." } },
    { "Power",
      &practiceLab.hitPower,
      4,
      { "ANY", "SOFT", "MEDIUM", "HARD" },
      { "The ball is hit as hard as this batter would.", "Every hit leaves the bat at 50 to 65 mph.",
        "Every hit leaves the bat at 75 to 90 mph.", "Every hit leaves the bat at 100 to 115 mph." } },
};

typedef struct Page {
    const char* title;
    u8 firstRow;
    u8 rowCount;
} Page;

static const Page pages[] = {
    { "Lab - Scene", ROW_BATTER, 8 },
    { "Lab - Players", ROW_BATTING, 4 },
    { "Lab - CPU Pitches", ROW_PITCH, 3 },
    { "Lab - CPU Hits", ROW_SWING, 4 },
};

typedef enum _STATE { STATE_CLOSED, STATE_OPEN, STATE_ASK_TO_LEAVE, STATE_RESTART, STATE_LEAVE } STATE;

static const MenuTextStyle resultText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };

static BOOL isDrawing;
static STATE state;
static int page;
static int row; // of the page
static PageFade pageFade;
static BOOL hasHit; // since the last pitch

static void playSound(int sound) {
    sndFXStartEx(sound, menuFxVolumes[sound - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0);
}

static int getCurrentRow(void) {
    return pages[page].firstRow + row;
}

// ---- Changing ----

static BOOL isPluggedIn(int port) {
    return g_PadInput[port].err != PAD_ERR_NO_CONTROLLER;
}

static BOOL canPlay(int player) {
    return player == LAB_CPU || isPluggedIn(player - 1);
}

static void changeRow(int direction) {
    int current = getCurrentRow();
    const Row* shown = &rows[current];
    int next;

    if (current == ROW_BATTER) {
        practiceLab.batter = (practiceLab.batter - 1 + PLAYERS_PER_TEAM + direction) % PLAYERS_PER_TEAM + 1;
        playSound(MENU_SFX_CURSOR);
        return;
    }
    next = *shown->value + direction;
    if (current >= ROW_BATTING && current <= ROW_FIELDING) {
        while (next >= 0 && next < shown->count && !canPlay(next)) {
            next += direction;
        }
    }
    if (next < 0 || next >= shown->count) {
        return;
    }
    *shown->value = next;
    if (current > ROW_SWING && next != 0) {
        practiceLab.swing = LAB_SWING_HITS;
    }
    playSound(MENU_SFX_CURSOR);
}

static void updateOpen(u32 pressed, u32 repeated) {
    if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_START)) {
        state = STATE_RESTART;
        playSound(MENU_SFX_CONFIRM);
    } else if (pressed & INPUT_BUTTON_Y) {
        state = STATE_ASK_TO_LEAVE;
        playSound(MENU_SFX_OPEN);
    } else if (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        page = (page + ((pressed & INPUT_TRIGGER_L) ? ARRAY_COUNT(pages) - 1 : 1)) % ARRAY_COUNT(pages);
        row = 0;
        playSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        row = (row + ((repeated & INPUT_BUTTON_UP) ? pages[page].rowCount - 1 : 1)) % pages[page].rowCount;
        playSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        changeRow((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
    }
}

static BOOL canOpen(void) {
    int i;

    for (i = 0; i < ARRAY_COUNT(hugeAnimStruct.loadSlots); i++) {
        if (hugeAnimStruct.loadSlots[i].state != 0) {
            return FALSE;
        }
    }
    return g_Pitcher.pitchTotalTimeCounter <= 0 && g_Pitcher.pitcherActionState != PITCHER_ACTION_STATE_WINDUP &&
           sceneTransition.state == SCENE_TRANSITION_NONE;
}

BOOL labMenu_update(void) {
    u32 pressed = 0;
    u32 repeated = 0;
    int i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        if (isPluggedIn(i)) {
            pressed |= g_PadInput[i].trg;
            repeated |= g_PadInput[i].rep;
        }
    }
    hasHit = FALSE;
    switch (state) {
        case STATE_CLOSED:
            if ((pressed & INPUT_BUTTON_START) && canOpen()) {
                state = STATE_OPEN;
                playSound(MENU_SFX_OPEN);
            }
            break;
        case STATE_OPEN:
            updateOpen(pressed, repeated);
            break;
        case STATE_ASK_TO_LEAVE:
            if (pressed & INPUT_BUTTON_A) {
                state = STATE_LEAVE;
                playSound(MENU_SFX_CONFIRM);
            } else if (pressed & INPUT_BUTTON_B) {
                state = STATE_OPEN;
                playSound(MENU_SFX_CANCEL);
            }
            break;
        case STATE_RESTART:
            changeScene(SCENE_TRANSITION_FADE_OUT, FADE_FRAMES);
            if (sceneTransition.covered) {
                state = STATE_CLOSED;
                lab_restartScene();
                pauseAnimations();
                spawnStadiumAmbientParticles();
                SetGameStatus(GAME_STATUS_TRANSITION);
            }
            return TRUE;
        case STATE_LEAVE:
            changeScene(SCENE_TRANSITION_RANDOM_OUT, FADE_FRAMES);
            if (sceneTransition.covered) {
                g_GameLogic.framesOfExitingToMenu = 1;
                g_d_GameSettings.quitFromPause = TRUE;
            }
            return TRUE;
    }
    return state != STATE_CLOSED;
}

// ---- Drawing ----

static void drawBatter(f32 y, BOOL isSelected) {
    int side = g_GameLogic.battingTeamIsHome;
    int rosterID = g_GameLogic.battingOrderAndPositionMapping[side][practiceLab.batter][0];
    int character = inMemRoster[g_GameLogic.teamBatting][rosterID].stats.CharID;
    char text[40];

    if (isSelected) {
        screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_ARROW_UP, VALUE_X - ARROW_DISTANCE, y, 16.0f, 3, COLOR_WHITE);
        screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_ARROW_UP, VALUE_X + ARROW_DISTANCE, y, 16.0f, 1, COLOR_WHITE);
    }
    menuFrame_append(menuFrame_append(menuFrame_writeNumber(text, practiceLab.batter), ". "),
                     characterNames[character]);
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_FACES + character, VALUE_X - FACE_DISTANCE, y, 26.0f, 0, COLOR_WHITE);
    menuDraw_text(text, VALUE_X + 10.0f, y, 10.5f, &menuValueText, MENU_TEXT_CENTER, 170.0f);
}

static const char* getHelp(int current) {
    const Row* shown = &rows[current];
    int value = shown->value != NULL ? *shown->value : 0;

    return shown->help[1] != NULL ? shown->help[value] : shown->help[0];
}

static const char* getNote(int current) {
    BOOL isBattingTwice = practiceLab.batting != LAB_CPU &&
                          (practiceLab.batting == practiceLab.pitching || practiceLab.batting == practiceLab.fielding);

    if (current >= ROW_BATTING && current <= ROW_FIELDING) {
        return isBattingTwice ? "One controller plays both teams at once now." : "";
    }
    if (current >= ROW_PITCH && current <= ROW_TO && practiceLab.pitching != LAB_CPU) {
        return "This only counts while the computer pitches.";
    }
    if (current >= ROW_SWING && current <= ROW_POWER && practiceLab.batting != LAB_CPU) {
        return "This only counts while the computer bats.";
    }
    return "";
}

static void drawPage(void) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Change" },
                                         { FOOTER_A, "Play" },
                                         { FOOTER_Y, "Leave the Lab" } };
    static const FooterItem leaveFooter[] = { { FOOTER_A, "Leave" }, { FOOTER_B, "Stay" } };
    const Page* shown = &pages[page];
    int current = getCurrentRow();
    int i;

    menuFrame_drawHeader(shown->title, ICON_FIELDING);
    menuFrame_drawPageArrows();
    menuFrame_drawPanel(PANEL_HEIGHT);
    for (i = 0; i < shown->rowCount; i++) {
        const Row* line = &rows[shown->firstRow + i];
        f32 y = FIRST_ROW_Y + ROW_SPACE * i;

        menuFrame_drawRow(line->name, y, i == 0, i == row);
        if (line->value == NULL) {
            drawBatter(y, i == row);
        } else {
            menuFrame_drawChoices(y, line->choices, line->count, *line->value, FALSE);
        }
    }
    if (state == STATE_ASK_TO_LEAVE || state == STATE_LEAVE) {
        menuFrame_drawFooter(leaveFooter, ARRAY_COUNT(leaveFooter));
        menuFrame_drawHelp("Leave the Lab", "A goes back to the main menu.\nB stays here.", "");
    } else {
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
        menuFrame_drawHelp(rows[current].name, getHelp(current), getNote(current));
    }
}

static char* writeTenths(char* end, int tenths) {
    return menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(end, tenths / 10), "."), tenths % 10);
}

// "Exit speed 101.3 mph   Launch angle 24   Distance 371 ft", and when the bat met the ball
static void drawResult(void) {
    char text[96];
    char* end;
    int angle = hitLog_getAngle();
    int timing = lab_getSwingTiming();

    screenDraw_begin(PAGE_LAYER);
    end =
        menuFrame_append(writeTenths(menuFrame_append(text, "Exit speed "), hitLog_getSpeed()), " mph   Launch angle ");
    if (angle < 0) {
        end = menuFrame_append(end, "-");
        angle = -angle;
    }
    end = menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(end, angle), "   Distance "), mods_getHitFeet());
    menuFrame_append(end, " ft");
    menuDraw_text(text, 320.0f, RESULT_Y, RESULT_SIZE, &resultText, MENU_TEXT_CENTER, 580.0f);
    if (g_Batter.isBunting) {
        return;
    }
    if (timing == 0) {
        strcpy(text, "Swing right on time");
    } else {
        end = menuFrame_writeNumber(menuFrame_append(text, "Swing "), timing < 0 ? -timing : timing);
        end = menuFrame_append(end, timing == 1 || timing == -1 ? " frame " : " frames ");
        menuFrame_append(end, timing < 0 ? "late" : "early");
    }
    menuDraw_text(text, 320.0f, RESULT_Y + RESULT_PITCH, RESULT_SIZE, timing == 0 ? &menuSelectedText : &resultText,
                  MENU_TEXT_CENTER, 0.0f);
}

static void drawTask(void) {
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        isDrawing = FALSE;
        removeCurrentDrawingItem();
        return;
    }
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && hasHit) {
        drawResult();
    }
    screenDraw_begin(PAGE_LAYER);
    if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT && state == STATE_CLOSED) {
        menuDraw_text("START  Lab Settings", 320.0f, HINT_Y, HINT_SIZE, &resultText, MENU_TEXT_CENTER, 0.0f);
    }
    if (menuFrame_drawPage(&pageFade, state != STATE_CLOSED, PAGE_LAYER)) {
        drawPage();
    }
}

void labMenu_start(void) {
    if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Batter.contactMadeInd) {
        hasHit = TRUE;
    }
    if (isDrawing || g_GameLogic.gameStatus != GAME_STATUS_AT_BAT) {
        return;
    }
    isDrawing = TRUE;
    memset(&pageFade, 0, sizeof(pageFade));
    menuDraw_init();
    insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
}
