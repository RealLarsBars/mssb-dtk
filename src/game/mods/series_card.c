#include "game/mods/series_card.h"
#include "game/match_setup/game_logic_types.h"
#include "game/mods/book_draw.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/menu_draw.h"
#include "main/mods/series.h"
#include "main/team_management/roster_data.h"
#include "string.h"

#define CENTER_X 320.0f
#define CARD_Y 272.0f
#define CARD_WIDTH 320.0f
#define CARD_HEIGHT 92.0f
#define CARD_EDGE 5.0f
#define TITLE_HEIGHT 26.0f
#define BODY_Y (CARD_Y + TITLE_HEIGHT)
#define BODY_HEIGHT (CARD_HEIGHT - TITLE_HEIGHT - CARD_EDGE)

// How far from the middle a team has its things
#define SCORE_X 21.0f
#define WINS_X 62.0f
#define FACE_X 128.0f
#define WIN_PITCH 15.0f
#define WIN_SIZE 11.0f

#define TEXT_LENGTH 32

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xDCE0E4FF, FALSE, FALSE };
static const MenuTextStyle scoreText = { BOOK_INK, BOOK_INK, FALSE, FALSE };

static void writeTeam(int team, char* text) {
    if (g_GameLogic.teamIsCPU[team]) {
        strcpy(text, "CPU");
    } else {
        strcpy(text, "P1");
        text[1] += g_GameLogic.teamPort[team];
    }
}

static void writeStanding(char* text) {
    int lead = series_getWins(0) - series_getWins(1);

    if (lead == 0) {
        strcpy(text, "Series tied");
        return;
    }
    writeTeam(lead > 0 ? 0 : 1, text);
    strcat(text, series_getWinner() >= 0 ? " wins the series" : " leads the series");
}

static void drawTeam(int team) {
    int character = inMemRoster[team][g_GameLogic.Team_CaptainRosterLoc[team]].stats.CharID;
    f32 side = team == 0 ? -1.0f : 1.0f;
    f32 centerY = BODY_Y + 0.5f * BODY_HEIGHT;
    char number[2];
    int i;

    if (character >= 0 && character < NUM_CHOOSABLE_CHARACTERS) {
        bookDraw_face(character, CENTER_X + side * FACE_X, centerY, 46.0f);
    }
    bookDraw_port(team, CENTER_X + side * (WINS_X + WIN_PITCH), centerY - 13.0f, 17.0f);
    for (i = 0; i < series_getWinsNeeded(); i++) {
        // Filled from the middle outwards
        f32 x = CENTER_X + side * (WINS_X + WIN_PITCH + WIN_PITCH * (i - 0.5f * (series_getWinsNeeded() - 1)));

        if (i < series_getWins(team)) {
            menuDraw_orangePill(x - 0.5f * WIN_SIZE, centerY + 12.0f, WIN_SIZE, WIN_SIZE);
        } else {
            menuDraw_pill(x - 0.5f * WIN_SIZE, centerY + 12.0f, WIN_SIZE, WIN_SIZE, 0x8C9691FF);
        }
    }
    number[0] = '0' + series_getWins(team);
    number[1] = '\0';
    menuDraw_text(number, CENTER_X + side * SCORE_X, centerY, 24.0f, &scoreText, MENU_TEXT_CENTER, 0.0f);
}

void seriesCard_draw(void) {
    f32 x = CENTER_X - 0.5f * CARD_WIDTH;
    char text[TEXT_LENGTH];

    if (!series_isOn()) {
        return;
    }
    bookDraw_frame(x, CARD_Y, CARD_WIDTH, CARD_HEIGHT);
    screenDraw_rect(x + CARD_EDGE, BODY_Y, CARD_WIDTH - 2.0f * CARD_EDGE, BODY_HEIGHT, BOOK_PAPER);
    strcpy(text, "Best of 0");
    text[8] += series_getLength();
    menuDraw_text(text, x + 12.0f, CARD_Y + 14.0f, 10.5f, &titleText, MENU_TEXT_LEFT, 0.0f);
    writeStanding(text);
    menuDraw_text(text, x + CARD_WIDTH - 12.0f, CARD_Y + 14.0f, 10.5f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    menuDraw_text("-", CENTER_X, BODY_Y + 0.5f * BODY_HEIGHT, 24.0f, &scoreText, MENU_TEXT_CENTER, 0.0f);
    drawTeam(0);
    drawTeam(1);
}
