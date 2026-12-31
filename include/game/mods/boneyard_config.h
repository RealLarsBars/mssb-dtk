#ifndef __GAME_MODS_BONEYARD_CONFIG_H_
#define __GAME_MODS_BONEYARD_CONFIG_H_

// Everything about the hazards of the Dry Bones Boneyard that is there to be tuned. Distances are in meters, times in frames
// (60 a second), speeds in meters a frame. The code is in src/game/mods/boneyard.c.

// The tar that the pit in left field spits out during a play.
#define TAR_SPITS 4          // in a play that lasts long enough
#define TAR_FIRST 6          // frames after the hit
#define TAR_WAIT 32          // from one to the next
#define TAR_WAIT_MORE 30     // and up to this much more
#define TAR_AIMED 60         // percent that go to where the ball is going, if that is in left field
#define TAR_AROUND 6.0f      // how far from there they land at most
#define TAR_LEFT 0.29f       // x for each z, how far it stays away from center field. The Angle begins there.
#define TAR_NEAREST 48.0f    // from home plate
#define TAR_FARTHEST 97.0f
#define TAR_APART 5.0f       // from one puddle to the next
#define TAR_SWELL_FRAMES 22  // the bubble that it comes out of
#define TAR_FLY_FRAMES 72    // its shadow grows on the grass for as long
#define TAR_FLY_HEIGHT 9.0f
#define TAR_ERUPT_HEIGHT 15.0f
#define TAR_BATTERS 2        // that it stays for after this one

#define TAR_REACH 0.45f     // a ball higher than this isn't in it
#define TAR_KEPT 0.93f      // of the ball's speed, each frame,
#define TAR_LEAST 0.06f     // but not to less than this,
#define TAR_OOZE 0.03f      // and it always slides on this fast until it is out
#define TAR_BOUNCE 0.015f   // the most that a ball comes up again
#define TAR_SLOW 0.4f       // share of the way that a player loses in it
#define TAR_HIT 1.6f         // how close to a player it has to land to hit them
#define TAR_HIT_HEIGHT 2.0f  // not if they jump higher than this
#define TAR_FREEZE_FRAMES 30 // that they can't move then

// The ribs in right field. Every wall leaves a ball 30% of its speed, and this comes on top of that.
#define RIB_KEPT 1.8f
#define RIB_LEAST 0.10f      // speed away from the wall, so that no ball stays between a rib and the wall

// The tumbleweeds.
#define WEED_SPEED 0.075f    // slower than the players run
#define WEED_HEIGHT 2.8f     // a ball higher than this flies over
#define WEED_REACH 1.8f      // from its middle, how close a ball gets
#define WEED_KEPT 1.5f       // on top of the 30% that a wall leaves
#define WEED_POP 0.055f      // up, for a ball that doesn't roll yet
#define WEED_AWAY 420        // until the next one comes in for one that has burst
#define WEED_BODY 1.1f       // from its middle, how close a player gets
#define WEED_SLOW_FRAMES 36  // that a player is slowed down
#define WEED_SLOW 0.6f       // share of the way that he loses
#define WEED_JUMP 3.2f       // over whoever stands in its way before the pitch
#define WEED_JUMP_ROOM 4.5f

#endif // !__GAME_MODS_BONEYARD_CONFIG_H_
