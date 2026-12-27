#include "game/mods/live_stats.h"
#include "game/batting/batter_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_loading.h"
#include "game/mods/match_mods.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/career_stats.h"
#include "main/mods/menu_draw.h"
#include "main/mods/mod_settings.h"
#include "main/team_management/roster_data.h"
#include "string.h"

#define BACK_LAYER 8  // behind the pictures of the players
#define FRONT_LAYER 7 // with the numbers of the display

#define SHOWN_FRAMES 300 // for each batter, with MOD_LIVE_STATS_START
#define FADE_FRAMES 15

// The pictures are on the side the batter doesn't stand on, so there is only grass beside them.
#define CENTER_RIGHTY_X 430.0f
#define CENTER_LEFTY_X 210.0f
#define PITCHER_Y 290.0f
#define BATTER_Y 384.0f
#define LINE_PITCH 17.0f

// In the colors of the scoreboard
#define PLATE_WIDTH 134.0f
#define PLATE_HEIGHT 42.0f
#define PLATE_BORDER 2.0f
#define PLATE_EDGE_COLOR 0xD2E1E1FF
#define PLATE_COLOR 0x4C443CFF

#define TEXT_WIDTH 108.0f
#define LINE_LENGTH 40

static const MenuTextStyle mainText = { 0xFFDC3CFF, 0xFFB414FF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };

static s8 shownTeam = -1;
static s8 shownBatter = -1;
static int shownFrames; // since that batter came up

static char* append(char* end, const char* text) {
    strcpy(end, text);
    return end + strlen(text);
}

static char* appendNumber(char* end, int number) {
    if (number >= 10) {
        end = appendNumber(end, number / 10);
    }
    *end++ = '0' + number % 10;
    *end = '\0';
    return end;
}

// ", 2 RBI", or without the number if there is one. Nothing for none.
static char* appendCount(char* end, const char* start, int count, const char* name) {
    if (count == 0) {
        return end;
    }
    if (end != start) {
        end = append(end, ", ");
    }
    if (count > 1) {
        end = append(appendNumber(end, count), " ");
    }
    return append(end, name);
}

// The game like 1-3, 2 RBI. Empty before the first time at bat.
static void writeBattingLine(char* line) {
    const StatisticsBatter* stats = &BatterStats_P1_P2[g_GameLogic.teamBatting][g_Batter.rosterID];
    char* end = line;

    line[0] = '\0';
    if (stats->AtBats != 0) {
        end = append(appendNumber(end, stats->Hits), "-");
        end = appendNumber(end, stats->AtBats);
    }
    end = appendCount(end, line, stats->HomeRuns, "HR");
    end = appendCount(end, line, stats->RBI, "RBI");
    if (stats->HomeRuns == 0 && stats->RBI == 0) {
        appendCount(end, line, stats->Walks_4Balls, "BB");
    }
}

// The lifetime average, with this match. Empty before the first time at bat.
static void writeAverage(char* line) {
    const StatisticsBatter* stats = &BatterStats_P1_P2[g_GameLogic.teamBatting][g_Batter.rosterID];
    const CareerStats* career = &careerStats[g_Batter.charID];
    int atBats = career->atBats;
    int hits = career->hits;

    line[0] = '\0';
    if (!g_GameLogic.teamIsCPU[g_GameLogic.teamBatting]) {
        atBats += stats->AtBats;
        hits += stats->Hits;
    }
    if (atBats != 0) {
        careerStats_writeAverage((2000 * hits + atBats) / (2 * atBats), append(line, "AVG "));
    }
}

static void writePitchingLines(char* pitches, char* results) {
    const StatisticsPitcher* stats = &PitcherStats_P1_P2[g_GameLogic.teamFielding][g_Pitcher.rosterID];
    char* end = results;

    pitches[0] = results[0] = '\0';
    if (stats->pitchesThrown == 0) {
        return;
    }
    append(appendNumber(pitches, stats->pitchesThrown), stats->pitchesThrown == 1 ? " pitch" : " pitches");
    end = append(appendNumber(end, stats->strikeouts), " K, ");
    append(appendNumber(end, stats->runsAllowed), stats->runsAllowed == 1 ? " run" : " runs");
}

static void drawPlate(f32 x, f32 centerY, f32 inset, u32 color) {
    menuDraw_pill(x - 0.5f * PLATE_WIDTH + inset, centerY, PLATE_WIDTH - 2.0f * inset, PLATE_HEIGHT - 2.0f * inset, color);
}

// Without one of the lines the other is in the middle.
static void drawLines(f32 centerY, const char* first, const char* second, int alpha) {
    f32 x = g_Batter.batterHand == BATTING_HAND_RIGHT ? CENTER_RIGHTY_X : CENTER_LEFTY_X;
    f32 offset = first[0] != '\0' && second[0] != '\0' ? 0.5f * LINE_PITCH : 0.0f;

    if (first[0] == '\0' && second[0] == '\0') {
        return;
    }
    screenDraw_begin(BACK_LAYER);
    screenDraw_setAlpha(alpha);
    drawPlate(x, centerY, 0.0f, PLATE_EDGE_COLOR);
    drawPlate(x, centerY, PLATE_BORDER, PLATE_COLOR);
    screenDraw_begin(FRONT_LAYER);
    screenDraw_setAlpha(alpha);
    menuDraw_text(first, x, centerY - offset, 11.0f, &mainText, MENU_TEXT_CENTER, TEXT_WIDTH);
    menuDraw_text(second, x, centerY + offset, 10.0f, &quietText, MENU_TEXT_CENTER, TEXT_WIDTH);
}

BOOL liveStats_open(void) {
    if (!MOD_ON(MOD_LIVE_STATS) || !mods_isMatch()) {
        return FALSE;
    }
    menuDraw_init();
    // The display opens again after a foul or a pickoff throw, with the same batter.
    if (shownTeam != g_GameLogic.teamBatting || shownBatter != g_Batter.rosterID) {
        shownTeam = g_GameLogic.teamBatting;
        shownBatter = g_Batter.rosterID;
        shownFrames = 0;
    }
    return TRUE;
}

void liveStats_draw(int alpha) {
    char first[LINE_LENGTH];
    char second[LINE_LENGTH];

    if (MOD_IS(MOD_LIVE_STATS, MOD_LIVE_STATS_START)) {
        if (shownFrames >= SHOWN_FRAMES) {
            return;
        }
        if (shownFrames > SHOWN_FRAMES - FADE_FRAMES) {
            alpha = alpha * (SHOWN_FRAMES - shownFrames) / FADE_FRAMES;
        }
        shownFrames++;
    }
    writePitchingLines(first, second);
    drawLines(PITCHER_Y, first, second, alpha);
    writeBattingLine(first);
    writeAverage(second);
    drawLines(BATTER_Y, first, second, alpha);
}
