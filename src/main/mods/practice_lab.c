#include "main/mods/practice_lab.h"
#include "main/frontend/mb_subfunc.h"
#include "main/team_management/character_tables.h"

PracticeLab practiceLab = {
    CHAR_ID_MARIO,           // batterCharacter
    CHAR_ID_LUIGI,           // pitcherCharacter
    0,                       // stadium
    1,                       // batter
    { FALSE, FALSE, FALSE }, // hasRunner
    0,                       // outs
    0,                       // balls
    0,                       // strikes
    FALSE,                   // goesOn
    1,                       // batting: controller 1
    LAB_CPU,                 // pitching
    LAB_CPU,                 // fielding
    LAB_LEVEL_NORMAL,        // level
    LAB_PITCH_ANY,           // pitch
    LAB_SPOT_ANY,            // pitchFrom
    LAB_SPOT_ANY,            // pitchTo
    LAB_SWING_ANY,           // swing
    LAB_HIT_ANY,             // hit
    LAB_SIDE_ANY,            // hitSide
    LAB_POWER_ANY,           // hitPower
};

static BOOL isOn;

BOOL practiceLab_isOn(void) {
    return isOn;
}

void practiceLab_start(void) {
    int i;

    isOn = TRUE;
    startPoint_reset();
    startPoint.batters[0] = practiceLab.batter;
    for (i = 0; i < START_POINT_BASES; i++) {
        startPoint.runners[i] = practiceLab.hasRunner[i] ? practiceLab_getRunner(i) : START_POINT_NOBODY;
    }
    startPoint.outs = practiceLab.outs;
    startPoint.balls = practiceLab.balls;
    startPoint.strikes = practiceLab.strikes;
}

void practiceLab_stop(void) {
    isOn = FALSE;
}

int practiceLab_getRunner(int base) {
    return (practiceLab.batter - 2 - base + PLAYERS_PER_TEAM) % PLAYERS_PER_TEAM + 1;
}
