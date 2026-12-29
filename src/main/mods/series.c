#include "main/mods/series.h"
#include "main/mods/mod_settings.h"
#include "main/mods/practice_lab.h"
#include "main/mods/tournament.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"

static int length; // 0: these are single games
static u8 wins[TEAMS_PER_GAME];
static BOOL isGoingOn;

void series_startGame(void) {
    BOOL isNext = isGoingOn;

    isGoingOn = FALSE;
    if (!g_d_GameSettings.exhibitionMatchInd || g_d_GameSettings.GameModeSelected != GAME_TYPE_EXHIBITION_GAME) {
        length = 0;
        return;
    }
    if (isNext) {
        return;
    }
    length = MOD_ON(MOD_SERIES) && !tournament_isSeason() && !practiceLab_isOn() ? 1 + 2 * modSettings[MOD_SERIES] : 0;
    wins[0] = wins[1] = 0;
}

void series_endGame(int winner) {
    if (series_isOn() && (winner == 0 || winner == 1)) {
        wins[winner]++;
    }
}

void series_resume(int seriesLength, int wins0, int wins1) {
    isGoingOn = TRUE;
    length = seriesLength;
    wins[0] = wins0;
    wins[1] = wins1;
}

void series_goOn(void) {
    isGoingOn = TRUE;
    g_d_GameSettings.home_AwaySetting ^= 1;
}

BOOL series_isOn(void) {
    return length != 0;
}

int series_getLength(void) {
    return length;
}

int series_getWinsNeeded(void) {
    return length / 2 + 1;
}

int series_getWins(int team) {
    return wins[team];
}

int series_getWinner(void) {
    int team;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        if (series_isOn() && wins[team] >= series_getWinsNeeded()) {
            return team;
        }
    }
    return -1;
}
