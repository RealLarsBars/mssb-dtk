#include "menus/mods_menu/season_menu.h"
#include "main/frontend/mb_subfunc.h"
#include "main/team_management/orderchange.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/saved_teams.h"
#include "main/mods/season.h"
#include "main/mods/stadium_names.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/rematch_teams.h"
#include "menus/mods_menu/tournament_menu.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    PICTURE_FACES = 153, // + CHAR_ID
    ICON_ARROW_UP = 346,
};

typedef enum _STEP { STEP_ENTER, STEP_OPEN, STEP_SETUP, STEP_SEASON, STEP_LEAVE } STEP;

typedef enum _PAGE { PAGE_TABLE, PAGE_RESULTS, PAGE_TEAM, PAGE_COUNT } PAGE;

typedef enum _ROW { ROW_TEAM, ROW_LEVEL, ROW_DAYS, ROW_COUNT } ROW;

#define LEVEL_MIXED 3 // after those of TOURNAMENT_PLAYER_CPU_*

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static BOOL isStartingGame;
static BOOL isSetupShown;
static int page;
static int row;
static int stadium; // of the next game

// Kept for the next season
static int choice; // a captain with random teammates, or after them a saved team
static u8 level = TOURNAMENT_PLAYER_CPU_NORMAL - TOURNAMENT_PLAYER_CPU_WEAK;
static BOOL isLong;

// ---- Starting a season ----

#define CHOICE_COUNT (NUM_CAPTAINS + SAVED_TEAM_COUNT)

static int getCaptain(int index) {
    return index < NUM_CAPTAINS ? captainIDOrderedOnCapSS[index] : savedTeams_getCaptain(index - NUM_CAPTAINS);
}

static const char* getChoiceName(void) {
    return choice < NUM_CAPTAINS ? characterNames[getCaptain(choice)] : savedTeams[choice - NUM_CAPTAINS].name;
}

static void changeTeam(int direction) {
    do {
        choice = (choice + CHOICE_COUNT + direction) % CHOICE_COUNT;
    } while (choice >= NUM_CAPTAINS && !savedTeams_isSaved(choice - NUM_CAPTAINS));
}

// The player's captain, then random other ones
static void pickCaptains(int* captains) {
    int count = 1;
    int i;

    captains[0] = getCaptain(choice);
    while (count < SEASON_TEAMS) {
        captains[count] = captainIDOrderedOnCapSS[randRangeInclusive(0, NUM_CAPTAINS - 1)];
        for (i = 0; i < count && captains[i] != captains[count]; i++) {}
        if (i == count) {
            count++;
        }
    }
}

// Every captain's teammates are drafted now, two teams at a time as the game does.
static void createSeason(void) {
    int captains[SEASON_TEAMS];
    int i;
    int side;

    pickCaptains(captains);
    for (i = 0; i < SEASON_TEAMS; i += TEAMS_PER_GAME) {
        for (side = 0; side < TEAMS_PER_GAME; side++) {
            Static_Stats_Tables.captainSelectedID[side] = captains[i + side];
        }
        matchTeams_draft();
        for (side = 0; side < TEAMS_PER_GAME; side++) {
            TournamentTeam* team = &season.teams[i + side];

            memset(team, 0, sizeof(*team));
            team->player = level == LEVEL_MIXED
                               ? randRangeInclusive(TOURNAMENT_PLAYER_CPU_WEAK, TOURNAMENT_PLAYER_CPU_STRONG)
                               : TOURNAMENT_PLAYER_CPU_WEAK + level;
            savedTeams_copyFromLineup(&team->team, side, characterNames[captains[i + side]]);
        }
    }
    season.teams[0].player = TOURNAMENT_PLAYER_HUMAN;
    if (choice >= NUM_CAPTAINS) {
        season.teams[0].team = savedTeams[choice - NUM_CAPTAINS];
    }
    season_start(isLong ? SEASON_MOST_DAYS : SEASON_ROUND);
}

// ---- Input ----

static BOOL hasNextGame(void) {
    return season_getPhase() != SEASON_PHASE_OVER;
}

static void leave(BOOL isStarting) {
    isStartingGame = isStarting;
    step = STEP_LEAVE;
    playModsMenuSound(isStarting ? MENU_SFX_CONFIRM : MENU_SFX_CANCEL);
    changeScene(isStarting ? SCENE_TRANSITION_TO_MATCH : SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

static void showSetup(void) {
    if (choice >= NUM_CAPTAINS && !savedTeams_isSaved(choice - NUM_CAPTAINS)) {
        choice = 0;
    }
    row = ROW_TEAM;
    isSetupShown = TRUE;
    step = STEP_SETUP;
}

static void showSeason(void) {
    page = PAGE_TABLE;
    if (hasNextGame()) {
        stadium = season_getHomeStadium();
    }
    isSetupShown = FALSE;
    step = STEP_SEASON;
}

static void changeNumber(int* number, int count, int direction) {
    if (*number + direction >= 0 && *number + direction < count) {
        *number += direction;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void changeRow(int direction) {
    int value = row == ROW_LEVEL ? level : isLong;

    switch (row) {
        case ROW_TEAM:
            changeTeam(direction);
            playModsMenuSound(MENU_SFX_CURSOR);
            break;
        case ROW_LEVEL:
            changeNumber(&value, LEVEL_MIXED + 1, direction);
            level = value;
            break;
        case ROW_DAYS:
            changeNumber(&value, 2, direction);
            isLong = value;
            break;
    }
}

static void updateSetup(u16 pressed, u16 repeated) {
    if (pressed & INPUT_BUTTON_B) {
        if (season_getPhase() != SEASON_PHASE_NONE) {
            showSeason();
            playModsMenuSound(MENU_SFX_CANCEL);
        } else {
            leave(FALSE);
        }
    } else if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        createSeason();
        showSeason();
        playModsMenuSound(MENU_SFX_CONFIRM);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        row = (row + ROW_COUNT + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % ROW_COUNT;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        changeRow((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
    }
}

static void updateSeason(u16 pressed, u16 repeated) {
    if (pressed & INPUT_BUTTON_B) {
        leave(FALSE);
    } else if (pressed & INPUT_BUTTON_Y) {
        showSetup(); // the old one stays until the new one begins
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        page = (page + PAGE_COUNT + ((pressed & INPUT_TRIGGER_L) ? -1 : 1)) % PAGE_COUNT;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (!hasNextGame()) {
        return;
    } else if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        leave(TRUE);
    } else if ((repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) && page == PAGE_TABLE) {
        stadium = stadiumNames_getNext(stadium, (repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

// ---- Drawing ----

#define ROW_PITCH 44.0f
#define FIRST_ROW_Y (MENU_PANEL_Y + 34.0f)
#define PANEL_HEIGHT (ROW_COUNT * ROW_PITCH + 22.0f)
#define VALUE_X 370.0f
#define ARROW_DISTANCE 130.0f
#define FACE_DISTANCE 98.0f

#define WINDOW_Y 44.0f
#define WINDOW_HEIGHT 300.0f
#define ROWS_Y (WINDOW_Y + MENU_WINDOW_TOP)
#define ROWS_HEIGHT (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM)
#define TITLE_Y (WINDOW_Y + 15.0f)
#define TITLE_SIZE 11.0f
#define TEXT_SIZE 10.5f
#define SMALL_SIZE 8.5f
#define FACE_SIZE 25.0f
#define PLAYER_COLOR 0xF2A02C60 // behind the player's own team
#define LINE_COLOR 0x9DB6CCFF

#define LEFT_X 14.0f
#define LEFT_WIDTH 336.0f
#define RIGHT_X 358.0f
#define RIGHT_WIDTH 268.0f
#define RIGHT_CENTER (RIGHT_X + 0.5f * RIGHT_WIDTH)
#define FULL_WIDTH 612.0f

static void drawFace(int character, f32 x, f32 y, f32 size) {
    screenDraw_icon(GLYPHS, PICTURE_FACES + character, x, y, size, 0, COLOR_WHITE);
}

static void drawArrows(f32 x, f32 y, f32 distance) {
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - distance, y, 16.0f, 3, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, x + distance, y, 16.0f, 1, COLOR_WHITE);
}

static void drawSetup(void) {
    static const FooterItem footer[] = {
        { FOOTER_UP_DOWN, "Move" },
        { FOOTER_ARROWS, "Change" },
        { FOOTER_A, "Begin" },
        { FOOTER_B, "Back" },
    };
    static const char* const levels[] = { "WEAK", "NORMAL", "STRONG", "MIXED" };
    static const char* const lengths[] = { "7 GAMES", "14 GAMES" };
    const char* note =
        season_getPhase() == SEASON_PHASE_NONE || !hasNextGame() ? "" : "This replaces the season you are playing.";
    f32 y = FIRST_ROW_Y;

    menuFrame_drawHeader("New Season", ICON_TEAMS);
    menuFrame_drawPanel(PANEL_HEIGHT);
    menuFrame_drawRow("Your Team", y, TRUE, row == ROW_TEAM);
    if (row == ROW_TEAM) {
        drawArrows(VALUE_X, y, ARROW_DISTANCE);
    }
    drawFace(getCaptain(choice), VALUE_X - FACE_DISTANCE, y, 30.0f);
    menuDraw_text(getChoiceName(), VALUE_X + 10.0f, y, TEXT_SIZE, &menuValueText, MENU_TEXT_CENTER, 170.0f);
    y += ROW_PITCH;
    menuFrame_drawRow("CPU Level", y, FALSE, row == ROW_LEVEL);
    menuFrame_drawChoices(y, levels, ARRAY_COUNT(levels), level, FALSE);
    y += ROW_PITCH;
    menuFrame_drawRow("Length", y, FALSE, row == ROW_DAYS);
    menuFrame_drawChoices(y, lengths, ARRAY_COUNT(lengths), isLong, FALSE);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    switch (row) {
        case ROW_TEAM:
            menuFrame_drawHelp("Your Team",
                               choice < NUM_CAPTAINS
                                   ? "This captain with random teammates.\nYou keep them for the whole season."
                                   : "One of your saved teams.\nYou keep it for the whole season.",
                               note);
            break;
        case ROW_LEVEL:
            menuFrame_drawHelp("CPU Level",
                               level == LEVEL_MIXED ? "Each of the 7 other teams is weak, normal or strong\nat random."
                                                    : "How well the 7 other teams play.",
                               note);
            break;
        default:
            menuFrame_drawHelp(
                "Length",
                isLong ? "You play every team twice, at home and away.\nThen the best four teams play for the cup."
                       : "You play every team once.\nThen the best four teams play for the cup.",
                note);
            break;
    }
}

static const char* getTeamName(int team) {
    return season.teams[team].team.name;
}

static int getTeamFace(int team) {
    return SAVED_TEAM_CAPTAIN(&season.teams[team].team);
}

static char* writeRecord(char* end, const SeasonRecord* record) {
    return menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(end, record->wins), "-"), record->losses);
}

static void drawStripe(int i, f32 x, f32 y, f32 width, f32 height) {
    if (i % 2 == 0) {
        screenDraw_rect(x + MENU_WINDOW_SIDE, y - 0.5f * height, width - 2.0f * MENU_WINDOW_SIDE, height,
                        MENU_WINDOW_STRIPE);
    }
}

static void drawNumber(int number, f32 x, f32 y, const MenuTextStyle* style) {
    char text[8];

    menuFrame_writeNumber(text, number);
    menuDraw_text(text, x, y, TEXT_SIZE, style, MENU_TEXT_CENTER, 0.0f);
}

static void drawTable(void) {
    f32 pitch = ROWS_HEIGHT / SEASON_TEAMS;
    u8 order[SEASON_TEAMS];
    int i;

    menuDraw_window(LEFT_X, WINDOW_Y, LEFT_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("Standings", LEFT_X + 22.0f, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("W", LEFT_X + 222.0f, TITLE_Y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("L", LEFT_X + 254.0f, TITLE_Y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("RUNS", LEFT_X + 297.0f, TITLE_Y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    season_getOrder(order);
    for (i = 0; i < SEASON_TEAMS; i++) {
        f32 y = ROWS_Y + (i + 0.5f) * pitch;
        int team = order[i];
        SeasonRecord record;
        int runs;
        char text[8];

        season_getRecord(team, &record);
        drawStripe(i, LEFT_X, y, LEFT_WIDTH, pitch);
        if (team == 0) {
            screenDraw_rect(LEFT_X + MENU_WINDOW_SIDE, y - 0.5f * pitch, LEFT_WIDTH - 2.0f * MENU_WINDOW_SIDE, pitch,
                            PLAYER_COLOR);
        }
        drawNumber(i + 1, LEFT_X + 27.0f, y, i < SEASON_PLAYOFF_TEAMS ? &menuSelectedText : &quietText);
        drawFace(getTeamFace(team), LEFT_X + 54.0f, y, FACE_SIZE);
        menuDraw_text(getTeamName(team), LEFT_X + 74.0f, y, TEXT_SIZE, &menuValueText, MENU_TEXT_LEFT, 128.0f);
        drawNumber(record.wins, LEFT_X + 222.0f, y, &menuValueText);
        drawNumber(record.losses, LEFT_X + 254.0f, y, &menuValueText);
        runs = record.runsFor - record.runsAgainst;
        text[0] = '-';
        menuFrame_writeNumber(runs < 0 ? &text[1] : text, runs < 0 ? -runs : runs);
        menuDraw_text(text, LEFT_X + 297.0f, y, TEXT_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    }
    // The teams above the line reach the playoffs.
    screenDraw_rect(LEFT_X + MENU_WINDOW_SIDE, ROWS_Y + SEASON_PLAYOFF_TEAMS * pitch - 1.0f,
                    LEFT_WIDTH - 2.0f * MENU_WINDOW_SIDE, 2.0f, LINE_COLOR);
}

static void drawSide(int team, const char* label, f32 x) {
    SeasonRecord record;
    char text[12];

    season_getRecord(team, &record);
    writeRecord(text, &record);
    drawFace(getTeamFace(team), x, WINDOW_Y + 112.0f, 60.0f);
    menuDraw_text(getTeamName(team), x, WINDOW_Y + 154.0f, TEXT_SIZE, &menuValueText, MENU_TEXT_CENTER, 104.0f);
    menuDraw_text(text, x, WINDOW_Y + 173.0f, TEXT_SIZE, &menuSelectedText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text(label, x, WINDOW_Y + 191.0f, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
}

static void drawNextGame(void) {
    static const char* const levels[] = { "Weak CPU team", "Normal CPU team", "Strong CPU team" };
    BOOL isAtHome = season_isAtHome();
    int opponent = season_getOpponent();
    SEASON_PHASE phase = season_getPhase();
    char text[24];

    menuDraw_window(RIGHT_X, WINDOW_Y, RIGHT_WIDTH, WINDOW_HEIGHT);
    if (phase == SEASON_PHASE_DAYS) {
        menuFrame_writeNumber(
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Game "), season.day + 1), " of "),
            season.dayCount);
    } else {
        strcpy(text, phase == SEASON_PHASE_FINAL ? "Final" : "Semifinal");
    }
    menuDraw_text(text, RIGHT_X + 22.0f, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_LEFT, 0.0f);
    drawSide(0, isAtHome ? "HOME" : "AWAY", RIGHT_CENTER - 62.0f);
    drawSide(opponent, isAtHome ? "AWAY" : "HOME", RIGHT_CENTER + 62.0f);
    menuDraw_text("VS", RIGHT_CENTER, WINDOW_Y + 112.0f, 12.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    drawArrows(RIGHT_CENTER, WINDOW_Y + 232.0f, 112.0f);
    menuDraw_text(stadiumNames_get(stadium), RIGHT_CENTER, WINDOW_Y + 232.0f, TEXT_SIZE, &menuValueText,
                  MENU_TEXT_CENTER, 196.0f);
    menuDraw_text(levels[season.teams[opponent].player - TOURNAMENT_PLAYER_CPU_WEAK], RIGHT_CENTER, WINDOW_Y + 258.0f,
                  SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
}

static void drawChampion(void) {
    int champion = season_getChampion();

    menuDraw_window(RIGHT_X, WINDOW_Y, RIGHT_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("Champion", RIGHT_X + 22.0f, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_LEFT, 0.0f);
    drawFace(getTeamFace(champion), RIGHT_CENTER, WINDOW_Y + 128.0f, 100.0f);
    menuDraw_text(getTeamName(champion), RIGHT_CENTER, WINDOW_Y + 198.0f, 14.0f, &menuSelectedText, MENU_TEXT_CENTER,
                  210.0f);
    menuDraw_text(champion == 0 ? "You won the season" : "This team won the season", RIGHT_CENTER, WINDOW_Y + 222.0f,
                  TEXT_SIZE, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

// A game of the player's in the list of results
static void drawResult(const char* label, int opponent, BOOL isAtHome, const SeasonGame* game, f32 x, f32 y) {
    BOOL isPlayed = game->runs[0] != SEASON_NOT_PLAYED;
    int own = isAtHome;
    char text[16];

    menuDraw_text(label, x + 18.0f, y, TEXT_SIZE, &quietText, MENU_TEXT_CENTER, 30.0f);
    menuDraw_text(isAtHome ? "vs" : "at", x + 46.0f, y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    drawFace(getTeamFace(opponent), x + 70.0f, y, FACE_SIZE);
    menuDraw_text(getTeamName(opponent), x + 88.0f, y, TEXT_SIZE, isPlayed ? &menuValueText : &quietText,
                  MENU_TEXT_LEFT, 116.0f);
    if (isPlayed) {
        BOOL hasWon = game->runs[own] > game->runs[own ^ 1];

        menuFrame_writeNumber(
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, hasWon ? "W " : "L "), game->runs[own]), "-"),
            game->runs[own ^ 1]);
        menuDraw_text(text, x + 280.0f, y, TEXT_SIZE, hasWon ? &menuSelectedText : &quietText, MENU_TEXT_RIGHT, 0.0f);
    }
}

static void drawResults(void) {
    f32 pitch = ROWS_HEIGHT / (SEASON_ROUND + 1);
    f32 bottomY = ROWS_Y + (SEASON_ROUND + 0.5f) * pitch;
    BOOL isInPlayoffs = FALSE;
    int day;
    int i;
    int x = 0;

    menuDraw_window(LEFT_X, WINDOW_Y, FULL_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("Your Games", LEFT_X + 22.0f, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_LEFT, 0.0f);
    for (day = 0; day < SEASON_ROUND + 1; day++) {
        drawStripe(day, LEFT_X, ROWS_Y + (day + 0.5f) * pitch, FULL_WIDTH, pitch);
    }
    for (day = 0; day < season.dayCount; day++) {
        int game = season_getGame(day);
        BOOL isAtHome = season_getTeam(day, game, 1) == 0;
        char label[4];

        menuFrame_writeNumber(label, day + 1);
        drawResult(label, season_getTeam(day, game, !isAtHome), isAtHome, &season.games[day][game],
                   LEFT_X + 10.0f + day / SEASON_ROUND * 294.0f, ROWS_Y + (day % SEASON_ROUND + 0.5f) * pitch);
    }
    // The last row is for the playoffs.
    for (i = 0; i < SEASON_PLAYOFF_GAMES; i++) {
        BOOL isAtHome = season_getPlayoffTeam(i, 1) == 0;
        int opponent = season_getPlayoffTeam(i, !isAtHome);

        if ((isAtHome || season_getPlayoffTeam(i, 0) == 0)) {
            isInPlayoffs = TRUE;
            if (opponent != TOURNAMENT_NOBODY) {
                drawResult(i == SEASON_PLAYOFF_GAMES - 1 ? "FINAL" : "SEMI", opponent, isAtHome, &season.playoffs[i],
                           LEFT_X + 10.0f + x++ * 294.0f, bottomY);
            }
        }
    }
    if (!isInPlayoffs) {
        menuDraw_text(season.day < season.dayCount ? "The playoffs come after these games."
                                                   : "Your team didn't reach the playoffs.",
                      LEFT_X + 0.5f * FULL_WIDTH, bottomY, TEXT_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    }
}

// Like .333, or 1.000
static void drawAverage(int hits, int atBats, f32 x, f32 y) {
    char text[8];
    int average;

    if (atBats == 0) {
        menuDraw_text("-", x, y, TEXT_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
        return;
    }
    average = (hits * 1000 + atBats / 2) / atBats;
    text[0] = '1';
    text[1] = '.';
    text[2] = '0' + average / 100 % 10;
    text[3] = '0' + average / 10 % 10;
    text[4] = '0' + average % 10;
    text[5] = '\0';
    menuDraw_text(average >= 1000 ? text : &text[1], x, y, TEXT_SIZE, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

static void drawEarnedRunAverage(const SeasonStats* stats, f32 x, f32 y) {
    char text[12];
    char* end;
    int hundredths = (stats->earnedRuns * 27 * 100 + stats->outsPitched / 2) / stats->outsPitched;

    if (hundredths > 9999) {
        hundredths = 9999;
    }
    end = menuFrame_append(menuFrame_writeNumber(text, hundredths / 100), ".");
    end = menuFrame_writeNumber(end, hundredths / 10 % 10);
    menuFrame_writeNumber(end, hundredths % 10);
    menuDraw_text(text, x, y, TEXT_SIZE, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

static void drawTeam(void) {
    static const char* const titles[] = { "AVG", "H", "HR", "RBI", "ERA", "IP", "SO" };
    static const f32 columns[] = { 290.0f, 340.0f, 384.0f, 428.0f, 482.0f, 534.0f, 576.0f };
    const SavedTeam* team = &season.teams[0].team;
    f32 pitch = ROWS_HEIGHT / PLAYERS_PER_TEAM;
    int i;

    menuDraw_window(LEFT_X, WINDOW_Y, FULL_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(team->name, LEFT_X + 22.0f, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_LEFT, 200.0f);
    for (i = 0; i < ARRAY_COUNT(titles); i++) {
        menuDraw_text(titles[i], LEFT_X + columns[i], TITLE_Y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const SavedPlayer* player = &team->players[i];
        const SeasonStats* stats = &season.stats[i];
        f32 y = ROWS_Y + (i + 0.5f) * pitch;

        drawStripe(i, LEFT_X, y, FULL_WIDTH, pitch);
        drawNumber(i + 1, LEFT_X + 28.0f, y, &menuSelectedText);
        drawFace(player->character, LEFT_X + 54.0f, y, FACE_SIZE);
        menuDraw_text(characterNames[player->character], LEFT_X + 74.0f, y, TEXT_SIZE, &menuValueText, MENU_TEXT_LEFT,
                      140.0f);
        menuDraw_text(positionNames[player->position], LEFT_X + 240.0f, y, TEXT_SIZE, &quietText, MENU_TEXT_CENTER,
                      0.0f);
        drawAverage(stats->hits, stats->atBats, LEFT_X + columns[0], y);
        drawNumber(stats->hits, LEFT_X + columns[1], y, &menuValueText);
        drawNumber(stats->homeRuns, LEFT_X + columns[2], y, &menuValueText);
        drawNumber(stats->runsBattedIn, LEFT_X + columns[3], y, &menuValueText);
        if (stats->outsPitched != 0) {
            char innings[12];

            drawEarnedRunAverage(stats, LEFT_X + columns[4], y);
            menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(innings, stats->outsPitched / 3), "."),
                                  stats->outsPitched % 3);
            menuDraw_text(innings, LEFT_X + columns[5], y, TEXT_SIZE, &menuValueText, MENU_TEXT_CENTER, 0.0f);
            drawNumber(stats->strikeouts, LEFT_X + columns[6], y, &menuValueText);
        }
    }
}

static const char* getSeasonHelp(void) {
    switch (page) {
        case PAGE_RESULTS:
            return "All your games this season, with your runs first.";
        case PAGE_TEAM:
            return "Your players in batting order, with their stats\nof this season.";
    }
    switch (season_getPhase()) {
        case SEASON_PHASE_DAYS:
            return "The four teams above the line reach the playoffs.\nTeams with the same wins go by runs.";
        case SEASON_PHASE_SEMIFINAL:
            return "Win this game to play for the cup.\nLosing it ends your season.";
        case SEASON_PHASE_FINAL:
            return "This game is for the cup.";
        default:
            return "The season is over.";
    }
}

static void drawSeason(void) {
    static const FooterItem tableFooter[] = {
        { FOOTER_ARROWS, "Stadium" },
        { FOOTER_A, "Play" },
        { FOOTER_Y, "New Season" },
        { FOOTER_B, "Back" },
    };
    static const FooterItem overFooter[] = { { FOOTER_Y, "New Season" }, { FOOTER_B, "Back" } };

    menuFrame_drawHeader("Season", ICON_TEAMS);
    menuFrame_drawPageArrows();
    switch (page) {
        case PAGE_TABLE:
            drawTable();
            if (hasNextGame()) {
                drawNextGame();
            } else {
                drawChampion();
            }
            break;
        case PAGE_RESULTS:
            drawResults();
            break;
        case PAGE_TEAM:
            drawTeam();
            break;
    }
    menuFrame_drawHelpLines(getSeasonHelp(), "");
    if (!hasNextGame()) {
        menuFrame_drawFooter(overFooter, ARRAY_COUNT(overFooter));
    } else if (page == PAGE_TABLE) {
        menuFrame_drawFooter(tableFooter, ARRAY_COUNT(tableFooter));
    } else {
        menuFrame_drawFooter(&tableFooter[1], ARRAY_COUNT(tableFooter) - 1);
    }
}

static void drawTask(void) {
    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    if (isSetupShown) {
        drawSetup();
    } else {
        drawSeason();
    }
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

void seasonScreen(void) {
    const controllerInputStruct* input = &Static_Stats_Tables.controllerInputs[0];

    switch (step) {
        case STEP_ENTER:
            if (sceneTransition.covered) {
                step = STEP_OPEN;
            }
            break;
        case STEP_OPEN:
            isClosing = isStartingGame = FALSE;
            if (season_getPhase() == SEASON_PHASE_NONE) {
                showSetup();
            } else {
                showSeason();
            }
            menuDraw_init();
            insertSceneTask(openBackgroundTask, 0x3000);
            insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            break;
        case STEP_SETUP:
            if (sceneTransition.state == SCENE_TRANSITION_NONE) {
                updateSetup(input->newInput, input->processedInput);
            }
            break;
        case STEP_SEASON:
            if (sceneTransition.state == SCENE_TRANSITION_NONE) {
                updateSeason(input->newInput, input->processedInput);
            }
            break;
        case STEP_LEAVE:
            if (sceneTransition.covered) {
                if (isStartingGame) {
                    tournamentScreen_prepareMatch(&season.teams[0], &season.teams[season_getOpponent()], FALSE,
                                                  stadium);
                    g_d_GameSettings.home_AwaySetting = season_isAtHome();
                    tournament_startGame();
                }
                isClosing = TRUE;
                step = STEP_ENTER;
                changeScreenVariables(MENU_SCREEN_MAIN_MENU);
            }
            break;
    }
}

BOOL seasonScreen_takeResult(void) {
    BOOL result = isStartingGame;

    isStartingGame = FALSE;
    return result;
}
