#include "game/mods/live_stats.h"
#include "game/batting/batter_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_loading.h"
#include "game/mods/hit_log.h"
#include "game/mods/match_mods.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_draw.h"
#include "main/mods/mod_settings.h"
#include "main/mods/practice_lab.h"
#include "main/team_management/roster_data.h"
#include "string.h"

#define TEXT_LAYER 7 // with the numbers of the at bat display

// They come up slowly, and only after the display around them.
#define DELAY_FRAMES 40
#define FADE_IN_FRAMES 40
#define FADE_OUT_FRAMES 30
#define SHOWN_FRAMES 340 // for each batter, with MOD_LIVE_STATS_START
#define MOST_ALPHA 255

// Under the wind in the top right corner, where the scoreboard and the count are on the left: over
// the stands, and away from the batter, the pitch and the pictures of the players.
#define RIGHT_X 616.0f
#define TOP_Y 112.0f
#define LINE_PITCH 14.0f
#define PLAYER_PITCH 34.0f
#define NOTES_PITCH 12.5f
#define NOTES_SIZE 9.0f
#define NAME_SIZE 10.5f
#define STATS_SIZE 10.0f

#define TEXT_WIDTH 160.0f
#define LINE_LENGTH 48
#define SHOWN_NOTES 4

static const MenuTextStyle nameText = { 0xFFDC3CFF, 0xFFB414FF, FALSE, TRUE };
static const MenuTextStyle statsText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };
static const MenuTextStyle notesText = { 0xC8E6FFFF, 0xA0D2FFFF, FALSE, TRUE };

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

// ", 2 RBI", or ", RBI" for one. Nothing for none.
static char* appendCount(char* end, int count, const char* name) {
    if (count == 0) {
        return end;
    }
    end = append(end, ", ");
    if (count > 1) {
        end = append(appendNumber(end, count), " ");
    }
    return append(end, name);
}

// This game's hits and times at bat, and what came of them: "1-3, HR, 2 RBI". FALSE before the first time up.
static BOOL writeBatting(char* line) {
    const StatisticsBatter* stats = &BatterStats_P1_P2[g_GameLogic.teamBatting][g_Batter.rosterID];

    if (stats->plateAppearances == 0) {
        return FALSE;
    }
    line = appendNumber(append(appendNumber(line, stats->Hits), "-"), stats->AtBats);
    line = appendCount(line, stats->HomeRuns, "HR");
    line = appendCount(line, stats->RBI, "RBI");
    line = appendCount(line, stats->Walks_4Balls, "BB");
    appendCount(line, stats->BasesStolen, "SB");
    return TRUE;
}

// How the batter's last times up ended, oldest first: "6-3, F8, 2B".
static void writeNotes(char* line) {
    int count = BatterStats_P1_P2[g_GameLogic.teamBatting][g_Batter.rosterID].plateAppearances;
    int i;

    for (i = count > SHOWN_NOTES ? count - SHOWN_NOTES : 0; i < count; i++) {
        line = hitLog_writeAtBat(g_GameLogic.teamBatting, g_Batter.rosterID, i, line);
        if (i + 1 < count) {
            line = append(line, ", ");
        }
    }
}

static BOOL writePitching(char* line) {
    const StatisticsPitcher* stats = &PitcherStats_P1_P2[g_GameLogic.teamFielding][g_Pitcher.rosterID];

    if (stats->pitchesThrown == 0) {
        return FALSE;
    }
    line = append(appendNumber(line, stats->pitchesThrown), stats->pitchesThrown == 1 ? " pitch, " : " pitches, ");
    line = append(appendNumber(line, stats->strikeouts), " K, ");
    append(appendNumber(line, stats->runsAllowed), stats->runsAllowed == 1 ? " run" : " runs");
    return TRUE;
}

static void drawPlayer(f32 y, int team, int player, const char* stats) {
    int character = inMemRoster[team][player].stats.CharID;

    if (character >= 0 && character < NUM_CHOOSABLE_CHARACTERS) {
        menuDraw_text(characterNames[character], RIGHT_X, y, NAME_SIZE, &nameText, MENU_TEXT_RIGHT, TEXT_WIDTH);
    }
    menuDraw_text(stats, RIGHT_X, y + LINE_PITCH, STATS_SIZE, &statsText, MENU_TEXT_RIGHT, TEXT_WIDTH);
}

// Of the text, 0 to MOST_ALPHA, by how long it has been since the batter came up.
static int getAlpha(void) {
    int frame = shownFrames - DELAY_FRAMES;

    if (frame <= 0) {
        return 0;
    }
    if (MOD_IS(MOD_LIVE_STATS, MOD_LIVE_STATS_START) && shownFrames > SHOWN_FRAMES - FADE_OUT_FRAMES) {
        return MOST_ALPHA * (SHOWN_FRAMES - shownFrames) / FADE_OUT_FRAMES;
    }
    return frame < FADE_IN_FRAMES ? MOST_ALPHA * frame / FADE_IN_FRAMES : MOST_ALPHA;
}

BOOL liveStats_open(void) {
    if (!MOD_ON(MOD_LIVE_STATS) || !mods_isMatch() || practiceLab_isOn()) {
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
    char line[LINE_LENGTH];
    f32 y = TOP_Y;

    if (shownFrames < SHOWN_FRAMES) {
        shownFrames++;
    }
    alpha = alpha * getAlpha() / 255;
    if (alpha <= 0) {
        return;
    }
    screenDraw_begin(TEXT_LAYER);
    screenDraw_setAlpha(alpha);
    if (writeBatting(line)) {
        drawPlayer(y, g_GameLogic.teamBatting, g_Batter.rosterID, line);
        writeNotes(line);
        menuDraw_text(line, RIGHT_X, y + LINE_PITCH + NOTES_PITCH, NOTES_SIZE, &notesText, MENU_TEXT_RIGHT, TEXT_WIDTH);
        y += PLAYER_PITCH + NOTES_PITCH;
    }
    if (writePitching(line)) {
        drawPlayer(y, g_GameLogic.teamFielding, g_Pitcher.rosterID, line);
    }
}
