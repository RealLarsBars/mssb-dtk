#ifndef __GAME_MODS_PARK_SHOW_H_
#define __GAME_MODS_PARK_SHOW_H_

#include "C3/actor.h"
#include "C3/control.h"
#include "Dolphin/vec.h"
#include "game/stadium/stadium_framework.h"
#include "mssbTypes.h"

// What the new parks (main/mods/new_parks.h) have in common: a crowd that turns to the camera, hops and does the wave, a
// scoreboard with the real game, and models that the park moves.

// 1 for a build to test the parks: a hit with Z held goes to where the park does something.
#define PARK_TEST 0

#define TO_DEGREES 57.29578f
#define HIDDEN_Y 5000.0f // below the ground, out of every camera's sight

// The place of a model in the park, or of its next copy. NULL: there are no more.
ActorBone* parkShow_findBone(const char* name, int copy);
Control* parkShow_findModel(const char* name, int copy);

// The points and colors of a model, which all its copies share.
DODisplayLayout* parkShow_getLayout(const ActorBone* bone);

// From -1 to 1 and back, once in so many frames.
f32 parkShow_sway(int time, int period);

// Puts a character somewhere, y up, looking toward a point. The model of its throwing arm points straight up, and armAngle is
// how far that leans forward, in degrees.
void parkShow_poseFigure(Control* body, Control* arm, const Vec* place, f32 lookX, f32 lookZ, f32 shoulderSide, f32 shoulderHeight,
                         f32 armAngle);

// Where a model is and how it is turned, y down as in the models.
typedef struct _ParkFrame {
    Quaternion turn;
    Vec place;
} ParkFrame;

// What turning around x (the left side up), then z (the front down), then y (to the right) makes, in degrees.
void parkShow_makeTurn(f32 roll, f32 pitch, f32 yaw, Quaternion* out);

// Puts a model on another one, at a place and with a turn that are as seen from that one. out: where it is then, or NULL.
void parkShow_hang(Control* model, const ParkFrame* parent, f32 x, f32 y, f32 z, const Quaternion* turn, ParkFrame* out);

// How much of its speed the ball keeps in a frame.
f32 parkShow_getAirFactor(void);

// The speed with which the ball flies from one place to another in so many frames.
void parkShow_getThrow(const Vec* from, const Vec* to, int frames, Vec* speed);

#if PARK_TEST
// Whether the batter holds Z, which makes a hit a test of the park's hazard.
BOOL parkShow_isTestHit(void);

// Sends the ball that was just hit to a place in so many frames, if the batter holds Z.
void parkShow_aimTestHit(f32 x, f32 y, f32 z, int frames);
#endif

// Part of what the load function of a stadium does. moveModels: called every frame.
void parkShow_start(void (*moveModels)(StadiumObject* object));

// Who is in the crowd: three wide fans and four narrow ones, which each park has its own pictures of.
typedef enum _FAN_KIND {
    FAN_KIND_WIDE_1,
    FAN_KIND_WIDE_2,
    FAN_KIND_WIDE_3,
    FAN_KIND_NARROW_1,
    FAN_KIND_NARROW_2,
    FAN_KIND_NARROW_3,
    FAN_KIND_NARROW_4,
    FAN_KIND_COUNT
} FAN_KIND;

typedef struct _CrowdFan {
    s16 x; // in the picture of the row, 256 wide
    u8 kind;
    u8 phase; // so that they don't all move at once
} CrowdFan;

#define CROWD_ROW_COUNT 3

// After parkShow_start: other places for the fans than the usual ones, which are the same in all three rows. rows: all of
// the first row, then the others.
void parkShow_setCrowd(const CrowdFan* rows, int perRow);

// Goes on by one a frame, and faster while the crowd is excited.
extern int parkShow_crowdTime;

#endif // !__GAME_MODS_PARK_SHOW_H_
