#include "game/mods/pinthouse.h"
#include "C3/actor.h"
#include "C3/control.h"
#include "C3/geoPalette.h"
#include "Dolphin/gx.h"
#include "Dolphin/stl.h"
#include "HugeAnimStruct.h"
#include "game/ball/ball_physics.h"
#include "game/ball/ball_types.h"
#include "game/batting/batter_types.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/replay/replay_inputs.h"
#include "game/mods/match_mods.h"
#include "game/mods/hazards_off.h"
#include "game/mods/park_show.h"
#include "game/sound/m_sound.h"
#include "game/stadium/sta_c0.h"
#include "game/stadium/stadium_framework.h"
#include "main/graphics/camera_projection.h"
#include "main/mods/character_names.h"
#include "main/mods/new_parks.h"
#include "main/mods/profiles.h"
#include "main/sound/sound_ids.h"
#include "main/system/input_types.h"
#include "main/system/main.h"
#include "main/system/memory_stack.h"
#include "main/system/sub.h"
#include "main/team_management/roster_data.h"
#include "string.h"

#define COASTER_COUNT 2
#define COASTER_RADIUS 11.0f
#define COASTER_TURN 0.6f // degrees a frame. At the edge that is about as fast as a slow fielder
#define COASTER_PUSH (COASTER_TURN * 0.0174532925f)
#define COASTER_BALL_HEIGHT 0.4f // a ball lower than this touches the coaster
// They whip a hit ball around: it bends along with the turn, gets a little faster, and never slower. Both have a limit for
// each hit, so that the fielders can still get to the ball in time.
#define COASTER_BEND 0.06f       // of the ball's way toward that of the turn, in a frame at the edge
#define COASTER_BEND_MOST 0.7f   // of all frames together, about 40 degrees
#define COASTER_GAIN 1.01f       // the speed of a rolling ball, in a frame
#define COASTER_GAIN_MOST 1.2f   // of the speed that it came with
#define COASTER_BOUNCE_BEND 6.0f // a bouncing ball gets this many frames at once each time it comes down
#define COASTER_BOUNCE_GAIN 1.15f
#define COASTER_BALL_FASTEST 0.6f // a ball that is faster than this keeps its speed

#define MONSTER_END_X -29.0f

// The rowdy Piantas sit in rows that rise right behind the wall, from the right field pole to center field.
#define ROWDY_CORNERS 5
#define ROWDY_FIRST_ROW 2.4f
#define ROWDY_RISE (8.0f / 13.2f)
#define ROWDY_FRONT_DEPTH 0.7f    // a ball closer to the wall than this is still for the fielders
#define ROWDY_WALL_TOP 3.1f       // a lower ball hits the wall
#define ROWDY_POLE_GAP 1.0f       // no throw goes through the foul pole
#define ROWDY_REACH 3.2f          // from a row's floor to their hands
#define ROWDY_SHALLOW_DEPTH 9.0f // only the front rows throw the ball back
// In a test build the rowdy Piantas throw every shallow home run back, and a hit with Z held goes to them.
#define ROWDY_TEST PARK_TEST
#if ROWDY_TEST
#define ROWDY_CHANCE 100
#else
#define ROWDY_CHANCE 20 // percent
#endif
#define ROWDY_LOOK_AHEAD 180
#define ROWDY_SET_OFF 45 // frames before the ball comes down

#define ROWDY_WIND_UP 24 // before they get ready to throw, at least
#define ROWDY_PITCH 29   // from then until the ball leaves the hand
#define ROWDY_GRAB 10    // the ball goes from where it was caught to the hand
#define ROWDY_FOLLOW 43  // after the throw, before the way back
#define ROWDY_LEAP 26    // the way back
#define ROWDY_LANDING 14 // after the catch, until they stand in their row
#define ROWDY_WAIT 150 // for somebody to get to first base. After that they keep the ball
#define ROWDY_THROW_SPEED 1.4f // a fielder's best throws are about 1.2
#define ROWDY_THROW_FRAMES 240
#define ROWDY_THROW_HEIGHT 0.6f // of the height that the receiver reaches

// The board with the batter's stats. Its texture has the digits and letters under the picture, and pinthouse_textures.py has
// the same numbers.
#define STATS_TEXTURE 5 // after the scoreboard
#define STATS_WIDTH 256
#define STATS_HEIGHT 192
#define STATS_NAME_X 14 // the part of the dark panel that is written on
#define STATS_NAME_Y 19
#define STATS_NAME_WIDTH 228
#define STATS_SLATE_EDGE 2
#define STATS_DIGIT_WIDTH 22
#define STATS_DIGIT_HEIGHT 36
#define STATS_DOT_WIDTH 10
#define STATS_CELL_WIDTH 21
#define STATS_CELL_HEIGHT 26
#define STATS_CELLS 12 // in a row
#define STATS_LETTERS_Y (STATS_HEIGHT + STATS_DIGIT_HEIGHT)
#define STATS_DOT_LETTER 26
#define STATS_LETTER_GAP 1
#define STATS_SPACE 8
#define STATS_TEXT_LENGTH 6
#define BLOCK_PIXEL(x, y) (((y) & ~3) * STATS_WIDTH + ((y) & 3) * 8 + ((x) & ~7) * 4 + ((x) & 7)) // blocks of 8 by 4

typedef enum _BATTER_STAT {
    BATTER_STAT_AT_BATS,
    BATTER_STAT_HITS,
    BATTER_STAT_AVERAGE,
    BATTER_STAT_HOME_RUNS,
    BATTER_STAT_RBI,
    BATTER_STAT_WALKS,
    BATTER_STAT_STEALS,
    BATTER_STAT_COUNT
} BATTER_STAT;

typedef struct _StatSlate {
    s16 x;
    s16 y;
    s16 width;
} StatSlate;

typedef enum _ROWDY_STATE {
    ROWDY_STATE_WATCH,
    ROWDY_STATE_LET_GO, // this one is a home run
    ROWDY_STATE_REACH,  // the ball is on its way to them
    ROWDY_STATE_HOLD,
    ROWDY_STATE_THROWN
} ROWDY_STATE;

static const StatSlate statSlates[BATTER_STAT_COUNT] = {
    { 16, 71, 50 }, { 74, 71, 50 }, { 132, 71, 108 }, { 16, 133, 50 }, { 74, 133, 50 }, { 132, 133, 50 }, { 190, 133, 50 },
};
// A to Z, and the dot. 0: no name has this letter.
static const u8 letterWidths[STATS_DOT_LETTER + 1] = {
    17, 15, 15, 16, 13, 13, 16, 16, 8, 13, 17, 12, 20, 17, 17, 15, 0, 16, 15, 15, 16, 0, 21, 17, 17, 0, 7,
};
static const char* const nameColors[] = { "Red ", "Blue ", "Green ", "Yellow ", "Purple ", "Black ", "Gray " };

static int shownTeam;
static int shownPlayer;
static int shownCharacter;
static int careerAtBats; // of the batter
static int careerHits;
static s16 shownStats[BATTER_STAT_COUNT];

static const VecXZ rowdyFront[ROWDY_CORNERS] = {
    { 56.29f, 55.26f }, // rowdy_path() in pinthouse.py
    { 57.71f, 73.30f },
    { 49.65f, 86.20f },
    { 32.41f, 96.12f },
    { 17.97f, 108.25f },
};

// Those who throw stand among the crowd, two or three of each color: the game's own Piantas, with a right arm that moves.
// The one who goes for the ball gives way to a "thrower" of the same color, which moves point by point.
// The giant behind center field is one of them too, only larger.
// tools/mods/stadiums/pinthouse.py builds them, and has the same sizes.
#define ROWDY_COLORS 3
#define ROWDY_MOST 12
#define ROWDY_SHOULDER_SIDE 0.63f
#define ROWDY_SHOULDER_HEIGHT 2.37f
#define ROWDY_ARM 1.05f
// How far the arm leans forward from straight up, in degrees.
#define ARM_CHEER 20.0f
#define ARM_REST 110.0f

typedef struct _RowdyPianta {
    Control* body;
    Control* arm;
    Vec home; // y up, like the ball's place
    f32 size; // times the size of the rowdy ones
    u8 color;
} RowdyPianta;

static const char* const rowdyNames[ROWDY_COLORS][2] = {
    { "rowdy_blue", "rowdy_blue_arm" },
    { "rowdy_red", "rowdy_red_arm" },
    { "rowdy_yellow", "rowdy_yellow_arm" },
};

static const char* const throwerNames[ROWDY_COLORS][2] = {
    { "thrower_blue", "thrower_blue_arm" },
    { "thrower_red", "thrower_red_arm" },
    { "thrower_yellow", "thrower_yellow_arm" },
};

static const char* const giantNames[2] = { "giant", "giant_arm" };
static const char* const vendorNames[2] = { "vendor", "vendor_arm" };

// The throwers all draw the same points. tools/mods/stadiums/rig.py writes these: each point goes with one or two bones,
// and at the times of the keys, in frames, the bones have the places of the game's own animation of a long throw.
#define RIG_OFFSET 0x3C // in the header of the file
#define RIG_BONES_MOST 24
#define RIG_REST_UNIT (1.0f / 4096.0f)
#define RIG_MOVE_UNIT (1.0f / 2048.0f)
#define RIG_LIVE_UNIT 4096.0f

typedef struct _ThrowRig {
    /* 0x00 */ u16 pointCount; // the last one is where the ball is held
    /* 0x02 */ u16 boneCount;
    /* 0x04 */ u16 keyCount;
    /* 0x06 */ u16 _06;
    // From the start of the rig.
    /* 0x08 */ u32 points;
    /* 0x0C */ u32 times;
    /* 0x10 */ u32 bones; // all of the first key, then all of the next one
    /* 0x14 */ u32 livePoints;
} ThrowRig;

typedef struct _RigPoint {
    s16 place[3];
    u8 bones[2];
    u8 share; // of the first bone, out of 255
    u8 _09;
} RigPoint;

typedef struct _RigBone {
    s16 turn[4]; // a quaternion
    s16 move[3];
} RigBone;

static RowdyPianta rowdies[ROWDY_MOST];
static u8 rowdyCount;
static RowdyPianta giant;
static RowdyPianta throwers[ROWDY_COLORS];
static const ThrowRig* throwRig;
static f32 rigMatrices[RIG_BONES_MOST][3][4];
static s8 catcher;       // who of them has to do with the ball, or -1
static s16 catcherTime;  // frames since they set off, or since they have thrown
static s16 catcherLeap;  // frames that the ball needs to get to them
static s16 catcherPitch; // frames since they got ready to throw
static Vec catcherPlace; // where they catch it
static f32 catcherFloor; // of the row below that
static Vec catcherNow;   // where they are
static Vec throwHand;    // of the thrower, from its place and before it is turned
static Vec catchPoint;
static s16 catchFrames; // until the ball is there
static Vec catcherHand;

static u8 rowdyState;
static s16 rowdyFrames;

static const VecXZ coasterPlaces[COASTER_COUNT] = { { -19.0f, 76.0f }, { 19.0f, 76.0f } }; // the gaps in the outfield
static const f32 coasterTurns[COASTER_COUNT] = { COASTER_TURN, -COASTER_TURN };
static Control* coasters[COASTER_COUNT];
static f32 coasterAngle;
static s8 whippedBy;   // the coaster that has this hit, or -1. Each hit has only one
static f32 whipSpeed;  // that it can get to
static f32 whipBend;   // that it has got

static int parkTime; // frames since the park was loaded

#define WHEEL_FRAMES 2400 // for a turn
#define AIRSHIP_FRAMES 7200
#define AIRSHIP_CIRCLE 150.0f
#define AIRSHIP_MIDDLE_Z 45.0f
#define AIRSHIP_HEIGHT 58.0f
#define FLAGS_MOST 12
#define BOATS_MOST 6
#define VENDORS_MOST 3
#define VENDOR_STEP 0.035f
#define VENDOR_REST 120

static Control* wheel;
static Control* airship;
static Control* flags[FLAGS_MOST];
static u8 flagCount;
static Control* boats[BOATS_MOST];
static Vec boatHomes[BOATS_MOST]; // y down
static u8 boatCount;
static RowdyPianta vendors[VENDORS_MOST];
static u8 vendorCount;
// Where they turn around. vendor_ways() in pinthouse.py has the same places: two aisles, and the deck on the Monster.
static const Vec vendorEnds[VENDORS_MOST] = {
    { -41.36f, 7.2f, 1.66f },
    { 41.36f, 7.2f, 1.66f },
    { -58.0f, 11.98f, 61.17f },
};

static void turnCoasters(void) {
    int i;

    if (mods_areHazardsOff()) {
        return;
    }
    coasterAngle += COASTER_TURN;
    if (coasterAngle >= 360.0f) {
        coasterAngle -= 360.0f;
    }
    for (i = 0; i < COASTER_COUNT; i++) {
        if (coasters[i] != NULL) {
            CTRLSetRotation(coasters[i], 0.0f, coasterTurns[i] > 0.0f ? coasterAngle : -coasterAngle, 0.0f);
        }
    }
}

static f32 wave(int time) {
    return parkShow_sway(time & 63, 64);
}

// Puts a rowdy Pianta somewhere, looking toward a point. Angle: of the arm.
static void poseRowdy(const RowdyPianta* pianta, const Vec* place, f32 lookX, f32 lookZ, f32 angle) {
    parkShow_poseFigure(pianta->body, pianta->arm, place, lookX, lookZ, ROWDY_SHOULDER_SIDE * pianta->size,
                        ROWDY_SHOULDER_HEIGHT * pianta->size, angle);
}

static void hidePianta(const RowdyPianta* pianta) {
    CTRLSetTranslation(pianta->body, 0.0f, HIDDEN_Y, 0.0f);
    CTRLSetTranslation(pianta->arm, 0.0f, HIDDEN_Y, 0.0f);
}

// Where the rig's bones are at some time of the throw, between the two keys around it.
static void turnRigBones(f32 time) {
    const s16* times = (const s16*)((const u8*)throwRig + throwRig->times);
    const RigBone* from = (const RigBone*)((const u8*)throwRig + throwRig->bones);
    const RigBone* to;
    f32 share;
    int key = 0;
    int i, k;

    while (key < throwRig->keyCount - 2 && time >= (f32)times[key + 1]) {
        key++;
    }
    share = (time - (f32)times[key]) / (f32)(times[key + 1] - times[key]);
    if (share > 1.0f) {
        share = 1.0f;
    }
    from += key * throwRig->boneCount;
    to = from + throwRig->boneCount;
    for (i = 0; i < throwRig->boneCount; i++, from++, to++) {
        f32(*m)[4] = rigMatrices[i];
        f32 q[4];
        f32 length = 0.0f;
        f32 x, y, z, w, twice;

        for (k = 0; k < 4; k++) {
            q[k] = (f32)from->turn[k] + share * (f32)(to->turn[k] - from->turn[k]);
            length += q[k] * q[k];
        }
        twice = 2.0f / length;
        x = q[0];
        y = q[1];
        z = q[2];
        w = q[3];
        m[0][0] = 1.0f - twice * (y * y + z * z);
        m[0][1] = twice * (x * y - z * w);
        m[0][2] = twice * (x * z + y * w);
        m[1][0] = twice * (x * y + z * w);
        m[1][1] = 1.0f - twice * (x * x + z * z);
        m[1][2] = twice * (y * z - x * w);
        m[2][0] = twice * (x * z - y * w);
        m[2][1] = twice * (y * z + x * w);
        m[2][2] = 1.0f - twice * (x * x + y * y);
        for (k = 0; k < 3; k++) {
            m[k][3] = RIG_MOVE_UNIT * ((f32)from->move[k] + share * (f32)(to->move[k] - from->move[k]));
        }
    }
}

// Moves the points of the thrower. Also sets throwHand.
static void moveThrower(f32 time) {
    const RigPoint* point = (const RigPoint*)((const u8*)throwRig + throwRig->points);
    s16* live = (s16*)((u8*)throwRig + throwRig->livePoints);
    f32 place[3];
    int i, k;

    turnRigBones(time);
    for (i = 0; i < throwRig->pointCount; i++, point++) {
        const f32(*a)[4] = rigMatrices[point->bones[0]];
        const f32(*b)[4] = rigMatrices[point->bones[1]];
        f32 x = RIG_REST_UNIT * (f32)point->place[0];
        f32 y = RIG_REST_UNIT * (f32)point->place[1];
        f32 z = RIG_REST_UNIT * (f32)point->place[2];
        f32 share = (f32)point->share / 255.0f;

        for (k = 0; k < 3; k++) {
            place[k] = a[k][0] * x + a[k][1] * y + a[k][2] * z + a[k][3];
            if (point->share != 255) {
                place[k] = share * place[k] + (1.0f - share) * (b[k][0] * x + b[k][1] * y + b[k][2] * z + b[k][3]);
            }
            *live++ = RIG_LIVE_UNIT * place[k];
        }
    }
    throwHand.x = place[0];
    throwHand.y = -place[1]; // the models' y is down
    throwHand.z = place[2];
    DCStoreRange((u8*)throwRig + throwRig->livePoints, throwRig->pointCount * 3 * sizeof(s16));
    GXInvalidateVtxCache();
}

// The one who has to do with the ball: goes there, throws like the Piantas on the field, and goes back.
static void poseCatcher(void) {
    const RowdyPianta* pianta = &rowdies[catcher];
    const RowdyPianta* thrower = &throwers[pianta->color];
    const VecXZ* base = &base_MoundCoordinates[COVER_LOCATION_FIRST];
    Vec place;
    f32 way = 1.0f; // from home to where they catch the ball
    f32 time;
    f32 x, z, distance, turn;

    if (rowdyState == ROWDY_STATE_REACH || rowdyState == ROWDY_STATE_HOLD) {
        if (rowdyState == ROWDY_STATE_REACH) {
            catcherTime++;
            way = catcherTime < catcherLeap ? (f32)catcherTime / (f32)catcherLeap : 1.0f;
        } else if (catcherPlace.y > catcherFloor) {
            // Down again after a catch in the air.
            catcherPlace.y -= (catcherPlace.y - catcherFloor) * (f32)rowdyFrames / (f32)ROWDY_LANDING;
            if (rowdyFrames >= ROWDY_LANDING) {
                catcherPlace.y = catcherFloor;
            }
        }
        time = catcherPitch;
        if (rowdyState == ROWDY_STATE_HOLD && catcherPitch == 0) {
            time = 1.0f + wave(rowdyFrames); // shows the ball around
        }
    } else {
        // The ball is gone: follow through, then back home.
        if (catcherTime > 0) {
            catcherTime = 0;
        }
        catcherTime--;
        // Without a throw there is nothing to follow through.
        time = catcherPitch > 0 ? catcherPitch - catcherTime : 0;
        if (catcherTime < -ROWDY_FOLLOW) {
            way = 1.0f - (f32)(-catcherTime - ROWDY_FOLLOW) / (f32)ROWDY_LEAP;
            if (way <= 0.0f) {
                hidePianta(thrower);
                catcher = -1;
                return;
            }
        }
    }
    place.x = pianta->home.x + (catcherPlace.x - pianta->home.x) * way;
    place.z = pianta->home.z + (catcherPlace.z - pianta->home.z) * way;
    place.y = pianta->home.y + (catcherPlace.y - pianta->home.y) * way + 6.0f * way * (1.0f - way);

    catcherNow = place;

    hidePianta(pianta);
    moveThrower(time);
    x = place.x - base->x;
    z = place.z - base->z;
    distance = dolsqrtf2(x * x + z * z);
    turn = game_atan2(z, x) * TO_DEGREES;
    x /= distance;
    z /= distance;
    CTRLSetTranslation(thrower->body, place.x, -place.y, place.z);
    CTRLSetRotation(thrower->body, 0.0f, turn, 0.0f);
    CTRLSetTranslation(thrower->arm, place.x, -place.y, place.z);
    CTRLSetRotation(thrower->arm, 0.0f, turn, 0.0f);
    catcherHand.x = place.x + throwHand.x * z + throwHand.z * x;
    catcherHand.y = place.y + throwHand.y;
    catcherHand.z = place.z - throwHand.x * x + throwHand.z * z;
}

// The one who has set off goes home again: a fielder has the ball after all, or it stayed in the park.
static void callBackCatcher(void) {
    rowdyState = ROWDY_STATE_LET_GO;
    catcherPlace = catcherNow;
    catcherPitch = 0;
    catcherTime = -ROWDY_FOLLOW; // there was no throw
}

// They bounce with the crowd, and wave their arms while the ball is in play.
static void moveRowdies(void) {
    BOOL isLive = g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL || g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_END ||
                  g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP;
    int i;

    if (rowdyState == ROWDY_STATE_REACH &&
        (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR || g_Ball.ballState != BALL_STATE_HIT ||
         g_Ball.numFieldersWhoHandledBallDuringPlay != 0 || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE)) {
        callBackCatcher();
    }
    if (catcher >= 0) {
        poseCatcher();
    }
    for (i = 0; i < rowdyCount; i++) {
        int time = parkShow_crowdTime + i * 23;
        Vec place = rowdies[i].home;
        f32 hop = wave(time);

        if (i == catcher) {
            continue;
        }
        if (hop > 0.0f) {
            place.y += (isLive ? 0.5f : 0.2f) * hop;
        }
        poseRowdy(&rowdies[i], &place, 0.0f, 0.0f, isLive ? ARM_CHEER + 25.0f * wave(time * 2) : ARM_REST + 15.0f * wave(time));
    }
    if (giant.body != NULL) {
        // Slower, since he is large.
        poseRowdy(&giant, &giant.home, 0.0f, 0.0f, (isLive ? ARM_CHEER : 60.0f) + 20.0f * wave(parkShow_crowdTime >> 1));
    }
}

// The big wheel, the airship, the flags on the roof and the boats.
static void moveSurroundings(void) {
    int i;

    if (wheel != NULL) {
        CTRLSetRotation(wheel, 0.0f, 0.0f, (f32)(parkTime % WHEEL_FRAMES) * (360.0f / (f32)WHEEL_FRAMES));
    }
    if (airship != NULL) {
        f32 angle = (f32)(parkTime % AIRSHIP_FRAMES) * (360.0f / (f32)AIRSHIP_FRAMES);
        f32 x, z;

        getComponentsFromRad(angle / TO_DEGREES, &z, &x);
        CTRLSetTranslation(airship, AIRSHIP_CIRCLE * x, -AIRSHIP_HEIGHT - 2.0f * parkShow_sway(parkTime, 420), AIRSHIP_MIDDLE_Z + AIRSHIP_CIRCLE * z);
        CTRLSetRotation(airship, 0.0f, angle + 90.0f, 0.0f);
    }
    for (i = 0; i < flagCount; i++) {
        CTRLSetRotation(flags[i], 0.0f, 14.0f * parkShow_sway(parkTime + i * 37, 150) + 6.0f * parkShow_sway(parkTime + i * 11, 41), 0.0f);
    }
    for (i = 0; i < boatCount; i++) {
        int time = parkTime + i * 500;

        CTRLSetTranslation(boats[i], boatHomes[i].x + 12.0f * parkShow_sway(time, 3000), boatHomes[i].y + 0.3f * parkShow_sway(time, 190), boatHomes[i].z);
        CTRLSetRotation(boats[i], 0.0f, 0.0f, 4.0f * parkShow_sway(time, 230));
    }
}

// Those who sell beer walk up and down with a hop in their step.
static void moveVendors(void) {
    int i;

    for (i = 0; i < vendorCount; i++) {
        const Vec* from = &vendors[i].home;
        const Vec* to = &vendorEnds[i];
        f32 x = to->x - from->x;
        f32 z = to->z - from->z;
        f32 length = dolsqrtf2(x * x + z * z);
        int frames = length / VENDOR_STEP;
        int time = (parkTime + i * 300) % (2 * (frames + VENDOR_REST));
        BOOL isBack = time >= frames + VENDOR_REST;
        f32 way;
        f32 hop = 0.0f;
        Vec place;

        if (isBack) {
            time -= frames + VENDOR_REST;
        }
        if (time < frames) {
            hop = wave(time * 3);
            way = (f32)time / (f32)frames;
        } else {
            way = 1.0f;
        }
        if (isBack) {
            way = 1.0f - way;
            x = -x;
            z = -z;
        }
        place.x = from->x + (to->x - from->x) * way;
        place.y = from->y + (to->y - from->y) * way + 0.12f * (hop > 0.0f ? hop : -hop);
        place.z = from->z + (to->z - from->z) * way;
        poseRowdy(&vendors[i], &place, place.x + x, place.z + z, 12.0f * wave(parkTime));
    }
}

static void copyOnStats(u8* board, int fromX, int fromY, int width, int height, int x, int y) {
    int i, k;

    for (k = 0; k < height; k++) {
        for (i = 0; i < width; i++) {
            board[BLOCK_PIXEL(x + i, y + k)] = board[BLOCK_PIXEL(fromX + i, fromY + k)];
        }
    }
}

static void wipeStats(u8* board, u8 color, int x, int y, int width, int height) {
    int i, k;

    for (k = 0; k < height; k++) {
        for (i = 0; i < width; i++) {
            board[BLOCK_PIXEL(x + i, y + k)] = color;
        }
    }
}

// The place of a letter in the sheet, or -1 if it has none.
static int getLetter(char c) {
    if (c >= 'a' && c <= 'z') {
        c -= 'a' - 'A';
    }
    if (c >= 'A' && c <= 'Z') {
        return letterWidths[c - 'A'] != 0 ? c - 'A' : -1;
    }
    return c == '.' ? STATS_DOT_LETTER : -1;
}

// Without the color that a name begins with, as the board has no room for it: "Paratroopa".
static const char* getBoardName(int character) {
    const char* name = characterNames[character];
    int i;

    for (i = 0; i < ARRAY_COUNT(nameColors); i++) {
        int length = strlen(nameColors[i]);

        if (strncmp(name, nameColors[i], length) == 0) {
            return name + length;
        }
    }
    return name;
}

static void writeStatsName(u8* board, const char* name) {
    int width = 0;
    int x, i;

    for (i = 0; name[i] != '\0'; i++) {
        int letter = getLetter(name[i]);

        width += letter < 0 ? STATS_SPACE : letterWidths[letter] + STATS_LETTER_GAP;
    }
    // The corner of the panel has only its color.
    wipeStats(board, board[BLOCK_PIXEL(STATS_NAME_X, STATS_NAME_Y)], STATS_NAME_X, STATS_NAME_Y, STATS_NAME_WIDTH, STATS_CELL_HEIGHT);
    x = STATS_NAME_X + (STATS_NAME_WIDTH - width) / 2;
    for (i = 0; name[i] != '\0'; i++) {
        int letter = getLetter(name[i]);

        if (letter < 0) {
            x += STATS_SPACE;
            continue;
        }
        copyOnStats(board, letter % STATS_CELLS * STATS_CELL_WIDTH, STATS_LETTERS_Y + letter / STATS_CELLS * STATS_CELL_HEIGHT,
                    letterWidths[letter], STATS_CELL_HEIGHT, x, STATS_NAME_Y);
        x += letterWidths[letter] + STATS_LETTER_GAP;
    }
}

// text: digits and dots.
static void writeStat(u8* board, const StatSlate* slate, const char* text) {
    int width = 0;
    int x, i;

    for (i = 0; text[i] != '\0'; i++) {
        width += text[i] == '.' ? STATS_DOT_WIDTH : STATS_DIGIT_WIDTH;
    }
    // The first line of the digits has only the color of the slates.
    wipeStats(board, board[BLOCK_PIXEL(0, STATS_HEIGHT)], slate->x + STATS_SLATE_EDGE, slate->y + STATS_SLATE_EDGE,
              slate->width - 2 * STATS_SLATE_EDGE, STATS_DIGIT_HEIGHT);
    x = slate->x + (slate->width - width) / 2;
    for (i = 0; text[i] != '\0'; i++) {
        int from = text[i] == '.' ? 10 : text[i] - '0';
        int digitWidth = text[i] == '.' ? STATS_DOT_WIDTH : STATS_DIGIT_WIDTH;

        copyOnStats(board, from * STATS_DIGIT_WIDTH, STATS_HEIGHT, digitWidth, STATS_DIGIT_HEIGHT, x, slate->y + STATS_SLATE_EDGE);
        x += digitWidth;
    }
}

static void writeCount(char* text, int count) {
    if (count > 99) {
        count = 99;
    }
    if (count >= 10) {
        *text++ = '0' + count / 10;
    }
    *text++ = '0' + count % 10;
    *text = '\0';
}

// The batter's hits and at bats in the profile's earlier games. They are read once for each batter, as the profile gets
// this game's stats before the park is gone.
static void readCareer(int team, int character) {
    int profile = PROFILE_NONE;

    // Games against the computer don't count for a profile, so its average stays out of them.
    if (mods_isMatch() && !g_GameLogic.teamIsCPU[0] && !g_GameLogic.teamIsCPU[1]) {
        profile = profiles_getShownForTeam(g_GameLogic.teamPort[team]);
    }
    careerAtBats = 0;
    careerHits = 0;
    if (profile != PROFILE_NONE) {
        careerAtBats = profiles[profile].stats[character].atBats;
        careerHits = profiles[profile].stats[character].hits;
    }
}

// Over all games of the profile and this one up to now, in thousandths. Without a profile, only this game's.
static int getAverage(int team, int character) {
    int atBats = careerAtBats;
    int hits = careerHits;
    int i;

    // Profiles don't tell copies of a character apart.
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (inMemRoster[team][i].stats.CharID == character) {
            atBats += BatterStats_P1_P2[team][i].AtBats;
            hits += BatterStats_P1_P2[team][i].Hits;
        }
    }
    return atBats > 0 ? (hits * 1000 + atBats / 2) / atBats : 0;
}

// Who is batting, what they did in this game, and their average.
static void updateStats(void) {
    TextureBody* textures = (TextureBody*)g_StadiumDetails.textures;
    int team = g_GameLogic.teamBatting;
    int player = g_Batter.rosterID;
    s16 values[BATTER_STAT_COUNT];
    const StatisticsBatter* stats;
    BOOL hasChanged = FALSE;
    int character, i;
    u8* board;

    if (textures == NULL || team < 0 || team >= TEAMS_PER_GAME || player < 0 || player >= PLAYERS_PER_TEAM) {
        return;
    }
    character = inMemRoster[team][player].stats.CharID;
    if (character < 0 || character >= NUM_CHOOSABLE_CHARACTERS) {
        return;
    }
    if (team != shownTeam || player != shownPlayer) {
        shownTeam = team;
        shownPlayer = player;
        readCareer(team, character);
    }
    board = textures[STATS_TEXTURE].pixels;
    stats = &BatterStats_P1_P2[team][player];
    values[BATTER_STAT_AT_BATS] = stats->AtBats;
    values[BATTER_STAT_HITS] = stats->Hits;
    values[BATTER_STAT_AVERAGE] = getAverage(team, character);
    values[BATTER_STAT_HOME_RUNS] = stats->HomeRuns;
    values[BATTER_STAT_RBI] = stats->RBI;
    values[BATTER_STAT_WALKS] = stats->Walks_4Balls + stats->Walks_Hit;
    values[BATTER_STAT_STEALS] = stats->BasesStolen;

    if (character != shownCharacter) {
        shownCharacter = character;
        writeStatsName(board, getBoardName(character));
        hasChanged = TRUE;
    }
    for (i = 0; i < BATTER_STAT_COUNT; i++) {
        if (values[i] != shownStats[i]) {
            char text[STATS_TEXT_LENGTH];

            shownStats[i] = values[i];
            if (i == BATTER_STAT_AVERAGE) {
                careerStats_writeAverage(values[i], text);
            } else {
                writeCount(text, values[i]);
            }
            writeStat(board, &statSlates[i], text);
            hasChanged = TRUE;
        }
    }
    if (hasChanged) {
        DCStoreRange(board, STATS_WIDTH * STATS_HEIGHT);
    }
}

static void updateModels(StadiumObject* object) {
    parkTime++;
    turnCoasters();
    moveRowdies();
    moveSurroundings();
    moveVendors();
    updateStats();
}

static BOOL findPianta(RowdyPianta* pianta, const char* const* names, int copy) {
    pianta->body = parkShow_findModel(names[0], copy);
    pianta->arm = parkShow_findModel(names[1], copy);
    if (pianta->body == NULL || pianta->arm == NULL) {
        pianta->body = NULL;
        return FALSE;
    }
    CTRLGetTranslation(pianta->body, &pianta->home.x, &pianta->home.y, &pianta->home.z);
    pianta->home.y = -pianta->home.y;
    pianta->size = pianta->body->controlParams.srt.s.x;
    return TRUE;
}

static void findRowdies(void) {
    int color, copy;

    rowdyCount = 0;
    for (color = 0; color < ROWDY_COLORS; color++) {
        for (copy = 0; rowdyCount < ROWDY_MOST && findPianta(&rowdies[rowdyCount], rowdyNames[color], copy); copy++) {
            rowdies[rowdyCount].color = color;
            rowdyCount++;
        }
        if (!findPianta(&throwers[color], throwerNames[color], 0)) {
            rowdyCount = 0; // a park file from before
        }
    }
    throwRig = (const ThrowRig*)((u8*)hugeAnimStruct.stadiumFileHeader + *(u32*)((u8*)hugeAnimStruct.stadiumFileHeader + RIG_OFFSET));
    findPianta(&giant, giantNames, 0);
}

static void addBoats(const char* name) {
    int copy;

    for (copy = 0; boatCount < BOATS_MOST && (boats[boatCount] = parkShow_findModel(name, copy)) != NULL; copy++) {
        Vec* home = &boatHomes[boatCount++];

        CTRLGetTranslation(boats[boatCount - 1], &home->x, &home->y, &home->z);
    }
}

static void findSurroundings(void) {
    parkTime = 0;
    wheel = parkShow_findModel("wheel", 0);
    airship = parkShow_findModel("airship", 0);
    for (flagCount = 0; flagCount < FLAGS_MOST && (flags[flagCount] = parkShow_findModel("flag", flagCount)) != NULL;) {
        flagCount++;
    }
    boatCount = 0;
    addBoats("boat_yellow");
    addBoats("boat_orange");
    for (vendorCount = 0; vendorCount < VENDORS_MOST && findPianta(&vendors[vendorCount], vendorNames, vendorCount);) {
        vendorCount++;
    }
}

void pinthouse_load(void) {
    coasters[0] = parkShow_findModel("coaster0", 0);
    coasters[1] = parkShow_findModel("coaster1", 0);
    coasterAngle = 0.0f;
    findRowdies();
    findSurroundings();
    catcher = -1;
    rowdyState = ROWDY_STATE_LET_GO;
    // The file has an empty board.
    shownPlayer = -1;
    shownCharacter = -1;
    memset(shownStats, -1, sizeof(shownStats));
    parkShow_start(updateModels);
}

void pinthouse_moveFielders(void) {
    int i, k;

    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL || !newParks_isIn(STADIUM_PIANTA_PINTHOUSE) || mods_areHazardsOff()) {
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        InMemFielder* fielder = &g_Fielders[i];

        for (k = 0; k < COASTER_COUNT; k++) {
            f32 x = fielder->pos.x - coasterPlaces[k].x;
            f32 z = fielder->pos.z - coasterPlaces[k].z;

            if (x * x + z * z < COASTER_RADIUS * COASTER_RADIUS) {
                f32 push = coasterTurns[k] > 0.0f ? COASTER_PUSH : -COASTER_PUSH;

                fielder->pos.x += push * z;
                fielder->pos.z -= push * x;
            }
        }
    }
}

// The first coaster that a hit rolls or bounces on whips it around with its turn. Throws and bobbled balls are left alone,
// and so is a ball that comes back from the wall.
static void turnBall(void) {
    f32* velocityX = &g_Ball.physicsSubstruct.velocity.x;
    f32* velocityZ = &g_Ball.physicsSubstruct.velocity.z;
    f32 bend = COASTER_BEND;
    f32 gain = COASTER_GAIN;
    f32 x, z, speed, faster, side, wayX, wayZ, length, turned;
    int k;

    if (g_Ball.ballPosition.y > COASTER_BALL_HEIGHT || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE ||
        g_Ball.ballState != BALL_STATE_HIT || g_Ball.numFieldersWhoHandledBallDuringPlay != 0 || g_Ball.hitWallInd != 0) {
        return;
    }
    if (!g_Ball.ballIsRollingIndicator) {
        if (g_Ball.framesSinceLastBounce != 0) {
            return; // between two bounces
        }
        bend *= COASTER_BOUNCE_BEND;
        gain = COASTER_BOUNCE_GAIN;
    }
    for (k = 0; k < COASTER_COUNT; k++) {
        // From the middle, in shares of the radius.
        x = (g_Ball.ballPosition.x - coasterPlaces[k].x) / COASTER_RADIUS;
        z = (g_Ball.ballPosition.z - coasterPlaces[k].z) / COASTER_RADIUS;
        if (x * x + z * z < 1.0f) {
            break;
        }
    }
    speed = dolsqrtf2(*velocityX * *velocityX + *velocityZ * *velocityZ);
    if (k == COASTER_COUNT || speed <= 0.0f || (whippedBy >= 0 && whippedBy != k)) {
        return;
    }
    if (whippedBy < 0) {
        whippedBy = k;
        whipSpeed = speed * COASTER_GAIN_MOST;
        if (whipSpeed > COASTER_BALL_FASTEST) {
            whipSpeed = COASTER_BALL_FASTEST;
        }
        whipBend = 0.0f;
    }
    faster = speed * gain;
    if (faster > whipSpeed) {
        faster = whipSpeed;
    }
    if (faster < speed) {
        faster = speed;
    }

    side = coasterTurns[k] > 0.0f ? 1.0f : -1.0f;
    *velocityX /= speed;
    *velocityZ /= speed;
    wayX = *velocityX + bend * side * z;
    wayZ = *velocityZ - bend * side * x;
    length = dolsqrtf2(wayX * wayX + wayZ * wayZ);
    wayX /= length;
    wayZ /= length;
    turned = *velocityX * wayZ - *velocityZ * wayX;
    if (turned < 0.0f) {
        turned = -turned;
    }
    if (whipBend + turned <= COASTER_BEND_MOST) {
        whipBend += turned;
        *velocityX = wayX;
        *velocityZ = wayZ;
    }
    *velocityX *= faster;
    *velocityZ *= faster;
}

BOOL pinthouse_isMonster(const Vec* point) {
    return point->x < MONSTER_END_X && newParks_isIn(STADIUM_PIANTA_PINTHOUSE);
}

// How far a point is behind the front row, or -1 if it is not over the seats.
static f32 getRowdyDepth(f32 x, f32 z) {
    f32 farthest = -1.0f;
    f32 along = 0.0f;
    f32 length = 0.0f;
    int side = 0;
    int i;

    // The wall bends around the field, so the side that a point is farthest behind is the one that it belongs to.
    for (i = 0; i < ROWDY_CORNERS - 1; i++) {
        f32 sideX = rowdyFront[i + 1].x - rowdyFront[i].x;
        f32 sideZ = rowdyFront[i + 1].z - rowdyFront[i].z;
        f32 sideLength = dolsqrtf2(sideX * sideX + sideZ * sideZ);
        f32 depth = ((x - rowdyFront[i].x) * sideZ - (z - rowdyFront[i].z) * sideX) / sideLength;

        if (depth > farthest) {
            farthest = depth;
            along = ((x - rowdyFront[i].x) * sideX + (z - rowdyFront[i].z) * sideZ) / sideLength;
            length = sideLength;
            side = i;
        }
    }
    if (farthest < 0.0f || (side == 0 && along < 0.0f) || (side == ROWDY_CORNERS - 2 && along > length)) {
        return -1.0f;
    }
    return farthest;
}

static BOOL isInRowdyHands(f32 x, f32 y, f32 z) {
    f32 depth;

    // First base and the pole are both on the foul line, so whoever is in fair ground can throw past the pole.
    if (z - x < ROWDY_POLE_GAP) {
        return FALSE;
    }
    depth = getRowdyDepth(x, z);
    return depth >= ROWDY_FRONT_DEPTH && depth <= ROWDY_SHALLOW_DEPTH && y <= ROWDY_FIRST_ROW + depth * ROWDY_RISE + ROWDY_REACH;
}

// Whether the ball comes down in the front rows within so many frames. Sets catchPoint and catchFrames.
static BOOL isShallowHomeRun(int frames) {
    Vec position = *(Vec*)&g_Ball.ballPosition;
    Vec velocity = *(Vec*)&g_Ball.physicsSubstruct.velocity;
    const Vec* push = (const Vec*)&g_Ball.physicsSubstruct.acceleration; // wind and curved hits
    f32 air = parkShow_getAirFactor();
    int i;

    for (i = 0; i <= frames; i++) {
        if (isInRowdyHands(position.x, position.y, position.z)) {
            if (position.y < ROWDY_WALL_TOP) {
                return FALSE;
            }
            catchPoint = position;
            catchFrames = i;
            return TRUE;
        }
        if (position.y < 0.0f) {
            return FALSE;
        }
        velocity.x = velocity.x * air + push->x;
        velocity.y = (velocity.y - g_Ball.physicsSubstruct.gravity) * air + push->y;
        velocity.z = velocity.z * air + push->z;
        position.x += velocity.x;
        position.y += velocity.y;
        position.z += velocity.z;
    }
    return FALSE;
}

#if ROWDY_TEST
#define ROWDY_TEST_FRAMES 230
#define ROWDY_TEST_DEPTH 4.0f

// One after the other to each side of the wall, from the pole to center field.
static void aimTestHit(void) {
    static int testHits;
    const VecXZ* from = &rowdyFront[testHits % (ROWDY_CORNERS - 1)];
    const VecXZ* to = from + 1;
    f32 sideX = to->x - from->x;
    f32 sideZ = to->z - from->z;
    f32 length = dolsqrtf2(sideX * sideX + sideZ * sideZ);

    if (parkShow_isTestHit()) {
        testHits++;
        parkShow_aimTestHit((from->x + to->x) / 2.0f + ROWDY_TEST_DEPTH * sideZ / length,
                            ROWDY_FIRST_ROW + ROWDY_TEST_DEPTH * ROWDY_RISE + ROWDY_REACH / 2.0f,
                            (from->z + to->z) / 2.0f - ROWDY_TEST_DEPTH * sideX / length, ROWDY_TEST_FRAMES);
    }
}
#endif

void pinthouse_onHit(void) {
    if (!newParks_isIn(STADIUM_PIANTA_PINTHOUSE) || mods_areHazardsOff()) {
        return;
    }
    rowdyState = ROWDY_STATE_WATCH;
    whippedBy = -1;
#if ROWDY_TEST
    aimTestHit();
#endif
}

static int getFirstBaseFielder(void) {
    return g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_FIRST];
}

// Where the one who goes for the ball has to be, with a hand up, when it comes down.
static void placeCatcher(void) {
    const VecXZ* base = &base_MoundCoordinates[COVER_LOCATION_FIRST];
    f32 x = catchPoint.x - base->x;
    f32 z = catchPoint.z - base->z;
    f32 distance = dolsqrtf2(x * x + z * z);

    // The shoulder is beside the body.
    catcherPlace.x = catchPoint.x - ROWDY_SHOULDER_SIDE * z / distance;
    catcherPlace.z = catchPoint.z + ROWDY_SHOULDER_SIDE * x / distance;
    catcherPlace.y = catchPoint.y - ROWDY_SHOULDER_HEIGHT - ROWDY_ARM;
    catcherFloor = ROWDY_FIRST_ROW + getRowdyDepth(catchPoint.x, catchPoint.z) * ROWDY_RISE;
    if (catcherPlace.y < catcherFloor) {
        catcherPlace.y = catcherFloor;
    }
    catcherLeap = catcherTime + catchFrames;
}

// The nearest of them sets off.
static void sendCatcher(void) {
    f32 best = 0.0f;
    int i;

    catcher = -1;
    for (i = 0; i < rowdyCount; i++) {
        f32 awayX = rowdies[i].home.x - catchPoint.x;
        f32 awayZ = rowdies[i].home.z - catchPoint.z;
        f32 away = awayX * awayX + awayZ * awayZ;

        if (catcher < 0 || away < best) {
            catcher = i;
            best = away;
        }
    }
    if (catcher >= 0) {
        catcherNow = rowdies[catcher].home;
    }
    catcherTime = 0;
    catcherPitch = 0;
    placeCatcher();
}

// Once for each hit that comes down in the front rows: does one of them go for it?
static void watchHomeRun(int frames) {
    if (rowdyState != ROWDY_STATE_WATCH || g_Ball.numFieldersWhoHandledBallDuringPlay != 0 || getFirstBaseFielder() < 0 ||
        !isShallowHomeRun(frames)) {
        return;
    }
    rowdyState = ROWDY_STATE_LET_GO;
    if (RandomInt_Game(100) < ROWDY_CHANCE) {
        rowdyState = ROWDY_STATE_REACH;
        sendCatcher();
    }
}

static void catchHomeRun(void) {
    rowdyState = ROWDY_STATE_HOLD;
    rowdyFrames = 0;
    catchPoint = *(Vec*)&g_Ball.ballPosition;
    setValsForPlantCatches();
    g_Ball.physicsSubstruct.velocity.x = 0.0f;
    g_Ball.physicsSubstruct.velocity.y = 0.0f;
    g_Ball.physicsSubstruct.velocity.z = 0.0f;
    // For the runners it is a hit that came down, so that the batter can be out at first base.
    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
    g_Ball.ballInitialHitDoneInd = 1;
    g_Ball.framesOnGroundUntilPickedUp = 1;
    g_Ball.ballHitGrroundDistanceFromHome = g_Ball.ballDistanceFromHome;
    g_Ball.matchFramesAndBallAngle.ballOverWallFrames = 0;
    g_Ball.wallHitCount = 0;
}

BOOL pinthouse_keepsHomeRun(BOOL hasLanded) {
    if (!newParks_isIn(STADIUM_PIANTA_PINTHOUSE) || mods_areHazardsOff()) {
        return FALSE;
    }
    watchHomeRun(ROWDY_LOOK_AHEAD);
    if (rowdyState != ROWDY_STATE_REACH) {
        return FALSE;
    }
    if (isInRowdyHands(g_Ball.ballPosition.x, g_Ball.ballPosition.y, g_Ball.ballPosition.z)) {
        catchHomeRun();
    } else if (hasLanded) {
        callBackCatcher();
        return FALSE;
    }
    return TRUE;
}

// What makeThrowVariables does for a fielder.
static void throwToFirstBase(int receiver) {
    const VecXZ* base = &base_MoundCoordinates[COVER_LOCATION_FIRST];
    f32 x = base->x - g_Ball.ballPosition.x;
    f32 z = base->z - g_Ball.ballPosition.z;
    f32 distance = dolsqrtf2(x * x + z * z);
    f32 height = ROWDY_THROW_HEIGHT * g_Fielders[receiver].hitbox[3];
    f32 air = parkShow_getAirFactor();
    f32 speed = ROWDY_THROW_SPEED;
    f32 travelled = 0.0f;
    f32 fallSpeed = 0.0f;
    f32 fall = 0.0f;
    f32 kept = 1.0f;
    f32 rise = 0.0f; // how far up the ball gets for each unit of its first speed upward
    int frames = 0;
    int i;

    while (travelled < distance && frames < ROWDY_THROW_FRAMES) {
        speed *= air;
        travelled += speed;
        fallSpeed = (fallSpeed + g_Ball.physicsSubstruct.gravity) * air;
        fall += fallSpeed;
        kept *= air;
        rise += kept;
        frames++;
    }

    rowdyState = ROWDY_STATE_THROWN;
    g_Ball.pauseBallMovementWhenInPlant = 0;
    g_Ball.physicsSubstruct.velocity.x = ROWDY_THROW_SPEED * x / distance;
    g_Ball.physicsSubstruct.velocity.y = (height - g_Ball.ballPosition.y + fall) / rise;
    g_Ball.physicsSubstruct.velocity.z = ROWDY_THROW_SPEED * z / distance;
    g_Ball.throwTarget.x = base->x;
    g_Ball.throwTarget.z = base->z;
    g_Ball.throwStartingLocation.x = g_Ball.ballPosition.x;
    g_Ball.throwStartingLocation.z = g_Ball.ballPosition.z;
    g_Ball.throwDistance = distance;
    g_Ball.framesUntilThrowReachesDest = frames;
    g_Ball.throwTimeEstimatesCompleteInd = 0;
    g_Ball.framesSinceThrowStarted = 0;
    g_Ball.numThrowsDuringPlay++;
    g_Ball.ballState = BALL_STATE_THROWN;
    g_Ball.throwingFielder = FIELDING_POSITION_NONE;
    g_Ball.fielderBeingThrownTo = receiver;
    g_Ball.fielderWBallIndex = FIELDING_POSITION_NONE;
    g_Ball.fielderAboutToGetBall_hasBall = -1;
    g_Ball.baseBallAndFielderAreOn = -1;
    g_Ball.thrownBallHasHitGround = 0;
    g_Ball.timeSinceBallPickedUp = -1;
    g_Ball.ballZoneFromHomeAtStartOfThrow = g_Ball.ballZoneAwayFromHome;
    g_Ball.ballIsRollingIndicator = 0;
    g_Ball.IsAntichemistryThrow = 0;
    g_FieldingLogic.IsChemistryThrow = 0;
    g_FieldingLogic.locationThrownTo = COVER_LOCATION_FIRST;
    g_FieldingLogic.locThrownTo2 = COVER_LOCATION_FIRST;
    g_FieldingLogic.humanSelectedPlaceToThrow = COVER_LOCATION_NONE;
    g_FieldingLogic.throwSpeedType = THROW_SPEED_TYPE_NORMAL;
    g_FieldingLogic.baseFielderIsOn = -1;
    g_FieldingLogic.targetBaseLockFrames = 0;
    g_FieldingLogic.tagAnimationCountdown = 0;
    g_FieldingLogic.laserThrowInFlight = 1; // for the look of the ball
    for (i = 0; i < RUNNER_SLOT_COUNT; i++) {
        g_Runners[i].baseReachedAtTimeOfThrow =
            g_Runners[i].runnerStatus == RUNNER_STATUS_ON_FIELD ? g_Runners[i].currentBase : -1;
    }
    playSoundEffect(SFX_FIELDING_ABILITY);
    playSoundEffectAtPosition(SFX_THROW_FAST, g_Ball.ballPosition.x, g_Ball.ballPosition.y, g_Ball.ballPosition.z);
}

void pinthouse_updateBall(void) {
    int receiver;

    if (!newParks_isIn(STADIUM_PIANTA_PINTHOUSE) || mods_areHazardsOff()) {
        return;
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.ballState == BALL_STATE_HIT) {
        watchHomeRun(ROWDY_SET_OFF);
        if (rowdyState == ROWDY_STATE_REACH) {
            if (isInRowdyHands(g_Ball.ballPosition.x, g_Ball.ballPosition.y, g_Ball.ballPosition.z)) {
                catchHomeRun();
            } else if (isShallowHomeRun(ROWDY_SET_OFF)) {
                placeCatcher(); // follows a ball that the wind moves
            }
        }
    }
    if (rowdyState != ROWDY_STATE_HOLD) {
        turnBall();
        return;
    }
    if (!g_Ball.pauseBallMovementWhenInPlant || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        rowdyState = ROWDY_STATE_LET_GO; // the play is over
        return;
    }
    rowdyFrames++;
    if (catcher >= 0) {
        f32 grab = rowdyFrames < ROWDY_GRAB ? (f32)rowdyFrames / (f32)ROWDY_GRAB : 1.0f;

        g_Ball.ballPosition.x = catchPoint.x + (catcherHand.x - catchPoint.x) * grab;
        g_Ball.ballPosition.y = catchPoint.y + (catcherHand.y - catchPoint.y) * grab;
        g_Ball.ballPosition.z = catchPoint.z + (catcherHand.z - catchPoint.z) * grab;
    }
    receiver = getFirstBaseFielder();
    if (rowdyFrames >= ROWDY_WIND_UP && receiver >= 0 && g_Fielders[receiver].baseCurrentlyOn == BASE_FIRST) {
        if (++catcherPitch >= ROWDY_PITCH) {
            throwToFirstBase(receiver);
        }
        return;
    }
    catcherPitch = 0;
    if (rowdyFrames >= ROWDY_WAIT) {
        rowdyState = ROWDY_STATE_LET_GO;
        g_Ball.pauseBallMovementWhenInPlant = 0;
        setDeadBall_homeRun();
    }
}
