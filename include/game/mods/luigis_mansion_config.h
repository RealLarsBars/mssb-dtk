#ifndef __GAME_MODS_LUIGIS_MANSION_CONFIG_H_
#define __GAME_MODS_LUIGIS_MANSION_CONFIG_H_

// Everything about the haunted furniture of Luigi's Mansion that is there to be tuned. Distances are in meters, times in frames
// (60 a second), speeds in meters a frame. The code is in src/game/mods/luigis_mansion.c.

// Which hits wake a piece of furniture, in percent. Nothing shows it before the bat has hit the ball.
#define DENY_CHANCE 25   // of the home runs that a piece can reach: it knocks the ball back into the field
#define LIFT_CHANCE 30   // of the flies that come down before the wall: the bed or the armchair bounces them over it
#define SLAM_CHANCE 18   // of the other flies to the outfield: a piece slams down beside the place where they land

// How a piece that woke up gets to where it goes.
#define WAKE_FRAMES 26      // it rattles, and its eyes light up
#define FLY_SPEED_MOST 0.75f // on average. A piece that is further away stays where it is
#define FLY_EARLY 5         // this long before the ball it is there
#define FLY_WAIT 30         // after the ball was there
#define RETURN_FRAMES 100   // back to where it drifts

#define DENY_DEPTH 3.0f       // before the wall
#define DENY_HEIGHT_MOST 17.0f
#define DENY_KEPT 0.22f       // of the ball's speed along the ground, the other way
#define DENY_DOWN 0.2f
#define LIFT_DEPTH_MOST 15.0f // before the wall. Closer than LIFT_DEPTH_LEAST there is no room for the bed
#define LIFT_DEPTH_LEAST 3.2f
#define LIFT_HEIGHT 5.0f      // of the ball when it meets the piece
#define LIFT_BEYOND 11.0f     // the wall
#define LIFT_FRAMES 130       // in the air after that

// A slam. The shadow grows under the piece while it rattles over the place, and everybody can get out of there.
#define SLAM_LEAST_FRAMES 90   // from the hit to the slam
#define SLAM_FROM_HOME 52.0f   // never closer
#define SLAM_ROOM 4.5f         // before the wall
#define SLAM_BESIDE_LEAST 2.8f // from where the ball lands
#define SLAM_BESIDE_MOST 4.4f
#define SLAM_HANG 13.0f        // how high it hangs over the place
#define SLAM_HANG_FRAMES 24
#define SLAM_FALL_FRAMES 16
#define SLAM_DOWN_FRAMES 55    // and then it gets up
#define CRUSH_FRAMES 45        // a piece that lands on a fielder breaks after this, and the fielder gets up
#define CRUSH_MARGIN 0.3f
#define JUMP_HEIGHT 0.8f       // a fielder this high isn't hit

// The ball against a piece that drifts or stands around.
#define BOUNCE_HARD 0.5f       // what it keeps of its speed away from the piece
#define BOUNCE_SOFT 0.85f      // off the bed and the armchair
#define BOUNCE_ALONG 0.8f
#define BOUNCE_SOFT_UP 0.12f   // and up from there
#define HIT_REST_FRAMES 12     // before the same piece can hit it again

// The house
#define HOUSE_HOLD_FRAMES 75 // that the camera stays on the hole
#define HOUSE_STEPS 6

// The drift. Slow, but it never stops.
#define PUSH_ROOM 2.0f    // this close to another piece, one that drifts makes room
#define PUSH_ROOM_UP 0.6f // the same for one over the other
#define PUSH_GENTLY 0.06f // of what is missing to PUSH_ROOM, each frame
#define PUSH_PASSES 4

// How solid the furniture looks: while it floats, so that nobody loses the ball behind it, and once it is after a hit.
#define OPACITY_DRIFT 0.45f
#define OPACITY_AWAKE 0.9f
#define OPACITY_STEP 0.05f // each frame

#endif // !__GAME_MODS_LUIGIS_MANSION_CONFIG_H_
