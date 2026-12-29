#ifndef __MODS_PRACTICE_LAB_H_
#define __MODS_PRACTICE_LAB_H_

#include "main/mods/start_point.h"

// The practice lab: an Exhibition match that goes on forever, where the players set who bats, who is on base and the
// count, and what the computer pitches and hits. After every play the scene can come back. The setup page starts it
// (menus/mods_menu/lab_setup.h), and START opens its settings in the match (game/mods/lab_menu.h).

// batting, pitching and fielding: LAB_CPU, or a controller plus 1
#define LAB_CPU 0

enum { LAB_LEVEL_WEAK, LAB_LEVEL_NORMAL, LAB_LEVEL_STRONG };
enum { LAB_PITCH_ANY, LAB_PITCH_CURVE, LAB_PITCH_FAST, LAB_PITCH_CHANGE_UP, LAB_PITCH_STAR };
enum { LAB_SPOT_ANY, LAB_SPOT_LEFT, LAB_SPOT_MIDDLE, LAB_SPOT_RIGHT };
enum { LAB_SWING_ANY, LAB_SWING_NEVER, LAB_SWING_HITS };
enum { LAB_HIT_ANY, LAB_HIT_GROUNDER, LAB_HIT_LINER, LAB_HIT_FLY, LAB_HIT_POP_UP };
enum { LAB_SIDE_ANY, LAB_SIDE_LEFT, LAB_SIDE_CENTER, LAB_SIDE_RIGHT };
enum { LAB_POWER_ANY, LAB_POWER_SOFT, LAB_POWER_MEDIUM, LAB_POWER_HARD };

typedef struct PracticeLab {
    // From the setup page
    u8 batterCharacter; // CHAR_ID: bats first
    u8 pitcherCharacter;
    u8 stadium;
    // The scene
    u8 batter; // the place in the batting order, from 1
    u8 hasRunner[START_POINT_BASES];
    u8 outs;
    u8 balls;
    u8 strikes;
    u8 goesOn; // the game goes on after a play. 0: the scene comes back
    // Who plays
    u8 batting;
    u8 pitching;
    u8 fielding;
    u8 level; // of the computer: LAB_LEVEL_*
    // What the computer pitches: LAB_PITCH_* and LAB_SPOT_*, as the batter sees them
    u8 pitch;
    u8 pitchFrom;
    u8 pitchTo;
    // What the computer hits: LAB_SWING_*, and with LAB_SWING_HITS the rest
    u8 swing;
    u8 hit;
    u8 hitSide;
    u8 hitPower;
} PracticeLab;

extern PracticeLab practiceLab;

BOOL practiceLab_isOn(void);
void practiceLab_start(void); // the next match is a lab
void practiceLab_stop(void);

// The runner on a base is the one who bats that many places before the batter: the last batter is on first.
int practiceLab_getRunner(int base);

#endif // !__MODS_PRACTICE_LAB_H_
