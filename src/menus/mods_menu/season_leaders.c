#include "menus/mods_menu/season_leaders.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/ui/spani_default.h"
#include "string.h"

#define PICTURE_FACES 153 // of UI_TAG_GLYPH_SHEETS, + CHAR_ID

typedef enum _CATEGORY {
    CATEGORY_AVERAGE,
    CATEGORY_EARNED_RUNS,
    CATEGORY_HOME_RUNS,
    CATEGORY_WINS,
    CATEGORY_RUNS_BATTED_IN,
    CATEGORY_STRIKEOUTS,
    CATEGORY_HITS,
    CATEGORY_STEALS,
    CATEGORY_COUNT
} CATEGORY;

#define PLACES_SHOWN 3
#define NOT_ENOUGH (-1) // a player who hasn't played enough for a category

// To be ranked, a player needs these for each game that the team has played.
#define AT_BATS_PER_GAME 2
#define OUTS_PER_GAME 3

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static s16 leaders[CATEGORY_COUNT][PLACES_SHOWN]; // places in season.stats, or -1
static s16 teamPlayers[SEASON_MOST_STATS];        // of the team that is shown, those who have played the most first
static int teamPlayerCount;

// ---- The numbers ----

static int countTeamGames(int team) {
    SeasonRecord record;

    season_getRecord(team, &record);
    return record.wins + record.losses;
}

int seasonLeaders_getAverage(const SeasonStats* stats) {
    return stats->atBats == 0 ? 0 : (stats->hits * 1000 + stats->atBats / 2) / stats->atBats;
}

// In hundredths, for nine innings
int seasonLeaders_getEarnedRunAverage(const SeasonStats* stats) {
    int average = stats->outsPitched == 0 ? 0 : (stats->earnedRuns * 2700 + stats->outsPitched / 2) / stats->outsPitched;

    return average > 9999 ? 9999 : average;
}

BOOL seasonLeaders_hasPitchedEnough(const SeasonStats* stats) {
    return stats->outsPitched != 0 && stats->outsPitched >= OUTS_PER_GAME * countTeamGames(stats->team);
}

// The higher the better, except for the earned run average
static int getValue(const SeasonStats* stats, CATEGORY category) {
    switch (category) {
        case CATEGORY_AVERAGE:
            return stats->atBats == 0 || stats->atBats < AT_BATS_PER_GAME * countTeamGames(stats->team) ? NOT_ENOUGH : seasonLeaders_getAverage(stats);
        case CATEGORY_EARNED_RUNS:
            return seasonLeaders_hasPitchedEnough(stats) ? seasonLeaders_getEarnedRunAverage(stats) : NOT_ENOUGH;
        case CATEGORY_HOME_RUNS:
            return stats->homeRuns;
        case CATEGORY_WINS:
            return stats->pitchingWins;
        case CATEGORY_RUNS_BATTED_IN:
            return stats->runsBattedIn;
        case CATEGORY_STRIKEOUTS:
            return stats->strikeouts;
        case CATEGORY_HITS:
            return stats->hits;
        default:
            return stats->steals;
    }
}

static BOOL isRanked(int value, CATEGORY category) {
    return category == CATEGORY_EARNED_RUNS || category == CATEGORY_AVERAGE ? value != NOT_ENOUGH : value > 0;
}

static BOOL isBetter(int value, int other, CATEGORY category) {
    return category == CATEGORY_EARNED_RUNS ? value < other : value > other;
}

static void rankPlayer(int index, CATEGORY category) {
    int value = getValue(&season.stats[index], category);
    int i;
    int k;

    if (!isRanked(value, category)) {
        return;
    }
    for (i = 0; i < PLACES_SHOWN; i++) {
        int other = leaders[category][i];

        if (other < 0 || isBetter(value, getValue(&season.stats[other], category), category)) {
            for (k = PLACES_SHOWN - 1; k > i; k--) {
                leaders[category][k] = leaders[category][k - 1];
            }
            leaders[category][i] = index;
            return;
        }
    }
}

void seasonLeaders_open(void) {
    int category;
    int i;

    memset(leaders, -1, sizeof(leaders));
    for (i = 0; i < SEASON_MOST_STATS; i++) {
        for (category = 0; category < CATEGORY_COUNT && season.stats[i].player != 0; category++) {
            rankPlayer(i, (CATEGORY)category);
        }
    }
}

// Everybody who has as much as the leader leads too.
int seasonLeaders_countWon(int team) {
    int count = 0;
    int category;
    int i;

    for (category = 0; category < CATEGORY_COUNT; category++) {
        int best;

        if (leaders[category][0] < 0) {
            continue;
        }
        best = getValue(&season.stats[leaders[category][0]], (CATEGORY)category);
        for (i = 0; i < SEASON_MOST_STATS; i++) {
            const SeasonStats* stats = &season.stats[i];

            if (stats->player != 0 && stats->team == team && getValue(stats, (CATEGORY)category) == best) {
                count++;
                break;
            }
        }
    }
    return count;
}

// ---- Drawing ----

#define WINDOW_X 14.0f
#define WINDOW_Y 44.0f
#define WINDOW_WIDTH 612.0f
#define WINDOW_HEIGHT 300.0f
#define ROWS_Y (WINDOW_Y + MENU_WINDOW_TOP)
#define ROWS_HEIGHT (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM)
#define TITLE_Y (WINDOW_Y + 15.0f)

int seasonLeaders_getCharacter(const SeasonStats* stats) {
    return season.rules.hasCards ? cardBox_getCharacter((stats->player - 1) % CARD_COUNT) : stats->player - 1;
}

CARD_KIND seasonLeaders_getKind(const SeasonStats* stats) {
    return season.rules.hasCards ? (CARD_KIND)((stats->player - 1) / CARD_COUNT) : CARD_NORMAL;
}

// Like .333, or 1.000
void seasonLeaders_writeAverage(int average, char* text) {
    if (average >= 1000) {
        *text++ = '1';
        average = 0;
    }
    text[0] = '.';
    text[1] = '0' + average / 100;
    text[2] = '0' + average / 10 % 10;
    text[3] = '0' + average % 10;
    text[4] = '\0';
}

void seasonLeaders_writeEarnedRunAverage(int average, char* text) {
    text = menuFrame_append(menuFrame_writeNumber(text, average / 100), ".");
    menuFrame_writeNumber(menuFrame_writeNumber(text, average / 10 % 10), average % 10);
}

static void drawFace(int character, f32 x, f32 y, f32 size) {
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_FACES + character, x, y, size, 0, COLOR_WHITE);
}

#define COLUMN_WIDTH 288.0f
#define ROW_HEIGHT 62.0f
#define LINE_PITCH 14.5f

static void drawCategory(CATEGORY category, f32 x, f32 y) {
    static const char* const names[CATEGORY_COUNT] = {
        "BATTING AVERAGE", "EARNED RUN AVERAGE", "HOME RUNS", "PITCHING WINS", "RUNS BATTED IN", "STRIKEOUTS", "HITS", "STOLEN BASES",
    };
    int i;

    menuDraw_text(names[category], x, y, 8.5f, &titleText, MENU_TEXT_LEFT, 0.0f);
    if (leaders[category][0] < 0) {
        menuDraw_text(season_getPhase() == SEASON_PHASE_OVER ? "Nobody" : "Nobody yet", x + 22.0f, y + LINE_PITCH, 9.5f, &quietText, MENU_TEXT_LEFT, 0.0f);
    }
    for (i = 0; i < PLACES_SHOWN && leaders[category][i] >= 0; i++) {
        const SeasonStats* stats = &season.stats[leaders[category][i]];
        const MenuTextStyle* style = i == 0 ? &menuSelectedText : &menuValueText;
        f32 lineY = y + (i + 1) * LINE_PITCH;
        char text[16];

        drawFace(seasonLeaders_getCharacter(stats), x + 8.0f, lineY, 15.0f);
        menuDraw_text(characterNames[seasonLeaders_getCharacter(stats)], x + 22.0f, lineY, 9.5f, style, MENU_TEXT_LEFT, 108.0f);
        menuDraw_text(season.teams[stats->team].name, x + 138.0f, lineY, 9.0f, &quietText, MENU_TEXT_LEFT, 84.0f);
        if (category == CATEGORY_AVERAGE) {
            seasonLeaders_writeAverage(seasonLeaders_getAverage(stats), text);
        } else if (category == CATEGORY_EARNED_RUNS) {
            seasonLeaders_writeEarnedRunAverage(seasonLeaders_getEarnedRunAverage(stats), text);
        } else {
            menuFrame_writeNumber(text, getValue(stats, category));
        }
        menuDraw_text(text, x + COLUMN_WIDTH - 18.0f, lineY, 9.5f, style, MENU_TEXT_RIGHT, 0.0f);
    }
}

// The batters on the left, the pitchers and the runners on the right
void seasonLeaders_draw(void) {
    int i;

    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("League Leaders", WINDOW_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < CATEGORY_COUNT; i++) {
        drawCategory((CATEGORY)i, WINDOW_X + 24.0f + i % 2 * COLUMN_WIDTH, ROWS_Y + 8.0f + i / 2 * ROW_HEIGHT);
    }
}

static void listPlayers(int team) {
    int i;
    int at;

    teamPlayerCount = 0;
    for (i = 0; i < SEASON_MOST_STATS; i++) {
        const SeasonStats* stats = &season.stats[i];

        if (stats->player == 0 || stats->team != team) {
            continue;
        }
        for (at = teamPlayerCount++; at > 0 && season.stats[teamPlayers[at - 1]].games < stats->games; at--) {
            teamPlayers[at] = teamPlayers[at - 1];
        }
        teamPlayers[at] = i;
    }
}

int seasonLeaders_countPages(int team) {
    listPlayers(team);
    return teamPlayerCount <= PLAYERS_PER_TEAM ? 1 : (teamPlayerCount + PLAYERS_PER_TEAM - 1) / PLAYERS_PER_TEAM;
}

typedef enum _COLUMN {
    COLUMN_GAMES,
    COLUMN_AVERAGE,
    COLUMN_HITS,
    COLUMN_HOME_RUNS,
    COLUMN_RUNS_BATTED_IN,
    COLUMN_RUNS,
    COLUMN_STEALS,
    COLUMN_WINS,
    COLUMN_EARNED_RUNS,
    COLUMN_INNINGS,
    COLUMN_STRIKEOUTS,
    COLUMN_COUNT
} COLUMN;

static BOOL writeColumn(const SeasonStats* stats, COLUMN column, char* text) {
    int number = 0;

    switch (column) {
        case COLUMN_GAMES:
            number = stats->games;
            break;
        case COLUMN_AVERAGE:
            if (stats->atBats == 0) {
                return FALSE;
            }
            seasonLeaders_writeAverage(seasonLeaders_getAverage(stats), text);
            return TRUE;
        case COLUMN_HITS:
            number = stats->hits;
            break;
        case COLUMN_HOME_RUNS:
            number = stats->homeRuns;
            break;
        case COLUMN_RUNS_BATTED_IN:
            number = stats->runsBattedIn;
            break;
        case COLUMN_RUNS:
            number = stats->runs;
            break;
        case COLUMN_STEALS:
            number = stats->steals;
            break;
        default: // the rest is for pitchers
            if (stats->outsPitched == 0) {
                return FALSE;
            }
            if (column == COLUMN_EARNED_RUNS) {
                seasonLeaders_writeEarnedRunAverage(seasonLeaders_getEarnedRunAverage(stats), text);
                return TRUE;
            }
            if (column == COLUMN_INNINGS) {
                menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, stats->outsPitched / 3), "."),
                                      stats->outsPitched % 3);
                return TRUE;
            }
            number = column == COLUMN_WINS ? stats->pitchingWins : stats->strikeouts;
            break;
    }
    menuFrame_writeNumber(text, number);
    return TRUE;
}

void seasonLeaders_drawTeam(int team, int page) {
    static const char* const titles[COLUMN_COUNT] = { "G", "AVG", "H", "HR", "RBI", "R", "SB", "W", "ERA", "IP", "K" };
    static const f32 columns[COLUMN_COUNT] = { 206.0f, 244.0f, 284.0f, 318.0f, 354.0f, 388.0f, 420.0f, 454.0f, 494.0f, 540.0f, 580.0f };
    f32 pitch = ROWS_HEIGHT / PLAYERS_PER_TEAM;
    int first = page * PLAYERS_PER_TEAM;
    int i;
    int k;

    listPlayers(team);
    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(season.teams[team].name, WINDOW_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 160.0f);
    for (k = 0; k < COLUMN_COUNT; k++) {
        menuDraw_text(titles[k], WINDOW_X + columns[k], TITLE_Y, 8.5f, &quietText, MENU_TEXT_CENTER, 0.0f);
    }
    if (teamPlayerCount == 0) {
        menuDraw_text("This team hasn't played yet.", WINDOW_X + 0.5f * WINDOW_WIDTH, ROWS_Y + 0.5f * ROWS_HEIGHT, 11.0f, &quietText,
                      MENU_TEXT_CENTER, 0.0f);
    }
    for (i = 0; i < PLAYERS_PER_TEAM && first + i < teamPlayerCount; i++) {
        const SeasonStats* stats = &season.stats[teamPlayers[first + i]];
        f32 y = ROWS_Y + (i + 0.5f) * pitch;

        if (i % 2 == 0) {
            screenDraw_rect(WINDOW_X + MENU_WINDOW_SIDE, y - 0.5f * pitch, WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE, pitch,
                            MENU_WINDOW_STRIPE);
        }
        drawFace(seasonLeaders_getCharacter(stats), WINDOW_X + 28.0f, y, 25.0f);
        // The better kinds of cards are orange.
        menuDraw_text(characterNames[seasonLeaders_getCharacter(stats)], WINDOW_X + 46.0f, y, 10.5f,
                      seasonLeaders_getKind(stats) == CARD_NORMAL ? &menuValueText : &menuSelectedText, MENU_TEXT_LEFT, 142.0f);
        for (k = 0; k < COLUMN_COUNT; k++) {
            char text[12];

            if (writeColumn(stats, (COLUMN)k, text)) {
                menuDraw_text(text, WINDOW_X + columns[k], y, 10.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
            }
        }
    }
}
