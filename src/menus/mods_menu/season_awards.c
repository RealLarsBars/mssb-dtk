#include "menus/mods_menu/season_awards.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/season_leaders.h"
#include "menus/mods_menu/tournament_menu.h"
#include "string.h"

#define PICTURE_FACES 153 // of UI_TAG_GLYPH_SHEETS, + CHAR_ID

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

// ---- Who gets them ----

static int getBattingPoints(const SeasonStats* stats) {
    return 3 * stats->hits + 5 * stats->homeRuns + 3 * stats->runsBattedIn + 3 * stats->runs + 2 * stats->steals -
           (stats->atBats - stats->hits);
}

static int getPitchingPoints(const SeasonStats* stats) {
    return stats->outsPitched + stats->strikeouts + 6 * stats->pitchingWins - 4 * stats->earnedRuns;
}

// A pitcher only plays every inning on one side, so half of it counts beside the batting.
static int getPlayerPoints(const SeasonStats* stats) {
    return getBattingPoints(stats) + getPitchingPoints(stats) / 2;
}

static u8 cap(int number) {
    return number > U8_MAX ? U8_MAX : number;
}

static void give(const SeasonStats* stats, BOOL isPitcher, SeasonAward* result) {
    result->character = seasonLeaders_getCharacter(stats);
    result->kind = seasonLeaders_getKind(stats);
    result->team = stats->team;
    result->isPitcher = isPitcher;
    result->average = isPitcher ? seasonLeaders_getEarnedRunAverage(stats) : seasonLeaders_getAverage(stats);
    result->first = cap(isPitcher ? stats->pitchingWins : stats->homeRuns);
    result->second = cap(isPitcher ? stats->strikeouts : stats->runsBattedIn);
}

static int getChampion(void) {
    u8 places[SEASON_MOST_TEAMS];

    if (season_getPhase() != SEASON_PHASE_OVER) {
        return TOURNAMENT_NOBODY;
    }
    season_getPlaces(places);
    return places[0];
}

void seasonAwards_find(AWARD award, SeasonAward* result) {
    const SeasonStats* all = award == AWARD_FINALS ? seasonExtras.finals : season.stats;
    int count = award == AWARD_FINALS ? SEASON_MOST_FINAL_STATS : SEASON_MOST_STATS;
    int champion = award == AWARD_FINALS ? getChampion() : TOURNAMENT_NOBODY;
    const SeasonStats* best = NULL;
    int most = 0;
    int i;

    memset(result, 0, sizeof(*result));
    result->character = AWARD_NOBODY;
    for (i = 0; i < count; i++) {
        const SeasonStats* stats = &all[i];
        int points;

        if (stats->player == 0 || (award == AWARD_FINALS && stats->team != champion) ||
            (award == AWARD_PITCHER && !seasonLeaders_hasPitchedEnough(stats))) {
            continue;
        }
        points = award == AWARD_PITCHER ? getPitchingPoints(stats) : getPlayerPoints(stats);
        if (best == NULL || points > most) {
            best = stats;
            most = points;
        }
    }
    if (best != NULL) {
        give(best, award == AWARD_PITCHER || getPitchingPoints(best) / 2 > getBattingPoints(best), result);
    }
}

// ---- Drawing ----

#define WINDOW_X 14.0f
#define WINDOW_Y 44.0f
#define WINDOW_WIDTH 612.0f
#define WINDOW_HEIGHT 300.0f
#define ROWS_Y (WINDOW_Y + MENU_WINDOW_TOP)
#define ROWS_HEIGHT (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM)
#define TITLE_Y (WINDOW_Y + 15.0f)
#define PITCH (ROWS_HEIGHT / AWARD_COUNT)
#define NAME_X (WINDOW_X + 116.0f)

const char* seasonAwards_getName(AWARD award) {
    static const char* const names[AWARD_COUNT] = { "MOST VALUABLE PLAYER", "BEST PITCHER", "FINALS MVP" };

    return names[award];
}

void seasonAwards_writeStats(const SeasonAward* award, char* text) {
    if (award->isPitcher) {
        seasonLeaders_writeEarnedRunAverage(award->average, text);
        text = menuFrame_append(text + strlen(text), " ERA, ");
        text = menuFrame_append(menuFrame_writeNumber(text, award->first), award->first == 1 ? " win, " : " wins, ");
        menuFrame_append(menuFrame_writeNumber(text, award->second), award->second == 1 ? " K" : " Ks");
    } else {
        seasonLeaders_writeAverage(award->average, text);
        text = menuFrame_append(text + strlen(text), ", ");
        text = menuFrame_append(menuFrame_writeNumber(text, award->first), " HR, ");
        menuFrame_append(menuFrame_writeNumber(text, award->second), " RBI");
    }
}

static const char* getMissingText(AWARD award) {
    if (award != AWARD_FINALS) {
        return season_getPhase() == SEASON_PHASE_OVER ? "Nobody" : "Nobody yet";
    }
    if (season.rules.playoffs == SEASON_PLAYOFFS_NONE) {
        return "This season has no final.";
    }
    return season_getPhase() == SEASON_PHASE_OVER ? "The final has no stats." : "The final decides this one.";
}

static void drawAward(AWARD which, f32 y) {
    SeasonAward award;
    char text[48];

    seasonAwards_find(which, &award);
    menuDraw_text(seasonAwards_getName(which), NAME_X, y - 24.0f, 8.5f, &titleText, MENU_TEXT_LEFT, 0.0f);
    if (award.character == AWARD_NOBODY) {
        menuDraw_text(getMissingText(which), NAME_X, y, 10.5f, &quietText, MENU_TEXT_LEFT, 0.0f);
        return;
    }
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_FACES + award.character, WINDOW_X + 66.0f, y, 58.0f, 0, COLOR_WHITE);
    menuDraw_text(characterNames[award.character], NAME_X, y - 3.0f, 15.0f, &menuSelectedText, MENU_TEXT_LEFT, 230.0f);
    menuDraw_text(season.teams[award.team].name, NAME_X, y + 20.0f, 10.5f, &menuValueText, MENU_TEXT_LEFT, 200.0f);
    seasonAwards_writeStats(&award, text);
    menuDraw_text(text, WINDOW_X + WINDOW_WIDTH - 32.0f, y, 13.0f, &menuValueText, MENU_TEXT_RIGHT, 220.0f);
}

void seasonAwards_draw(void) {
    int i;

    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(season_getPhase() == SEASON_PHASE_OVER ? "Season Awards" : "Award Race", WINDOW_X + 22.0f, TITLE_Y, 11.0f,
                  &titleText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < AWARD_COUNT; i++) {
        f32 y = ROWS_Y + (i + 0.5f) * PITCH;

        if (i % 2 == 0) {
            screenDraw_rect(WINDOW_X + MENU_WINDOW_SIDE, y - 0.5f * PITCH, WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE, PITCH,
                            MENU_WINDOW_STRIPE);
        }
        drawAward((AWARD)i, y);
    }
}
