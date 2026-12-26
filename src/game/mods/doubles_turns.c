#include "game/mods/doubles_turns.h"
#include "game/batting/batter_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/pause_menu.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/doubles.h"

#define NO_BATTER -1

typedef struct BattingTurn {
    int batterCount; // of the team so far, without the one who is up
    int batter;      // who is up, or was last: roster ID
} BattingTurn;

static BattingTurn battingTurns[TEAMS_PER_GAME];
static BOOL isBallInOutfield; // the fielder in control is an outfielder

// The jobs in the field of a team with three players or more, in the order that a player gets them.
enum { JOB_PITCHER, JOB_INFIELD, JOB_OUTFIELD };

void doubles_resetTurns(void) {
    int team;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        battingTurns[team].batterCount = -1; // the first batter makes it 0
        battingTurns[team].batter = NO_BATTER;
    }
    isBallInOutfield = FALSE;
}

void doubles_countBatter(void) {
    BattingTurn* turn = &battingTurns[g_GameLogic.teamBatting];

    // A batter who is still up after the third out bats first in the next inning. It stays the same player's turn.
    if (g_Stats.replayInd == 0 && turn->batter != g_Batter.rosterID) {
        turn->batter = g_Batter.rosterID;
        turn->batterCount++;
    }
}

static int getBattingPlayer(int playerCount) {
    int count = battingTurns[g_GameLogic.teamBatting].batterCount;

    return count > 0 ? count % playerCount : 0;
}

static int getFieldingPlayer(int job, int playerCount) {
    return (g_Scores.Inning - 1 + job) % playerCount;
}

static int getLiveBallPlayer(int playerCount) {
    int fielder = g_FieldingLogic.selectedFielder;

    if (fielder >= 0) {
        isBallInOutfield = fielder >= FIELDING_POSITION_LEFT_FIELD;
    }
    return getFieldingPlayer(playerCount > 2 && isBallInOutfield ? JOB_OUTFIELD : JOB_INFIELD, playerCount);
}

static void setActivePlayer(int team, int player) {
    doubles_setActivePlayer(g_GameLogic.teamPort[team], player);
}

void doubles_takeTurns(void) {
    int batters;
    int fielders;

    if (!doubles_isOn()) {
        return;
    }
    batters = doubles_getPlayerCount(g_GameLogic.teamPort[g_GameLogic.teamBatting]);
    fielders = doubles_getPlayerCount(g_GameLogic.teamPort[g_GameLogic.teamFielding]);

    setActivePlayer(0, DOUBLES_EVERYONE);
    setActivePlayer(1, DOUBLES_EVERYONE);
    if (mods_isMatch() && g_Stats.replayInd == 0 && !pauseControl.isPaused &&
        (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL)) {
        if (batters != 0) {
            setActivePlayer(g_GameLogic.teamBatting, getBattingPlayer(batters));
        }
        if (g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
            isBallInOutfield = FALSE;
        }
        if (fielders != 0) {
            setActivePlayer(g_GameLogic.teamFielding, g_GameLogic.gameStatus == GAME_STATUS_AT_BAT
                                                          ? getFieldingPlayer(JOB_PITCHER, fielders)
                                                          : getLiveBallPlayer(fielders));
        }
    }
    doubles_updatePads();
}

int doubles_getTurnPort(int team) {
    int port = g_GameLogic.teamPort[team];
    int playerCount;

    if (!doubles_isOn() || (playerCount = doubles_getPlayerCount(port)) == 0) {
        return port;
    }
    return doubles_getPort(port, team == g_GameLogic.teamBatting ? getBattingPlayer(playerCount)
                                                                 : getFieldingPlayer(JOB_PITCHER, playerCount));
}
