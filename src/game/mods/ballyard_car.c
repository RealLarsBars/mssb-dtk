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

// How far the outfield wall is from home plate, from -45 to 45 degrees. ballyard.py prints it.
#define WALL_STEP 5.0f
static const f32 wallFar[] = {
    91.8f, 91.5f, 91.7f, 91.0f, 91.1f, 92.3f, 94.2f, 96.9f, 100.1f, 102.7f,
    103.7f, 103.3f, 101.7f, 98.1f, 94.5f, 92.5f, 93.4f, 92.1f, 91.5f,
};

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

// Then the rolled up roof behind the back seat.
static const CarBox boxes[] = { { -2.75f, 2.65f, 1.25f, 1.75f }, { -1.2f, 0.7f, 0.95f, 2.95f }, { -2.75f, -1.2f, 1.1f, 1.92f } };

// All that a replay needs to play a hit again.
typedef struct _CarDrive {
    VecXZ place;    // of the middle of the car
    VecXZ ahead;    // the way that it looks
    VecXZ goal;     // where he wants to go
    f32 speed;      // meters a frame, below 0 backward
    f32 curve;      // how much it turns, in radians a meter
    f32 curveGoal;
    u32 luck;
    s16 goalTime;   // frames that he has left to get to the goal
    s16 planTime;   // frames until he looks around again
    s16 backTime;   // frames that he still drives backward
    s16 calmTime;   // frames until he forgets that he has backed up
    s16 backs;      // times that he has, lately
    s8 isStuck;     // no way is free
    s16 wait;    // frames that he has waited for a player
    s16 startle; // frames that are left of the shock after a hit
    s16 rest;    // frames until the ball can hit the car again
    s8 isHurrying; // after this hit
    s16 hitFrame; // frames since the hit
    s8 touches;    // of the ball since the hit
    s16 lookTime; // frames since the ball bounced off the car, or -1
    s8 sides[PLAYERS_PER_TEAM]; // which way around the car each player runs: 1 or -1, 0 when not at it
} CarDrive;

// Where it was in every frame of a hit, so that a replay shows the same drive.
typedef struct _CarStep {
    s16 x, z, aheadX, aheadZ, speed, curve;
} CarStep;

static CarStep steps[CAR_STEPS];
static int stepCount;

static CarDrive drive;
static CarDrive driveAtHit;
static CarDrive driveBeforeReplay;
static BOOL wasHit; // in this play
static int roomTime; // frames that are left to make room for the players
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
static Control* shadow; // stays flat on the ground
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

static void turnBy(VecXZ* way, f32 angle) {
    f32 x = way->x - angle * way->z;
    f32 z = way->z + angle * way->x;
    f32 length = dolsqrtf2(x * x + z * z);

    way->x = x / length;
    way->z = z / length;
}

static void showPlace(void) {
    place.x = drive.place.x;
    place.y = 0.0f;
    place.z = drive.place.z;
    ahead = drive.ahead;
    steer = CAR_AXLES * drive.curve * TO_DEGREES;
}

// How many meters a place is outside of the grass where he may drive: the outfield, between the infield and the wall.
static f32 getOutside(f32 x, f32 z) {
    f32 far = dolsqrtf2(x * x + z * z);
    f32 up = z - INFIELD_Z;
    f32 worst = CAR_INFIELD_ROOM - dolsqrtf2(x * x + up * up);
    f32 line = CAR_LINE_X * absolute(x) - CAR_LINE_Z * z;
    f32 at = (game_atan2(z, x) * TO_DEGREES + 45.0f) / WALL_STEP;
    int i;

    at = clamp(at, 0.0f, (f32)(ARRAY_COUNT(wallFar) - 2) + 0.99f);
    i = at;
    far += CAR_WALL_ROOM - (wallFar[i] + (at - (f32)i) * (wallFar[i + 1] - wallFar[i]));
    worst = MAX(worst, line);
    return MAX(worst, far);
}

// How close the closest player is, squared.
static f32 getClosest(f32 x, f32 z) {
    f32 best = 1000000.0f;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        f32 awayX = g_Fielders[i].pos.x - x;
        f32 awayZ = g_Fielders[i].pos.z - z;
        f32 away = awayX * awayX + awayZ * awayZ;

        if (away < best) {
            best = away;
        }
    }
    return best;
}

static void findSpot(VecXZ* out) {
    int i;

    for (i = 0; i < 30; i++) {
        out->x = 120.0f * roll() - 60.0f;
        out->z = 50.0f + 50.0f * roll();
        if (100.0f * roll() < CAR_WALL_CHANCE) {
            // Somewhere along the wall.
            while (getOutside(out->x, out->z) < -2.0f) {
                out->x *= 1.02f;
                out->z *= 1.02f;
            }
        }
        if (getOutside(out->x, out->z) < -1.0f && getClosest(out->x, out->z) > CAR_PLAYER_ROOM * CAR_PLAYER_ROOM) {
            return;
        }
    }
    out->x = 0.0f;
    out->z = 88.0f;
}

static void findGoal(void) {
    int i;

    for (i = 0; i < 8; i++) {
        f32 x, z;

        findSpot(&drive.goal);
        x = drive.goal.x - drive.place.x;
        z = drive.goal.z - drive.place.z;
        if (x * x + z * z > CAR_GOAL_FAR * CAR_GOAL_FAR) {
            break;
        }
    }
    drive.goalTime = CAR_GOAL_FRAMES;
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

// How close he drives to a player, squared. When he has to back up again and again, he squeezes by.
static f32 getRoom(void) {
    f32 room = drive.backs < 2 ? CAR_PLAYER_ROOM : CAR_LEAST_ROOM;

    return room * room;
}

// How bad it is to take a curve from a place: he drives it for half of the way that he looks ahead, and then toward the goal.
static f32 rateCurve(const VecXZ* from, const VecXZ* look, f32 curve, BOOL* isFree) {
    VecXZ at = *from;
    VecXZ to = *look;
    f32 bad = 0.0f;
    f32 outsideNow = getOutside(at.x, at.z);
    f32 closestNow = getClosest(at.x, at.z);
    f32 x, z;
    int i;

    *isFree = TRUE;
    for (i = 0; i < CAR_PLAN_STEPS; i++) {
        f32 outside, closest;

        if (i >= CAR_PLAN_STEPS / 2) {
            x = drive.goal.x - at.x;
            z = drive.goal.z - at.z;
            curve = clamp((to.x * z - to.z * x) / (dolsqrtf2(x * x + z * z) + 0.1f), -1.0f, 1.0f) * CAR_CURVE_MOST;
        }
        turnBy(&to, curve * CAR_PLAN_STEP);
        at.x += CAR_PLAN_STEP * to.x;
        at.z += CAR_PLAN_STEP * to.z;
        outside = getOutside(at.x, at.z);
        closest = getClosest(at.x, at.z);
        // Out of a bad place every way is good that makes it better.
        if (outside > 0.0f && outside > outsideNow - 0.3f * (f32)i) {
            bad += (f32)(CAR_PLAN_STEPS - i) * (3.0f + outside);
            if (i < CAR_PLAN_NEAR) {
                *isFree = FALSE;
            }
        }
        if (closest < getRoom() && closest < closestNow) {
            bad += 10.0f * (f32)(CAR_PLAN_STEPS - i);
            if (i < CAR_PLAN_NEAR) {
                *isFree = FALSE;
            }
        }
    }
    x = drive.goal.x - at.x;
    z = drive.goal.z - at.z;
    return bad + 0.4f * dolsqrtf2(x * x + z * z) + (*isFree ? 0.0f : 1000.0f);
}

// The best curve from a place. Returns how bad it is, 1000 or more if there is no free one.
static f32 findCurve(const VecXZ* from, const VecXZ* look, f32* out) {
    f32 best = 1000000.0f;
    int i;

    for (i = -CAR_CURVES; i <= CAR_CURVES; i++) {
        BOOL isFree;
        f32 curve = CAR_CURVE_MOST * (f32)i / (f32)CAR_CURVES;
        f32 bad = rateCurve(from, look, curve, &isFree) + 2.0f * absolute(curve - drive.curve) / CAR_CURVE_MOST;

        if (bad < best) {
            best = bad;
            *out = curve;
        }
    }
    return best;
}

// How to back up, so that there is a free way ahead afterward. FALSE if there is none.
static BOOL findWayBack(void) {
    f32 best = 1000.0f;
    int i, k;

    for (i = -1; i <= 1; i++) {
        VecXZ at = drive.place;
        VecXZ to = drive.ahead;
        f32 closestNow = getClosest(at.x, at.z);
        f32 outsideNow = getOutside(at.x, at.z);
        f32 curve = CAR_CURVE_MOST * (f32)i;

        for (k = 1; k <= CAR_BACK_STEPS; k++) {
            f32 bad, next, closest, outside;

            turnBy(&to, -curve * CAR_PLAN_STEP);
            at.x -= CAR_PLAN_STEP * to.x;
            at.z -= CAR_PLAN_STEP * to.z;
            closest = getClosest(at.x, at.z);
            outside = getOutside(at.x, at.z);
            if ((closest < getRoom() && closest < closestNow) || (outside > 1.0f && outside > outsideNow)) {
                break;
            }
            if (k < 2) {
                continue;
            }
            bad = findCurve(&at, &to, &next) + 2.0f * (f32)k;
            if (bad < best) {
                best = bad;
                drive.curveGoal = curve;
                drive.backTime = CAR_PLAN_STEP * (f32)k / CAR_BACK_SPEED;
            }
        }
    }
    if (best >= 1000.0f) {
        return FALSE;
    }
    drive.backs++;
    drive.calmTime = CAR_CALM_FRAMES;
    return TRUE;
}

// He looks around: which way to steer, or whether to back up. He doesn't see far, but he hasn't hit anybody yet.
static void plan(void) {
    drive.planTime = CAR_PLAN_FRAMES;
    drive.isStuck = FALSE;
    if (drive.backTime > 0) {
        // On with it, if nobody has come up behind him.
        f32 x = drive.place.x - CAR_PLAN_STEP * drive.ahead.x;
        f32 z = drive.place.z - CAR_PLAN_STEP * drive.ahead.z;
        f32 closest = getClosest(x, z);

        if (closest >= getRoom() || closest >= getClosest(drive.place.x, drive.place.z)) {
            return;
        }
        drive.backTime = 0;
    }
    if (findCurve(&drive.place, &drive.ahead, &drive.curveGoal) < 1000.0f) {
        return;
    }
    // Somewhere else, that may be easier.
    findGoal();
    if (findCurve(&drive.place, &drive.ahead, &drive.curveGoal) >= 1000.0f && !findWayBack()) {
        drive.isStuck = TRUE;
    }
}

// Until a player has had the ball: nobody's throw bounces off the car.
static BOOL isLiveHit(void) {
    return wasHit && g_Ball.numFieldersWhoHandledBallDuringPlay == 0 && g_Ball.ballState == BALL_STATE_HIT && g_Ball.fielderWBallIndex < 0 && g_Ball.deadBallReason == DEAD_BALL_REASON_NONE &&
           g_Ball.hitStadiumObjectInd == 0;
}

// A ball that a fielder has dropped.
static BOOL isLooseBall(void) {
    return wasHit && g_Ball.ballState == BALL_STATE_LOOSE && g_Ball.fielderWBallIndex < 0 && g_Ball.deadBallReason == DEAD_BALL_REASON_NONE;
}

// He gets excited about some hits, and drives to where he can meet the ball. Only if he can make it. Returns the speed for that, or 0.
static f32 findHurry(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    const VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    f32 ballSpeed = dolsqrtf2(speed->x * speed->x + speed->z * speed->z);
    f32 best = CAR_HURRY_MOST;
    BOOL isFound = FALSE;
    int i;

    if (ballSpeed < 0.1f) {
        return 0.0f;
    }
    for (i = 1; i < 40; i++) {
        f32 far = 3.0f * (f32)i;
        f32 x = ball->x + far * speed->x / ballSpeed;
        f32 z = ball->z + far * speed->z / ballSpeed;
        f32 wayX = x - drive.place.x;
        f32 wayZ = z - drive.place.z;
        f32 way = dolsqrtf2(wayX * wayX + wayZ * wayZ);
        f32 needed = way * ballSpeed * CAR_HURRY_SLOWER / far;

        // What is behind him takes longer.
        if (wayX * drive.ahead.x + wayZ * drive.ahead.z < 0.3f * way) {
            needed *= 1.8f;
        }
        if (needed <= best && getOutside(x, z) < 0.0f) {
            best = needed;
            drive.goal.x = x;
            drive.goal.z = z;
            isFound = TRUE;
        }
    }
    return isFound ? MAX(best, CAR_SPEED) : 0.0f;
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

static void driveOn(void) {
    f32 goal = CAR_SPEED;
    f32 hurry = 0.0f;
    BOOL isLive = isLiveHit();
    f32 x, z;

    if (drive.rest > 0) {
        drive.rest--;
    }
    if (drive.backTime > 0) {
        drive.backTime--;
    }
    if (drive.calmTime > 0 && --drive.calmTime == 0) {
        drive.backs = 0;
    }
    x = drive.goal.x - drive.place.x;
    z = drive.goal.z - drive.place.z;
    if (--drive.goalTime <= 0 || (x * x + z * z < CAR_GOAL_NEAR * CAR_GOAL_NEAR && !(isLive && drive.isHurrying))) {
        findGoal();
    }
    if (drive.isHurrying && isLive) {
        hurry = findHurry();
    }
    if (--drive.planTime <= 0) {
        plan();
    }
    if (drive.backTime > 0) {
        goal = -CAR_BACK_SPEED;
    } else if (hurry > 0.0f) {
        goal = hurry;
    }
    if (drive.startle > 0) {
        drive.startle--;
        goal = 0.0f;
    } else if (isLive ? isBlocked() : drive.isStuck) {
        // While the ball is in play he doesn't wait for long: the players can step aside then.
        if (!isLive || ++drive.wait < CAR_PATIENCE) {
            goal = 0.0f;
        }
    } else {
        drive.wait = 0;
    }
    approach(&drive.speed, goal, hurry > 0.0f ? CAR_HURRY_START : absolute(goal) < absolute(drive.speed) || goal * drive.speed < 0.0f ? CAR_BRAKE : CAR_START);
#if PARK_TEST
    if (isLive) {
        drive.curveGoal = 0.0f; // straight on, so that the test hits can meet it
        drive.backTime = 0;
    }
#endif
    approach(&drive.curve, drive.curveGoal, CAR_STEER * absolute(drive.speed));
    turnBy(&drive.ahead, drive.curve * drive.speed);
    drive.place.x += drive.speed * drive.ahead.x;
    drive.place.z += drive.speed * drive.ahead.z;
    showPlace();
    rolled += drive.speed / WHEEL_RADIUS * TO_DEGREES;
    if (rolled >= 360.0f) {
        rolled -= 360.0f;
    } else if (rolled < 0.0f) {
        rolled += 360.0f;
    }
}

// Writes down where he is in this frame of a hit, or reads it in a replay.
static void followSteps(void) {
    CarStep* step;

    if (drive.hitFrame >= CAR_STEPS) {
        return;
    }
    step = &steps[drive.hitFrame++];
    if (g_Stats.replayInd == 0) {
        step->x = 200.0f * drive.place.x;
        step->z = 200.0f * drive.place.z;
        step->aheadX = 30000.0f * drive.ahead.x;
        step->aheadZ = 30000.0f * drive.ahead.z;
        step->speed = 30000.0f * drive.speed;
        step->curve = 30000.0f * drive.curve;
        stepCount = drive.hitFrame;
    } else if (drive.hitFrame <= stepCount) {
        drive.place.x = (f32)step->x / 200.0f;
        drive.place.z = (f32)step->z / 200.0f;
        drive.ahead.x = (f32)step->aheadX / 30000.0f;
        drive.ahead.z = (f32)step->aheadZ / 30000.0f;
        drive.speed = (f32)step->speed / 30000.0f;
        drive.curve = (f32)step->curve / 30000.0f;
        showPlace();
    }
}

// Before an at bat the game puts the players back to their places, while the picture changes. Nobody may stand in the car then, so it
// goes somewhere else. At any other time it would vanish before everybody's eyes.
static void makeRoom(void) {
    if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT) {
        roomTime = CAR_ROOM_FRAMES;
        return;
    }
    if (roomTime == 0) {
        return;
    }
    roomTime--;
    wasHit = FALSE;
    if (getClosest(drive.place.x, drive.place.z) < CAR_SPOT_ROOM * CAR_SPOT_ROOM) {
        findSpot(&drive.place);
        findGoal();
        drive.planTime = 0;
        drive.backTime = 0;
        showPlace();
    }
}

// The ball.

static BOOL isInside(const CarBox* box, f32 along, f32 height, f32 across) {
    return along > box->back && along < box->front && absolute(across) < box->side && height < box->top;
}

// Whether a straight line at one height goes through the box. A line that starts in it doesn't count.
static BOOL isCrossing(const CarBox* box, f32 height, const f32* from, const f32* to) {
    f32 least[2], most[2];
    f32 start = 0.0f, end = 1.0f;
    int i;

    if (height >= box->top || isInside(box, from[0], height, from[1])) {
        return FALSE;
    }
    least[0] = box->back;
    most[0] = box->front;
    least[1] = -box->side;
    most[1] = box->side;
    for (i = 0; i < 2; i++) {
        f32 way = to[i] - from[i];

        if (absolute(way) < 0.001f) {
            if (from[i] <= least[i] || from[i] >= most[i]) {
                return FALSE;
            }
        } else {
            f32 a = (least[i] - from[i]) / way;
            f32 b = (most[i] - from[i]) / way;

            start = MAX(start, MIN(a, b));
            end = MIN(end, MAX(a, b));
        }
    }
    return start < end;
}

BOOL ballyardCar_isBetween(int fielderIndex) {
    const InMemFielder* fielder = &g_Fielders[fielderIndex];
    f32 height = MIN(g_Ball.ballPosition.y, fielder->hitbox[3]);
    f32 from[2], to[2];
    f32 x, z;
    int i;

    if (mods_areHazardsOff()) {
        return FALSE;
    }
    x = g_Ball.ballPosition.x - place.x;
    z = g_Ball.ballPosition.z - place.z;
    from[0] = x * ahead.x + z * ahead.z;
    from[1] = x * ahead.z - z * ahead.x;
    x = fielder->pos.x - place.x;
    z = fielder->pos.z - place.z;
    to[0] = x * ahead.x + z * ahead.z;
    to[1] = x * ahead.z - z * ahead.x;
    for (i = 0; i < ARRAY_COUNT(boxes); i++) {
        if (isCrossing(&boxes[i], height, from, to)) {
            return TRUE;
        }
    }
    return FALSE;
}

// Looks a few frames back and ahead on the way of the throw. Only the picture changes: the throw arrives as it always does.
f32 ballyardCar_getThrowLift(void) {
    const VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    f32 x = g_Ball.ballPosition.x - place.x;
    f32 z = g_Ball.ballPosition.z - place.z;
    f32 alongSpeed = speed->x * ahead.x + speed->z * ahead.z;
    f32 acrossSpeed = speed->x * ahead.z - speed->z * ahead.x;
    f32 along = x * ahead.x + z * ahead.z;
    f32 across = x * ahead.z - z * ahead.x;
    f32 lift = 0.0f;
    f32 near;
    int i, k;

    if (mods_areHazardsOff()) {
        return 0.0f;
    }
    for (i = -CAR_LIFT_FRAMES; i <= CAR_LIFT_FRAMES; i++) {
        f32 height = g_Ball.ballPosition.y + (speed->y - 0.5f * g_Ball.physicsSubstruct.gravity * i) * i;
        f32 share = 1.0f - absolute((f32)i) / CAR_LIFT_FRAMES;

        height = MAX(height, 0.0f);
        share = share * share * (3.0f - 2.0f * share);
        for (k = 0; k < ARRAY_COUNT(boxes); k++) {
            CarBox box = boxes[k];

            // The ball has a size too.
            box.back -= CAR_LIFT_ROOM;
            box.front += CAR_LIFT_ROOM;
            box.side += CAR_LIFT_ROOM;
            box.top += CAR_LIFT_ROOM;
            if (isInside(&box, along + i * alongSpeed, height, across + i * acrossSpeed)) {
                lift = MAX(lift, share * (box.top - height));
            }
        }
    }
    // It leaves one hand and ends in another.
    if (g_Ball.framesSinceThrowStarted < CAR_LIFT_START_FRAMES) {
        lift *= (f32)g_Ball.framesSinceThrowStarted / CAR_LIFT_START_FRAMES;
    }
    x = g_Ball.throwTarget.x - g_Ball.ballPosition.x;
    z = g_Ball.throwTarget.z - g_Ball.ballPosition.z;
    near = dolsqrtf2(x * x + z * z) / CAR_LIFT_END;
    return lift * MIN(near, 1.0f);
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
    f32 height = ball->y;
    f32 alongSpeed = speed->x * ahead.x + speed->z * ahead.z;
    f32 acrossSpeed = speed->x * ahead.z - speed->z * ahead.x;
    f32 wasAlong, wasAcross, wasHeight, side;
    const CarBox* box = NULL;
    f32 up, fast;
    Vec dust;
    int i, k;

    // A ball between the car and the wall gets out after a few bounces.
    if (drive.rest > 0 || drive.touches >= CAR_MOST_TOUCHES) {
        return;
    }
    // A fast ball could jump over a corner, so half a step ahead counts too.
    for (i = 0; i < 2 && box == NULL; i++) {
        if (i > 0) {
            along += 0.5f * alongSpeed;
            across += 0.5f * acrossSpeed;
            height += 0.5f * speed->y;
        }
        for (k = ARRAY_COUNT(boxes) - 1; k >= 0 && box == NULL; k--) {
            if (isInside(&boxes[k], along, height, across)) {
                box = &boxes[k];
            }
        }
    }
    if (box == NULL) {
        return;
    }
    wasAlong = along - alongSpeed;
    wasAcross = across - acrossSpeed;
    wasHeight = height - speed->y;
    if (g_Ball.ballState == BALL_STATE_HIT) {
        fairOrFoulBall(BALL_COLLISION_TYPE_UNCLIMBABLE_WALL);
    }
    cancelAllFielderCatches(); // whoever was about to catch it has to run after it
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

// The computer's fielders go to where a ball was going to land, and the game's own second look can send an infielder who then leaves the
// ball to the outfielders. So the closest player who won't leave it goes after it.
static void sendSomebody(void) {
    const VecXYZ* there = &g_Ball.physicsSubstruct.futureCoordsAndDist[60].pos;
    f32 best = 1000.0f;
    int bestFielder = -1;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const InMemFielder* fielder = &g_Fielders[i];
        f32 x = fielder->pos.x - there->x;
        f32 z = fielder->pos.z - there->z;
        f32 far = dolsqrtf2(x * x + z * z);

        if (i < FIELDING_POSITION_LEFT_FIELD && fielder->distanceFromHomePlate + 1.0f < g_Ball.ballDistanceFromHome) {
            continue;
        }
        if (fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
            far += 0.1f * (f32)fielder->knockOutCountDown;
        }
        if (g_FieldingLogic.fielderAutoMovementCode[i] == FIELDER_MOVEMENT_CODE_GO_TO_BALL) {
            far -= 4.0f; // no changing back and forth
        }
        if (far < best) {
            best = far;
            bestFielder = i;
        }
    }
    if (bestFielder >= 0 && g_Fielders[bestFielder].catchAnimation == CATCH_ANIMATION_NONE) {
        releaseCoverAssignment_outOfLine(bestFielder);
        assignFielderAutoMovement(bestFielder, AUTO_MOVEMENT_GO_TO_BALL_AI);
        setIntendedLocToInterceptBall(bestFielder);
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
            drive.hitFrame = 0;
            drive.goalTime = CAR_GOAL_FRAMES;
            driveAtHit = drive;
            wasHit = TRUE;
        } else {
            drive = driveAtHit;
            showPlace();
        }
    }
    isBallMoved = TRUE;
    driveOn();
    followSteps();
    if (isLiveHit() || isLooseBall()) {
        bounceBall();
        // Whoever plays himself sees the ball.
        if (drive.lookTime >= 0 && ++drive.lookTime % CAR_LOOK_FRAMES == 2 && g_GameLogic.fieldingAIInd[g_GameLogic.fieldingTeamIsHome]) {
            sendSomebody();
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
    if (shadow != NULL) {
        CTRLSetTranslation(shadow, 0.0f, HIDDEN_Y, 0.0f);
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
    f32 bumps = 0.8f * moving; // the grass isn't flat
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
    if (shadow != NULL) {
        CTRLSetTranslation(shadow, place.x, 0.0f, place.z);
        CTRLSetQuat(shadow, ground.turn.x, ground.turn.y, ground.turn.z, ground.turn.w);
    }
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
        driveBeforeReplay = drive;
        if (wasHit) {
            drive = driveAtHit;
            showPlace();
        }
    } else if (isNewReplay) {
        drive = driveBeforeReplay;
        showPlace();
    }
    // Until the ball is held, the replay of a hit has to drive as the hit did, and may be slower than the picture.
    if (!isBallMoved && (!isReplay || !wasHit || g_Ball.ballState == BALL_STATE_HELD)) {
        if (!isReplay) {
            makeRoom();
        }
        driveOn();
    }
    isBallMoved = FALSE;
    showCar();
}

void ballyardCar_load(void) {
    static const CarDrive start = { { 0.0f, 88.0f }, { 1.0f, 0.0f } };
    int i;

    drive = start;
    drive.lookTime = -1;
    drive.luck = g_d_GameSettings.FrameCountWhileNotAtMainMenu;
    findSpot(&drive.place);
    findGoal();
    driveAtHit = drive;
    driveBeforeReplay = drive;
    stepCount = 0;
    wasHit = FALSE;
    roomTime = CAR_ROOM_FRAMES;
    jolt = 0.0f;
    joltSpeed = 0.0f;
    rolled = 0.0f;
    isBallMoved = FALSE;
    isAway = FALSE;
    body = parkShow_findModel("car_body", 0);
    shadow = parkShow_findModel("car_shadow", 0);
    driver = parkShow_findModel("car_driver", 0);
    for (i = 0; i < WHEEL_COUNT; i++) {
        wheels[i] = parkShow_findModel("car_wheel", i);
    }
    showPlace();
}
