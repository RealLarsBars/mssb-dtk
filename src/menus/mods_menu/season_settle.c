#include "menus/mods_menu/season_settle.h"
#include "main/mods/menu_frame.h"
#include "main/mods/stadium_names.h"
#include "main/system/input_types.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/season.h"
#include "menus/mods_menu/season_import.h"
#include "menus/mods_menu/season_setup.h"
#include "menus/mods_menu/tournament_menu.h"
#include "string.h"

#define WINDOW_WIDTH 380.0f
#define WINDOW_X (320.0f - 0.5f * WINDOW_WIDTH)
#define WINDOW_HEIGHT 250.0f
#define WINDOW_Y 70.0f
#define ROWS_Y (WINDOW_Y + 86.0f)
#define PITCH 26.0f
#define SHADE 0x000000A0

#define MOST_RUNS 99
#define FORFEIT_RUNS 9 // the score of a forfeit in the major leagues

typedef enum _PAGE {
    PAGE_CLOSED,
    PAGE_CHOICES,
    PAGE_REPORT,
    PAGE_IMPORT,
    PAGE_CHECK, // whether the score that was put in is right
    PAGE_SIMULATE,
    PAGE_FORFEIT
} PAGE;

typedef enum _CHOICE { CHOICE_PLAY, CHOICE_REPORT, CHOICE_IMPORT, CHOICE_SIMULATE, CHOICE_FORFEIT, CHOICE_RULES, CHOICE_COUNT } CHOICE;

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static PAGE page;
static int choice;
static int side; // a team of the match
static u8 runs[TEAMS_PER_GAME];
static char result[48];
static const char* note = "";

static const char* getName(int matchTeam) {
    return season.teams[season_getMatchTeam(matchTeam)].name;
}

static BOOL isHuman(int matchTeam) {
    return season.teams[season_getMatchTeam(matchTeam)].player == TOURNAMENT_PLAYER_HUMAN;
}

static void open(PAGE next) {
    page = next;
    side = 0; // always a person
    note = "";
}

void seasonSettle_open(void) {
    choice = CHOICE_PLAY;
    open(PAGE_CHOICES);
}

BOOL seasonSettle_isOpen(void) {
    return page != PAGE_CLOSED;
}

const char* seasonSettle_getResult(void) {
    return result;
}

static void writeResult(void) {
    int winner = runs[1] > runs[0];
    char* text = menuFrame_append(menuFrame_append(result, getName(winner)), " ");

    text = menuFrame_append(menuFrame_writeNumber(text, runs[winner]), ", ");
    menuFrame_writeNumber(menuFrame_append(menuFrame_append(text, getName(winner ^ 1)), " "), runs[winner ^ 1]);
}

static SETTLE end(BOOL isSkipped) {
    writeResult();
    season_endByHand(runs[0], runs[1], isSkipped);
    page = PAGE_CLOSED;
    playModsMenuSound(MENU_SFX_SCORE_UPDATE);
    return SETTLE_ENDED;
}

// ---- Input ----

static SETTLE choose(void) {
    switch (choice) {
        case CHOICE_PLAY:
            page = PAGE_CLOSED;
            return SETTLE_PLAY;
        case CHOICE_REPORT:
            runs[0] = runs[1] = 0;
            open(PAGE_REPORT);
            break;
        case CHOICE_IMPORT:
            open(PAGE_IMPORT);
            seasonImport_open();
            break;
        case CHOICE_SIMULATE:
            open(PAGE_SIMULATE);
            break;
        case CHOICE_FORFEIT:
            open(PAGE_FORFEIT);
            break;
        case CHOICE_RULES:
            page = PAGE_CLOSED;
            return SETTLE_CHANGE_RULES;
    }
    playModsMenuSound(MENU_SFX_OPEN);
    return SETTLE_NOTHING;
}

static SETTLE confirm(void) {
    switch (page) {
        case PAGE_CHOICES:
            return choose();
        case PAGE_REPORT:
            if (runs[0] == runs[1]) {
                note = "One team has to win.";
                playModsMenuSound(MENU_SFX_DENIED);
            } else {
                open(PAGE_CHECK);
                playModsMenuSound(MENU_SFX_CONFIRM);
            }
            return SETTLE_NOTHING;
        case PAGE_CHECK:
            return end(FALSE);
        case PAGE_SIMULATE:
            season_simulateGame(runs);
            return end(TRUE);
        default:
            runs[side] = 0;
            runs[side ^ 1] = FORFEIT_RUNS;
            return end(TRUE);
    }
}

static void changeRuns(int by) {
    int changed = runs[side] + by;

    if (changed >= 0 && changed <= MOST_RUNS) {
        runs[side] = changed;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void move(int direction) {
    if (page == PAGE_CHOICES) {
        choice = (choice + CHOICE_COUNT + direction) % CHOICE_COUNT;
    } else if (page == PAGE_REPORT || (page == PAGE_FORFEIT && isHuman(1))) {
        side ^= 1;
    } else {
        return;
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

static SETTLE updateImport(u16 pressed, u16 repeated) {
    switch (seasonImport_update(pressed, repeated)) {
        case SETTLE_ENDED:
            seasonImport_readRuns(runs);
            writeResult(); // before the season goes on to its next game
            seasonImport_finish();
            page = PAGE_CLOSED;
            return SETTLE_ENDED;
        case SETTLE_PLAY:
            page = PAGE_CHOICES;
            break;
    }
    return SETTLE_NOTHING;
}

SETTLE seasonSettle_update(u16 pressed, u16 repeated) {
    if (page == PAGE_IMPORT) {
        return updateImport(pressed, repeated);
    }
    if (pressed != 0) {
        note = "";
    }
    if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        return confirm();
    }
    if (pressed & INPUT_BUTTON_B) {
        page = page == PAGE_CHOICES ? PAGE_CLOSED : page == PAGE_CHECK ? PAGE_REPORT : PAGE_CHOICES;
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        move((repeated & INPUT_BUTTON_UP) ? -1 : 1);
    } else if ((repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) && page == PAGE_REPORT) {
        changeRuns((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
    }
    return SETTLE_NOTHING;
}

// ---- Drawing ----

static void drawPill(int row, BOOL isChosen) {
    if (isChosen) {
        menuDraw_orangePill(WINDOW_X + 16.0f, ROWS_Y + row * PITCH, WINDOW_WIDTH - 32.0f, PITCH - 3.0f);
    }
}

static void drawChoices(void) {
    static const char* const names[CHOICE_COUNT] = {
        "Play", "Report the Score", "Import a Game", "Simulate", "Forfeit", "Change the Season's Rules",
    };
    int i;

    for (i = 0; i < CHOICE_COUNT; i++) {
        drawPill(i, i == choice);
        menuDraw_text(names[i], 320.0f, ROWS_Y + i * PITCH, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
}

// A row for each team
static void drawTeams(BOOL hasRuns) {
    int i;

    for (i = 0; i < TEAMS_PER_GAME; i++) {
        f32 y = ROWS_Y + (i + 1) * PITCH;
        char text[8];

        drawPill(i + 1, i == side && page != PAGE_CHECK);
        menuDraw_text(getName(i), hasRuns ? WINDOW_X + 60.0f : 320.0f, y, 13.0f,
                      page == PAGE_FORFEIT && !isHuman(i) ? &quietText : &menuValueText, hasRuns ? MENU_TEXT_LEFT : MENU_TEXT_CENTER, 180.0f);
        if (hasRuns) {
            menuFrame_writeNumber(text, runs[i]);
            menuDraw_text(text, WINDOW_X + WINDOW_WIDTH - 72.0f, y, 15.0f,
                          page == PAGE_CHECK && runs[i] > runs[i ^ 1] ? &menuSelectedText : &menuValueText, MENU_TEXT_CENTER, 0.0f);
        }
    }
}

static const char* getQuestion(void) {
    switch (page) {
        case PAGE_REPORT:
            return "The final score";
        case PAGE_CHECK:
            return "Is this right";
        case PAGE_FORFEIT:
            return "Who gives up this game";
    }
    return "The computer makes up the score.";
}

static const char* getHelp(void) {
    static const char* const helps[CHOICE_COUNT] = {
        "Play this game now.",
        "For a game that you have played somewhere else.\nThe result counts, but its stats aren't known.",
        "Takes a game that you have played outside of the season,\nwith its stats, also from the memory card in Slot B.",
        "The computer decides who wins, by chance. No stats,\nand smaller season rewards. None if nobody plays a game.",
        "The other team wins 9-0. No stats, and smaller\nseason rewards. None if nobody plays a game.",
        "Innings, mercy rule, extra innings and the length of\nthe playoff rounds. Games that are over stay as they are.",
    };

    switch (page) {
        case PAGE_REPORT:
            return "Up and down pick a team, left and right change its runs.";
        case PAGE_CHECK:
            return "The result can't be changed afterwards.";
    }
    return helps[choice];
}

static void drawFooter(void) {
    static const FooterItem choicesFooter[] = { { FOOTER_UP_DOWN, "Move" }, { FOOTER_A, "Choose" }, { FOOTER_B, "Back" } };
    static const FooterItem reportFooter[] = { { FOOTER_UP_DOWN, "Team" }, { FOOTER_ARROWS, "Runs" }, { FOOTER_A, "Done" }, { FOOTER_B, "Back" } };
    static const FooterItem checkFooter[] = { { FOOTER_A, "Yes" }, { FOOTER_B, "Back" } };
    static const FooterItem simulateFooter[] = { { FOOTER_A, "Simulate" }, { FOOTER_B, "Back" } };
    static const FooterItem forfeitFooter[] = { { FOOTER_UP_DOWN, "Team" }, { FOOTER_A, "Forfeit" }, { FOOTER_B, "Back" } };

    switch (page) {
        case PAGE_CHOICES:
            menuFrame_drawFooter(choicesFooter, ARRAY_COUNT(choicesFooter));
            break;
        case PAGE_REPORT:
            menuFrame_drawFooter(reportFooter, ARRAY_COUNT(reportFooter));
            break;
        case PAGE_CHECK:
            menuFrame_drawFooter(checkFooter, ARRAY_COUNT(checkFooter));
            break;
        case PAGE_SIMULATE:
            menuFrame_drawFooter(simulateFooter, ARRAY_COUNT(simulateFooter));
            break;
        case PAGE_FORFEIT:
            menuFrame_drawFooter(forfeitFooter, ARRAY_COUNT(forfeitFooter));
            break;
    }
}

void seasonSettle_draw(void) {
    char text[96];

    if (page != PAGE_IMPORT) {
        menuFrame_drawHelpLines(getHelp(), note);
    }
    screenDraw_rect(0.0f, 0.0f, 640.0f, 352.0f, SHADE);
    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuFrame_append(menuFrame_append(menuFrame_append(text, getName(0)), " - "), getName(1));
    menuDraw_text(text, WINDOW_X + 22.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 260.0f);
    if (page == PAGE_IMPORT) {
        seasonImport_draw(WINDOW_X, WINDOW_Y, WINDOW_WIDTH);
        return;
    }
    if (page == PAGE_CHOICES) {
        menuDraw_text(stadiumNames_get(season_getMatchStadium()), 320.0f, WINDOW_Y + 44.0f, 11.0f, &menuSelectedText, MENU_TEXT_CENTER, 300.0f);
        seasonSetup_writeGameRules(text);
        menuDraw_text(text, 320.0f, WINDOW_Y + 62.0f, 9.5f, &quietText, MENU_TEXT_CENTER, WINDOW_WIDTH - 40.0f);
        drawChoices();
    } else {
        menuDraw_text(getQuestion(), 320.0f, WINDOW_Y + 62.0f, 12.0f, &menuSelectedText, MENU_TEXT_CENTER, WINDOW_WIDTH - 40.0f);
        if (page != PAGE_SIMULATE) {
            drawTeams(page != PAGE_FORFEIT);
        }
    }
    drawFooter();
}
