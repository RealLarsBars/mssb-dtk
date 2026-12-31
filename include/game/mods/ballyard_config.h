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

// Toadsworth's car (src/game/mods/ballyard_car.c).
#define CAR_SPEED 0.055f
#define CAR_START 0.0008f         // how much faster it gets in a frame
#define CAR_BRAKE 0.003f
#define CAR_HURRY_CHANCE 60.0f    // in percent, of the hits that he tries to meet
#define CAR_HURRY_MOST 0.17f      // how fast he can get
#define CAR_HURRY_START 0.004f
#define CAR_HURRY_SLOWER 0.75f    // the ball loses speed on its way to him
#define CAR_LOOK_AHEAD 5.5f       // he stops for a player who is so close to the middle of the car
#define CAR_PATIENCE 240          // frames
#define CAR_KEPT 0.25f            // of the ball's speed: the old car gives way
#define CAR_PUSH 0.1f             // the least speed away from the car
#define CAR_MOST 0.2f             // and the most, so that the ball stays in the outfield
#define CAR_POP 0.05f             // up, off its side
#define CAR_POP_TOP 0.09f         // and off its top
#define CAR_PUSH_TOP 0.12f        // toward the infield, off its top
#define CAR_MOST_TOUCHES 4
#define CAR_REST_FRAMES 6
#define CAR_STARTLE_FRAMES 75    // that he stands still after a hit
#define CAR_LOOK_FRAMES 30        // how often the computer's fielders look again where the ball is after it hit the car
#define CAR_ROOM 1.5f              // how far players stay from the line through the car
#define CAR_ROOM_AHEAD 1.8f       // half the length of that line
#define CAR_PUSH_HOME 0.12f       // the least speed toward the infield, for a ball from there
#define CAR_HORN_VOLUME 80
#define WRONG_TURN_CHANCE 10.0f   // in percent, every time he comes along the wall
#define WRONG_TURN_LENGTH 22.0f   // points of the lane
#define WRONG_TURN_LEAST 12.0f    // how far into the field he gets
#define WRONG_TURN_MOST 36.0f
#define WRONG_TURN_DEPTHS 13      // that he tries
#define WRONG_TURN_ROOM 5.0f      // from the players, as they stand when he starts
#define WRONG_TURN_WOBBLE 1.5f
#define WRONG_TURN_TOWARD 25.0f   // the z of the place that he drives toward

#endif // !__GAME_MODS_BALLYARD_CONFIG_H_
