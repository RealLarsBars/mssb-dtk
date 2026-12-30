#ifndef __GAME_MODS_TOOLSHED_CONFIG_H_
#define __GAME_MODS_TOOLSHED_CONFIG_H_

// Everything about the Bro Workshops of the Hammer Bros. Toolshed that is there to be tuned. Distances are in meters, times in
// frames (60 a second), speeds in meters a frame. The code is in src/game/mods/toolshed_workshops.c, and the places of the
// furnaces, tapes and panels are the ones of tools/mods/stadiums/workshops.py.

// Left field, the Fire Bros' foundry: a hit into a furnace comes out of its chimney.
#define FURNACE_TOUCH 0.3f          // this far from the mouth it is drawn in
#define FURNACE_SLOWEST 0.001f      // a ball that comes closer more slowly than this stays outside
#define FURNACE_DRAW 0.004f         // how much faster a slow ball before it gets in each frame
#define FURNACE_DRAW_SPEED 0.1f     // up to this
#define FURNACE_DRAW_REACH 1.5f     // from the mouth
#define FURNACE_DRAW_HEIGHT 0.6f
#define FURNACE_DRAW_LEAVES 0.02f   // one that rolls away faster than this is let go
#define FURNACE_CAPTURE_DELAY 40    // it swirls in the mouth
#define FURNACE_CHIMNEY_DELAY 14    // on its way up the chimney
#define FURNACE_ARC_HEIGHT 7.0f     // over the straight way from the chimney to the hands
#define FURNACE_ARC_SPEED 0.42f     // along the ground
#define FURNACE_ARC_FRAMES_MIN 50   // so that it can always be seen coming
#define FURNACE_ARC_FRAMES_MAX 110
#define FURNACE_HOMING 0.12f        // how much of the way to where the outfielder is now its goal moves each frame
#define FURNACE_CATCH_HEIGHT 1.1f   // over the feet of the one who catches it
#define FURNACE_FIELD_MARGIN 1.2f   // it never comes down closer to the wall than this

// The hot potato after that.
// The upper floor over the furnaces, where the Bros work. A ball that lands there rolls to the closest furnace.
#define FLOOR_ROLL_START 0.08f
#define FLOOR_ROLL_FASTER 0.008f   // each frame
#define FLOOR_ROLL_MOST 0.45f
#define FLOOR_LANE_SPEED 0.09f     // on its way to the front of the floor
#define FLOOR_GRAVITY 0.012f
#define FLOOR_BOUNCE 0.45f
#define FLOOR_SLOWS 0.93f          // what it keeps of the hit each frame
#define FLOOR_BALL_SIZE 0.2f

#define HOT_POTATO_BOBBLES_MIN 1
#define HOT_POTATO_BOBBLES_MAX 2
#define HOT_POTATO_HANDOFF_RADIUS 9.0f // another fielder this close gets it, else it goes straight up again
#define HOT_POTATO_JUGGLE_FRAMES 34    // of a bobble to oneself
#define HOT_POTATO_JUGGLE_HEIGHT 2.2f
#define HOT_POTATO_LOB_FRAMES 40       // of a bobble to a teammate
#define HOT_POTATO_LOB_HEIGHT 2.8f
#define HOT_POTATO_HOLD_FRAMES 7       // in the hands before it hops out again
#define HOT_POTATO_LIMIT 600           // if anything goes wrong, the ball is an ordinary one after this

// Center field, the Hammer Bros' toolshed: tape measures that pull fielders to the wall.
#define TAPE_TRIGGER_RADIUS 5.5f
#define TAPE_TELEGRAPH_FRAMES 26 // it rattles, and the hook shows where it will snap
#define TAPE_SNAP_FRAMES 6
#define TAPE_DODGE_HEIGHT 0.35f  // feet higher than this when it snaps: it goes under them
#define TAPE_PULL_FORCE 0.055f   // speed toward the wall
#define TAPE_BREAK_THRESHOLD 40  // this many frames of running away from the wall tear the hook off
#define TAPE_BREAK_LENGTH 7.5f   // so does getting this far away
#define TAPE_MAX_PULL_DURATION 130
#define TAPE_COOLDOWN 300        // of the tape
#define TAPE_FIELDER_COOLDOWN 180 // no tape goes for the same fielder again so soon
#define TAPE_WALL_CLEARANCE 1.7f // it stops pulling here

// Right field, the Boomerang Bros' woodshop: how much of its speed a ball keeps. The game's own walls keep 0.3.
#define PANEL_PLYWOOD_THIN 0.30f
#define PANEL_PLYWOOD 0.38f
#define PANEL_PLYWOOD_THICK 0.46f
#define PANEL_STUD_RESTITUTION 0.62f
#define PANEL_TARP_RESTITUTION 0.05f
#define PANEL_TARP_FALL 0.02f     // speed downward after the tarp has caught it
#define PANEL_STUD_REACH 0.17f    // from the middle of a stud

// The foul lines of planks.
#define PLANK_RESTITUTION 1.3f    // times as much speed upward after the first bounce as from the grass
#define PLANK_BOUNCE_KEPT 1.12f   // times as much speed along the ground after a bounce
#define PLANK_ROLLING_KEPT 0.9985f // of its speed, in a frame. On grass it is 0.995.
#define PLANK_MOST_BOUNCE 0.16f   // no bounce gets faster upward than this from the planks alone

// Safety: a ball inside a workshop is pushed out, and after this long it is put back in front.
#define WORKSHOP_PUSH 0.012f
#define WORKSHOP_STUCK_FRAMES 45

// After a ball has come off the wall, the computer's fielders look again who gets to it first.
#define CHASE_EVERY 12         // frames
#define CHASE_LAST 360
#define CHASE_LONGEST 400
#define CHASE_SOONER 30        // only someone who is there this much sooner takes over
#define CHASE_RUN 0.125f
#define CHASE_REACH 1.5f
#define CHASE_BALL_SLOWS 0.995f

#endif // !__GAME_MODS_TOOLSHED_CONFIG_H_
