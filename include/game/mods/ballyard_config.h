#ifndef __GAME_MODS_BALLYARD_CONFIG_H_
#define __GAME_MODS_BALLYARD_CONFIG_H_

// Everything about the hazards of Toadsworth's Ballyard that is there to be tuned. Distances are in meters, times in frames
// (60 a second), speeds in meters a frame. The code is in src/game/mods/ballyard.c.

// The outfield wall. Every other wall leaves a ball 30% of its speed, and these come on top of that.
#define IVY_KEPT 0.12f       // thick ivy: the ball drops dead at the foot of the wall
#define IVY_PUSH 0.02f       // away from the wall, so that it doesn't lie against it
#define BRICK_KEPT 1.9f      // bare brick: a hard bounce back to the infield
#define BRICK_KEPT_UP 1.4f

// The big electric fans in the outfield. They all look toward the infield, so that they can't make a home run out of a single:
// whatever they catch comes back toward the fielders. The first ones are their size, as the model in ballyard.py has it.
#define YARD_FAN_HEIGHT 2.57f      // the middle of the blades
#define YARD_FAN_RADIUS 2.15f      // a little more than one sees
#define YARD_FAN_FRONT 1.0f
#define YARD_FAN_BACK 0.9f
#define YARD_FAN_FOOT 1.35f
#define YARD_FAN_FOOT_HEIGHT 0.6f
#define YARD_FAN_ROOM 1.9f         // how close a player gets
#define YARD_FAN_REST_FRAMES 20    // before it can hit the ball again
#define YARD_FAN_SWEEP 40.0f       // degrees to both sides
#define YARD_FAN_REACH 18.0f       // short, so that the air of two fans never meets
#define YARD_FAN_WIDTH 3.0f        // to both sides, right in front of it
#define YARD_FAN_TOP 9.0f
#define YARD_FAN_SPREAD 0.25f      // so much wider and higher with every meter
#define YARD_FAN_WIND 0.20f        // speed of the air
#define YARD_FAN_LINE_ROOM 16.0f   // this close to a foul line, it doesn't blow toward it
#define YARD_FAN_PULL 0.13f        // share of the difference that the ball takes on in a frame
#define YARD_FAN_BEND_MOST 0.12f    // speed that a fly gets from the fans in all, so it comes down a few meters away at most
#define YARD_FAN_BRAKE 0.02f        // of the speed that it flies toward a fan with, in a frame
#define YARD_FAN_LOW 8.0f           // a hit that never got this high is a liner: the next two count instead
#define YARD_FAN_BEND_LOW 0.30f
#define YARD_FAN_BRAKE_LOW 0.05f
#define YARD_FAN_PULL_RISING 0.0f  // while a hit still climbs, so that a good one gets through
#define YARD_FAN_PULL_GROUND 0.10f
#define YARD_FAN_ON_GROUND 0.38f    // once it has landed: slower than the players run, so that it can't get away from them
#define YARD_FAN_BUSY_FRAMES 40
#define YARD_FAN_SPIN 6.0f         // degrees that the blades turn in a frame, once they run
#define YARD_FAN_SIGHT 26.0f       // a fan starts when a hit is this close,
#define YARD_FAN_SIGHT_HEIGHT 14.0f // and not higher than this
#define YARD_FAN_START_FRAMES 20.0f
#define YARD_FAN_STOP_FRAMES 100.0f
#define YARD_FAN_TURN_SPEED 2.0f   // degrees in a frame that the head turns after the ball
#define YARD_FAN_RETURN_SPEED 0.6f
#define YARD_FAN_LOOK_FRAMES 30    // how often the computer's fielders look again where a blown ball is going
#define YARD_FAN_DIZZY_FRAMES 200
#define SWAT_LEAST_SPEED 0.045f    // of the ball after it has hit the cage
#define SWAT_FRAMES_AHEAD 50.0f    // so long before, the air leaves a ball alone that flies right into the blades
#define SWAT_DISTANCE 17.0f        // where the blades send it: a high pop fly in front of the fan
#define SWAT_FRAMES 190
#define HOP_DISTANCE 10.0f         // off the top of a fan
#define HOP_FRAMES 90
#define GUST_FRAMES 150            // the streaks of air
#define GUST_REACH 14.0f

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
