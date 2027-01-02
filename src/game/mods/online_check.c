#include "game/mods/online_check.h"

#if ONLINE_TEST
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_state.h"
#include "main/team_management/character_tables.h"

typedef struct Checked {
    void* start;
    u32 size;
} Checked;

// Left out are the ball's turning and the height of its shadow: they are only seen, and the game takes the second from
// memory that it never filled when nothing is under the ball.
#define BALL_FLOOR ((u32)&((InMemBallType*)0)->physicsSubstruct.twoFrameLookback[1])
#define BALL_SPIN ((u32)&((InMemBallType*)0)->matchFramesAndBallAngle.ballSpinAngle)
#define BALL_SPIN_END (BALL_SPIN + sizeof(Orientationf))

// In the order of partNames in online_log.c
static const Checked checked[] = {
    { &g_Ball, BALL_FLOOR },
    { (u8*)&g_Ball + BALL_FLOOR + 4, BALL_SPIN - BALL_FLOOR - 4 },
    { (u8*)&g_Ball + BALL_SPIN_END, sizeof(g_Ball) - BALL_SPIN_END },
    { &g_Pitcher, sizeof(g_Pitcher) },
    { &g_Batter, sizeof(g_Batter) },
    { g_Fielders, sizeof(g_Fielders) },
    { g_Runners, sizeof(g_Runners) },
    { &g_FieldingLogic, sizeof(g_FieldingLogic) },
    { &g_RunningLogic, sizeof(g_RunningLogic) },
    { &g_AiLogic, sizeof(g_AiLogic) },
    { &g_GameLogic, sizeof(g_GameLogic) },
    { &g_Scores, sizeof(g_Scores) },
    { &g_BallsStrikesOuts, sizeof(g_BallsStrikesOuts) },
    { &g_SimulationControl, sizeof(g_SimulationControl) },
};

void onlineCheck_add(u32* sums, u32 tick) {
    int i;

    for (i = 0; i < ARRAY_COUNT(checked); i++) {
        sums[ONLINE_MATCH_PARTS + i] = online_getSum(checked[i].start, checked[i].size);
    }
    online.matchStatus = g_GameLogic.gameStatus;
}
#endif
