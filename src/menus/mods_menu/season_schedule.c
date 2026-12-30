#include "menus/mods_menu/season_schedule.h"
#include "main/mods/menu_frame.h"
#include "main/mods/stadium_names.h"
#include "string.h"

#define MOST_ROWS (SEASON_MOST_DAYS * SEASON_MOST_TEAMS / 2 + SEASON_MOST_PLAYOFF_GAMES)
#define PLAYOFFS 0xFF // instead of a day

typedef struct ScheduleRow {
    u8 day; // or PLAYOFFS
    u8 game;
} ScheduleRow;

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static ScheduleRow rows[MOST_ROWS];
static int rowCount;
static int cursor;

static void addRow(int day, int game) {
    rows[rowCount].day = day;
    rows[rowCount].game = game;
    rowCount++;
}

static BOOL isChosen(const ScheduleRow* row) {
    return season_getPhase() != SEASON_PHASE_OVER && row->game == season.game &&
           row->day == (season.isInPlayoffs ? PLAYOFFS : season.day);
}

void seasonSchedule_open(void) {
    int day;
    int game;
    int i;

    rowCount = cursor = 0;
    for (day = 0; day < season_getDays(&season.rules); day++) {
        for (game = 0; game < SEASON_MOST_GAMES_PER_DAY; game++) {
            if (season_getTeam(day, game, 0) != TOURNAMENT_NOBODY && season_getTeam(day, game, 1) != TOURNAMENT_NOBODY) {
                addRow(day, game);
            }
        }
    }
    for (game = 0; game < season_getPlayoffGames(); game++) {
        addRow(PLAYOFFS, game);
    }
    for (i = 0; i < rowCount; i++) {
        if (isChosen(&rows[i])) {
            cursor = i;
        }
    }
}

static BOOL isPlayed(const ScheduleRow* row) {
    if (row->day == PLAYOFFS) {
        return season.isInPlayoffs && season_getPlayoffWinner(row->game) != TOURNAMENT_NOBODY;
    }
    return season.games[row->day][row->game].runs[0] != SEASON_NOT_PLAYED;
}

static void choose(void) {
    const ScheduleRow* row = &rows[cursor];

    if ((row->day == PLAYOFFS) == season.isInPlayoffs) {
        season_chooseGame(row->day == PLAYOFFS ? 0 : row->day, row->game);
    }
}

void seasonSchedule_move(int direction) {
    cursor = (cursor + rowCount + direction) % rowCount;
    choose();
}

void seasonSchedule_moveDay(int direction) {
    int day = rows[cursor].day;

    while (rows[cursor].day == day && cursor + direction >= 0 && cursor + direction < rowCount) {
        cursor += direction;
    }
    while (cursor > 0 && rows[cursor - 1].day == rows[cursor].day) {
        cursor--;
    }
    choose();
}

const char* seasonSchedule_getProblem(void) {
    const ScheduleRow* row = &rows[cursor];

    if (isChosen(row)) {
        return NULL;
    }
    if (isPlayed(row)) {
        return "This game is over.";
    }
    if (row->day == PLAYOFFS) {
        return "The teams of this game aren't known yet.";
    }
    return "The computer plays this one when its day comes.";
}

// ---- Drawing ----

#define WINDOW_X 14.0f
#define WINDOW_Y 44.0f
#define WINDOW_WIDTH 612.0f
#define WINDOW_HEIGHT 300.0f
#define ROWS_Y (WINDOW_Y + MENU_WINDOW_TOP)
#define ROWS_HEIGHT (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM)
#define TITLE_Y (WINDOW_Y + 15.0f)
#define ROWS_SHOWN 11
#define PITCH (ROWS_HEIGHT / ROWS_SHOWN)
#define TEXT_SIZE 9.5f
#define SMALL_SIZE 8.5f
#define CURSOR_COLOR 0xF2A02C60

#define DAY_X (WINDOW_X + 40.0f)
#define AT_X (WINDOW_X + 204.0f) // between the two teams
#define TEAM_WIDTH 120.0f
#define STADIUM_X (WINDOW_X + 348.0f)
#define STADIUM_WIDTH 158.0f
#define RESULT_X (WINDOW_X + WINDOW_WIDTH - 24.0f)

static BOOL isSourceGame(int source) {
    return source >= SEASON_WINNER_OF;
}

void seasonSchedule_writePlayoffSide(int game, int side, char* text) {
    int team = season_getPlayoffTeam(game, side);
    int source = season_getPlayoffSource(game, side);

    if (team != TOURNAMENT_NOBODY) {
        strcpy(text, season.teams[team].name);
    } else if (!isSourceGame(source)) {
        menuFrame_writeNumber(menuFrame_append(text, "Seed "), source + 1);
    } else {
        text = menuFrame_append(text, source < SEASON_LOSER_OF ? "Winner of " : "Loser of ");
        text[0] = 'A' + source % SEASON_WINNER_OF;
        text[1] = '\0';
    }
}

static BOOL isHuman(int team) {
    return team != TOURNAMENT_NOBODY && season.teams[team].player == TOURNAMENT_PLAYER_HUMAN;
}

// The teams of people are white. After a game, its winner is orange.
static void drawSide(const ScheduleRow* row, int side, int winner, f32 y) {
    int team = row->day == PLAYOFFS ? season_getPlayoffTeam(row->game, side) : season_getTeam(row->day, row->game, side);
    const MenuTextStyle* style = winner == side ? &menuSelectedText : isHuman(team) ? &menuValueText : &quietText;
    char text[SAVED_TEAM_NAME_LENGTH + 16];

    if (row->day == PLAYOFFS) {
        seasonSchedule_writePlayoffSide(row->game, side, text);
    } else {
        strcpy(text, season.teams[team].name);
    }
    menuDraw_text(text, side == 0 ? AT_X - 16.0f : AT_X + 16.0f, y, TEXT_SIZE, style, side == 0 ? MENU_TEXT_RIGHT : MENU_TEXT_LEFT,
                  TEAM_WIDTH);
}

static void drawResult(const ScheduleRow* row, f32 y) {
    const u8* result = season.games[row->day % SEASON_MOST_DAYS][row->game].runs;
    u8 wins[2];
    char text[16];

    if (row->day == PLAYOFFS) {
        wins[0] = season_getPlayoffWins(row->game, 0);
        wins[1] = season_getPlayoffWins(row->game, 1);
        result = season_getWinsNeeded(row->game) > 1 ? wins : season.playoffs[row->game].runs;
        if (!season.isInPlayoffs || season_countPlayoffGames(row->game) == 0) {
            return;
        }
    } else if (!isPlayed(row)) {
        return;
    }
    menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, result[0]), "-"), result[1]);
    menuDraw_text(text, RESULT_X, y, TEXT_SIZE, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

static void drawRow(int i, BOOL isFirst, f32 y) {
    const ScheduleRow* row = &rows[i];
    int winner = TOURNAMENT_NOBODY;
    char text[8];

    if (i == cursor) {
        screenDraw_rect(WINDOW_X + MENU_WINDOW_SIDE, y - 0.5f * PITCH, WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE, PITCH, CURSOR_COLOR);
    }
    if (row->day == PLAYOFFS) {
        text[0] = 'A' + row->game; // as on the page with the playoffs
        text[1] = '\0';
        menuDraw_text(text, DAY_X, y, TEXT_SIZE, &titleText, MENU_TEXT_CENTER, 0.0f);
        if (isPlayed(row)) {
            winner = season_getPlayoffWinner(row->game);
        }
    } else {
        if (isFirst || rows[i - 1].day != row->day) {
            menuFrame_writeNumber(text, row->day + 1);
            menuDraw_text(text, DAY_X, y, TEXT_SIZE, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        }
        if (isPlayed(row)) {
            winner = season.games[row->day][row->game].runs[1] > season.games[row->day][row->game].runs[0];
        }
    }
    // The trade deadline comes right before this game.
    if (season_canTrade() && !isFirst && row->day == season_getTradeDays(&season.rules) && rows[i - 1].day != row->day) {
        screenDraw_rect(WINDOW_X + MENU_WINDOW_SIDE, y - 0.5f * PITCH - 1.0f, WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE, 2.0f, 0xFF9A20FF);
    }
    drawSide(row, 0, winner, y);
    // In a longer round, they take turns at home.
    menuDraw_text(row->day == PLAYOFFS && season_getWinsNeeded(row->game) > 1 ? "vs" : "at", AT_X, y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    drawSide(row, 1, winner, y);
    menuDraw_text(stadiumNames_get(season_getStadium(row->day == PLAYOFFS, row->day, row->game)), STADIUM_X, y, TEXT_SIZE,
                  isPlayed(row) ? &quietText : &menuValueText, MENU_TEXT_LEFT, STADIUM_WIDTH);
    drawResult(row, y);
}

void seasonSchedule_draw(void) {
    int first = cursor - ROWS_SHOWN / 2;
    int i;

    if (first > rowCount - ROWS_SHOWN) {
        first = rowCount - ROWS_SHOWN;
    }
    if (first < 0) {
        first = 0;
    }
    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("Schedule", WINDOW_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("STADIUM", STADIUM_X, TITLE_Y, SMALL_SIZE, &quietText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("RESULT", RESULT_X, TITLE_Y, SMALL_SIZE, &quietText, MENU_TEXT_RIGHT, 0.0f);
    for (i = 0; i < ROWS_SHOWN; i++) {
        f32 y = ROWS_Y + (i + 0.5f) * PITCH;

        if (i % 2 == 0) {
            screenDraw_rect(WINDOW_X + MENU_WINDOW_SIDE, y - 0.5f * PITCH, WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE, PITCH,
                            MENU_WINDOW_STRIPE);
        }
        if (first + i < rowCount) {
            drawRow(first + i, i == 0, y);
        }
    }
}
