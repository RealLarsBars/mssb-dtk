#include "game/mods/ballyard.h"
#include "game/ball/ball_physics.h"
#include "game/fielding/fielder.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/ballyard_config.h"
#include "game/mods/hazards_off.h"
#include "game/mods/park_show.h"
#include "game/mods/wind.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "main/effects/dust.h"
#include "main/mods/new_parks.h"
#include "main/system/sub.h"
#include "string.h"

// The ivy grows in the same places all the time, so that players can learn them: a ball that hits it drops dead, and one that hits
// the bricks between bounces far. The Toad with the headphones sits in the first row by the left field line, and sometimes takes
// a foul fly away from the fielder. It stays a foul. Three big electric fans in the outfield turn from side to side and blow at
// what is in front of them. They look toward the infield, so the ball bends or slows down but never gets carried to the wall. The
// places are y up; only the models have y down.

#define NO_HIT 0x7FFF

// The outfield wall from the right field pole to the left one, and which of the equal parts of it have thick ivy.
static const VecXZ wallCorners[] = {
    { 64.67f, 64.67f }, { 52.72f, 77.49f }, { 52.39f, 77.79f }, { 52.05f, 78.01f }, { 51.68f, 78.15f }, { 51.28f, 78.22f },
    { 50.87f, 78.20f }, { 50.44f, 78.10f }, { 50.21f, 78.02f }, { 49.77f, 77.92f }, { 49.35f, 77.90f }, { 48.95f, 77.95f },
    { 48.57f, 78.08f }, { 48.21f, 78.29f }, { 47.87f, 78.58f }, { 46.24f, 80.14f }, { 40.98f, 84.75f }, { 38.87f, 86.69f },
    { 37.10f, 88.46f }, { 33.29f, 92.47f }, { 31.50f, 94.23f }, { 29.51f, 95.96f }, { 27.51f, 97.45f }, { 25.90f, 98.48f },
    { 24.16f, 99.42f }, { 22.36f, 100.26f }, { 20.46f, 101.00f }, { 18.52f, 101.62f }, { 16.42f, 102.17f }, { 14.13f, 102.65f },
    { 11.73f, 103.04f }, { 8.50f, 103.37f }, { 5.50f, 103.41f }, { 2.52f, 103.18f }, { -0.43f, 102.66f }, { -3.48f, 101.82f },
    { -6.73f, 100.63f }, { -10.24f, 99.09f }, { -13.65f, 97.32f }, { -21.25f, 92.78f }, { -28.65f, 88.55f }, { -40.23f, 81.48f },
    { -44.52f, 79.00f }, { -44.79f, 78.87f }, { -45.06f, 78.79f }, { -45.34f, 78.77f }, { -45.60f, 78.80f }, { -45.87f, 78.89f },
    { -46.14f, 79.03f }, { -46.28f, 79.11f }, { -46.55f, 79.25f }, { -46.81f, 79.32f }, { -47.06f, 79.34f }, { -47.32f, 79.29f },
    { -47.57f, 79.18f }, { -47.81f, 79.02f }, { -65.04f, 65.04f },
};
static const u8 ivyPlaces[] = { 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 0, 1 };

#define WALL_SIDES (ARRAY_COUNT(wallCorners) - 1)

static f32 wallLength;

// The low wall by the left field line, from the pole to home. Its other side is out of the field.
#define POLE_X (-65.035f)
#define POLE_Z 65.035f
#define WAY_X 0.44775f
#define WAY_Z (-0.89416f)
#define FIELD_X 0.89416f
#define FIELD_Z 0.44775f

// The seat of the Toad: how far from the pole, how far behind the front of the wall, and how high.
#define SEAT_WAY 9.0f
#define SEAT_BACK (-0.9f)
#define SEAT_HEIGHT 1.85f
#define WALL_HEIGHT 1.5f
#define WALL_BACK (-0.15f) // where he stands on it
#define ARM_LENGTH 3.0f

typedef enum _FAN_STATE {
    FAN_STATE_SIT,
    FAN_STATE_RUN,
    FAN_STATE_LUNGE,
    FAN_STATE_STARE,
    FAN_STATE_SINK,
    FAN_STATE_GONE // until the next pitch
} FAN_STATE;

typedef struct _Listener {
    Control* model;
    u8 state;
    s16 frames; // in this state
    f32 way;    // along the wall
    f32 out;    // into the field
    f32 height;
    f32 lean;   // degrees, into the field
    f32 goal;   // where the ball comes down, along the wall
    f32 reach;  // and into the field
    s16 framesLeft;
} Listener;

// The big fans in the outfield, from right to left. facing: which way the air goes in the middle of a turn, in degrees as the
// models have them.
#define YARD_FAN_COUNT 3
typedef struct _YardFan {
    f32 x;
    f32 z;
    f32 facing;
} YardFan;

static const YardFan yardFans[YARD_FAN_COUNT] = {
    { 38.00f, 72.00f, 130.8f },
    { 0.00f, 91.00f, 90.0f },
    { -38.00f, 72.00f, 49.2f },
};

typedef struct _YardFanShow {
    Control* head;
    Control* blades;
    f32 spin;    // of the blades, in degrees
    f32 power;   // 0 while it stands still, 1 when it blows with all it has
    f32 turned;  // how far the head has turned after the ball, in degrees
    s16 busy;    // frames that they still go faster because of the ball
    s16 dizzy;   // frames left after a ball has hit it
    s16 rest;    // frames until it can hit the ball again
} YardFanShow;

static YardFanShow yardFanShows[YARD_FAN_COUNT];
static BOOL areFansAway; // without hazards, nothing stands in the field
static s16 blownTime;    // frames since a fan first moved the ball, or -1
static f32 bent;         // how much speed the fans have given a ball in the air
static f32 highest;      // how high the ball has been since the hit
static BOOL isTestOfWall; // a test hit that has to reach its goal, whatever the fans do
static BOOL isSwatted;   // the ball got into the blades, and flies as they sent it

#define GUST_COUNT 9 // as GUSTS in ballyard.py
static Control* gusts[GUST_COUNT];

static Listener fan;
static BOOL isFanAwake; // for this hit, and for its replay
static s16 hitTime;     // the ball's framesSinceHit when it was last looked at
static int parkTime;
static int shownReplay;
static u8 lastStatus;

#define LEAF_COUNT 10
#define LEAF_FRAMES 130

typedef struct _Leaf {
    Control* model;
    Vec place;
    Vec speed;
    s16 frames; // that are left, or -1
} Leaf;

static Leaf leaves[LEAF_COUNT];

#define FLAG_COUNT 3
static Control* flags[FLAG_COUNT];
static f32 flagTurn;

// The Toad who changes the slates by hand. The board is in the middle of the park and as wide as SCOREBOARD_WIDTH.
#define SCOREBOARD_WIDTH 31.0f
#define KEEPER_INNINGS 9
#define SLATE_MIDDLE(slate) ((148.0f + 27.0f * (f32)(slate) + 11.5f) / 512.0f - 0.5f)
#define KEEPER_FRAMES 260
#define KEEPER_REST 0.445f // of the board's width from its middle
#define KEEPER_STEP 0.006f // so far in a frame

static Control* keeper;
static Vec keeperPlace; // on the edge under the middle of the board
static s16 keeperTime;  // that is left
static s16 keeperX;
static f32 keeperWay;
static u8 keeperRow;
static s16 shownRuns[TEAMS_PER_GAME];

// Seven fans in a row, as CROWD_ROWS in ballyard.py.
#define YARD_FANS_PER_ROW 7
static const CrowdFan yardRows[CROWD_ROW_COUNT][YARD_FANS_PER_ROW] = {
    { { 0, FAN_KIND_WIDE_1, 0 },
      { 64, FAN_KIND_NARROW_2, 21 },
      { 96, FAN_KIND_NARROW_3, 52 },
      { 128, FAN_KIND_NARROW_1, 40 },
      { 160, FAN_KIND_NARROW_4, 3 },
      { 192, FAN_KIND_NARROW_3, 30 },
      { 224, FAN_KIND_NARROW_2, 11 } },
    { { 0, FAN_KIND_WIDE_2, 36 },
      { 64, FAN_KIND_NARROW_4, 58 },
      { 96, FAN_KIND_NARROW_2, 28 },
      { 128, FAN_KIND_NARROW_3, 5 },
      { 160, FAN_KIND_NARROW_1, 60 },
      { 192, FAN_KIND_NARROW_2, 45 },
      { 224, FAN_KIND_NARROW_4, 18 } },
    { { 0, FAN_KIND_WIDE_3, 15 },
      { 64, FAN_KIND_NARROW_3, 44 },
      { 96, FAN_KIND_NARROW_1, 12 },
      { 128, FAN_KIND_NARROW_4, 25 },
      { 160, FAN_KIND_NARROW_2, 55 },
      { 192, FAN_KIND_NARROW_4, 33 },
      { 224, FAN_KIND_NARROW_3, 9 } },
};

static BOOL isHere(void) {
    return newParks_isIn(STADIUM_TOADSWORTHS_BALLYARD);
}

static f32 absolute(f32 value) {
    return value < 0.0f ? -value : value;
}

static f32 clamp(f32 value, f32 least, f32 most) {
    return value < least ? least : value > most ? most : value;
}

static void hide(Control* model) {
    if (model != NULL) {
        CTRLSetTranslation(model, 0.0f, HIDDEN_Y, 0.0f);
    }
}

static void playAt(int id, const Vec* place) {
    playSoundEffectAtPosition(id, place->x, place->y, place->z);
}

// The outfield wall.

// Whether there is thick ivy where the ball has hit the wall. inward: the way from there into the field.
static BOOL findIvy(f32 x, f32 z, VecXZ* inward) {
    f32 nearest = 1000000.0f;
    f32 along = 0.0f;
    f32 start = 0.0f;
    int i, place;

    for (i = 0; i < WALL_SIDES; i++) {
        const VecXZ* corner = &wallCorners[i];
        f32 wayX = corner[1].x - corner[0].x;
        f32 wayZ = corner[1].z - corner[0].z;
        f32 length = dolsqrtf2(wayX * wayX + wayZ * wayZ);
        f32 way, offX, offZ, distance;

        wayX /= length;
        wayZ /= length;
        way = clamp((x - corner->x) * wayX + (z - corner->z) * wayZ, 0.0f, length);
        offX = x - corner->x - way * wayX;
        offZ = z - corner->z - way * wayZ;
        distance = offX * offX + offZ * offZ;
        if (distance < nearest) {
            nearest = distance;
            along = start + way;
            inward->x = wayZ == 0.0f ? 0.0f : -wayZ;
            inward->z = wayX;
        }
        start += length;
    }
    // The wall goes from right to left, so the field is on the left of its way.
    place = along / wallLength * (f32)ARRAY_COUNT(ivyPlaces);
    if (place >= ARRAY_COUNT(ivyPlaces)) {
        place = ARRAY_COUNT(ivyPlaces) - 1;
    }
    return ivyPlaces[place];
}

static void measureWall(void) {
    int i;

    wallLength = 0.0f;
    for (i = 0; i < WALL_SIDES; i++) {
        f32 x = wallCorners[i + 1].x - wallCorners[i].x;
        f32 z = wallCorners[i + 1].z - wallCorners[i].z;

        wallLength += dolsqrtf2(x * x + z * z);
    }
}

static void shakeLeaves(const Vec* place, const VecXZ* inward) {
    int i;

    for (i = 0; i < LEAF_COUNT; i++) {
        Leaf* leaf = &leaves[i];
        f32 side = (f32)i / (f32)(LEAF_COUNT - 1) - 0.5f;
        f32 out = 0.025f + 0.017f * (f32)(i * 7 % 5); // so that they don't land in a row

        leaf->place.x = place->x + 1.4f * side * inward->z;
        leaf->place.y = place->y + 0.25f * (f32)(i * 7 % 5) - 0.3f;
        leaf->place.z = place->z - 1.4f * side * inward->x;
        leaf->speed.x = out * inward->x + 0.07f * side * inward->z;
        leaf->speed.y = 0.03f + 0.012f * (f32)(i * 3 % 4);
        leaf->speed.z = out * inward->z - 0.07f * side * inward->x;
        leaf->frames = LEAF_FRAMES;
    }
}

static void moveLeaves(void) {
    int i;

    for (i = 0; i < LEAF_COUNT; i++) {
        Leaf* leaf = &leaves[i];
        int time = parkTime + 23 * i;

        if (leaf->model == NULL || leaf->frames < 0) {
            continue;
        }
        if (leaf->frames-- == 0) {
            hide(leaf->model);
            continue;
        }
        // They slow down and swing on their way to the ground.
        leaf->speed.x *= 0.96f;
        leaf->speed.y = 0.94f * leaf->speed.y - 0.0022f;
        leaf->speed.z *= 0.96f;
        leaf->place.x += leaf->speed.x + 0.012f * parkShow_sway(time, 47);
        leaf->place.y += leaf->speed.y;
        leaf->place.z += leaf->speed.z;
        if (leaf->place.y < 0.06f) {
            leaf->place.y = 0.06f;
            CTRLSetRotation(leaf->model, 80.0f, (f32)(40 * i), 0.0f);
        } else {
            CTRLSetRotation(leaf->model, 60.0f * parkShow_sway(time, 47), (f32)(40 * i + 3 * time % 360), 45.0f * parkShow_sway(time, 61));
        }
        CTRLSetTranslation(leaf->model, leaf->place.x, -leaf->place.y, leaf->place.z);
    }
}

// The big fans.

// The way that its air goes: x and z, and how many degrees that is for the model.
static f32 getFacing(int i, VecXZ* way) {
    f32 facing = yardFans[i].facing + yardFanShows[i].turned;

    getComponentsFromRad(facing / TO_DEGREES, &way->x, &way->z);
    way->z = -way->z;
    return facing;
}

static BOOL isLiveHit(void) {
    return g_Ball.ballState == BALL_STATE_HIT && g_Ball.fielderWBallIndex < 0 && g_Ball.deadBallReason == DEAD_BALL_REASON_NONE &&
           g_Ball.hitStadiumObjectInd == 0;
}

// How far to turn from where a head looks, so that it looks at the ball: -180 to 180 degrees.
static f32 getTurnToBall(int i) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    f32 x = ball->x - yardFans[i].x;
    f32 z = ball->z - yardFans[i].z;
    VecXZ way;

    getFacing(i, &way);
    return TO_DEGREES * game_atan2(x * way.x + z * way.z, x * way.z - z * way.x); // cosine first
}

static void approach(f32* value, f32 goal, f32 step) {
    if (*value < goal - step) {
        *value += step;
    } else if (*value > goal + step) {
        *value -= step;
    } else {
        *value = goal;
    }
}

// The fans stand still until a hit comes near. Then they start, and turn after the ball. Every hit finds them the same, so a replay does too.
static void runYardFans(BOOL isBallLive) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    int i;

    for (i = 0; i < YARD_FAN_COUNT; i++) {
        YardFanShow* show = &yardFanShows[i];
        f32 x = ball->x - yardFans[i].x;
        f32 z = ball->z - yardFans[i].z;

        if (isBallLive && x * x + z * z < YARD_FAN_SIGHT * YARD_FAN_SIGHT && ball->y < YARD_FAN_SIGHT_HEIGHT) {
            approach(&show->power, 1.0f, 1.0f / YARD_FAN_START_FRAMES);
            approach(&show->turned, clamp(show->turned + getTurnToBall(i), -YARD_FAN_SWEEP, YARD_FAN_SWEEP), YARD_FAN_TURN_SPEED);
        } else {
            approach(&show->power, 0.0f, 1.0f / YARD_FAN_STOP_FRAMES);
            approach(&show->turned, 0.0f, YARD_FAN_RETURN_SPEED);
        }
    }
}

// The air doesn't throw the ball: it only brings it closer to its own speed, which gets less with the distance.
static void blowBall(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    BOOL isOnGround = g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR;
    int i;

    if (ball->y > highest) {
        highest = ball->y;
    }
    for (i = 0; i < YARD_FAN_COUNT; i++) {
        f32 x = ball->x - yardFans[i].x;
        f32 z = ball->z - yardFans[i].z;
        f32 along, across, toward, share, pull, missing;
        VecXZ way;

        getFacing(i, &way);
        along = x * way.x + z * way.z;
        across = x * way.z - z * way.x;
        if (yardFanShows[i].dizzy > 0 || along < 0.0f || along > YARD_FAN_REACH ||
            absolute(across) > YARD_FAN_WIDTH + YARD_FAN_SPREAD * along || ball->y > YARD_FAN_TOP + YARD_FAN_SPREAD * along) {
            continue;
        }
        // A ball on its way right into the blades gets there.
        toward = -(speed->x * way.x + speed->z * way.z);
        if (toward > 0.0f && along < SWAT_FRAMES_AHEAD * toward) {
            f32 frames = along / toward;
            f32 side = across + frames * (speed->x * way.z - speed->z * way.x);
            f32 up = ball->y + frames * (speed->y - 0.5f * frames * g_Ball.physicsSubstruct.gravity) - YARD_FAN_HEIGHT;

            if (side * side + up * up < YARD_FAN_RADIUS * YARD_FAN_RADIUS) {
                continue;
            }
        }
        share = 1.0f - along / YARD_FAN_REACH;
        pull = isOnGround ? YARD_FAN_PULL_GROUND : speed->y > 0.0f ? YARD_FAN_PULL_RISING : YARD_FAN_PULL;
        missing = YARD_FAN_WIND * (0.3f + 0.7f * share) * (isOnGround ? YARD_FAN_ON_GROUND : 1.0f) - speed->x * way.x - speed->z * way.z;
        // A fair fly stays fair: near a line, nothing pushes it over.
        if (missing > 0.0f && ball->z - absolute(ball->x) < YARD_FAN_LINE_ROOM && way.z + (ball->x > 0.0f ? -way.x : way.x) < 0.0f) {
            missing = 0.0f;
        }
        if (missing > 0.0f) {
            f32 push = pull * missing * yardFanShows[i].power;

            if (!isOnGround) {
                // A fly bends and goes on. It never stops in the air, hangs there or turns around.
                // A low liner may take more: it lands a moment later anyway.
                BOOL isLow = highest < YARD_FAN_LOW;

                push = clamp(push, 0.0f, MAX((isLow ? YARD_FAN_BEND_LOW : YARD_FAN_BEND_MOST) - bent, 0.0f));
                if (toward > 0.0f) {
                    push = clamp(push, 0.0f, toward * (isLow ? YARD_FAN_BRAKE_LOW : YARD_FAN_BRAKE));
                }
                bent += push;
            }
            speed->x += push * way.x;
            speed->z += push * way.z;
            if (blownTime < 0) {
                blownTime = 0;
            }
        }
        yardFanShows[i].busy = YARD_FAN_BUSY_FRAMES;
    }
}

// The blades hit the ball back into the air, and the fan gets dizzy. Off the top it hops forward, and off the back it only bounces.
// The game takes it for a ball that has hit a wall, so it is alive and no out anymore.
static void hitYardFans(void) {
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    int i;

    for (i = 0; i < YARD_FAN_COUNT; i++) {
        YardFanShow* show = &yardFanShows[i];
        f32 x = ball->x - yardFans[i].x;
        f32 z = ball->z - yardFans[i].z;
        f32 along, across, up, toward;
        BOOL isInCage, isOnTop;
        VecXZ way;
        Vec to, dust, flight;

        if (show->rest > 0) {
            show->rest--;
            continue;
        }
        getFacing(i, &way);
        along = x * way.x + z * way.z;
        across = x * way.z - z * way.x;
        up = ball->y - YARD_FAN_HEIGHT;
        isInCage = along > -YARD_FAN_BACK && along < YARD_FAN_FRONT && across * across + up * up < YARD_FAN_RADIUS * YARD_FAN_RADIUS;
        if (!isInCage && (ball->y > YARD_FAN_FOOT_HEIGHT || x * x + z * z > YARD_FAN_FOOT * YARD_FAN_FOOT)) {
            continue;
        }
        toward = speed->x * way.x + speed->z * way.z;
        isOnTop = isInCage && up > 0.75f * YARD_FAN_RADIUS && speed->y < 0.0f;
        dust = *ball;
        dust.y = -dust.y; // y is down for the particles
        fairOrFoulBall(BALL_COLLISION_TYPE_UNCLIMBABLE_WALL);
        g_FieldingLogic.fieldersNeedReassignInd = 1; // it isn't where they expected it
        show->rest = YARD_FAN_REST_FRAMES;
        if (isInCage && (isOnTop || toward < -SWAT_LEAST_SPEED)) {
            to.x = yardFans[i].x + (isOnTop ? HOP_DISTANCE : SWAT_DISTANCE) * way.x;
            to.y = 0.2f;
            to.z = yardFans[i].z + (isOnTop ? HOP_DISTANCE : SWAT_DISTANCE) * way.z;
            parkShow_getThrow(ball, &to, isOnTop ? HOP_FRAMES : SWAT_FRAMES, &flight);
            speed->x = flight.x;
            speed->y = flight.y;
            speed->z = flight.z;
            show->dizzy = YARD_FAN_DIZZY_FRAMES;
            isSwatted = TRUE;
            blownTime = 0;
            spawnDust(&dust);
            playAt(isOnTop ? SFX_WALL_HIT_YOSHI_PARK : SFX_BAT_CONTACT_NICE, ball);
        } else {
            // Away from the foot or from the motor, whichever side that is.
            f32 length = dolsqrtf2(x * x + z * z);

            if (length > 0.01f) {
                f32 push = dolsqrtf2(speed->x * speed->x + speed->z * speed->z) + 0.03f;

                speed->x = push * x / length;
                speed->z = push * z / length;
            }
            if (isInCage && toward > SWAT_LEAST_SPEED) {
                show->dizzy = YARD_FAN_DIZZY_FRAMES / 2;
                spawnDust(&dust);
            }
        }
        return;
    }
}

// The players run around the fans: whoever gets too close slides along a circle.
void ballyard_moveFielders(void) {
    int i, j;

    if (!isHere() || mods_areHazardsOff()) {
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        InMemFielder* fielder = &g_Fielders[i];

        for (j = 0; j < YARD_FAN_COUNT; j++) {
            f32 x = fielder->pos.x - yardFans[j].x;
            f32 z = fielder->pos.z - yardFans[j].z;
            f32 distance = dolsqrtf2(x * x + z * z);
            f32 side, turn;

            if (distance >= YARD_FAN_ROOM || distance < 0.01f) {
                continue;
            }
            x /= distance;
            z /= distance;
            // To the side that the player already leans to, and to one of them after running straight at it.
            side = fielder->velocityX * z - fielder->velocityZ * x;
            turn = fielder->velocityX * x + fielder->velocityZ * z < 0.0f ? (YARD_FAN_ROOM - distance) * (side < 0.0f ? -1.0f : 1.0f) : 0.0f;
            fielder->pos.x = yardFans[j].x + YARD_FAN_ROOM * x + turn * z;
            fielder->pos.z = yardFans[j].z + YARD_FAN_ROOM * z - turn * x;
        }
    }
}

static void moveYardFans(void) {
    int i;

    if (areFansAway) {
        return;
    }
    if (!isLiveHit()) {
        runYardFans(FALSE);
    }
    for (i = 0; i < YARD_FAN_COUNT; i++) {
        YardFanShow* show = &yardFanShows[i];
        VecXZ way;
        f32 facing = getFacing(i, &way);
        f32 tilt = -4.0f; // up a little
        f32 speed = YARD_FAN_SPIN * show->power;
        Quaternion turn;

        if (show->busy > 0) {
            show->busy--;
        }
        if (show->dizzy > 0) {
            // The head whirls around, slower and slower, while the blades stutter.
            f32 left = (f32)--show->dizzy / (f32)YARD_FAN_DIZZY_FRAMES;

            facing += 1080.0f * left * left * left;
            tilt += 22.0f * left * parkShow_sway(show->dizzy, 34);
            speed = YARD_FAN_SPIN * (1.0f + parkShow_sway(show->dizzy, 26));
        }
        show->spin += speed;
        if (show->spin >= 360.0f) {
            show->spin -= 360.0f;
        }
        if (show->head != NULL && show->blades != NULL) {
            parkShow_makeTurn(0.0f, tilt, facing, &turn);
            CTRLSetQuat(show->head, turn.x, turn.y, turn.z, turn.w);
            parkShow_makeTurn(show->spin, tilt, facing, &turn);
            CTRLSetQuat(show->blades, turn.x, turn.y, turn.z, turn.w);
        }
    }
    // Streaks of air show where it goes.
    for (i = 0; i < GUST_COUNT; i++) {
        int number = i % YARD_FAN_COUNT;
        int time = (parkTime + i * GUST_FRAMES / GUST_COUNT) % GUST_FRAMES;
        f32 share = (f32)time / (f32)GUST_FRAMES;
        f32 distance = 2.0f + (GUST_REACH - 2.0f) * share;
        f32 side = (f32)(i / YARD_FAN_COUNT - 1) * (0.7f + 0.09f * distance) + 0.3f * parkShow_sway(time, 50);
        f32 size = 4.0f * share * (1.0f - share) * yardFanShows[number].power;
        VecXZ way;
        f32 facing;

        if (gusts[i] == NULL) {
            continue;
        }
        if (yardFanShows[number].dizzy > 0 || yardFanShows[number].power < 0.2f || time < 2) {
            hide(gusts[i]);
            continue;
        }
        facing = getFacing(number, &way);
        if (yardFanShows[number].busy == YARD_FAN_BUSY_FRAMES - 1) {
            // Around a ball that it blows at, so that one sees why the ball turns.
            const Vec* ball = (const Vec*)&g_Ball.ballPosition;
            int row = i / YARD_FAN_COUNT;

            time = (parkTime * 2 + 14 * row) % 42;
            share = (f32)time / 42.0f;
            size = 5.2f * share * (1.0f - share);
            distance = 9.0f * share - 4.5f;
            side = 0.8f * (f32)(row - 1);
            CTRLSetTranslation(gusts[i], ball->x + distance * way.x + side * way.z, -(ball->y + (row == 1 ? 0.6f : -0.2f)),
                               ball->z + distance * way.z - side * way.x);
            CTRLSetScale(gusts[i], 0.5f + 0.7f * size, 1.6f * size, 1.6f * size);
        } else {
            CTRLSetTranslation(gusts[i], yardFans[number].x + distance * way.x + side * way.z,
                               -(1.6f + 1.7f * (f32)(i / YARD_FAN_COUNT) + 0.5f * parkShow_sway(time + 40 * i, 90) + 0.04f * distance),
                               yardFans[number].z + distance * way.z - side * way.x);
            CTRLSetScale(gusts[i], 0.4f + 0.9f * size, 1.4f * size, 1.4f * size);
        }
        CTRLSetRotation(gusts[i], 0.0f, facing, 0.0f);
    }
}

void ballyard_hitWall(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    VecXZ inward;

    // Only a ball off the bat. A wild throw bounces as in every park.
    if (!isHere() || mods_areHazardsOff() || g_Ball.ballState != BALL_STATE_HIT || g_Ball.fielderWBallIndex >= 0) {
        return;
    }
    if (findIvy(ball->x, ball->z, &inward)) {
        f32 away;

        speed->x *= IVY_KEPT;
        speed->z *= IVY_KEPT;
        if (speed->y > 0.0f) {
            speed->y = 0.0f;
        }
        away = speed->x * inward.x + speed->z * inward.z;
        if (away < IVY_PUSH) {
            speed->x += (IVY_PUSH - away) * inward.x;
            speed->z += (IVY_PUSH - away) * inward.z;
        }
        shakeLeaves(ball, &inward);
    } else {
        Vec dust = *ball;

        speed->x *= BRICK_KEPT;
        speed->z *= BRICK_KEPT;
        if (speed->y > 0.0f) {
            speed->y *= BRICK_KEPT_UP;
        }
        dust.y = -dust.y; // y is down for the particles
        spawnDust(&dust);
    }
    g_FieldingLogic.fieldersNeedReassignInd = 1; // it isn't where they expected it
}

// The Toad with the headphones.

static void getFanPlace(f32 way, f32 out, f32 height, Vec* place) {
    place->x = POLE_X + way * WAY_X + out * FIELD_X;
    place->y = height;
    place->z = POLE_Z + way * WAY_Z + out * FIELD_Z;
}

static void setFanState(int state) {
    fan.state = state;
    fan.frames = 0;
}

static void sitDown(void) {
    fan.way = SEAT_WAY;
    fan.out = SEAT_BACK;
    fan.height = SEAT_HEIGHT;
    fan.lean = 0.0f;
    setFanState(FAN_STATE_SIT);
}

static BOOL isFoulFly(void) {
    return g_Ball.ballState == BALL_STATE_HIT && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR &&
           g_Ball.numFieldersWhoHandledBallDuringPlay == 0 && g_Ball.fielderWBallIndex < 0 &&
           g_Ball.deadBallReason == DEAD_BALL_REASON_NONE && g_Ball.hitStadiumObjectInd == 0;
}

// Follows the ball to where it comes down to his hands. FALSE if that is out of his reach.
static BOOL findFoulFly(void) {
    Vec place = *(const Vec*)&g_Ball.ballPosition;
    Vec speed = *(const Vec*)&g_Ball.physicsSubstruct.velocity;
    f32 air = parkShow_getAirFactor();
    f32 x, z;
    int i;

    for (i = 0; i < 400; i++) {
        if (speed.y < 0.0f && place.y <= FAN_HAND_HEIGHT) {
            break;
        }
        speed.x = speed.x * air + g_Ball.physicsSubstruct.acceleration.x;
        speed.y = (speed.y - g_Ball.physicsSubstruct.gravity) * air + g_Ball.physicsSubstruct.acceleration.y;
        speed.z = speed.z * air + g_Ball.physicsSubstruct.acceleration.z;
        place.x += speed.x;
        place.y += speed.y;
        place.z += speed.z;
    }
    if (place.x + place.z > -1.414f * FAN_FOUL_ROOM) {
        return FALSE; // fair
    }
    x = place.x - POLE_X;
    z = place.z - POLE_Z;
    fan.goal = x * WAY_X + z * WAY_Z;
    fan.reach = x * FIELD_X + z * FIELD_Z;
    fan.framesLeft = i;
    return fan.goal >= FAN_WAY_FIRST && fan.goal <= FAN_WAY_LAST && fan.reach >= -FAN_REACH_BACK && fan.reach <= FAN_REACH;
}

static int getFramesToGoal(void) {
    return absolute(fan.goal - SEAT_WAY) / FAN_RUN_SPEED + (f32)(FAN_JUMP_FRAMES + FAN_LUNGE_FRAMES);
}

static void knockBall(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    Vec to, speed;

    getFanPlace(fan.way + KNOCK_ALONG, -KNOCK_BACK, KNOCK_HEIGHT, &to);
    chompCollision_processStarHitVariables();
    g_Ball.wallClearanceLevel = WALL_CLEARANCE_NONE;
    g_FieldingLogic.fieldersNeedReassignInd = 1;
    parkShow_getThrow(ball, &to, KNOCK_FRAMES, &speed);
    g_Ball.physicsSubstruct.velocity.x = speed.x;
    g_Ball.physicsSubstruct.velocity.y = speed.y;
    g_Ball.physicsSubstruct.velocity.z = speed.z;
    playAt(SFX_SWING_SLAP, ball);
    playAt(SFX_BOBBLE, ball);
}

static void ruin(void) {
    if (fan.state != FAN_STATE_RUN && fan.state != FAN_STATE_LUNGE) {
        return;
    }
    if (!isFoulFly() || !findFoulFly()) {
        // Somebody was faster.
        setFanState(FAN_STATE_STARE);
        return;
    }
    if (fan.framesLeft == 0) {
        if (absolute(fan.way - fan.goal) < 1.0f) {
            knockBall();
        }
        setFanState(FAN_STATE_STARE);
    } else if (fan.state == FAN_STATE_RUN && fan.framesLeft <= FAN_LUNGE_FRAMES) {
        setFanState(FAN_STATE_LUNGE);
    }
}

void ballyard_updateBall(void) {
    BOOL isNewHit;

    if (!isHere()) {
        return;
    }
    isNewHit = g_Ball.framesSinceHit < hitTime;
    hitTime = g_Ball.framesSinceHit;
    if (isNewHit) {
        int i;

        for (i = 0; i < YARD_FAN_COUNT; i++) {
            yardFanShows[i].dizzy = 0;
            yardFanShows[i].rest = 0;
            yardFanShows[i].power = 0.0f;
            yardFanShows[i].turned = 0.0f;
        }
        isSwatted = FALSE;
        blownTime = -1;
        bent = 0.0f;
        highest = 0.0f;
        if (g_Stats.replayInd == 0) {
            isFanAwake = !mods_areHazardsOff() && isFoulFly() && findFoulFly() && fan.framesLeft >= getFramesToGoal() &&
                         (PARK_TEST || RandomInt_Game(100) < FAN_CHANCE);
        }
        sitDown();
        if (isFanAwake) {
            findFoulFly();
            setFanState(FAN_STATE_RUN);
        }
    }
    ruin();
    if (!mods_areHazardsOff()) {
        if (isLiveHit()) {
            runYardFans(TRUE);
            if (!isSwatted && !isTestOfWall && g_Ball.currentStarSwing == CAPTAIN_STAR_TYPE_NONE) {
                blowBall();
            }
            hitYardFans();
            // The computer's fielders go to where a ball was going to land, and wait there. Whoever plays himself sees the ball.
            if (blownTime >= 0 && ++blownTime % YARD_FAN_LOOK_FRAMES == 0 && g_GameLogic.fieldingAIInd[g_GameLogic.fieldingTeamIsHome]) {
                g_FieldingLogic.fieldersNeedReassignInd = 1;
            }
        }
    }
}

// Turns a flat model toward the camera, and leans it into the field as far as that shows from there.
static void showFlat(Control* model, const Vec* place, f32 lean, f32 height) {
    const camera_803c639c_s* camera = getDrawCamera(0);
    f32 x = place->x - camera->eye.x;
    f32 z = place->z - camera->eye.z;
    f32 length = dolsqrtf2(x * x + z * z);
    Quaternion turn;

    if (model == NULL || length < 0.1f) {
        return;
    }
    // Its right side points along (z, -x).
    parkShow_makeTurn(0.0f, lean * (FIELD_X * z - FIELD_Z * x) / length, game_atan2(z, x) * TO_DEGREES, &turn);
    CTRLSetTranslation(model, place->x, -place->y, place->z);
    CTRLSetQuat(model, turn.x, turn.y, turn.z, turn.w);
    CTRLSetScale(model, 1.0f, height, 1.0f);
}

static void moveFan(void) {
    f32 height = 1.0f;
    f32 lean, hop = 0.0f;
    Vec place;

    fan.frames++;
    lean = fan.lean;
    switch (fan.state) {
    case FAN_STATE_SIT:
        // He nods to his music, whatever the others do.
        lean = 7.0f * parkShow_sway(parkTime, 64);
        height = 1.0f + 0.035f * parkShow_sway(parkTime, 32);
        break;
    case FAN_STATE_RUN:
        approach(&fan.out, WALL_BACK, 0.06f);
        approach(&fan.height, WALL_HEIGHT, 0.03f);
        if (fan.frames < FAN_JUMP_FRAMES) {
            hop = 0.9f * (1.0f - (f32)fan.frames / (f32)FAN_JUMP_FRAMES) * (4.0f * (f32)fan.frames / (f32)FAN_JUMP_FRAMES);
        } else {
            approach(&fan.way, fan.goal, FAN_RUN_SPEED);
            if (fan.way != fan.goal) {
                hop = 0.28f * absolute(parkShow_sway(parkTime, 22));
                lean = 9.0f * parkShow_sway(parkTime, 22);
            }
        }
        break;
    case FAN_STATE_LUNGE: {
        f32 share = clamp((f32)fan.frames / (f32)FAN_LUNGE_FRAMES, 0.0f, 1.0f);
        f32 angle = game_atan2(FAN_HAND_HEIGHT - WALL_HEIGHT, fan.reach - WALL_BACK) * TO_DEGREES;

        approach(&fan.way, fan.goal, FAN_RUN_SPEED);
        fan.height = WALL_HEIGHT;
        fan.lean = lean = share * share * clamp(angle, -15.0f, FAN_LEAN_MOST);
        height = 1.0f + 0.1f * share;
        break;
    }
    case FAN_STATE_STARE:
        // He straightens up slowly, and looks around.
        fan.lean = lean = 0.93f * fan.lean;
        if (fan.frames > FAN_STARE_FRAMES / 2) {
            lean += 5.0f * parkShow_sway(fan.frames, 9);
        }
        if (fan.frames >= FAN_STARE_FRAMES) {
            setFanState(FAN_STATE_SINK);
        }
        break;
    case FAN_STATE_SINK:
        // Down behind the wall.
        approach(&fan.out, SEAT_BACK, 0.06f);
        fan.height -= 3.2f / (f32)FAN_SINK_FRAMES;
        if (fan.frames >= FAN_SINK_FRAMES) {
            setFanState(FAN_STATE_GONE);
        }
        break;
    default:
        hide(fan.model);
        return;
    }
    getFanPlace(fan.way, fan.out, fan.height + hop, &place);
    showFlat(fan.model, &place, lean, height);
}

// The board and the flags.

static void moveKeeper(void) {
    int team;
    f32 goal, away;
    Vec place;

    if (keeper == NULL) {
        return;
    }
    if (g_GameLogic.gameStatus != GAME_STATUS_HOMERUN_END && g_GameLogic.gameStatus != GAME_STATUS_HOMERUN_LAP) {
        // As the board, he waits while a home run is celebrated.
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            if (g_Scores.scores[team].total != shownRuns[team]) {
                if (g_Scores.scores[team].total > shownRuns[team]) {
                    keeperTime = KEEPER_FRAMES;
                    keeperRow = team;
                    keeperX = (g_Scores.Inning - 1) % KEEPER_INNINGS;
                }
                shownRuns[team] = g_Scores.scores[team].total;
            }
        }
    }
    // He stands at the end of the ledge, and runs over to the slate when a run comes in.
    goal = KEEPER_REST;
    if (keeperTime > 0) {
        keeperTime--;
        goal = SLATE_MIDDLE(keeperX);
    }
    away = goal - keeperWay;
    keeperWay = absolute(away) <= KEEPER_STEP ? goal : keeperWay + (away > 0.0f ? KEEPER_STEP : -KEEPER_STEP);
    place = keeperPlace;
    place.x += SCOREBOARD_WIDTH * keeperWay;
    if (keeperWay != goal) {
        place.y += 0.18f * absolute(parkShow_sway(parkTime, 24)); // his steps
    } else if (keeperTime > 0) {
        place.y += (keeperRow == 0 ? 1.7f : 0.6f) * absolute(parkShow_sway(keeperTime, 50)); // up to the slate
    } else if (parkTime % 400 < 40) {
        place.y += 0.25f * absolute(parkShow_sway(parkTime % 400, 40));
    }
    showFlat(keeper, &place, 0.0f, 1.0f);
}

// They show the wind if there is any, and else hang about in a light breeze.
static void moveFlags(void) {
    Wind wind;
    f32 goal, difference;
    int i;

    mods_getWind(&wind);
    goal = 25.0f + 20.0f * parkShow_sway(parkTime, 1500);
    if (wind.mph != 0) {
        goal = game_atan2(wind.towardsX, -wind.towardsZ) * TO_DEGREES;
    }
    difference = goal - flagTurn;
    while (difference > 180.0f) {
        difference -= 360.0f;
    }
    while (difference < -180.0f) {
        difference += 360.0f;
    }
    flagTurn += 0.03f * difference;
    for (i = 0; i < FLAG_COUNT; i++) {
        if (flags[i] != NULL) {
            int time = (1 + wind.mph / 10) * parkTime + 31 * i;

            CTRLSetRotation(flags[i], 0.0f, flagTurn + 9.0f * parkShow_sway(time, 70) + 4.0f * parkShow_sway(time, 29),
                            (wind.mph == 0 ? 14.0f : 4.0f) + 3.0f * parkShow_sway(time, 53));
        }
    }
}

static void moveModels(StadiumObject* object) {
    int status = g_GameLogic.gameStatus;

    if (status == GAME_STATUS_PAUSED) {
        return;
    }
    parkTime++;
    if (g_Stats.replayInd != shownReplay) {
        shownReplay = g_Stats.replayInd;
        sitDown();
        hitTime = NO_HIT;
    }
    if (status == GAME_STATUS_AT_BAT && lastStatus != GAME_STATUS_AT_BAT && fan.state != FAN_STATE_SIT) {
        sitDown();
    }
    lastStatus = status;
    moveFan();
    moveYardFans();
    moveLeaves();
    moveKeeper();
    moveFlags();
}

#if PARK_TEST
#define TEST_HITS 9

// The blades of the left fan, the top of the right one, a fly through the air of the middle one, then ivy, bricks, a foul for the Toad, the basket, ivy in the left field corner and a home run onto the bleachers.
void ballyard_aimTestHit(void) {
    static const f32 goals[TEST_HITS][4] = {
        { -38.0f, 2.6f, 72.0f, 85.0f },  { 38.0f, 4.5f, 72.0f, 160.0f },  { 3.0f, 0.2f, 84.0f, 190.0f },
        { -9.0f, 1.6f, 102.0f, 120.0f }, { 25.5f, 1.6f, 98.4f, 120.0f },  { -56.5f, 1.6f, 52.0f, 230.0f },
        { 37.1f, 4.4f, 88.4f, 130.0f },  { -54.0f, 1.4f, 78.0f, 110.0f }, { 30.0f, 7.0f, 100.0f, 200.0f },
    };
    static int next;
    static int target;

    isTestOfWall = FALSE;
    if (!isHere() || !parkShow_isTestHit()) {
        return;
    }
    // A replay plays the hit again, and it has to go to the same place.
    if (g_Stats.replayInd == 0) {
        target = next++ % TEST_HITS;
    }
    isTestOfWall = target >= 3; // after the fans
    parkShow_aimTestHit(goals[target][0], goals[target][1], goals[target][2], (int)goals[target][3]);
}
#else
void ballyard_aimTestHit(void) {
}
#endif

void ballyard_load(void) {
    int i;

    parkTime = 0;
    shownReplay = 0;
    lastStatus = 0;
    hitTime = NO_HIT; // so that the first hit is a new one
    isFanAwake = FALSE;
    measureWall();
    fan.model = parkShow_findModel("headphones", 0);
    sitDown();
    for (i = 0; i < LEAF_COUNT; i++) {
        leaves[i].model = parkShow_findModel("leaf", i);
        leaves[i].frames = -1;
        hide(leaves[i].model);
    }
    areFansAway = mods_areHazardsOff();
    memset(yardFanShows, 0, sizeof(yardFanShows));
    for (i = 0; i < YARD_FAN_COUNT; i++) {
        yardFanShows[i].head = parkShow_findModel("yard_fan_head", i);
        yardFanShows[i].blades = parkShow_findModel("yard_fan_blades", i);
        if (areFansAway) {
            hide(yardFanShows[i].head);
            hide(yardFanShows[i].blades);
            hide(parkShow_findModel("yard_fan_foot", i));
        }
    }
    for (i = 0; i < GUST_COUNT; i++) {
        gusts[i] = parkShow_findModel("gust", i);
        hide(gusts[i]);
    }
    isSwatted = FALSE;
    blownTime = -1;
    for (i = 0; i < FLAG_COUNT; i++) {
        flags[i] = parkShow_findModel("flag", i);
    }
    flagTurn = 25.0f;
    keeper = parkShow_findModel("keeper", 0);
    if (keeper != NULL) {
        CTRLGetTranslation(keeper, &keeperPlace.x, &keeperPlace.y, &keeperPlace.z);
        keeperPlace.y = -keeperPlace.y;
    }
    keeperTime = 0;
    keeperWay = KEEPER_REST;
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        shownRuns[i] = g_Scores.scores[i].total;
    }
    parkShow_start(moveModels);
    parkShow_setCrowd(&yardRows[0][0], YARD_FANS_PER_ROW);
}
