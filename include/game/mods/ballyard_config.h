#ifndef __GAME_MODS_BALLYARD_CONFIG_H_
#define __GAME_MODS_BALLYARD_CONFIG_H_

// Everything about the hazards of Toadsworth's Ballyard that is there to be tuned. Distances are in meters, times in frames
// (60 a second), speeds in meters a frame. The code is in src/game/mods/ballyard.c.

// The outfield wall. Every other wall leaves a ball 30% of its speed, and these come on top of that.
#define IVY_KEPT 0.12f       // thick ivy: the ball drops dead at the foot of the wall
#define IVY_PUSH 0.02f       // away from the wall, so that it doesn't lie against it
#define BRICK_KEPT 1.9f      // bare brick: a hard bounce back to the infield
#define BRICK_KEPT_UP 1.4f

// The big electric fans at the wall. They all look into the field, so that they can't make a home run out of a single: whatever they
// catch comes back toward the fielders.
#define YARD_FAN_PERIOD 540        // from one side to the other and back
#define YARD_FAN_SWEEP 24.0f       // degrees to both sides: the ones in the corners, which look across at short center field
#define YARD_FAN_SWEEP_MIDDLE 36.0f
#define YARD_FAN_REACH 34.0f
#define YARD_FAN_WIDTH 1.9f        // to both sides, right in front of it
#define YARD_FAN_TOP 4.6f
#define YARD_FAN_SPREAD 0.16f      // so much wider and higher with every meter
#define YARD_FAN_WIND 0.36f        // speed of the air
#define YARD_FAN_PULL 0.022f       // share of the difference that the ball takes on in a frame
#define YARD_FAN_ON_GROUND 0.4f    // the ball rolls slower than the air
#define YARD_FAN_BUSY_FRAMES 40
#define YARD_FAN_DIZZY_FRAMES 200
#define SWAT_LEAST_SPEED 0.045f    // of the ball after it has hit the cage
#define SWAT_DISTANCE 23.0f        // where the blades send it: a pop fly to the middle of the outfield
#define SWAT_FRAMES 140
#define HOP_DISTANCE 12.0f         // off the top of a fan
#define HOP_FRAMES 90
#define GUST_FRAMES 150            // the streaks of air
#define GUST_REACH 24.0f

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
