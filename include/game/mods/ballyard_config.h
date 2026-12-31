#ifndef __GAME_MODS_BALLYARD_CONFIG_H_
#define __GAME_MODS_BALLYARD_CONFIG_H_

// Everything about the hazards of Toadsworth's Ballyard that is there to be tuned. Distances are in meters, times in frames
// (60 a second), speeds in meters a frame. The code is in src/game/mods/ballyard.c.

// The outfield wall. Every other wall leaves a ball 30% of its speed, and these come on top of that.
#define IVY_KEPT 0.12f       // thick ivy: the ball drops dead at the foot of the wall
#define IVY_PUSH 0.02f       // away from the wall, so that it doesn't lie against it
#define BRICK_KEPT 1.9f      // bare brick: a hard bounce back to the infield
#define BRICK_KEPT_UP 1.4f

// The Toad with the headphones, who doesn't hear that everybody shouts at him.
#define FAN_CHANCE 40        // in percent, of the foul flies that he can reach
#define FAN_WAY_FIRST 2.5f   // where he can go, along the wall from the foul pole
#define FAN_WAY_LAST 22.0f
#define FAN_REACH 2.4f       // over the wall into the field
#define FAN_REACH_BACK 0.5f
#define FAN_HAND_HEIGHT 3.3f // he touches the ball when it comes down to here, before a fielder can
#define FAN_FOUL_ROOM 0.4f   // how far from fair ground he stays
#define FAN_RUN_SPEED 0.17f
#define FAN_JUMP_FRAMES 14   // onto the wall
#define FAN_LUNGE_FRAMES 16  // before he touches the ball
#define FAN_LEAN_MOST 62.0f  // degrees
#define FAN_STARE_FRAMES 70  // until he understands what he has done
#define FAN_SINK_FRAMES 40
#define KNOCK_FRAMES 52      // that the ball flies into the seats behind him
#define KNOCK_BACK 5.0f
#define KNOCK_ALONG 2.0f
#define KNOCK_HEIGHT 4.6f

#endif // !__GAME_MODS_BALLYARD_CONFIG_H_
