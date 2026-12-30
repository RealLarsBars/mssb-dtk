#include "game/mods/luigis_mansion.h"
#include "game/ball/ball_physics.h"
#include "game/fielding/fielder.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/ghost_furniture.h"
#include "game/mods/hazards_off.h"
#include "game/mods/homer_distance.h"
#include "game/mods/luigis_mansion_config.h"
#include "game/mods/park_show.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "main/effects/dust.h"
#include "main/mods/new_parks.h"
#include "main/system/sub.h"
#include "string.h"

// The furniture floats over the outfield. Each piece drifts in its own slice of it, as seen from home plate, so that they
// never meet. When a hit is on its way, one of them may wake up: it knocks a home run back into the field, bounces a fly over the
// wall, or slams down on the grass. Which one it is shows only then. The places are y up; only the models have y down.

#define PIECE_COUNT 7
#define BALL_RADIUS 0.16f
#define NO_PIECE (-1)
#define NO_HIT 0x7FFF

typedef struct _PieceInfo {
    const char* name;
    Vec half; // half of its width, height and depth, as PIECES in haunted_furniture.py
    BOOL isSoft;
    // The middle of its slice in degrees from center field to the right, how far away it is and how high, and how far it goes
    // from there.
    f32 angle;
    f32 angleSwing;
    f32 distance;
    f32 distanceSwing;
    f32 height;
    s16 period; // of the way there and back
} PieceInfo;

enum { PIECE_WARDROBE, PIECE_PIANO, PIECE_CLOCK, PIECE_BED };

static const PieceInfo pieceInfos[PIECE_COUNT] = {
    { "wardrobe", { 1.9f, 2.8f, 1.0f }, FALSE, 23.0f, 2.6f, 70.0f, 5.0f, 16.5f, 860 },
    { "piano", { 2.3f, 1.7f, 1.8f }, FALSE, 35.5f, 3.0f, 65.0f, 4.5f, 15.5f, 1040 },
    { "clock", { 0.95f, 2.8f, 0.75f }, FALSE, 0.0f, 3.4f, 82.0f, 5.0f, 17.5f, 780 },
    { "bed", { 1.8f, 1.6f, 2.6f }, TRUE, 11.5f, 2.6f, 66.0f, 4.5f, 14.5f, 960 },
    { "armchair", { 1.7f, 1.9f, 1.5f }, TRUE, -11.0f, 2.2f, 66.0f, 6.0f, 15.0f, 720 },
    { "bookcase", { 1.9f, 2.6f, 0.75f }, FALSE, -33.0f, 1.4f, 66.0f, 5.0f, 15.8f, 900 },
    { "dresser", { 1.9f, 2.3f, 0.9f }, FALSE, -41.3f, 1.4f, 62.0f, 5.0f, 16.4f, 820 },
};

#define BOB 1.3f
#define BOB_PERIOD 250
#define TURN 17.0f // degrees to both sides
#define ROLL 6.0f

typedef enum _PIECE_STATE {
    PIECE_STATE_DRIFT,
    PIECE_STATE_WAKE,   // rattles where it is
    PIECE_STATE_FLY,    // to its goal, and waits there
    PIECE_STATE_FALL,   // slams down
    PIECE_STATE_DOWN,   // on the grass
    PIECE_STATE_RETURN, // back to its drift
    PIECE_STATE_BROKEN  // until the next batter
} PIECE_STATE;

typedef struct _Piece {
    Control* model;
    Control* shadow;
    u8 state;
    s16 frames;  // in this state
    s16 rest;    // before it can hit the ball again
    Vec place;   // of its middle
    Vec from;    // where it was when the state began
    Vec knock;   // how far a hit or another piece has moved it from its drift
    f32 turn;    // degrees
    f32 wobble;  // 1 after a hit, and then less and less
    f32 opacity;
} Piece;

typedef enum _PLAN_KIND {
    PLAN_KIND_NONE,
    PLAN_KIND_DENY,
    PLAN_KIND_LIFT,
    PLAN_KIND_SLAM
} PLAN_KIND;

// What one piece does with this hit.
typedef struct _Plan {
    u8 kind;
    s8 piece;
    s16 time;       // the ball's framesSinceHit when it does it
    Vec goal;       // the middle of the piece then
    int driftTime;  // of the hit, for its replay
    f32 lower;      // how much slower the ball goes up, so that it meets the front of a dormer
} Plan;

static Piece pieces[PIECE_COUNT];
#define FAIR_CALL 2 // of g_Ball.unused_fairFoulOverride

static Plan plan;
static BOOL isPlanDone;
static BOOL isCalledFair; // the ball has hit a piece over fair ground
static BOOL hasCrushed;
static s8 crushedFielders[PLAYERS_PER_TEAM]; // TRUE for those who lie under the piece
static int driftTime;
static int parkTime;
static s16 hitTime; // the ball's framesSinceHit when it was last looked at
static int shownReplay;
static u8 lastStatus;

static Control* doors[2];
static Control* lid;
static Control* eyes;

// As in haunted_furniture.py.
#define DOOR_X 1.68f
#define DOOR_Z -0.72f
#define LID_Y 0.77f
#define LID_Z 1.8f

// The outfield wall from the right field pole to the left one, as WALL_PATH in luigis_mansion.py, and where home runs begin.
#define WALL_SIDES 6
#define HOUSE_SIDE 0 // the first one is the mansion

typedef struct _WallCorner {
    f32 x;
    f32 z;
    f32 top; // of the wall that begins there
} WallCorner;

static const WallCorner wallCorners[WALL_SIDES + 1] = {
    { 64.1223f, 64.1223f, 5.0292f },   { 41.4528f, 87.8281f, 5.0292f },  { 22.5141f, 107.5182f, 2.4384f }, { -16.7366f, 107.5182f, 2.4384f },
    { -37.8257f, 93.6833f, 2.4384f }, { -55.9613f, 72.5683f, 3.9624f }, { -63.5782f, 63.5782f, 3.9624f },
};

// The upper floors of the mansion behind its balcony, and the roof. A home run breaks into them.
#define HOUSE_END 2.6f
#define HOUSE_LENGTH 32.8f
#define HOUSE_FRONT 2.45f
#define HOUSE_LEAN 0.05f     // the front leans back, for each meter
#define HOUSE_FLOOR 5.0292f
#define HOUSE_EAVES 13.4f
#define HOUSE_EDGE_DEPTH 1.4f // of the front edge of the roof
#define HOUSE_RIDGE_DEPTH 12.5f
#define HOUSE_RIDGE 21.5f
#define HOUSE_RIDGE_SHARE 0.482f // how much shorter the ridge is than the roof below
#define HOUSE_TOWER_HALF 2.0f
#define HOUSE_TOWER_TOP 26.0f
#define HOUSE_BACK 22.0f
#define HOLE_LEAST 7.0f      // so that the hole stays between the balcony and the eaves
#define HOLE_MOST 11.6f
#define HOUSE_DORMER_SIDE 10.17f // from the middle one to the others
#define DORMER_DEPTH 2.15f
#define DORMER_CRASH_MOST 3.4f // over the eaves
#define DORMER_REACH 2.2f      // to the side of its middle
#define DORMER_AIM_STEP 0.002f // of the ball's speed up
#define DORMER_AIM_STEPS 20
#define ROOF_THICK 0.35f
#define HOLE_ON_ROOF 0.3f // over the shingles, which aren't quite flat there

#define LIGHTS_MOST 8
#define LIGHT_APART 9       // frames from one window to the next
#define LIGHTS_FRAMES 420   // that all of them are on after a home run
#define HIDDEN_BELOW 60.0f  // HIDDEN in luigis_mansion.py
#define JET_FRAMES 400
#define JET_RISE 30

static Control* lights[LIGHTS_MOST];
static Vec lightPlaces[LIGHTS_MOST];
static u8 lightCount;
static s16 lightTime;  // since the house woke up, or -1
static u8 firstLight;
static Control* jet;
static Vec jetPlace;
static s16 jetTime; // that is left
static Control* hole;
static BOOL isInHouse; // this hit
static int houseTime;  // since then
static Vec housePlace; // where it broke in
static BOOL hasCheered;

typedef enum _DEBRIS_KIND {
    DEBRIS_KIND_SPLINTER,
    DEBRIS_KIND_GLASS,
    DEBRIS_KIND_SHINGLE,
    DEBRIS_KIND_COUNT
} DEBRIS_KIND;

#define DEBRIS_EACH 6
#define DEBRIS_FRAMES 110
#define DEBRIS_GRAVITY 0.006f

typedef struct _Debris {
    Control* model;
    Vec place;
    Vec speed;
    s16 frames; // that are left
} Debris;

static const char* const debrisNames[DEBRIS_KIND_COUNT] = { "haunt_splinter", "haunt_glass", "haunt_shingle" };
static Debris debris[DEBRIS_KIND_COUNT][DEBRIS_EACH];

static BOOL isHere(void) {
    return newParks_isIn(STADIUM_LUIGIS_MANSION);
}

static BOOL isHaunted(void) {
    return isHere() && !mods_areHazardsOff();
}

static f32 absolute(f32 value) {
    return value < 0.0f ? -value : value;
}

static f32 getLength(f32 x, f32 z) {
    return dolsqrtf2(x * x + z * z);
}

// From 0 to 1, softly at both ends.
static f32 ease(int time, int frames) {
    f32 part;

    if (time <= 0) {
        return 0.0f;
    }
    if (time >= frames) {
        return 1.0f;
    }
    part = (f32)time / (f32)frames;
    return part * part * (3.0f - 2.0f * part);
}

static void hide(Control* model) {
    if (model != NULL) {
        CTRLSetTranslation(model, 0.0f, HIDDEN_Y, 0.0f);
    }
}

static void moveModel(Control* model, const Vec* place, f32 roll, f32 pitch, f32 yaw) {
    Quaternion q;

    if (model == NULL) {
        return;
    }
    parkShow_makeTurn(roll, pitch, yaw, &q);
    CTRLSetTranslation(model, place->x, -place->y, place->z);
    CTRLSetQuat(model, q.x, q.y, q.z, q.w);
}

static void playAt(int id, const Vec* place) {
    playSoundEffectAtPosition(id, place->x, place->y, place->z);
}

static void puffAt(const Vec* place) {
    Vec at = *place;

    at.y = -at.y; // y is down for the particles
    spawnDust(&at);
}

// The things that fly.

// spread: the most speed to the side. along: the way that most of it goes, or NULL.
static void throwDebris(int kind, const Vec* place, f32 spread, const Vec* along) {
    int i;

    for (i = 0; i < DEBRIS_EACH; i++) {
        Debris* piece = &debris[kind][i];
        f32 x, z;

        getComponentsFromRad((f32)i * (6.2831853f / (f32)DEBRIS_EACH) + (f32)kind, &x, &z);
        piece->place = *place;
        piece->place.x += 0.7f * x;
        piece->place.y += 0.35f * (f32)(i % 3);
        piece->place.z += 0.7f * z;
        piece->speed.x = spread * x;
        piece->speed.y = 0.09f + 0.035f * (f32)((i * 5) % 4);
        piece->speed.z = spread * z;
        if (along != NULL) {
            piece->speed.x += along->x;
            piece->speed.y += along->y;
            piece->speed.z += along->z;
        }
        piece->frames = DEBRIS_FRAMES;
    }
}

static void moveDebris(void) {
    int kind, i;

    for (kind = 0; kind < DEBRIS_KIND_COUNT; kind++) {
        for (i = 0; i < DEBRIS_EACH; i++) {
            Debris* piece = &debris[kind][i];
            f32 spin;

            if (piece->model == NULL || piece->frames < 0) {
                continue;
            }
            if (piece->frames-- == 0) {
                hide(piece->model);
                continue;
            }
            piece->speed.y -= DEBRIS_GRAVITY;
            piece->place.x += piece->speed.x;
            piece->place.y += piece->speed.y;
            piece->place.z += piece->speed.z;
            if (piece->place.y < 0.12f) {
                // It hops once or twice and lies there.
                piece->place.y = 0.12f;
                piece->speed.x *= 0.5f;
                piece->speed.y *= -0.35f;
                piece->speed.z *= 0.5f;
            }
            spin = (f32)(DEBRIS_FRAMES - piece->frames) * (f32)(5 + 2 * i);
            if (piece->frames < 20) {
                piece->place.y -= 0.02f; // into the ground
            }
            moveModel(piece->model, &piece->place, spin, 0.6f * spin, (f32)(60 * i));
        }
    }
}

// The drift.

static void getDriftPlace(int number, int time, Vec* out) {
    const PieceInfo* info = &pieceInfos[number];
    f32 angle, distance;
    f32 x, z;

    time += number * 1311;
    angle = info->angle + info->angleSwing * parkShow_sway(time, info->period);
    distance = info->distance + info->distanceSwing * parkShow_sway(time, info->period * 3 / 4 + 97);
    getComponentsFromRad(angle / TO_DEGREES, &z, &x);
    out->x = distance * x;
    out->y = info->height + BOB * parkShow_sway(time, BOB_PERIOD + 11 * number);
    out->z = distance * z;
}

static f32 getDriftTurn(int number, const Vec* place) {
    // Its front is toward home plate.
    return game_atan2(place->z, place->x) * TO_DEGREES + TURN * parkShow_sway(driftTime + number * 517, 640 + 37 * number);
}

static BOOL isSolid(const Piece* piece) {
    return piece->state != PIECE_STATE_BROKEN;
}

static void setState(Piece* piece, int state) {
    piece->state = state;
    piece->frames = 0;
    piece->from = piece->place;
}

static void resetPieces(void) {
    int i;

    for (i = 0; i < PIECE_COUNT; i++) {
        Piece* piece = &pieces[i];

        getDriftPlace(i, driftTime, &piece->place);
        piece->turn = getDriftTurn(i, &piece->place);
        piece->knock.x = piece->knock.y = piece->knock.z = 0.0f;
        piece->wobble = 0.0f;
        piece->rest = 0;
        setState(piece, PIECE_STATE_DRIFT);
    }
    isPlanDone = TRUE;
    hasCrushed = FALSE;
    memset(crushedFielders, FALSE, sizeof(crushedFielders));
}

// The hits.

static BOOL isFair(f32 x, f32 z) {
    return z > absolute(x);
}

// The side of the wall that a place in fair ground is before or behind.
static int findSide(f32 x, f32 z) {
    int i;

    for (i = 0; i < WALL_SIDES - 1; i++) {
        if (wallCorners[i + 1].x * z - wallCorners[i + 1].z * x < 0.0f) {
            break;
        }
    }
    return i;
}

// How far behind a side of the wall a place is, below 0 on the field. along: from its corner on the right.
static f32 getDepth(int side, f32 x, f32 z, f32* along) {
    const WallCorner* wall = &wallCorners[side];
    f32 wayX = wall[1].x - wall[0].x;
    f32 wayZ = wall[1].z - wall[0].z;
    f32 length = getLength(wayX, wayZ);

    x -= wall->x;
    z -= wall->z;
    if (along != NULL) {
        *along = (x * wayX + z * wayZ) / length;
    }
    return (x * wayZ - z * wayX) / length;
}

// The nearest that a place is to any side of the wall, as above.
static f32 getDepthAnywhere(f32 x, f32 z) {
    f32 deepest = -1000.0f;
    int i;

    for (i = 0; i < WALL_SIDES; i++) {
        f32 depth = getDepth(i, x, z, NULL);

        if (depth > deepest) {
            deepest = depth;
        }
    }
    return deepest;
}

static void stepBall(Vec* place, Vec* speed, f32 air) {
    speed->y -= g_Ball.physicsSubstruct.gravity;
    speed->x = speed->x * air + g_Ball.physicsSubstruct.acceleration.x;
    speed->y = speed->y * air + g_Ball.physicsSubstruct.acceleration.y;
    speed->z = speed->z * air + g_Ball.physicsSubstruct.acceleration.z;
    place->x += speed->x;
    place->y += speed->y;
    place->z += speed->z;
}

// The closest piece that can be there in time. soft: only the bed and the armchair, else only the others.
static int findPiece(const Vec* goal, int time, BOOL isAnyKind, BOOL isSoft) {
    f32 best = FLY_SPEED_MOST * (f32)(time - WAKE_FRAMES);
    int found = NO_PIECE;
    int i;

    for (i = 0; i < PIECE_COUNT; i++) {
        const Vec* place = &pieces[i].place;
        f32 distance;

        if (pieces[i].state != PIECE_STATE_DRIFT || (!isAnyKind && pieceInfos[i].isSoft != isSoft)) {
            continue;
        }
        distance = getLength(goal->x - place->x, goal->z - place->z) + absolute(goal->y - place->y);
        if (distance < best) {
            best = distance;
            found = i;
        }
    }
    return found;
}

// early: how long before that time it has to be there.
static BOOL setPlan(int kind, int time, int early, const Vec* goal, BOOL isAnyKind, BOOL isSoft) {
    int piece = findPiece(goal, time - early, isAnyKind, isSoft);

    if (piece == NO_PIECE) {
        return FALSE;
    }
    plan.kind = kind;
    plan.piece = piece;
    plan.time = g_Ball.framesSinceHit + time;
    plan.goal = *goal;
    return TRUE;
}

#if PARK_TEST
#define TEST_HITS 5
#define TEST_FURNITURE_HITS 3 // the first ones
static int testTarget;
#endif

static BOOL isLucky(int chance) {
#if PARK_TEST
    if (parkShow_isTestHit()) {
        return testTarget < TEST_FURNITURE_HITS;
    }
#endif
    return RandomInt_Game(100) < chance;
}

static void planSlam(const Vec* landing, int time) {
    f32 distance = getLength(landing->x, landing->z);
    f32 beside = SLAM_BESIDE_LEAST + (SLAM_BESIDE_MOST - SLAM_BESIDE_LEAST) * 0.01f * (f32)RandomInt_Game(101);
    Vec goal;

    if (distance < SLAM_FROM_HOME) {
        return;
    }
    if (RandomInt_Game(2) != 0) {
        beside = -beside;
    }
    // Beside the ball as seen from home plate, so that it is in the way of one fielder and not of the ball.
    goal.x = landing->x + beside * landing->z / distance;
    goal.y = SLAM_HANG;
    goal.z = landing->z - beside * landing->x / distance;
    if (!isFair(goal.x, goal.z) || getDepthAnywhere(goal.x, goal.z) > -SLAM_ROOM) {
        return;
    }
    if (time < SLAM_LEAST_FRAMES) {
        time = SLAM_LEAST_FRAMES;
    }
    setPlan(PLAN_KIND_SLAM, time, SLAM_FALL_FRAMES + SLAM_HANG_FRAMES, &goal, TRUE, FALSE);
}

// Follows the ball ahead of time, and chooses what happens to it.
static void makePlan(void) {
    Vec place = *(const Vec*)&g_Ball.ballPosition;
    Vec speed = *(const Vec*)&g_Ball.physicsSubstruct.velocity;
    f32 air = parkShow_getAirFactor();
    Vec deny, lift;
    int denyTime = 0;
    int liftTime = 0;
    int time;

    plan.kind = PLAN_KIND_NONE;
    plan.piece = NO_PIECE;
    if (g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_NONE || g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
        return; // star hits go their own ways
    }
    for (time = 1; time < 420; time++) {
        f32 depth;

        stepBall(&place, &speed, air);
        depth = getDepthAnywhere(place.x, place.z);
        if (depth < -DENY_DEPTH) {
            deny = place;
            denyTime = time;
        }
        if (speed.y < 0.0f && place.y < LIFT_HEIGHT && liftTime == 0) {
            lift = place;
            liftTime = time;
        }
        if (depth > 0.0f || place.y < BALL_RADIUS) {
            break;
        }
    }
    if (time == 420 || !isFair(place.x, place.z)) {
        return;
    }
    if (place.y > wallCorners[findSide(place.x, place.z)].top + BALL_RADIUS) {
        // A home run.
        if (denyTime != 0 && deny.y < DENY_HEIGHT_MOST && isLucky(DENY_CHANCE) &&
            setPlan(PLAN_KIND_DENY, denyTime, FLY_EARLY, &deny, FALSE, FALSE)) {
            // The ball meets its front.
            f32 distance = getLength(deny.x, deny.z);
            f32 behind = pieceInfos[plan.piece].half.z + BALL_RADIUS;

            plan.goal.x += behind * deny.x / distance;
            plan.goal.z += behind * deny.z / distance;
        }
        return;
    }
    if (liftTime != 0) {
        f32 depth = getDepthAnywhere(lift.x, lift.z);

        if (depth > -LIFT_DEPTH_MOST && depth < -LIFT_DEPTH_LEAST) {
            if (isLucky(LIFT_CHANCE)) {
                // The ball meets the top of the bed.
                lift.y -= pieceInfos[PIECE_BED].half.y;
                setPlan(PLAN_KIND_LIFT, liftTime, FLY_EARLY, &lift, FALSE, TRUE);
            }
            if (plan.kind != PLAN_KIND_NONE) {
                return;
            }
        }
    }
    if (place.y < BALL_RADIUS && isLucky(SLAM_CHANCE)) {
        planSlam(&place, time);
    }
}

static BOOL isBallUntouched(void) {
    return g_Ball.ballState == BALL_STATE_HIT && g_Ball.numFieldersWhoHandledBallDuringPlay == 0 && g_Ball.fielderWBallIndex < 0;
}

// What a ball that a piece has hit has in common with one that hits something in the game's own parks.
static void changeHit(void) {
    if (isFair(g_Ball.ballPosition.x, g_Ball.ballPosition.z)) {
        isCalledFair = TRUE;
    }
    chompCollision_processStarHitVariables();
    g_Ball.wallClearanceLevel = WALL_CLEARANCE_NONE;
    g_FieldingLogic.fieldersNeedReassignInd = 1;
}

// A ball that a piece over fair ground sends back over the line stays fair, as it does off the wall.
static void keepFair(void) {
    if (!isCalledFair) {
        return;
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_LANDED) {
        g_Ball.ballInitialHitDoneInd = 1;
    } else if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        // The umpire only says so where it is close.
        g_Ball.unused_fairFoulOverride = isFair(absolute(g_Ball.ballPosition.x) + 1.0f, g_Ball.ballPosition.z) ? 0 : FAIR_CALL;
    }
}

static void setBallSpeed(const Vec* speed) {
    g_Ball.physicsSubstruct.velocity.x = speed->x;
    g_Ball.physicsSubstruct.velocity.y = speed->y;
    g_Ball.physicsSubstruct.velocity.z = speed->z;
}

static void denyHomeRun(Piece* piece) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    Vec speed = *(const Vec*)&g_Ball.physicsSubstruct.velocity;

    // Down, and a little back into the field.
    speed.x *= -DENY_KEPT;
    speed.y = -DENY_DOWN;
    speed.z *= -DENY_KEPT;
    changeHit();
    setBallSpeed(&speed);
    piece->wobble = 1.0f;
    piece->rest = HIT_REST_FRAMES;
    playAt(SFX_WALL_HIT, ball);
    playAt(SFX_BODY_CHECK, ball);
}

static void liftBall(Piece* piece) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    f32 distance = getLength(ball->x, ball->z);
    f32 depth = getDepthAnywhere(ball->x, ball->z);
    Vec to, speed;

    to.x = ball->x + (LIFT_BEYOND - depth) * ball->x / distance;
    to.y = 1.0f;
    to.z = ball->z + (LIFT_BEYOND - depth) * ball->z / distance;
    changeHit();
    parkShow_getThrow(ball, &to, LIFT_FRAMES, &speed);
    setBallSpeed(&speed);
    mods_measureHit(); // it goes further than it was going to
    piece->wobble = 1.0f;
    piece->rest = LIFT_FRAMES;
    playAt(SFX_WALL_HIT, ball);
}

// The first time that the ball is in a piece on its way in this frame. Returns the axis of the side that it goes through, or -1.
static int findSideOfPiece(const Vec* from, const Vec* way, const Vec* half, f32* share, f32* sign) {
    const f32* start = &from->x;
    const f32* step = &way->x;
    const f32* size = &half->x;
    f32 enter = 0.0f;
    f32 leave = 1.0f;
    int found = -1;
    int i;

    for (i = 0; i < 3; i++) {
        f32 most = size[i] + BALL_RADIUS;
        f32 side = step[i] > 0.0f ? -1.0f : 1.0f;
        f32 in, out;

        if (absolute(step[i]) < 0.0001f) {
            if (absolute(start[i]) > most) {
                return -1;
            }
            continue;
        }
        in = (side * most - start[i]) / step[i];
        out = (-side * most - start[i]) / step[i];
        if (in > enter) {
            enter = in;
            found = i;
            *sign = side;
        }
        if (out < leave) {
            leave = out;
        }
    }
    *share = enter;
    return enter <= leave ? found : -1;
}

static BOOL isInside(const Vec* point, const Vec* half) {
    return absolute(point->x) < half->x + BALL_RADIUS && absolute(point->y) < half->y + BALL_RADIUS &&
           absolute(point->z) < half->z + BALL_RADIUS;
}

static void turnToPiece(const Vec* v, f32 ahead, f32 side, Vec* out) {
    out->x = v->x * ahead - v->z * side;
    out->y = v->y;
    out->z = v->x * side + v->z * ahead;
}

static void turnFromPiece(const Vec* v, f32 ahead, f32 side, Vec* out) {
    out->x = v->x * ahead + v->z * side;
    out->y = v->y;
    out->z = v->z * ahead - v->x * side;
}

// Puts a ball that is in a piece on the closest side of it. A piece slammed down on it, or flew into it.
static void pushBallOut(const Piece* piece, const Vec* half, Vec* local, Vec* speed) {
    f32 outX = half->x + BALL_RADIUS - absolute(local->x);
    f32 outZ = half->z + BALL_RADIUS - absolute(local->z);
    f32 outY = half->y + BALL_RADIUS - local->y;

    if (piece->state != PIECE_STATE_DOWN && piece->state != PIECE_STATE_FALL && outY < outX && outY < outZ) {
        local->y += outY + 0.01f;
        if (speed->y < 0.05f) {
            speed->y = 0.05f;
        }
    } else if (outX < outZ) {
        f32 way = local->x < 0.0f ? -1.0f : 1.0f;

        local->x += way * (outX + 0.01f);
        speed->x = way * 0.09f;
    } else {
        f32 way = local->z < 0.0f ? -1.0f : 1.0f;

        local->z += way * (outZ + 0.01f);
        speed->z = way * 0.09f;
    }
}

static void bounceOffPieces(void) {
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    int i;

    for (i = 0; i < PIECE_COUNT; i++) {
        Piece* piece = &pieces[i];
        const PieceInfo* info = &pieceInfos[i];
        Vec offset, local, way, old;
        f32 ahead, side, share, sign;
        f32* part;
        int axis;

        if (piece->rest > 0) {
            piece->rest--;
        }
        if (!isSolid(piece) || (i == plan.piece && !isPlanDone && plan.kind != PLAN_KIND_SLAM)) {
            continue; // the one that waits for the ball hits it when it is time
        }
        offset.x = ball->x - piece->place.x;
        offset.y = ball->y - piece->place.y;
        offset.z = ball->z - piece->place.z;
        if (getLength(offset.x, offset.z) > 7.0f || absolute(offset.y) > 7.0f) {
            continue;
        }
        getComponentsFromRad(piece->turn / TO_DEGREES, &ahead, &side);
        old = *(const Vec*)&g_Ball.physicsSubstruct.velocity;
        turnToPiece(&offset, ahead, side, &local);
        turnToPiece(&old, ahead, side, &way);
        if (isInside(&local, &info->half)) {
            pushBallOut(piece, &info->half, &local, &way);
        } else {
            if (piece->rest > 0) {
                continue;
            }
            axis = findSideOfPiece(&local, &way, &info->half, &share, &sign);
            if (axis < 0) {
                continue;
            }
            // To the side, and from there on away from it.
            local.x += share * way.x;
            local.y += share * way.y;
            local.z += share * way.z;
            way.x *= BOUNCE_ALONG;
            way.y *= BOUNCE_ALONG;
            way.z *= BOUNCE_ALONG;
            part = &way.x + axis;
            *part *= -(info->isSoft ? BOUNCE_SOFT : BOUNCE_HARD) / BOUNCE_ALONG;
            (&local.x)[axis] += sign * 0.01f;
            if (info->isSoft && axis == 1 && sign > 0.0f) {
                way.y += BOUNCE_SOFT_UP;
            }
            playAt(SFX_WALL_HIT, ball);
            piece->wobble = 1.0f;
            if (piece->state == PIECE_STATE_DRIFT) {
                piece->knock.x += 2.0f * old.x;
                piece->knock.y += old.y;
                piece->knock.z += 2.0f * old.z;
            }
        }
        piece->rest = HIT_REST_FRAMES;
        turnFromPiece(&local, ahead, side, &offset);
        turnFromPiece(&way, ahead, side, &old);
        ball->x = piece->place.x + offset.x;
        ball->y = piece->place.y + offset.y;
        ball->z = piece->place.z + offset.z;
        if (ball->y < BALL_RADIUS) {
            ball->y = BALL_RADIUS;
        }
        changeHit();
        setBallSpeed(&old);
        return;
    }
}

// The house.

// The front edge of the roof rises over each of the three dormers. side: from the middle of the house.
static f32 getEave(f32 side) {
    static const f32 wave[4][2] = { { 0.9f, 5.0f }, { 1.5f, 4.4f }, { 2.3f, 1.6f }, { 3.5f, 0.0f } };
    f32 away = absolute(side);
    int i;

    if (away > HOUSE_DORMER_SIDE + 3.5f) {
        return HOUSE_EAVES - 0.28f * (away - HOUSE_DORMER_SIDE - 3.5f); // it droops at the ends
    }
    away = away > 0.5f * HOUSE_DORMER_SIDE ? absolute(away - HOUSE_DORMER_SIDE) : away;
    if (away <= wave[0][0]) {
        return HOUSE_EAVES + wave[0][1];
    }
    for (i = 1; i < 4; i++) {
        if (away < wave[i][0]) {
            f32 share = (away - wave[i - 1][0]) / (wave[i][0] - wave[i - 1][0]);

            return HOUSE_EAVES + wave[i - 1][1] + share * (wave[i][1] - wave[i - 1][1]);
        }
    }
    return HOUSE_EAVES;
}

// How high the roof is, as in luigis_mansion.py: straight lines from its front edge up to the ridge, which bend in the middle.
// 0: there is no roof.
static f32 getRoof(f32 side, f32 depth) {
    f32 up = 1.0f - absolute(depth - HOUSE_RIDGE_DEPTH) / (HOUSE_RIDGE_DEPTH - HOUSE_EDGE_DEPTH);
    f32 eave;

    if (up < 0.0f) {
        return 0.0f;
    }
    side /= 1.0f - HOUSE_RIDGE_SHARE * up;
    if (absolute(side) > 0.5f * HOUSE_LENGTH + HOUSE_END) {
        return 0.0f;
    }
    eave = depth < HOUSE_RIDGE_DEPTH ? getEave(side) : HOUSE_EAVES - 1.5f;
    return eave + (HOUSE_RIDGE - eave) * up - 2.0f * (up < 0.5f ? up : 1.0f - up);
}

static f32 getHouseFront(f32 y) {
    return HOUSE_FRONT + HOUSE_LEAN * (y - HOUSE_FLOOR);
}

// Whether a place is in the upper floors or under the roof. side, depth: from the middle of the house and behind the wall.
// isRoof: it is right under the shingles.
static BOOL isInsideHouse(f32 side, f32 depth, f32 y, BOOL* isRoof) {
    f32 roof;

    *isRoof = FALSE;
    if (y < HOUSE_FLOOR || depth > HOUSE_BACK) {
        return FALSE;
    }
    if (absolute(side) < HOUSE_TOWER_HALF && absolute(depth - HOUSE_RIDGE_DEPTH) < HOUSE_TOWER_HALF && y > HOUSE_RIDGE - 1.0f &&
        y < HOUSE_TOWER_TOP) {
        *isRoof = TRUE;
        return TRUE;
    }
    if (y < HOUSE_EAVES - 1.5f) {
        return absolute(side) < 0.5f * HOUSE_LENGTH && depth > getHouseFront(y);
    }
    roof = getRoof(side, depth);
    if (y > roof) {
        return FALSE;
    }
    // Its front edge stands out before the wall.
    *isRoof = y > roof - ROOF_THICK;
    return *isRoof || (depth > getHouseFront(y) && absolute(side) < 0.5f * HOUSE_LENGTH);
}

static f32 clamp(f32 value, f32 least, f32 most) {
    return value < least ? least : value > most ? most : value;
}

// A place of the house in the park.
static void getHousePlace(f32 side, f32 depth, f32 y, Vec* out) {
    const WallCorner* wall = &wallCorners[HOUSE_SIDE];
    f32 x = wall[1].x - wall[0].x;
    f32 z = wall[1].z - wall[0].z;
    f32 along = side + 0.5f * HOUSE_LENGTH;
    f32 length = getLength(x, z);

    out->x = wall->x + (along * x + depth * z) / length;
    out->y = y;
    out->z = wall->z + (along * z - depth * x) / length;
}

// Puts the hole where the ball went through: in the front, in a dormer, or flat on the shingles.
static void showHole(f32 side, f32 depth, f32 y, BOOL isRoof) {
    Vec at, a, b, front;
    Quaternion turn = { 0.0f, 0.0f, 0.0f, 1.0f };

    if (hole == NULL) {
        return;
    }
    if (isRoof) {
        f32 acrossRise, upRise, length, nx, ny, nz, size;

        depth = clamp(depth, HOUSE_EDGE_DEPTH + 2.0f, HOUSE_RIDGE_DEPTH - 2.0f);
        side = clamp(side, -11.0f, 11.0f);
        // How steep it is there, and what stands square on it.
        acrossRise = (getRoof(side + 1.2f, depth) - getRoof(side - 1.2f, depth)) / 2.4f;
        upRise = (getRoof(side, depth + 1.2f) - getRoof(side, depth - 1.2f)) / 2.4f;
        length = dolsqrtf2(1.0f + acrossRise * acrossRise + upRise * upRise);
        getHousePlace(side, depth, 0.0f, &at);
        getHousePlace(side + 1.0f, depth, 0.0f, &a);
        getHousePlace(side, depth - 1.0f, 0.0f, &b);
        front.x = b.x - at.x;
        front.z = b.z - at.z;
        nx = (upRise * front.x - acrossRise * (a.x - at.x)) / length;
        ny = 1.0f / length;
        nz = (upRise * front.z - acrossRise * (a.z - at.z)) / length;
        // The shortest turn from the front to there. The models have y down.
        size = 1.0f / dolsqrtf2(2.0f * (1.0f + front.x * nx + front.z * nz));
        turn.w = 0.5f / size;
        turn.x = size * front.z * ny;
        turn.y = size * (front.z * nx - front.x * nz);
        turn.z = -size * front.x * ny;
        at.x += HOLE_ON_ROOF * nx;
        at.y = getRoof(side, depth) + HOLE_ON_ROOF * ny;
        at.z += HOLE_ON_ROOF * nz;
    } else if (y > HOUSE_EAVES - 0.4f) {
        f32 dormer = side > 0.5f * HOUSE_DORMER_SIDE ? HOUSE_DORMER_SIDE : side < -0.5f * HOUSE_DORMER_SIDE ? -HOUSE_DORMER_SIDE : 0.0f;

        getHousePlace(clamp(side, dormer - 0.8f, dormer + 0.8f), DORMER_DEPTH, clamp(y, HOUSE_EAVES + 0.4f, HOUSE_EAVES + 2.8f), &at);
    } else {
        y = clamp(y, HOLE_LEAST, HOLE_MOST);
        getHousePlace(side, getHouseFront(y) - 0.12f, y, &at);
    }
    CTRLSetTranslation(hole, at.x, -at.y, at.z);
    CTRLSetQuat(hole, turn.x, turn.y, turn.z, turn.w);
}

static void breakIntoHouse(const Vec* place, f32 side, f32 depth, BOOL isRoof) {
    const WallCorner* wall = &wallCorners[HOUSE_SIDE];
    Vec out;
    f32 length = getLength(wall[1].x - wall[0].x, wall[1].z - wall[0].z);
    f32 closest = 1000.0f;
    int i;

    out.x = -0.13f * (wall[1].z - wall[0].z) / length;
    out.y = isRoof ? 0.12f : 0.02f;
    out.z = 0.13f * (wall[1].x - wall[0].x) / length;
    throwDebris(DEBRIS_KIND_SPLINTER, place, 0.09f, &out);
    if (isRoof) {
        throwDebris(DEBRIS_KIND_SHINGLE, place, 0.12f, &out);
    } else {
        throwDebris(DEBRIS_KIND_GLASS, place, 0.11f, &out);
    }
    showHole(side, depth, place->y, isRoof);
    puffAt(place);
    playAt(SFX_WALL_HIT, place);
    playAt(SFX_BODY_CHECK, place);

    // The lights go on from there to both sides.
    firstLight = 0;
    for (i = 0; i < lightCount; i++) {
        f32 distance = getLength(lightPlaces[i].x - place->x, lightPlaces[i].z - place->z);

        if (distance < closest) {
            closest = distance;
            firstLight = i;
        }
    }
    lightTime = 0;
}

// Where this hit would break into the house. FALSE: it wouldn't.
static BOOL findCrash(f32 lower, f32* side, f32* y, BOOL* isRoof) {
    Vec place = *(const Vec*)&g_Ball.ballPosition;
    Vec speed = *(const Vec*)&g_Ball.physicsSubstruct.velocity;
    f32 air = parkShow_getAirFactor();
    int time;

    speed.y -= lower;
    for (time = 0; time < 420 && place.y > 0.0f; time++) {
        f32 along;
        f32 depth;

        stepBall(&place, &speed, air);
        depth = getDepth(HOUSE_SIDE, place.x, place.z, &along);
        *side = along - 0.5f * HOUSE_LENGTH;
        *y = place.y;
        if (depth > 0.0f && isInsideHouse(*side, depth, place.y, isRoof)) {
            return TRUE;
        }
    }
    return FALSE;
}

// A home run that comes down just behind the edge of a dormer crashes out of sight, on top of it. Such a ball goes a little
// lower, from the bat on, so that it breaks through the front. Returns how much slower it goes up.
static f32 aimAtDormer(void) {
    f32 side, y, away;
    BOOL isRoof;
    int i;

    if (g_Ball.currentStarSwing != CAPTAIN_STAR_TYPE_NONE || g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR ||
        !findCrash(0.0f, &side, &y, &isRoof) || y < HOUSE_EAVES + DORMER_CRASH_MOST) {
        return 0.0f;
    }
    away = absolute(side);
    away = away > 0.5f * HOUSE_DORMER_SIDE ? absolute(away - HOUSE_DORMER_SIDE) : away;
    if (away > DORMER_REACH) {
        return 0.0f;
    }
    for (i = 1; i <= DORMER_AIM_STEPS; i++) {
        if (!findCrash(DORMER_AIM_STEP * i, &side, &y, &isRoof)) {
            break;
        }
        if (!isRoof && y < HOUSE_EAVES + DORMER_CRASH_MOST) {
            return DORMER_AIM_STEP * i;
        }
    }
    return 0.0f; // it is too high for that
}

static void checkHouse(void) {
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    const Vec* speed = (const Vec*)&g_Ball.physicsSubstruct.velocity;
    BOOL isRoof;
    int step;

    if (isInHouse) {
        // It is in there and can't be seen anymore. The camera stays on the hole for a while.
        g_Ball.physicsSubstruct.velocity.x = 0.0f;
        g_Ball.physicsSubstruct.velocity.z = 0.0f;
        if (houseTime < HOUSE_HOLD_FRAMES) {
            houseTime++;
            *ball = housePlace;
            g_Ball.physicsSubstruct.velocity.y = 0.0f;
        }
        return;
    }
    // The game calls the home run when the ball is a few frames past the wall, often before it is at the house. From then on
    // it counts as landed.
    if (ball->y + speed->y < HOUSE_FLOOR || g_Ball.ballState != BALL_STATE_HIT ||
        (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR && g_Ball.deadBallReason != DEAD_BALL_REASON_HOME_RUN)) {
        return;
    }
    // In small steps, so that it breaks in right where the wall or the roof is.
    for (step = 1; step <= HOUSE_STEPS; step++) {
        f32 share = (f32)step / (f32)HOUSE_STEPS;
        f32 along, depth;

        housePlace.x = ball->x + share * speed->x;
        housePlace.y = ball->y + share * speed->y;
        housePlace.z = ball->z + share * speed->z;
        depth = getDepth(HOUSE_SIDE, housePlace.x, housePlace.z, &along);
        if (isInsideHouse(along - 0.5f * HOUSE_LENGTH, depth, housePlace.y, &isRoof)) {
            isInHouse = TRUE;
            houseTime = 0;
            breakIntoHouse(&housePlace, along - 0.5f * HOUSE_LENGTH, depth, isRoof);
            changeHit();
            *ball = housePlace;
            g_Ball.physicsSubstruct.velocity.x = 0.0f;
            g_Ball.physicsSubstruct.velocity.y = 0.0f;
            g_Ball.physicsSubstruct.velocity.z = 0.0f;
            if (g_Ball.deadBallReason == DEAD_BALL_REASON_NONE && isBallUntouched() && isFair(ball->x, ball->z)) {
                setDeadBall_homeRun();
            }
            return;
        }
    }
}

BOOL mansion_isBallHidden(void) {
    // Only for the hit that broke in, not for the next pitch.
    return isHere() && isInHouse && g_Ball.ballState == BALL_STATE_HIT && g_Ball.framesSinceHit >= hitTime && g_Ball.framesSinceHit <= hitTime + 1;
}

static void showLights(void) {
    // A window for each run of the match, and all of them after a home run into the house.
    int runs = g_Scores.scores[0].total + g_Scores.scores[1].total;
    int i;

    if (lightTime >= 0 && ++lightTime > LIGHTS_FRAMES) {
        lightTime = -1;
    }
    for (i = 0; i < lightCount; i++) {
        BOOL isOn = i < runs;

        if (lightTime >= 0) {
            int away = i > firstLight ? i - firstLight : firstLight - i;
            int time = lightTime - 6 - away * LIGHT_APART;

            // It flickers as it goes on.
            isOn = isOn || time > 10 || (time > 0 && (time & 4) == 0);
        }
        if (isOn) {
            CTRLSetTranslation(lights[i], lightPlaces[i].x, -lightPlaces[i].y, lightPlaces[i].z);
        } else {
            hide(lights[i]);
        }
    }
}

static void moveJet(void) {
    f32 height;

    if (jet == NULL) {
        return;
    }
    if (jetTime <= 0) {
        hide(jet);
        return;
    }
    jetTime--;
    height = ease(JET_FRAMES - jetTime, JET_RISE) * ease(jetTime, JET_RISE) * (1.0f + 0.12f * parkShow_sway(parkTime, 23)) + 0.01f;
    CTRLSetTranslation(jet, jetPlace.x, -jetPlace.y, jetPlace.z);
    CTRLSetScale(jet, 1.0f, height, 1.0f);
}

// The pieces that are awake.

static void breakPiece(Piece* piece) {
    throwDebris(DEBRIS_KIND_SPLINTER, &piece->place, 0.14f, NULL);
    puffAt(&piece->place);
    playAt(SFX_WALL_HIT, &piece->place);
    setState(piece, PIECE_STATE_BROKEN);
}

static void letFieldersGo(void) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (crushedFielders[i]) {
            crushedFielders[i] = FALSE;
            if (g_Fielders[i].knockoutStatus == KNOCKOUT_STATUS_SLIDING) {
                g_Fielders[i].knockOutCountDown = 1; // the next frame, they get up
            }
        }
    }
}

// Whether a fielder is where the piece is on the ground, or this close to it. local: where, as seen from the piece.
static BOOL isUnder(const Piece* piece, const Vec* half, const InMemFielder* fielder, f32 margin, Vec* local) {
    f32 ahead, side;
    Vec offset;

    offset.x = fielder->pos.x - piece->place.x;
    offset.y = 0.0f;
    offset.z = fielder->pos.z - piece->place.z;
    getComponentsFromRad(piece->turn / TO_DEGREES, &ahead, &side);
    turnToPiece(&offset, ahead, side, local);
    return absolute(local->x) < half->x + margin && absolute(local->z) < half->z + margin && fielder->pos.y < JUMP_HEIGHT;
}

static void crushFielders(const Piece* piece, const Vec* half) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        InMemFielder* fielder = &g_Fielders[i];
        Vec local;

        if (i == g_Ball.fielderWBallIndex || fielder->knockoutStatus != KNOCKOUT_STATUS_NONE ||
            !isUnder(piece, half, fielder, CRUSH_MARGIN, &local)) {
            continue;
        }
        if (processFielderKnockout(i, 0)) {
            fielder->knockOutVelo = 0.0f;
            crushedFielders[i] = TRUE;
            hasCrushed = TRUE;
        }
    }
}

// Nobody runs through a piece that stands there.
static void keepFieldersOut(const Piece* piece, const Vec* half) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        InMemFielder* fielder = &g_Fielders[i];
        Vec local, out;
        f32 ahead, side, outX, outZ;

        if (crushedFielders[i] || fielder->clamberStatus != CLAMBER_STATUS_NONE || fielder->wallJumpStatus != WALL_JUMP_STATUS_NONE ||
            !isUnder(piece, half, fielder, 0.4f, &local)) {
            continue;
        }
        outX = half->x + 0.4f - absolute(local.x);
        outZ = half->z + 0.4f - absolute(local.z);
        if (outX < outZ) {
            local.x += local.x < 0.0f ? -outX : outX;
        } else {
            local.z += local.z < 0.0f ? -outZ : outZ;
        }
        getComponentsFromRad(piece->turn / TO_DEGREES, &ahead, &side);
        turnFromPiece(&local, ahead, side, &out);
        fielder->pos.x = piece->place.x + out.x;
        fielder->pos.z = piece->place.z + out.z;
    }
}

static void mix(const Vec* from, const Vec* to, f32 share, Vec* out) {
    out->x = from->x + share * (to->x - from->x);
    out->y = from->y + share * (to->y - from->y);
    out->z = from->z + share * (to->z - from->z);
}

static void goHome(Piece* piece) {
    letFieldersGo();
    setState(piece, PIECE_STATE_RETURN);
}

static void movePiece(int number) {
    Piece* piece = &pieces[number];
    const PieceInfo* info = &pieceInfos[number];
    int left = plan.time - g_Ball.framesSinceHit; // until the ball or the slam
    Vec drift;
    f32 turn;

    getDriftPlace(number, driftTime, &drift);
    piece->frames++;
    piece->wobble *= 0.955f;
    piece->knock.x *= 0.965f;
    piece->knock.y *= 0.965f;
    piece->knock.z *= 0.965f;
    drift.x += piece->knock.x;
    drift.y += piece->knock.y;
    drift.z += piece->knock.z;
    turn = getDriftTurn(number, &drift);

    switch (piece->state) {
    case PIECE_STATE_DRIFT:
        piece->place = drift;
        piece->turn = turn;
        return;
    case PIECE_STATE_WAKE:
        if (piece->frames >= WAKE_FRAMES) {
            setState(piece, PIECE_STATE_FLY);
        }
        return;
    case PIECE_STATE_FLY: {
        int early = plan.kind == PLAN_KIND_SLAM ? SLAM_FALL_FRAMES + SLAM_HANG_FRAMES : FLY_EARLY;
        int all = left - early + piece->frames;

        mix(&piece->from, &plan.goal, ease(piece->frames, all > 1 ? all : 1), &piece->place);
        // The front to home plate.
        piece->turn += 0.1f * (game_atan2(piece->place.z, piece->place.x) * TO_DEGREES - piece->turn);
        if (plan.kind != PLAN_KIND_SLAM) {
            if (left < -FLY_WAIT) {
                goHome(piece);
            }
        } else if (left <= SLAM_FALL_FRAMES) {
            setState(piece, PIECE_STATE_FALL);
        }
        return;
    }
    case PIECE_STATE_FALL: {
        f32 part = (f32)piece->frames / (f32)SLAM_FALL_FRAMES;

        piece->place.y = piece->from.y + part * part * (info->half.y - piece->from.y);
        if (piece->frames >= SLAM_FALL_FRAMES) {
            Vec ground = piece->place;

            piece->place.y = info->half.y;
            setState(piece, PIECE_STATE_DOWN);
            piece->wobble = 1.0f;
            crushFielders(piece, &info->half);
            ground.y = 0.1f;
            puffAt(&ground);
            playAt(SFX_BODY_CHECK, &ground);
            playAt(SFX_WALL_HIT, &ground);
        }
        return;
    }
    case PIECE_STATE_DOWN:
        keepFieldersOut(piece, &info->half);
        if (hasCrushed) {
            int i;

            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (crushedFielders[i] && g_Fielders[i].knockoutStatus == KNOCKOUT_STATUS_SLIDING) {
                    g_Fielders[i].knockOutCountDown = 3; // stays down
                    g_Fielders[i].knockOutVelo = 0.0f;
                }
            }
            if (piece->frames >= CRUSH_FRAMES) {
                hasCrushed = FALSE;
                letFieldersGo();
                breakPiece(piece);
            }
        } else if (piece->frames >= SLAM_DOWN_FRAMES) {
            goHome(piece);
        }
        return;
    case PIECE_STATE_RETURN:
        mix(&piece->from, &drift, ease(piece->frames, RETURN_FRAMES), &piece->place);
        piece->turn += 0.08f * (turn - piece->turn);
        if (piece->frames >= RETURN_FRAMES) {
            setState(piece, PIECE_STATE_DRIFT);
        }
        return;
    default:
        return;
    }
}

static void push(Piece* piece, f32 x, f32 z) {
    piece->knock.x += x;
    piece->knock.z += z;
    piece->place.x += x;
    piece->place.z += z;
}

// The pieces that drift make room for one that is on its way, and for each other: gently when it comes near, and at once
// where they would touch.
static void keepPiecesApart(void) {
    int i, k, pass;

    for (pass = 0; pass < PUSH_PASSES; pass++) {
        for (i = 0; i < PIECE_COUNT; i++) {
            for (k = 0; k < i; k++) {
                Piece* one = &pieces[i];
                Piece* other = &pieces[k];
                BOOL isOneFree = one->state == PIECE_STATE_DRIFT;
                BOOL isOtherFree = other->state == PIECE_STATE_DRIFT;
                f32 x, z, distance, room, amount;

                if ((!isOneFree && !isOtherFree) || !isSolid(one) || !isSolid(other)
                    || absolute(one->place.y - other->place.y) >= pieceInfos[i].half.y + pieceInfos[k].half.y + PUSH_ROOM_UP) {
                    continue;
                }
                x = one->place.x - other->place.x;
                z = one->place.z - other->place.z;
                room = getLength(pieceInfos[i].half.x, pieceInfos[i].half.z) + getLength(pieceInfos[k].half.x, pieceInfos[k].half.z);
                distance = getLength(x, z);
                if (distance >= room + PUSH_ROOM) {
                    continue;
                }
                if (distance < 0.01f) {
                    x = distance = 0.01f;
                }
                amount = distance < room ? room - distance : 0.0f;
                if (pass == 0) {
                    amount += PUSH_GENTLY * (room + PUSH_ROOM - distance);
                }
                amount /= distance;
                if (isOneFree && isOtherFree) {
                    amount *= 0.5f;
                }
                if (isOneFree) {
                    push(one, amount * x, amount * z);
                }
                if (isOtherFree) {
                    push(other, -amount * x, -amount * z);
                }
            }
        }
    }
}

// One frame of the furniture.
static void stepPieces(void) {
    int i;

    if (shownReplay == 0 || hitTime != NO_HIT) {
        driftTime++; // before the hit of a replay, it waits
    }
    for (i = 0; i < PIECE_COUNT; i++) {
        movePiece(i);
    }
    keepPiecesApart();
}

static void showPiece(int number) {
    Piece* piece = &pieces[number];
    const PieceInfo* info = &pieceInfos[number];
    int time = parkTime + number * 173;
    f32 shake = piece->wobble;
    f32 roll, pitch, size;
    ParkFrame start, frame;
    Quaternion turn;
    BOOL isUp = piece->state != PIECE_STATE_DOWN && piece->state != PIECE_STATE_FALL;

    if (!isSolid(piece) || !isHaunted()) {
        hide(piece->model);
        hide(piece->shadow);
        ghostFurniture_show(number, &piece->place, 0.0f);
        return;
    }
    if (piece->state == PIECE_STATE_DRIFT || piece->state == PIECE_STATE_RETURN) {
        piece->opacity = piece->opacity > OPACITY_DRIFT + OPACITY_STEP ? piece->opacity - OPACITY_STEP : OPACITY_DRIFT;
    } else if (piece->opacity < OPACITY_AWAKE) {
        piece->opacity += OPACITY_STEP;
    }
    ghostFurniture_show(number, &piece->place, piece->opacity);
    roll = shake * 13.0f * parkShow_sway(time, 19);
    pitch = shake * 11.0f * parkShow_sway(time, 23);
    if (isUp) {
        roll += ROLL * parkShow_sway(time, 410);
        pitch += ROLL * parkShow_sway(time, 330);
    }
    if (piece->state == PIECE_STATE_WAKE || (piece->state == PIECE_STATE_FLY && plan.kind == PLAN_KIND_SLAM)) {
        // It rattles.
        roll += 5.0f * parkShow_sway(time, 5);
        pitch += 4.0f * parkShow_sway(time, 7);
    }
    memset(&start, 0, sizeof(start));
    start.turn.w = 1.0f;
    parkShow_makeTurn(roll, pitch, piece->turn, &turn);
    parkShow_hang(piece->model, &start, piece->place.x, -piece->place.y, piece->place.z, &turn, &frame);

    if (number == PIECE_WARDROBE && doors[0] != NULL && doors[1] != NULL) {
        // The doors flap slowly, and wide when it is awake or hit.
        f32 open = 16.0f + 12.0f * parkShow_sway(time, 170) + 60.0f * shake + (piece->state == PIECE_STATE_DRIFT ? 0.0f : 30.0f);

        parkShow_makeTurn(0.0f, 0.0f, open, &turn);
        parkShow_hang(doors[0], &frame, -DOOR_X, 0.0f, DOOR_Z, &turn, NULL);
        parkShow_makeTurn(0.0f, 0.0f, -open, &turn);
        parkShow_hang(doors[1], &frame, DOOR_X, 0.0f, DOOR_Z, &turn, NULL);
    }
    if (number == PIECE_PIANO && lid != NULL) {
        // It chews.
        f32 bite = 14.0f + 10.0f * absolute(parkShow_sway(time, 200)) + 22.0f * shake;

        if (piece->state != PIECE_STATE_DRIFT) {
            bite += 14.0f * absolute(parkShow_sway(time, 22));
        }
        parkShow_makeTurn(-bite, 0.0f, 0.0f, &turn);
        parkShow_hang(lid, &frame, 0.0f, -LID_Y, LID_Z, &turn, NULL);
    }
    if (piece->state == PIECE_STATE_WAKE || piece->state == PIECE_STATE_FLY || piece->state == PIECE_STATE_FALL) {
        parkShow_makeTurn(0.0f, 0.0f, 0.0f, &turn);
        parkShow_hang(eyes, &frame, 0.0f, -0.15f * info->half.y, -info->half.z - 0.14f, &turn, NULL);
    }
    // The shadow is as large as the piece when that is on the ground.
    size = 1.0f - piece->place.y / 22.0f;
    if (size < 0.2f) {
        size = 0.2f;
    }
    CTRLSetTranslation(piece->shadow, piece->place.x, -0.07f, piece->place.z);
    CTRLSetRotation(piece->shadow, 0.0f, piece->turn, 0.0f);
    CTRLSetScale(piece->shadow, 1.25f * size * info->half.x, 1.0f, 1.25f * size * info->half.z);
}

static void moveModels(StadiumObject* object) {
    int status = g_GameLogic.gameStatus;
    int i;

    if (status == GAME_STATUS_PAUSED) {
        return;
    }
    parkTime++;
    if (g_Stats.replayInd != shownReplay) {
        // A replay starts with the furniture as it was at the hit.
        shownReplay = g_Stats.replayInd;
        if (shownReplay != 0) {
            driftTime = plan.driftTime;
        }
        resetPieces();
        hide(hole);
        lightTime = -1;
        isInHouse = FALSE;
        hitTime = NO_HIT;
    }
    if (status == GAME_STATUS_AT_BAT && lastStatus != GAME_STATUS_AT_BAT) {
        // The next pitch: nobody is on the way anymore, and what broke comes down again from the night sky.
        letFieldersGo();
        hasCrushed = FALSE;
        for (i = 0; i < PIECE_COUNT; i++) {
            if (pieces[i].state == PIECE_STATE_BROKEN) {
                getDriftPlace(i, driftTime, &pieces[i].place);
                pieces[i].place.y += 45.0f;
                setState(&pieces[i], PIECE_STATE_RETURN);
            } else if (pieces[i].state != PIECE_STATE_DRIFT && pieces[i].state != PIECE_STATE_RETURN) {
                setState(&pieces[i], PIECE_STATE_RETURN);
            }
        }
        hide(hole);
        lightTime = -1;
        isInHouse = FALSE;
    }
    lastStatus = status;
    if (status != GAME_STATUS_LIVE_BALL) {
        stepPieces(); // else with the fielders, who can be slower
    }
    hide(eyes);
    if (!isHaunted()) {
        hide(doors[0]);
        hide(doors[1]);
        hide(lid);
    }
    for (i = 0; i < PIECE_COUNT; i++) {
        showPiece(i);
    }
    if (pieces[PIECE_WARDROBE].state == PIECE_STATE_BROKEN) {
        hide(doors[0]);
        hide(doors[1]);
    }
    if (pieces[PIECE_PIANO].state == PIECE_STATE_BROKEN) {
        hide(lid);
    }
    moveDebris();
    showLights();
    moveJet();
}

void mansion_updateBall(void) {
    BOOL isNewHit;

    if (!isHere()) {
        return;
    }
    isNewHit = g_Ball.framesSinceHit < hitTime;
    hitTime = g_Ball.framesSinceHit;
    if (isNewHit) {
        isInHouse = FALSE;
        hasCheered = FALSE;
        isCalledFair = FALSE;
        if (g_Stats.replayInd == 0) {
            plan.driftTime = driftTime;
            plan.kind = PLAN_KIND_NONE;
            if (isHaunted()) {
                makePlan();
            }
            plan.lower = plan.kind == PLAN_KIND_NONE ? aimAtDormer() : 0.0f;
        }
        g_Ball.physicsSubstruct.velocity.y -= plan.lower;
        isPlanDone = plan.kind == PLAN_KIND_NONE;
        if (!isPlanDone) {
            setState(&pieces[plan.piece], PIECE_STATE_WAKE);
        }
    }
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN && !hasCheered) {
        hasCheered = TRUE;
        jetTime = JET_FRAMES;
    }
    checkHouse();
    keepFair();
    if (!isHaunted() || isInHouse) {
        return;
    }
    if (!isPlanDone) {
        Piece* piece = &pieces[plan.piece];

        if (piece->state != PIECE_STATE_WAKE && piece->state != PIECE_STATE_FLY) {
            isPlanDone = TRUE;
        } else if (!isBallUntouched() || g_Ball.hitStadiumObjectInd != 0 || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
            // Somebody has it already, or it bounced off another piece: nothing falls on them.
            isPlanDone = TRUE;
            goHome(piece);
        } else if (plan.kind != PLAN_KIND_SLAM && g_Ball.framesSinceHit >= plan.time) {
            f32 x = g_Ball.ballPosition.x - plan.goal.x;
            f32 z = g_Ball.ballPosition.z - plan.goal.z;

            isPlanDone = TRUE;
            if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && getLength(x, z) < 3.0f) {
                if (plan.kind == PLAN_KIND_DENY) {
                    denyHomeRun(piece);
                } else {
                    liftBall(piece);
                }
                return;
            }
        }
    }
    if (g_Ball.ballState == BALL_STATE_HIT && g_Ball.fielderWBallIndex < 0) {
        bounceOffPieces();
    }
}

void mansion_moveFielders(void) {
    if (isHaunted() && g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL) {
        stepPieces();
    }
}

#if PARK_TEST
// A denied home run, a lucky one, a slam, and two hits into the mansion.
void mansion_aimTestHit(void) {
    static const f32 goals[TEST_HITS][4] = {
        { 30.0f, 3.0f, 112.0f, 190.0f }, { -20.0f, 0.2f, 96.0f, 200.0f }, { -28.0f, 0.2f, 74.0f, 190.0f }, { 50.0f, 8.5f, 86.0f, 115.0f }, { 60.0f, 14.0f, 86.0f, 190.0f },
    };
    static int next;

    if (!isHere() || !parkShow_isTestHit()) {
        return;
    }
    // A replay plays the hit again, and it has to go to the same place.
    if (g_Stats.replayInd == 0) {
        testTarget = next++ % TEST_HITS;
    }
    parkShow_aimTestHit(goals[testTarget][0], goals[testTarget][1], goals[testTarget][2], (int)goals[testTarget][3]);
}
#else
void mansion_aimTestHit(void) {
}
#endif

void mansion_load(void) {
    const char* names[PIECE_COUNT];
    int i, kind;

    parkTime = 0;
    driftTime = 0;
    shownReplay = 0;
    lastStatus = 0;
    hitTime = NO_HIT; // so that the first hit is a new one
    memset(&plan, 0, sizeof(plan));
    for (i = 0; i < PIECE_COUNT; i++) {
        names[i] = pieceInfos[i].name;
        pieces[i].model = parkShow_findModel(pieceInfos[i].name, 0);
        pieces[i].shadow = parkShow_findModel("haunt_shadow", i);
    }
    resetPieces();
    doors[0] = parkShow_findModel("wardrobe_left", 0);
    doors[1] = parkShow_findModel("wardrobe_right", 0);
    lid = parkShow_findModel("piano_lid", 0);
    eyes = parkShow_findModel("haunt_eyes", 0);
    hole = parkShow_findModel("hole", 0);
    ghostFurniture_load(names, PIECE_COUNT);
    ghostFurniture_addPart(PIECE_WARDROBE, "wardrobe_left");
    ghostFurniture_addPart(PIECE_WARDROBE, "wardrobe_right");
    ghostFurniture_addPart(PIECE_PIANO, "piano_lid");
    ghostFurniture_setEyes("haunt_eyes");
    for (kind = 0; kind < DEBRIS_KIND_COUNT; kind++) {
        for (i = 0; i < DEBRIS_EACH; i++) {
            debris[kind][i].model = parkShow_findModel(debrisNames[kind], i);
            debris[kind][i].frames = -1;
        }
    }
    lightCount = 0;
    for (i = 0; i < LIGHTS_MOST; i++) {
        lights[i] = parkShow_findModel("light", i);
        if (lights[i] == NULL) {
            break;
        }
        CTRLGetTranslation(lights[i], &lightPlaces[i].x, &lightPlaces[i].y, &lightPlaces[i].z);
        lightPlaces[i].y = HIDDEN_BELOW - lightPlaces[i].y;
        lightCount++;
    }
    lightTime = -1;
    jet = parkShow_findModel("jet", 0);
    jetTime = 0;
    if (jet != NULL) {
        CTRLGetTranslation(jet, &jetPlace.x, &jetPlace.y, &jetPlace.z);
        jetPlace.y = HIDDEN_BELOW - jetPlace.y;
    }
    isInHouse = FALSE;
    hasCheered = TRUE;
    parkShow_start(moveModels);
}
