#include "game/mods/wind.h"
#include "game/ball/ball_types.h"
#include "game/batting/batter_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/mod_settings.h"

#define DIRECTIONS 16
#define SPEEDS 4 // 5, 10, 15 and 20 mph
#define MPH_STEP 5
#define PUSH_PER_MPH 0.00002f // speed added to the ball every frame, against gravity's 0.00275

// The wind comes from this number and the inning, not from a random number for each inning, so that a replay always has
// the wind that its play had.
static u16 gameSeed;

void mods_startWind(void) {
    gameSeed = RandomInt_Game(0x7FFF);
}

void mods_getWind(Wind* wind) {
    u32 number;
    f32 angle;

    if (!MOD_ON(MOD_WIND) || !mods_isMatch()) {
        wind->mph = 0;
        return;
    }
    number = (gameSeed + g_Scores.Inning * 40503) * 2654435761u >> 16;
    wind->mph = MPH_STEP * (1 + number % SPEEDS);
    angle = shortAngleToRad(number / SPEEDS % DIRECTIONS * (SANG_ANG_360 / DIRECTIONS));
    wind->towardsX = COSF(angle);
    wind->towardsZ = SINF(angle);
}

void mods_blowBall(void) {
    Wind wind;

    mods_getWind(&wind);
    if (wind.mph == 0 || g_Batter.isBunting) {
        return;
    }
    g_Ball.physicsSubstruct.acceleration.x += PUSH_PER_MPH * wind.mph * wind.towardsX;
    g_Ball.physicsSubstruct.acceleration.z += PUSH_PER_MPH * wind.mph * wind.towardsZ;
}
