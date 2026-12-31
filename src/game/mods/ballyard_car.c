#include "game/mods/ballyard_car.h"
#include "game/ball/ball_physics.h"
#include "game/fielding/fielder.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/ballyard_config.h"
#include "game/mods/hazards_off.h"
#include "game/mods/park_show.h"
#include "game/replay/replay_inputs.h"
#include "main/effects/dust.h"
#include "main/team_management/character_tables.h"
#include "main/mods/car_horn.h"
#include "main/system/sub.h"

// The way of the car, a closed line: up the wall, a turn, back in the same lane, and a turn. ballyard.py prints it. Its place on
// it is counted in these points.
static const VecXZ lane[] = {
    { -15.86f, 92.95f }, { -18.43f, 91.45f }, { -21.01f, 89.95f }, { -23.59f, 88.44f }, { -26.16f, 86.94f }, { -28.73f, 85.42f },
    { -31.28f, 83.88f }, { -33.83f, 82.34f }, { -36.38f, 80.79f }, { -38.93f, 79.24f }, { -41.01f, 77.18f }, { -41.29f, 74.28f },
    { -39.60f, 71.90f }, { -36.76f, 71.19f }, { -34.16f, 72.51f }, { -33.03f, 75.20f }, { -32.45f, 78.12f }, { -31.24f, 80.84f },
    { -29.46f, 83.23f }, { -27.30f, 85.28f }, { -24.94f, 87.11f }, { -22.48f, 88.79f }, { -19.97f, 90.39f }, { -17.47f, 92.01f },
    { -14.89f, 93.50f }, { -12.28f, 94.95f }, { -9.62f, 96.31f }, { -6.91f, 97.54f }, { -4.12f, 98.61f }, { -1.27f, 99.47f },
    { 1.65f, 100.09f }, { 4.61f, 100.44f }, { 7.59f, 100.52f }, { 10.56f, 100.33f }, { 13.51f, 99.90f }, { 16.42f, 99.25f },
    { 19.27f, 98.36f }, { 22.02f, 97.21f }, { 24.65f, 95.81f }, { 27.12f, 94.15f }, { 29.45f, 92.28f }, { 31.65f, 90.27f },
    { 33.78f, 88.18f }, { 35.90f, 86.09f }, { 38.04f, 84.01f }, { 40.16f, 81.91f }, { 40.99f, 79.11f }, { 39.80f, 76.44f },
    { 37.16f, 75.20f }, { 34.35f, 75.98f }, { 32.72f, 78.40f }, { 32.77f, 81.37f }, { 32.61f, 84.34f }, { 31.76f, 87.19f },
    { 30.32f, 89.79f }, { 28.42f, 92.08f }, { 26.20f, 94.07f }, { 23.74f, 95.76f }, { 21.10f, 97.15f }, { 18.33f, 98.26f },
    { 15.48f, 99.12f }, { 12.56f, 99.72f }, { 9.60f, 100.08f }, { 6.62f, 100.18f }, { 3.64f, 100.00f }, { 0.70f, 99.56f },
    { -2.20f, 98.87f }, { -5.04f, 97.95f }, { -7.82f, 96.86f }, { -10.53f, 95.62f }, { -13.19f, 94.27f },
};

#define LANE_LENGTH ((f32)ARRAY_COUNT(lane))
#define LANE_STEP 2.98f // meters from point to point
#define CHORD 0.55f // points to the front and to the back axle

// Where both straight parts start. A wrong turn takes WRONG_TURN_LENGTH points from there, and ends in the lane again.
static const f32 straights[] = { 21.0f, 55.0f };

#define WHEEL_COUNT 4
#define WHEEL_RADIUS 0.56f
static const VecXZ wheelPlaces[WHEEL_COUNT] = { { 1.55f, 0.98f }, { 1.55f, -0.98f }, { -1.45f, 0.98f }, { -1.45f, -0.98f } };

// The driver's lower edge.
#define DRIVER_AHEAD (-0.36f)
#define DRIVER_HEIGHT 1.12f
#define DRIVER_SIDE 0.2f

// What the ball can hit, with the ball's radius: the body, and above it the windshield and the driver.
typedef struct _CarBox {
    f32 back, front, side, top;
} CarBox;

static const CarBox boxes[] = { { -2.75f, 2.65f, 1.25f, 1.75f }, { -1.2f, 0.7f, 0.95f, 2.95f } };

// All that a replay needs to play a hit again.
typedef struct _CarDrive {
    f32 way;        // points along the lane
    f32 speed;      // meters a frame
    f32 wrongStart; // the point where the wrong turn started, or -1
    f32 wrongDepth; // how far into the field it goes
    u32 luck;
    s16 wait;    // frames that he has waited for a player
    s16 startle; // frames that are left of the shock after a hit
    s16 rest;    // frames until the ball can hit the car again
    s8 isHurrying; // after this hit
    s8 touches;    // of the ball since the hit
    s16 lookTime; // frames since the ball bounced off the car, or -1
    s8 sides[PLAYERS_PER_TEAM]; // which way around the car each player runs: 1 or -1, 0 when not at it
} CarDrive;

static CarDrive drive;
static CarDrive driveAtHit;
static Vec place; // of the middle of the car, on the ground
static VecXZ ahead;
static f32 steer; // degrees
static f32 rolled; // degrees
static f32 jolt;  // meters up
static f32 joltSpeed;
static int carTime;
static BOOL isBallMoved; // updateBall has driven the car in this frame
static BOOL isAway;

static Control* body;
static Control* wheels[WHEEL_COUNT];
static Control* driver;

static f32 absolute(f32 value) {
    return value < 0.0f ? -value : value;
}

static f32 clamp(f32 value, f32 least, f32 most) {
    return value < least ? least : value > most ? most : value;
}

static f32 roll(void) {
    drive.luck = drive.luck * 1103515245 + 12345;
    return (f32)(drive.luck >> 16 & 0x7FFF) / 32768.0f;
}

static f32 wrap(f32 way) {
    if (way >= LANE_LENGTH) {
        return way - LANE_LENGTH;
    }
    return way < 0.0f ? way + LANE_LENGTH : way;
}

// Where the car is at a point of its way: in the lane, or on its detour across the outfield.
static void findPlace(f32 way, VecXZ* out) {
    int i;
    f32 share;
    const VecXZ* from;
    const VecXZ* to;

    way = wrap(way);
    i = way;
    share = way - (f32)i;
    from = &lane[i];
    to = &lane[(i + 1) % ARRAY_COUNT(lane)];
    out->x = from->x + share * (to->x - from->x);
    out->z = from->z + share * (to->z - from->z);
    if (drive.wrongStart >= 0.0f) {
        f32 done = wrap(way - drive.wrongStart) / WRONG_TURN_LENGTH;

        if (done < 1.0f) {
            // Out and back in one soft bend, with a wobble, since he doesn't see where he is.
            f32 toX = -out->x;
            f32 toZ = WRONG_TURN_TOWARD - out->z;
            f32 length = dolsqrtf2(toX * toX + toZ * toZ);
            f32 bend = 0.5f - 0.5f * parkShow_sway((int)(done * 4096.0f) + 1024, 4096);
            f32 depth = drive.wrongDepth * bend + WRONG_TURN_WOBBLE * bend * parkShow_sway((int)(done * 4096.0f), 1100);

            out->x += depth * toX / length;
            out->z += depth * toZ / length;
        }
    }
}

// Finds place and ahead. Returns how many meters one point is long here.
static f32 findCar(void) {
    VecXZ front, back;
    f32 x, z, length;

    findPlace(drive.way + CHORD, &front);
    findPlace(drive.way - CHORD, &back);
    x = front.x - back.x;
    z = front.z - back.z;
    length = dolsqrtf2(x * x + z * z);
    place.x = 0.5f * (front.x + back.x);
    place.y = 0.0f;
    place.z = 0.5f * (front.z + back.z);
    steer = 60.0f * (ahead.x * z - ahead.z * x) / length + 0.9f * steer; // ahead is still the old one
    ahead.x = x / length;
    ahead.z = z / length;
    return length / (2.0f * CHORD);
}

// Whether a player is right in front of the car.
static BOOL isBlocked(void) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        f32 x = g_Fielders[i].pos.x - place.x;
        f32 z = g_Fielders[i].pos.z - place.z;
        f32 along = x * ahead.x + z * ahead.z;
        f32 across = x * ahead.z - z * ahead.x;

        if (drive.speed < 0.0f) {
            along = -along;
        }
        if (along > 0.0f && along < CAR_LOOK_AHEAD && absolute(across) < 1.7f) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL isLiveHit(void) {
    return g_Ball.ballState == BALL_STATE_HIT && g_Ball.fielderWBallIndex < 0 && g_Ball.deadBallReason == DEAD_BALL_REASON_NONE &&
           g_Ball.hitStadiumObjectInd == 0;
}

// He gets excited about some hits, and tries to get out of the way, or into it: he drives, also backward, so that he is where the
// ball crosses the lane when it gets there. Only if he can make it. Returns the speed for that.
static f32 findHurry(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    const VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    f32 ballSpeed = dolsqrtf2(speed->x * speed->x + speed->z * speed->z);
    f32 best = CAR_HURRY_MOST;
    BOOL isFound = FALSE;
    int i;

    if (ballSpeed < 0.1f) {
        return CAR_SPEED;
    }
    for (i = 0; i < ARRAY_COUNT(lane); i++) {
        f32 x = lane[i].x - ball->x;
        f32 z = lane[i].z - ball->z;
        f32 far = (x * speed->x + z * speed->z) / ballSpeed;
        f32 beside = absolute(x * speed->z - z * speed->x) / ballSpeed;
        f32 way, needed;

        if (far < 1.0f || beside > 0.5f * LANE_STEP) {
            continue;
        }
        way = (f32)i - drive.way;
        if (way > 0.5f * LANE_LENGTH) {
            way -= LANE_LENGTH;
        } else if (way < -0.5f * LANE_LENGTH) {
            way += LANE_LENGTH;
        }
        needed = way * LANE_STEP * ballSpeed * CAR_HURRY_SLOWER / far;
        if (absolute(needed) <= absolute(best)) {
            best = needed;
            isFound = TRUE;
        }
    }
    return isFound ? best : CAR_SPEED;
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

// How deep into the field a wrong turn goes: at random, but not where a player stands. Or 0 if there is no way.
static f32 findWrongDepth(void) {
    f32 good[WRONG_TURN_DEPTHS];
    int count = 0;
    int i, j, k;

    for (i = 0; i < WRONG_TURN_DEPTHS; i++) {
        BOOL isFree = TRUE;

        drive.wrongDepth = WRONG_TURN_LEAST + (WRONG_TURN_MOST - WRONG_TURN_LEAST) * (f32)i / (f32)(WRONG_TURN_DEPTHS - 1);
        for (j = 0; j < 2 * (int)WRONG_TURN_LENGTH && isFree; j++) {
            VecXZ spot;

            findPlace(drive.wrongStart + 0.5f * (f32)j, &spot);
            for (k = 0; k < PLAYERS_PER_TEAM; k++) {
                f32 x = g_Fielders[k].pos.x - spot.x;
                f32 z = g_Fielders[k].pos.z - spot.z;

                if (x * x + z * z < WRONG_TURN_ROOM * WRONG_TURN_ROOM) {
                    isFree = FALSE;
                }
            }
        }
        if (isFree) {
            good[count++] = drive.wrongDepth;
        }
    }
    return count == 0 ? 0.0f : good[(int)((f32)count * roll())];
}

static void driveOn(void) {
    f32 goal = CAR_SPEED;
    f32 before = drive.way;
    BOOL isHurrying = drive.isHurrying && drive.wrongStart < 0.0f && isLiveHit();
    int i;

    if (drive.rest > 0) {
        drive.rest--;
    }
    if (drive.startle > 0) {
        drive.startle--;
        goal = 0.0f;
    } else if (isBlocked()) {
        // He waits. While the ball is in play, not for long: the players can step aside then.
        if (!isLiveHit() || ++drive.wait < CAR_PATIENCE) {
            goal = 0.0f;
        }
    } else {
        drive.wait = 0;
        if (isHurrying) {
            goal = findHurry();
        }
    }
    approach(&drive.speed, goal, isHurrying ? CAR_HURRY_START : absolute(goal) < absolute(drive.speed) ? CAR_BRAKE : CAR_START);
    drive.way = wrap(drive.way + drive.speed / findCar());
    if (drive.wrongStart >= 0.0f && wrap(drive.way - drive.wrongStart) >= WRONG_TURN_LENGTH) {
        drive.wrongStart = -1.0f;
    }
    for (i = 0; i < ARRAY_COUNT(straights); i++) {
        if (before < straights[i] && drive.way >= straights[i] && (PARK_TEST || 100.0f * roll() < WRONG_TURN_CHANCE)) {
            drive.wrongStart = straights[i];
            drive.wrongDepth = findWrongDepth();
            if (drive.wrongDepth == 0.0f) {
                drive.wrongStart = -1.0f;
            }
        }
    }
    rolled += drive.speed / WHEEL_RADIUS * TO_DEGREES;
    if (rolled >= 360.0f) {
        rolled -= 360.0f;
    } else if (rolled < 0.0f) {
        rolled += 360.0f;
    }
    findCar();
}

// The ball.

static BOOL isInside(const CarBox* box, f32 along, f32 height, f32 across) {
    return along > box->back && along < box->front && absolute(across) < box->side && height < box->top;
}

// A ball that hits the car bounces back into play, and he honks. The game takes it for a ball that has hit a wall, so it is alive
// and no out anymore. height, along and across are as seen from the car.
static void bounceBall(void) {
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    f32 x = ball->x - place.x;
    f32 z = ball->z - place.z;
    f32 along = x * ahead.x + z * ahead.z;
    f32 across = x * ahead.z - z * ahead.x;
    f32 alongSpeed, acrossSpeed, wasAlong, wasAcross, wasHeight, side;
    const CarBox* box;
    f32 up, fast;
    Vec dust;

    // A ball between the car and the wall gets out after a few bounces.
    if (drive.rest > 0 || drive.touches >= CAR_MOST_TOUCHES) {
        return;
    }
    if (isInside(&boxes[1], along, ball->y, across)) {
        box = &boxes[1];
    } else if (isInside(&boxes[0], along, ball->y, across)) {
        box = &boxes[0];
    } else {
        return;
    }
    alongSpeed = speed->x * ahead.x + speed->z * ahead.z;
    acrossSpeed = speed->x * ahead.z - speed->z * ahead.x;
    wasAlong = along - alongSpeed;
    wasAcross = across - acrossSpeed;
    wasHeight = ball->y - speed->y;
    fairOrFoulBall(BALL_COLLISION_TYPE_UNCLIMBABLE_WALL);
    up = absolute(speed->y) + CAR_POP;
    if (wasHeight >= box->top && speed->y < 0.0f) {
        // Onto it: a hop toward the infield. The next hop is a small one.
        f32 length = dolsqrtf2(place.x * place.x + place.z * place.z);

        ball->y = box->top + 0.05f;
        up = absolute(speed->y) + (drive.touches > 0 ? 0.0f : CAR_POP_TOP);
        alongSpeed = 0.3f * alongSpeed - CAR_PUSH_TOP * (place.x * ahead.x + place.z * ahead.z) / length;
        acrossSpeed = 0.3f * acrossSpeed - CAR_PUSH_TOP * (place.x * ahead.z - place.z * ahead.x) / length;
    } else if (wasAlong >= box->front || wasAlong <= box->back) {
        side = wasAlong >= box->front ? 1.0f : -1.0f;
        alongSpeed = side * MAX(CAR_KEPT * absolute(alongSpeed), CAR_PUSH) + drive.speed;
        acrossSpeed *= CAR_KEPT;
        along = side > 0.0f ? box->front + 0.05f : box->back - 0.05f;
    } else {
        side = wasAcross >= 0.0f ? 1.0f : -1.0f;
        acrossSpeed = side * MAX(CAR_KEPT * absolute(acrossSpeed), CAR_PUSH);
        alongSpeed *= CAR_KEPT;
        across = side * (box->side + 0.05f);
    }
    fast = dolsqrtf2(alongSpeed * alongSpeed + acrossSpeed * acrossSpeed);
    if (fast > CAR_MOST) {
        alongSpeed *= CAR_MOST / fast;
        acrossSpeed *= CAR_MOST / fast;
    }
    speed->x = alongSpeed * ahead.x + acrossSpeed * ahead.z;
    speed->y = up;
    speed->z = alongSpeed * ahead.z - acrossSpeed * ahead.x;
    if (x * place.x + z * place.z < 0.0f) {
        // On the infield's side it never goes on to the wall.
        f32 length = dolsqrtf2(place.x * place.x + place.z * place.z);
        f32 toward = -(speed->x * place.x + speed->z * place.z) / length;

        if (toward < CAR_PUSH_HOME) {
            speed->x -= (CAR_PUSH_HOME - toward) * place.x / length;
            speed->z -= (CAR_PUSH_HOME - toward) * place.z / length;
        }
    }
    ball->x = place.x + along * ahead.x + across * ahead.z;
    ball->z = place.z + along * ahead.z - across * ahead.x;
    g_FieldingLogic.fieldersNeedReassignInd = 1; // it isn't where they expected it
    drive.rest = CAR_REST_FRAMES;
    drive.lookTime = 0;
    if (drive.touches++ == 0) {
        dust = *ball;
        dust.y = -dust.y; // y is down for the particles
        spawnDust(&dust);
        carHorn_play(CAR_HORN_VOLUME, 64 + (int)(40.0f * place.x / 50.0f));
        joltSpeed = 0.05f;
        drive.startle = CAR_STARTLE_FRAMES;
    }
}

void ballyardCar_updateBall(BOOL isNewHit) {
    if (mods_areHazardsOff()) {
        return;
    }
    if (isNewHit) {
        const VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;

        // A replay has to find the car where it was.
        if (g_Stats.replayInd == 0) {
            drive.rest = 0;
            drive.touches = 0;
            drive.lookTime = -1;
            drive.luck += (u32)(int)(100000.0f * (absolute(speed->x) + speed->z));
            drive.isHurrying = !PARK_TEST && 100.0f * roll() < CAR_HURRY_CHANCE;
            driveAtHit = drive;
        } else {
            drive = driveAtHit;
        }
    }
    isBallMoved = TRUE;
    driveOn();
    if (isLiveHit()) {
        bounceBall();
        // The computer's fielders go to where a ball was going to land, and wait there. Whoever plays himself sees the ball.
        if (drive.lookTime >= 0 && ++drive.lookTime % CAR_LOOK_FRAMES == 0 &&
            g_GameLogic.fieldingAIInd[g_GameLogic.fieldingTeamIsHome]) {
            g_FieldingLogic.fieldersNeedReassignInd = 1;
        }
    }
}

// The players run around the car: whoever gets too close slides along it, and stays with the way around that he has chosen. Only while a
// ball is in play. Before the pitch they stand still, and the car keeps away from them.
void ballyardCar_moveFielders(void) {
    int i;

    if (mods_areHazardsOff()) {
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        InMemFielder* fielder = &g_Fielders[i];
        f32 x = fielder->pos.x - place.x;
        f32 z = fielder->pos.z - place.z;
        f32 along = x * ahead.x + z * ahead.z;
        f32 across = x * ahead.z - z * ahead.x;
        f32 nearest = clamp(along, -CAR_ROOM_AHEAD, CAR_ROOM_AHEAD); // on the line through the car
        f32 off = along - nearest;
        f32 distance = dolsqrtf2(off * off + across * across);
        f32 speedAlong = fielder->velocityX * ahead.x + fielder->velocityZ * ahead.z;
        f32 speedAcross = fielder->velocityX * ahead.z - fielder->velocityZ * ahead.x;
        f32 inward;

        if (distance >= CAR_ROOM) {
            if (distance > CAR_ROOM + 0.6f) {
                drive.sides[i] = 0;
            }
            continue;
        }
        if (distance < 0.01f) {
            across = 0.01f;
            distance = 0.01f;
        }
        if (drive.sides[i] == 0) {
            drive.sides[i] = (along + 12.0f * speedAlong > 0.5f) == (across > 0.0f) ? 1 : -1; // rather behind it
        }
        off /= distance;
        across /= distance;
        inward = -(speedAlong * off + speedAcross * across);
        along = nearest + CAR_ROOM * off;
        if (inward > 0.0f) {
            // Instead of into the car he runs along it, as fast as before.
            f32 turn = drive.sides[i];
            f32 speed = dolsqrtf2(speedAlong * speedAlong + speedAcross * speedAcross);
            f32 more = speed - turn * (speedAlong * across - speedAcross * off);

            along += more * turn * across;
            across = CAR_ROOM * across - more * turn * off;
        } else {
            across *= CAR_ROOM;
        }
        fielder->pos.x = place.x + along * ahead.x + across * ahead.z;
        fielder->pos.z = place.z + along * ahead.z - across * ahead.x;
    }
}

#if PARK_TEST
void ballyardCar_getTestGoal(int frames, Vec* goal) {
    goal->x = place.x + (f32)frames * drive.speed * ahead.x;
    goal->y = 1.0f;
    goal->z = place.z + (f32)frames * drive.speed * ahead.z;
}
#endif

static void hideCar(void) {
    int i;

    if (body != NULL) {
        CTRLSetTranslation(body, 0.0f, HIDDEN_Y, 0.0f);
    }
    if (driver != NULL) {
        CTRLSetTranslation(driver, 0.0f, HIDDEN_Y, 0.0f);
    }
    for (i = 0; i < WHEEL_COUNT; i++) {
        if (wheels[i] != NULL) {
            CTRLSetTranslation(wheels[i], 0.0f, HIDDEN_Y, 0.0f);
        }
    }
}

static void showCar(void) {
    const camera_803c639c_s* camera = getDrawCamera(0);
    f32 yaw = game_atan2(ahead.x, -ahead.z) * TO_DEGREES;
    f32 moving = clamp(absolute(drive.speed) / CAR_SPEED, 0.0f, 2.0f);
    f32 shake = 0.012f * parkShow_sway(carTime, 9); // of the engine
    BOOL isOnGrass = drive.wrongStart >= 0.0f;
    f32 bumps = moving * (isOnGrass ? 1.0f : 0.3f);
    ParkFrame ground;
    Quaternion turn;
    f32 x, z, up;
    int i;

    if (body == NULL || driver == NULL) {
        return;
    }
    // The body rocks on its springs.
    joltSpeed = 0.9f * joltSpeed - 0.09f * jolt;
    jolt += joltSpeed;
    up = jolt + shake + 0.03f * bumps * parkShow_sway(carTime, 31);
    parkShow_makeTurn(1.6f * bumps * parkShow_sway(carTime, 43) + 40.0f * jolt, 1.3f * bumps * parkShow_sway(carTime, 37), yaw, &turn);
    CTRLSetTranslation(body, place.x, -up, place.z);
    CTRLSetQuat(body, turn.x, turn.y, turn.z, turn.w);

    ground.place.x = place.x;
    ground.place.y = 0.0f;
    ground.place.z = place.z;
    parkShow_makeTurn(0.0f, 0.0f, yaw, &ground.turn);
    for (i = 0; i < WHEEL_COUNT; i++) {
        if (wheels[i] != NULL) {
            parkShow_makeTurn(0.0f, rolled, i < 2 ? -steer : 0.0f, &turn);
            parkShow_hang(wheels[i], &ground, wheelPlaces[i].x, -WHEEL_RADIUS, wheelPlaces[i].z, &turn, NULL);
        }
    }

    // He is flat, and always turned to the camera.
    x = place.x + DRIVER_AHEAD * ahead.x - DRIVER_SIDE * ahead.z;
    z = place.z + DRIVER_AHEAD * ahead.z + DRIVER_SIDE * ahead.x;
    CTRLSetTranslation(driver, x, -(DRIVER_HEIGHT + 1.6f * up), z);
    parkShow_makeTurn(0.0f, 4.0f * bumps * parkShow_sway(carTime, 43) + (drive.startle > 0 ? 6.0f * parkShow_sway(drive.startle, 16) : 0.0f),
                      game_atan2(z - camera->eye.z, x - camera->eye.x) * TO_DEGREES, &turn);
    CTRLSetQuat(driver, turn.x, turn.y, turn.z, turn.w);
}

void ballyardCar_move(BOOL isNewReplay) {
    BOOL isReplay = g_Stats.replayInd != 0;

    carTime++;
    if (mods_areHazardsOff()) {
        if (!isAway) {
            hideCar();
            isAway = TRUE;
        }
        return;
    }
    isAway = FALSE;
    if (isNewReplay && isReplay) {
        drive = driveAtHit;
        findCar();
    }
    // Until the ball is held, a replay has to drive as the hit did, and may be slower than the picture.
    if (!isBallMoved && (!isReplay || g_Ball.ballState == BALL_STATE_HELD)) {
        driveOn();
    }
    isBallMoved = FALSE;
    showCar();
}

void ballyardCar_load(void) {
    static const CarDrive start = { 0.0f, 0.0f, -1.0f, 0.0f, 0, 0, 0, 0, FALSE, 0, -1, { 0 } };
    int i;

    drive = start;
    drive.luck = g_d_GameSettings.FrameCountWhileNotAtMainMenu;
    drive.way = roll() * (LANE_LENGTH - 1.0f);
    driveAtHit = drive;
    jolt = 0.0f;
    joltSpeed = 0.0f;
    steer = 0.0f;
    rolled = 0.0f;
    isBallMoved = FALSE;
    isAway = FALSE;
    body = parkShow_findModel("car_body", 0);
    driver = parkShow_findModel("car_driver", 0);
    for (i = 0; i < WHEEL_COUNT; i++) {
        wheels[i] = parkShow_findModel("car_wheel", i);
    }
    findCar();
    steer = 0.0f;
}
