#include "game/mods/achievement_game.h"
#include "game/baserunning/runner.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_end.h"
#include "game/mods/hit_log.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/at_bat_types.h"
#include "game/stats/result_stats.h"
#include "main/mods/achievements.h"
#include "main/mods/menu_draw.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "musyx/musyx.h"

#define FRAMES_EACH 150
#define SLIDE_FRAMES 12
#define MOST_SHOWN 8
#define NOT_PLAYED 0xFFFF // in place of an inning's runs

#define PLATE_WIDTH 300.0f
#define PLATE_HEIGHT 44.0f
#define PLATE_Y 34.0f
#define PLATE_BORDER 2.0f
#define FRONT_LAYER 3

typedef struct NewAchievement {
    u8 profile;
    E(u8, ACHIEVEMENT) achievement;
} NewAchievement;

static const MenuTextStyle nameText = { 0xFFDC3CFF, 0xFFB414FF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };

static NewAchievement found[MOST_SHOWN];
static int foundCount;
static int shownFrames;

// ---- What each one asks for ----

static BOOL isFullGame(void) {
    return StatsScreenScores.inning >= ACHIEVEMENT_FULL_GAME_INNINGS;
}

static int countHitsAllowed(int team) {
    int count = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        count += PitcherStats_P1_P2[team][i].hitsAllowed;
    }
    return count;
}

static int countErrors(int team) {
    int count = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        count += BatterStats_P1_P2[team][i].runnersAdvancedAgainst;
    }
    return count;
}

static int countSteals(int team) {
    int count = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        count += BatterStats_P1_P2[team][i].BasesStolen;
    }
    return count;
}

static BOOL wasPerfect(int team) {
    return storedInningInfo.noHitterTracker[team ^ g_GameLogic.team0IsHome] == NO_HITTER_STATE_PERFECT;
}

static BOOL hasPlayer(int team, ACHIEVEMENT achievement) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const StatisticsBatter* batting = &BatterStats_P1_P2[team][i];
        BOOL isDone = FALSE;

        switch (achievement) {
        case ACHIEVEMENT_CYCLE:
            isDone = batting->Singles != 0 && batting->Doubles != 0 && batting->Triples != 0 && batting->HomeRuns != 0;
            break;
        case ACHIEVEMENT_GRAND_SLAM:
            isDone = hitLog[team][i].grandSlams != 0;
            break;
        case ACHIEVEMENT_THREE_HOMERS:
            isDone = batting->HomeRuns >= ACHIEVEMENT_HOMERS_IN_GAME;
            break;
        case ACHIEVEMENT_MOONSHOT:
            isDone = hitLog[team][i].longestHomer >= ACHIEVEMENT_MOONSHOT_FEET;
            break;
        case ACHIEVEMENT_STRIKEOUTS:
            isDone = PitcherStats_P1_P2[team][i].strikeouts >= ACHIEVEMENT_STRIKEOUTS_IN_GAME;
            break;
        }
        if (isDone) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL wasFarBehind(int team) {
    int lead = 0;
    int i;

    for (i = 0; i < MAX_INNINGS; i++) {
        int runs = StatsScreenScores.scores[team].byInning[i];
        int against = StatsScreenScores.scores[!team].byInning[i];

        lead += runs != NOT_PLAYED ? runs : 0;
        lead -= against != NOT_PLAYED ? against : 0;
        if (lead <= -ACHIEVEMENT_COMEBACK_RUNS) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL hasLifetimeHomers(int profile) {
    int count = 0;
    int i;

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        count += profiles[profile].stats[i].homeRuns;
    }
    return count >= ACHIEVEMENT_LIFETIME_HOMERS;
}

static BOOL hasBeatenEveryone(int profile) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (i != profile && profiles[profile].records[i].wins == 0) {
            return FALSE;
        }
    }
    return TRUE;
}

static BOOL isAchieved(int profile, int team, ACHIEVEMENT achievement) {
    BOOL hasWon = StatsScreenScores.winnerSlot == team;

    switch (achievement) {
    case ACHIEVEMENT_WIN:
        return hasWon;
    case ACHIEVEMENT_NO_HITTER:
        return hasWon && isFullGame() && countHitsAllowed(team) == 0;
    case ACHIEVEMENT_PERFECT_GAME:
        return hasWon && isFullGame() && wasPerfect(team);
    case ACHIEVEMENT_SHUTOUT:
        return hasWon && isFullGame() && StatsScreenScores.scores[!team].total == 0;
    case ACHIEVEMENT_WALK_OFF:
        return hasWon && storedInningInfo.walkOffInning != 0;
    case ACHIEVEMENT_COMEBACK:
        return hasWon && wasFarBehind(team);
    case ACHIEVEMENT_STEALS:
        return countSteals(team) >= ACHIEVEMENT_STEALS_IN_GAME;
    case ACHIEVEMENT_NO_ERRORS:
        return hasWon && isFullGame() && countErrors(team) == 0;
    case ACHIEVEMENT_RUNS:
        return StatsScreenScores.scores[team].total >= ACHIEVEMENT_RUNS_IN_GAME;
    case ACHIEVEMENT_HUNDRED_HOMERS:
        return hasLifetimeHomers(profile);
    case ACHIEVEMENT_BEAT_EVERYONE:
        return hasBeatenEveryone(profile);
    default:
        return hasPlayer(team, achievement);
    }
}

void achievementGame_reset(void) {
    foundCount = 0;
}

void achievementGame_add(int profile, int team) {
    int i;

    for (i = 0; i < ACHIEVEMENT_COUNT; i++) {
        if (achievements_has(profile, (ACHIEVEMENT)i) || !isAchieved(profile, team, (ACHIEVEMENT)i)) {
            continue;
        }
        profiles[profile].achievements |= 1 << i;
        if (foundCount < MOST_SHOWN) {
            found[foundCount].profile = profile;
            found[foundCount].achievement = i;
            foundCount++;
        }
    }
}

// ---- Showing them ----

static void drawPlate(const NewAchievement* shown, f32 y) {
    char text[64];
    f32 x = 0.5f * (640.0f - PLATE_WIDTH);
    char* end = text;
    const char* from;

    menuDraw_pill(x, y, PLATE_WIDTH, PLATE_HEIGHT, 0xD2E1E1FF);
    menuDraw_pill(x + PLATE_BORDER, y, PLATE_WIDTH - 2.0f * PLATE_BORDER, PLATE_HEIGHT - 2.0f * PLATE_BORDER, 0x4C443CFF);
    for (from = profiles_getName(shown->profile); *from != '\0'; from++) {
        *end++ = *from;
    }
    for (from = "'s new achievement"; *from != '\0'; from++) {
        *end++ = *from;
    }
    *end = '\0';
    menuDraw_text(text, 320.0f, y - 9.0f, 10.0f, &quietText, MENU_TEXT_CENTER, PLATE_WIDTH - 40.0f);
    menuDraw_text(achievementNames[shown->achievement], 320.0f, y + 8.0f, 13.0f, &nameText, MENU_TEXT_CENTER,
                  PLATE_WIDTH - 40.0f);
}

static void drawTask(void) {
    int index = shownFrames / FRAMES_EACH;
    int frame = shownFrames % FRAMES_EACH;
    int edge = frame < FRAMES_EACH - frame ? frame : FRAMES_EACH - frame; // to when it comes or goes
    f32 away = edge < SLIDE_FRAMES ? 1.0f - (f32)edge / SLIDE_FRAMES : 0.0f;

    if (index >= foundCount || g_GameLogic.gameStatusStep >= MVP_END_GAME_STEP_FADE_OUT) {
        foundCount = 0;
        removeCurrentDrawingItem();
        return;
    }
    if (frame == 1) {
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
    }
    screenDraw_begin(FRONT_LAYER);
    drawPlate(&found[index], PLATE_Y - (PLATE_Y + PLATE_HEIGHT) * away * away);
    shownFrames++;
}

void achievementGame_show(void) {
    if (foundCount != 0) {
        shownFrames = 0;
        menuDraw_init();
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
    }
}
