#include "menus/mods_menu/season_history.h"
#include "main/mods/card_sharing.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/ui/spani_default.h"
#include "string.h"

#define PICTURE_FACES 153 // of UI_TAG_GLYPH_SHEETS, + CHAR_ID

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static int shown; // which one, from the oldest on

static int getBytes(int teamCount) {
    return OFFSET_OF(SeasonPast, teams) + teamCount * sizeof(SeasonPastTeam);
}

static const SeasonPast* get(int which) {
    const u8* place = seasonExtras.history;

    while (which-- > 0) {
        place += getBytes(((const SeasonPast*)place)->teamCount);
    }
    return (const SeasonPast*)place;
}

int seasonHistory_count(void) {
    int count = 0;
    int bytes = 0;

    while (bytes < seasonExtras.historyBytes) {
        bytes += getBytes(((const SeasonPast*)&seasonExtras.history[bytes])->teamCount);
        count++;
    }
    return count;
}

static void removeOldest(void) {
    int bytes = getBytes(get(0)->teamCount);
    int i;

    seasonExtras.historyBytes -= bytes;
    for (i = 0; i < seasonExtras.historyBytes; i++) {
        seasonExtras.history[i] = seasonExtras.history[i + bytes];
    }
}

static BOOL isThere(void) {
    int count = seasonHistory_count();
    int i;

    for (i = 0; i < count; i++) {
        if (get(i)->id == season.id) {
            return TRUE;
        }
    }
    return FALSE;
}

static int findPlace(const u8* places, int team) {
    int place = 0;

    while (places[place] != team) {
        place++;
    }
    return place;
}

void seasonHistory_add(void) {
    int bytes = getBytes(season.rules.teamCount);
    u8 places[SEASON_MOST_TEAMS];
    SeasonPast* past;
    int i;

    if (season.id == 0) {
        season.id = cardSharing_makeID() | 1; // it began before seasons had one
    }
    if (isThere()) {
        return;
    }
    while (seasonExtras.historyBytes + bytes > SEASON_HISTORY_BYTES) {
        removeOldest();
    }
    past = (SeasonPast*)&seasonExtras.history[seasonExtras.historyBytes];
    seasonExtras.historyBytes += bytes;
    memset(past, 0, bytes);
    past->id = season.id;
    past->number = ++seasonExtras.pastSeasons;
    past->teamCount = season.rules.teamCount;
    season_getPlaces(places);
    for (i = 0; i < season.rules.teamCount; i++) {
        SeasonRecord record;

        season_getRecord(places[i], &record);
        strcpy(past->teams[i].name, season.teams[places[i]].name);
        past->teams[i].wins = record.wins;
        past->teams[i].losses = record.losses;
    }
    for (i = 0; i < AWARD_COUNT; i++) {
        seasonAwards_find((AWARD)i, &past->awards[i]);
        if (past->awards[i].character != AWARD_NOBODY) {
            past->awards[i].team = findPlace(places, past->awards[i].team);
        }
    }
    season_keep();
}

void seasonHistory_open(void) {
    shown = seasonHistory_count() - 1;
}

void seasonHistory_move(int direction) {
    int count = seasonHistory_count();

    shown = (shown + count + direction) % count;
}

// ---- Drawing ----

#define WINDOW_Y 44.0f
#define WINDOW_HEIGHT 300.0f
#define ROWS_Y (WINDOW_Y + MENU_WINDOW_TOP)
#define ROWS_HEIGHT (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM)
#define TITLE_Y (WINDOW_Y + 15.0f)
#define LEFT_X 14.0f
#define LEFT_WIDTH 296.0f
#define RIGHT_X 318.0f
#define RIGHT_WIDTH 308.0f
#define MOST_PITCH 32.0f
#define AWARD_PITCH 62.0f

static void drawStandings(const SeasonPast* past) {
    f32 pitch = ROWS_HEIGHT / past->teamCount;
    char text[16];
    int i;

    if (pitch > MOST_PITCH) {
        pitch = MOST_PITCH;
    }
    menuDraw_window(LEFT_X, WINDOW_Y, LEFT_WIDTH, WINDOW_HEIGHT);
    menuFrame_writeNumber(menuFrame_append(text, "Season "), past->number);
    menuDraw_text(text, LEFT_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("W - L", LEFT_X + LEFT_WIDTH - 24.0f, TITLE_Y, 8.5f, &quietText, MENU_TEXT_RIGHT, 0.0f);
    for (i = 0; i < past->teamCount; i++) {
        const SeasonPastTeam* team = &past->teams[i];
        const MenuTextStyle* style = i == 0 ? &menuSelectedText : &menuValueText;
        f32 y = ROWS_Y + (i + 0.5f) * pitch;

        if (i % 2 == 0) {
            screenDraw_rect(LEFT_X + MENU_WINDOW_SIDE, y - 0.5f * pitch, LEFT_WIDTH - 2.0f * MENU_WINDOW_SIDE, pitch, MENU_WINDOW_STRIPE);
        }
        menuFrame_writeNumber(text, i + 1);
        menuDraw_text(text, LEFT_X + 30.0f, y, 10.5f, &quietText, MENU_TEXT_CENTER, 0.0f);
        menuDraw_text(team->name, LEFT_X + 50.0f, y, 10.5f, style, MENU_TEXT_LEFT, 150.0f);
        menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, team->wins), "-"), team->losses);
        menuDraw_text(text, LEFT_X + LEFT_WIDTH - 24.0f, y, 10.5f, style, MENU_TEXT_RIGHT, 0.0f);
    }
}

static void drawAward(const SeasonPast* past, AWARD which, f32 y) {
    const SeasonAward* award = &past->awards[which];
    f32 nameX = RIGHT_X + 74.0f;
    char text[48];

    menuDraw_text(seasonAwards_getName(which), nameX, y - 17.0f, 8.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    if (award->character == AWARD_NOBODY) {
        menuDraw_text("Nobody", nameX, y, 10.5f, &quietText, MENU_TEXT_LEFT, 0.0f);
        return;
    }
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_FACES + award->character, RIGHT_X + 44.0f, y, 40.0f, 0, COLOR_WHITE);
    menuDraw_text(characterNames[award->character], nameX, y, 11.0f, &menuValueText, MENU_TEXT_LEFT, 118.0f);
    menuDraw_text(past->teams[award->team].name, RIGHT_X + RIGHT_WIDTH - 22.0f, y, 9.0f, &quietText, MENU_TEXT_RIGHT, 92.0f);
    seasonAwards_writeStats(award, text);
    menuDraw_text(text, nameX, y + 17.0f, 9.0f, &quietText, MENU_TEXT_LEFT, 200.0f);
}

void seasonHistory_draw(void) {
    const SeasonPast* past = get(shown);
    int i;

    drawStandings(past);
    menuDraw_window(RIGHT_X, WINDOW_Y, RIGHT_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("Champion", RIGHT_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(past->teams[0].name, RIGHT_X + 0.5f * RIGHT_WIDTH, ROWS_Y + 26.0f, 18.0f, &menuSelectedText, MENU_TEXT_CENTER, 250.0f);
    for (i = 0; i < AWARD_COUNT; i++) {
        drawAward(past, (AWARD)i, ROWS_Y + 84.0f + i * AWARD_PITCH);
    }
}
