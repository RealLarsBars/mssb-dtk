#include "game/mods/replay_cameras.h"
#include "game/ball/ball_types.h"
#include "game/ball/collision_primitives.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/batter_types.h"
#include "game/camera/camera.h"
#include "game/camera/camera_script.h"
#include "game/fielding/fielder_types.h"
#include "game/hud/runner_items.h"
#include "game/match_setup/character_constants.h"
#include "game/math/vec_math.h"
#include "game/mods/match_mods.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stadium/stadium_draw.h"
#include "math.h"

// Positions are in meters from home plate: z to center field, x to right field, y up.

typedef enum SHOT {
    // The windup
    SHOT_PITCHER,      // low, in front of the pitcher
    SHOT_BATTER,       // low, in front of the batter
    SHOT_SHOULDER,     // over the pitcher's shoulder
    // The pitch
    SHOT_RIDE,         // behind the ball, all the way to the plate
    SHOT_PLATE_VIEW,   // from beside the catcher
    SHOT_PITCH_SIDE,   // along with the ball, from the side
    // The swing
    SHOT_SWING_ORBIT,  // the play stops at contact, and the camera goes around the batter
    SHOT_SWING_LOW,    // from the grass in front of the plate
    SHOT_SWING_BEHIND, // from behind the plate, then up to follow the ball
    // The ball's flight
    SHOT_OUTFIELD,     // from the outfield grass, with the infield behind the ball
    SHOT_CHASE,        // behind and over the ball, with the outfield under it
    SHOT_AHEAD,        // in front of the ball, with the field behind it
    SHOT_DRONE,        // beside the ball, high up
    // How it ends
    SHOT_OUTFIELDER,   // behind the outfielder who watches it go
    SHOT_FIELDER,      // behind the fielder who picks it up, toward the infield
    SHOT_CATCH,        // around the fielder who catches it
    SHOT_RUNNER,       // in front of the runner who scores
    SHOT_HOME_PLATE,   // low behind home plate
    SHOT_TROT,         // in front of the batter, on the way around the bases

    SHOT_COUNT
} SHOT;

typedef struct ShotStyle {
    f32 width;     // degrees from the left to the right edge of the picture
    f32 eyeFollow; // the part of the way the camera catches up each frame
    f32 aimFollow;
} ShotStyle;

static const ShotStyle shotStyles[SHOT_COUNT] = {
    { 44.0f, 0.20f, 0.20f }, // SHOT_PITCHER
    { 44.0f, 0.20f, 0.20f }, // SHOT_BATTER
    { 40.0f, 0.20f, 0.20f }, // SHOT_SHOULDER
    { 50.0f, 0.35f, 0.30f }, // SHOT_RIDE
    { 38.0f, 0.20f, 0.25f }, // SHOT_PLATE_VIEW
    { 54.0f, 0.30f, 0.40f }, // SHOT_PITCH_SIDE
    { 50.0f, 0.50f, 0.50f }, // SHOT_SWING_ORBIT
    { 52.0f, 0.20f, 0.20f }, // SHOT_SWING_LOW
    { 58.0f, 0.15f, 0.30f }, // SHOT_SWING_BEHIND
    { 58.0f, 0.20f, 0.25f }, // SHOT_OUTFIELD
    { 54.0f, 0.18f, 0.35f }, // SHOT_CHASE
    { 54.0f, 0.30f, 0.45f }, // SHOT_AHEAD
    { 48.0f, 0.18f, 0.35f }, // SHOT_DRONE
    { 58.0f, 0.10f, 0.25f }, // SHOT_OUTFIELDER
    { 50.0f, 0.12f, 0.20f }, // SHOT_FIELDER
    { 46.0f, 0.20f, 0.25f }, // SHOT_CATCH
    { 48.0f, 0.15f, 0.25f }, // SHOT_RUNNER
    { 46.0f, 0.10f, 0.15f }, // SHOT_HOME_PLATE
    { 44.0f, 0.12f, 0.20f }, // SHOT_TROT
};

typedef struct Cut {
    int frame; // of the play
    E(u8, SHOT) shot;
    s8 side; // 1 or -1, for the shots that can be on either side
} Cut;

#define MOST_CUTS 10
#define SHORTEST_SHOT 22

#define SWING_LEAD 5 // the shot of the swing starts this long before contact
#define ORBIT_FREEZE_FRAMES 55
#define CATCH_FREEZE_FRAMES 40
#define RELEASE_LEAD 8
#define LANDING_LEAD 45
#define TROT_DELAY 40
#define SHOW_AFTER_RUN 100
#define SHOW_AFTER_CATCH 130
#define LEAST_LEFT_TO_SKIP 20 // of the recording, when the replay ends early

#define FIRST_OUTFIELDER 6
#define OUTFIELD_DISTANCE 54.0f // from home plate; the walls begin at 63
#define HOLD_NONE 0

#define QUARTER_TURN 1.5707964f
#define ANGLE4K_TO_RADIANS (QUARTER_TURN / 1024.0f)
#define DEGREES_TO_RADIANS (QUARTER_TURN / 90.0f)

#define CAMERA_LOWEST 0.4f
#define CLEAR_STEP 2.0f // a blocked camera goes up by this much at a time
#define CLEAR_STEPS 4
#define AIM_UP_PART 0.4f

#define SCRIPT (&g_pCamera->scripts[0])

static Cut cuts[MOST_CUTS];
static int cutCount;
static int currentCut;
static int shotFrame; // of the screen; it goes on while the play is stopped
static int endFrame;  // of the play, 0 to show all of it
static int freezeFrame;
static int freezeLength;
static int lastPlayFrame;
static u32 randomSeed;
static u8 lastChoice[SHOT_COUNT]; // by the first shot of the group

static VecXYZ eye;
static VecXYZ aim;
static VecXYZ wantedEye;
static VecXYZ wantedAim;
static VecXYZ shotStart; // where the shot's subject was at its first frame
static VecXZ ballWay;    // the direction of the ball over the ground, length 1
static VecXZ runnerWay;
static VecXYZ runnerBefore;
static int watchedFielder;

// ---- The plan ----

// Not the match's own random numbers: the replay needs those to go as they did in the play.
static int getRandom(int count) {
    randomSeed = randomSeed * 1103515245 + 12345 + FrameCountOfEntireGame.unused_totalFrameCount;
    return (randomSeed >> 16) % count;
}

// One of the shots of a group, and never the one that was last taken from it.
static SHOT choose(SHOT first, int count) {
    int choice = (lastChoice[first] + 1 + getRandom(count - 1)) % count;

    lastChoice[first] = choice;
    return (SHOT)(first + choice);
}

// The end of a play matters most, so a shot takes the place of those before it that would be too short.
static void addCut(int frame, SHOT shot) {
    while (cutCount > 1 && cuts[cutCount - 1].frame > frame - SHORTEST_SHOT) {
        cutCount--;
    }
    if (cutCount == 1 && frame < SHORTEST_SHOT) {
        cutCount = 0;
        frame = 0;
    }
    if (cutCount == MOST_CUTS) {
        cutCount--;
    }
    cuts[cutCount].frame = frame;
    cuts[cutCount].shot = shot;
    cuts[cutCount].side = getRandom(2) == 0 ? 1 : -1;
    cutCount++;
}

static void planPitch(void) {
    int release = SCRIPT->pitchReleaseFrame;

    addCut(0, choose(SHOT_PITCHER, 3));
    addCut(release - RELEASE_LEAD, choose(SHOT_RIDE, 3));
}

static void planFlight(int start, int end) {
    // Before the ball is over the camera in the outfield
    int middle = start + 2 * (end - start) / 5;

    if (end - start < 2 * SHORTEST_SHOT) {
        return;
    }
    if (end - start < 110) {
        addCut(start, choose(SHOT_OUTFIELD, 4));
        return;
    }
    addCut(start, SHOT_OUTFIELD);
    addCut(middle, choose(SHOT_CHASE, 3));
}

static void planHomeRun(BOOL isSecond) {
    int contact = SCRIPT->contactFrame;
    int gone = SCRIPT->deadBallFrame != 0 ? SCRIPT->deadBallFrame : g_Stats.recordedFrames;
    SHOT swing = isSecond ? (SHOT)(SHOT_SWING_LOW + getRandom(2)) : SHOT_SWING_ORBIT;
    int flight = contact + (swing == SHOT_SWING_BEHIND ? 40 : 20);
    SHOT landing;

    planPitch();
    addCut(contact - SWING_LEAD, swing);
    if (swing == SHOT_SWING_ORBIT) {
        freezeFrame = contact + 1;
        freezeLength = ORBIT_FREEZE_FRAMES;
    }
    planFlight(flight, gone - LANDING_LEAD);
    if (!isSecond) {
        landing = SHOT_OUTFIELDER;
    } else if (cuts[cutCount - 1].shot == SHOT_AHEAD) {
        landing = SHOT_CHASE;
    } else {
        landing = SHOT_AHEAD;
    }
    addCut(gone - LANDING_LEAD, landing);
    if (gone + TROT_DELAY + SHORTEST_SHOT < g_Stats.recordedFrames) {
        addCut(gone + TROT_DELAY, SHOT_TROT);
    }
}

static void planSwingAndFlight(int end) {
    int contact = SCRIPT->contactFrame;
    SHOT swing = choose(SHOT_SWING_LOW, 2);

    planPitch();
    addCut(contact - SWING_LEAD, swing);
    planFlight(contact + (swing == SHOT_SWING_BEHIND ? 40 : 20), end);
}

static void planRun(BOOL isCaught) {
    int held = SCRIPT->ballHeldFrame;
    int scored = SCRIPT->runnerScoredFrame;

    if (held == 0) {
        held = scored;
    }
    planSwingAndFlight(held - 30);
    if (held < scored) {
        addCut(held - 30, isCaught ? SHOT_CATCH : SHOT_FIELDER);
    }
    if (scored != 0) {
        addCut(scored - 85, SHOT_RUNNER);
        addCut(scored - 35, SHOT_HOME_PLATE);
        endFrame = scored + SHOW_AFTER_RUN;
    }
}

static void planCatch(void) {
    int held = SCRIPT->ballHeldFrame;

    planSwingAndFlight(held - 50);
    addCut(held - 50, SHOT_CATCH);
    freezeFrame = held;
    freezeLength = CATCH_FREEZE_FRAMES;
    endFrame = held + SHOW_AFTER_CATCH;
}

static void planStrikeout(void) {
    int strikeout = SCRIPT->strikeoutFrame;

    planPitch();
    addCut(strikeout - 12, SHOT_BATTER);
    addCut(strikeout + 45, SHOT_PITCHER);
}

static void plan(BOOL isSecond) {
    cutCount = 0;
    endFrame = 0;
    freezeFrame = HOLD_NONE;
    switch (g_Stats.replayReason) {
        case REPLAY_REASON_RBI_HIT:
        case REPLAY_REASON_RBI_HIT_BATTER_SAFE:
        case REPLAY_REASON_10:
            planRun(FALSE);
            break;
        case REPLAY_REASON_SAC_FLY:
        case REPLAY_REASON_WALK_OFF_SAC_FLY:
            planRun(TRUE);
            break;
        case REPLAY_REASON_STRIKEOUT:
            planStrikeout();
            break;
        case REPLAY_REASON_BIG_CATCH:
            planCatch();
            break;
        default:
            planHomeRun(isSecond);
            break;
    }
}

static void start(BOOL isSecond) {
    plan(isSecond);
    currentCut = -1;
    lastPlayFrame = g_Stats.playFrameCounter;
    camera_switchScene(CAM_SCENE_REPLAY_DIRECTED);
}

BOOL replayCameras_start(void) {
    if (!mods_isMatch()) {
        return FALSE;
    }
    if (SCRIPT->sceneId != CAM_SCENE_REPLAY_DIRECTED || g_Stats.playFrameCounter < lastPlayFrame || !SCRIPT->activeInd) {
        start(FALSE);
    }
    return TRUE;
}

void replayCameras_startSecondAngle(void) {
    start(TRUE);
}

// ---- The shots ----

static void setVec(VecXYZ* v, f32 x, f32 y, f32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static f32 getLength(f32 x, f32 z) {
    return dolsqrtf2(x * x + z * z);
}

// The camera around something. At angle 0 it is on the center field side, at a positive one toward right field.
static void orbit(const VecXYZ* center, f32 angle, f32 distance, f32 height) {
    setVec(&wantedEye, center->x + SINF(angle) * distance, height, center->z + COSF(angle) * distance);
}

// The camera from something: along a way over the ground, and to one side of it.
static void place(const VecXYZ* from, const VecXZ* way, f32 along, f32 right, f32 height) {
    setVec(&wantedEye, from->x + way->x * along + way->z * right, height, from->z + way->z * along - way->x * right);
}

static f32 getBodyHeight(int character) {
    return character >= 0 && character < NUM_CHOOSABLE_CHARACTERS ? 0.01f * characterHeightsCm[character] : 1.5f;
}

static void getFielder(int i, VecXYZ* chest) {
    const InMemFielder* fielder = &g_Fielders[i];

    setVec(chest, fielder->pos.x, 0.6f * fielder->height + fielder->actionYOffset, fielder->pos.z);
}

static void getRunner(int i, VecXYZ* chest) {
    const InMemRunnerType* runner = &g_Runners[i];

    setVec(chest, runner->position.x, 0.6f * getBodyHeight(runner->charID), runner->position.z);
}

static void getBatter(VecXYZ* chest) {
    setVec(chest, g_Batter.batterPos.x, 0.6f * getBodyHeight(g_Runners[RUNNER_SLOT_BATTER].charID), g_Batter.batterPos.z);
}

// The side of the plate the batter leaves free: 1 is toward right field.
static f32 getOpenSide(void) {
    return g_Batter.batterPos.x < 0.0f ? 1.0f : -1.0f;
}

static BOOL isPitchReleased(void) {
    return SCRIPT->pitchReleaseFrame == 0 || g_Stats.playFrameCounter >= SCRIPT->pitchReleaseFrame;
}

static int findOutfielder(void) {
    int nearest = FIRST_OUTFIELDER;
    f32 least = 10000.0f;
    int i;

    for (i = FIRST_OUTFIELDER; i < PLAYERS_PER_TEAM; i++) {
        f32 distance = getLength(g_Fielders[i].pos.x - g_Ball.ballPosition.x, g_Fielders[i].pos.z - g_Ball.ballPosition.z);

        if (distance < least) {
            least = distance;
            nearest = i;
        }
    }
    return nearest;
}

// Turns a way toward another one, a part of the difference at a time.
static void turnWay(VecXZ* way, f32 x, f32 z, f32 part) {
    f32 length = getLength(x, z);

    if (length < 0.02f) {
        return;
    }
    x = way->x + (x / length - way->x) * part;
    z = way->z + (z / length - way->z) * part;
    length = getLength(x, z);
    if (length > 0.05f) {
        way->x = x / length;
        way->z = z / length;
    }
}

static int getScorer(void) {
    return SCRIPT->lastRunnerScored < RUNNER_SLOT_COUNT ? SCRIPT->lastRunnerScored : 0;
}

static void startShot(void) {
    SHOT shot = (SHOT)cuts[currentCut].shot;
    int runner = shot == SHOT_TROT ? RUNNER_SLOT_BATTER : getScorer();
    f32 hit = SCRIPT->hitAngle * ANGLE4K_TO_RADIANS;

    if (shot >= SHOT_SWING_ORBIT && shot <= SHOT_SWING_BEHIND) {
        ballWay.x = COSF(hit);
        ballWay.z = SINF(hit);
    }
    // The catcher and home plate share the view with the batter.
    cutscene_setActorDisplayState(FIELDING_POSITION_CATCHER, shot != SHOT_SWING_ORBIT && shot != SHOT_SWING_BEHIND);
    VEC_COPY(&shotStart, &g_Ball.ballPosition);
    if (shot == SHOT_OUTFIELDER) {
        watchedFielder = findOutfielder();
    } else {
        watchedFielder = SCRIPT->lastFielderWithBall;
    }
    if (watchedFielder < 0 || watchedFielder >= PLAYERS_PER_TEAM) {
        watchedFielder = 0;
    }
    VEC_COPY(&runnerBefore, &g_Runners[runner].position);
    runnerWay.x = g_Runners[runner].nextBaseCoordinates.x - runnerBefore.x;
    runnerWay.z = g_Runners[runner].nextBaseCoordinates.z - runnerBefore.z;
    if (getLength(runnerWay.x, runnerWay.z) < 0.5f) {
        runnerWay.x = 0.0f;
        runnerWay.z = 1.0f;
    }
    turnWay(&runnerWay, runnerWay.x, runnerWay.z, 1.0f);
}

// 0 to 1, slow at both ends.
static f32 ease(f32 part) {
    if (part <= 0.0f) {
        return 0.0f;
    }
    if (part >= 1.0f) {
        return 1.0f;
    }
    return part * part * (3.0f - 2.0f * part);
}

static void takePitchShot(SHOT shot, f32 side) {
    const VecXYZ* ball = &g_Ball.ballPosition;
    f32 open = getOpenSide();
    VecXYZ pitcher;
    VecXYZ batter;

    getFielder(FIELDING_POSITION_PITCHER, &pitcher);
    getBatter(&batter);
    switch (shot) {
        case SHOT_PITCHER:
            orbit(&pitcher, 2.0f * QUARTER_TURN + side * (0.75f - 0.007f * shotFrame), 3.4f, 0.55f);
            wantedAim = pitcher;
            break;
        case SHOT_BATTER:
            orbit(&batter, open * (0.95f - 0.006f * shotFrame), 3.6f - 0.004f * shotFrame, 0.55f);
            wantedAim = batter;
            break;
        case SHOT_SHOULDER:
            orbit(&pitcher, side * 0.28f, 4.4f - 0.010f * shotFrame, 1.0f + pitcher.y);
            setVec(&wantedAim, 0.0f, 0.8f, 0.0f);
            break;
        case SHOT_RIDE:
            if (isPitchReleased()) {
                setVec(&wantedEye, ball->x + side * 0.35f, ball->y + 0.5f, ball->z + 2.8f);
                setVec(&wantedAim, 0.5f * ball->x, 0.9f, 0.0f);
            } else {
                orbit(&pitcher, side * 0.30f, 3.6f, 1.2f + pitcher.y);
                setVec(&wantedAim, 0.0f, 1.0f, 0.0f);
            }
            break;
        case SHOT_PLATE_VIEW:
            setVec(&wantedEye, open * 1.9f, 0.75f, -4.4f + 0.008f * shotFrame);
            wantedAim = *ball;
            break;
        default:
            // The batter comes into the picture before the ball gets there.
            setVec(&wantedEye, open * 6.0f, 0.7f, 0.45f * ball->z + 1.5f);
            setVec(&wantedAim, ball->x, 1.0f, 0.75f * ball->z);
            break;
    }
}

static void takeSwingShot(SHOT shot) {
    const VecXYZ* ball = &g_Ball.ballPosition;
    f32 open = getOpenSide();
    BOOL isHit = g_Stats.playFrameCounter > SCRIPT->contactFrame;
    VecXYZ batter;
    f32 done;

    getBatter(&batter);
    switch (shot) {
        case SHOT_SWING_ORBIT:
            // From behind the free side, across the front, to the batter's back.
            done = ease((f32)shotFrame / (SWING_LEAD + ORBIT_FREEZE_FRAMES + 12));
            orbit(&batter, open * (1.95f - 3.3f * done), 3.5f, 0.5f + 1.3f * done);
            wantedAim = batter;
            wantedAim.x *= 0.6f;
            break;
        case SHOT_SWING_LOW:
            orbit(&batter, open * (0.85f - 0.01f * shotFrame), 3.3f, 0.4f);
            wantedAim = batter;
            wantedAim.y += 0.2f;
            break;
        default:
            done = isHit ? ease((f32)(g_Stats.playFrameCounter - SCRIPT->contactFrame) / 120.0f) : 0.0f;
            setVec(&wantedEye, open * 1.5f, 1.3f + 9.0f * done, -4.8f - 4.0f * done);
            wantedAim = *ball;
            break;
    }
}

static void takeFlightShot(SHOT shot, f32 side) {
    const VecXYZ* ball = &g_Ball.ballPosition;

    wantedAim = *ball;
    switch (shot) {
        case SHOT_OUTFIELD:
            if (shotFrame == 0) {
                VecXYZ home = { 0.0f, 0.0f, 0.0f };

                place(&home, &ballWay, OUTFIELD_DISTANCE, side * 5.0f, 2.0f);
                shotStart = wantedEye;
            }
            wantedEye = shotStart;
            break;
        case SHOT_CHASE:
            place(ball, &ballWay, -6.5f, 0.6f * side, ball->y + 3.0f);
            wantedAim.x += 4.0f * ballWay.x;
            wantedAim.z += 4.0f * ballWay.z;
            break;
        case SHOT_AHEAD:
            place(ball, &ballWay, 6.5f, 1.5f * side, ball->y + 2.8f);
            break;
        default:
            place(ball, &ballWay, -4.0f + 0.04f * shotFrame, 10.0f * side, ball->y + 6.0f);
            break;
    }
}

static void takePersonShot(SHOT shot, f32 side) {
    const VecXYZ* ball = &g_Ball.ballPosition;
    VecXYZ person;
    VecXZ out; // from home plate
    f32 distance;

    if (shot == SHOT_OUTFIELDER || shot == SHOT_FIELDER || shot == SHOT_CATCH) {
        getFielder(watchedFielder, &person);
        out.x = 0.0f;
        out.z = 1.0f;
        turnWay(&out, person.x, person.z, 1.0f);
    } else {
        int runner = shot == SHOT_TROT ? RUNNER_SLOT_BATTER : getScorer();

        getRunner(runner, &person);
        turnWay(&runnerWay, person.x - runnerBefore.x, person.z - runnerBefore.z, 0.08f);
        VEC_COPY(&runnerBefore, &g_Runners[runner].position);
    }
    switch (shot) {
        case SHOT_OUTFIELDER:
            place(&person, &out, -5.5f, 1.8f * side, 1.4f);
            wantedAim = *ball;
            break;
        case SHOT_FIELDER:
            place(&person, &out, 4.4f, 1.5f * side, 1.5f + person.y);
            setVec(&wantedAim, person.x - 2.5f * out.x, person.y, person.z - 2.5f * out.z);
            break;
        case SHOT_CATCH:
            distance = 5.2f - 0.02f * shotFrame;
            if (distance < 3.6f) {
                distance = 3.6f;
            }
            place(&person, &out, -distance * COSF(0.012f * shotFrame), -distance * side * SINF(0.012f * shotFrame), 0.7f + 0.5f * person.y);
            wantedAim = person;
            break;
        case SHOT_RUNNER:
            place(&person, &runnerWay, 4.0f, 1.8f * side, 0.8f);
            wantedAim = person;
            break;
        case SHOT_HOME_PLATE:
            setVec(&wantedEye, 2.6f, 0.6f, -3.4f);
            wantedAim = person;
            // A runner who has scored goes on to the dugout.
            if (g_Stats.playFrameCounter > SCRIPT->runnerScoredFrame + 25 && getLength(person.x, person.z) > 6.0f) {
                wantedAim = aim;
            }
            break;
        default:
            place(&person, &runnerWay, 4.2f - 0.004f * shotFrame, side * (2.2f - 0.02f * shotFrame), 0.7f);
            wantedAim = person;
            break;
    }
}

// ---- Each frame ----

static BOOL isBlocked(const VecXYZ* from, const VecXYZ* to) {
    VecSrcDst line;
    CollisionStruct hit;

    // The stadium's own y points down.
    line.src.x = from->x;
    line.src.y = -from->y;
    line.src.z = from->z;
    line.dst.x = to->x;
    line.dst.y = -to->y;
    line.dst.z = to->z;
    return checkCollision(&line, &hit, COLLISION_CHECK_BOUNDING_BOXES, FALSE) != BALL_COLLISION_TYPE_NONE;
}

// Keeps walls and stands from coming between the camera and what it follows.
static void clearView(void) {
    VecXYZ subject = wantedAim;
    int i;

    if (subject.y < CAMERA_LOWEST) {
        subject.y = CAMERA_LOWEST;
    }
    for (i = 0; i < CLEAR_STEPS && isBlocked(&subject, &wantedEye); i++) {
        wantedEye.y += CLEAR_STEP;
    }
}

static void follow(VecXYZ* at, const VecXYZ* wanted, f32 part) {
    at->x += (wanted->x - at->x) * part;
    at->y += (wanted->y - at->y) * part;
    at->z += (wanted->z - at->z) * part;
}

static void takeShot(void) {
    SHOT shot = (SHOT)cuts[currentCut].shot;
    f32 side = cuts[currentCut].side;

    if (shot <= SHOT_PITCH_SIDE) {
        takePitchShot(shot, side);
    } else if (shot <= SHOT_SWING_BEHIND) {
        takeSwingShot(shot);
    } else if (shot <= SHOT_DRONE) {
        takeFlightShot(shot, side);
    } else {
        takePersonShot(shot, side);
    }
    if (wantedEye.y < CAMERA_LOWEST) {
        wantedEye.y = CAMERA_LOWEST;
    }
    if (shot >= SHOT_CHASE && shot != SHOT_OUTFIELDER && shot != SHOT_HOME_PLATE) {
        clearView();
    }
    if (wantedAim.y > wantedEye.y && (shot == SHOT_SWING_BEHIND || shot == SHOT_OUTFIELD || shot == SHOT_OUTFIELDER)) {
        // The ball goes to the upper part of the picture, or there would be nothing but sky around it.
        wantedAim.y = wantedEye.y + AIM_UP_PART * (wantedAim.y - wantedEye.y);
    }
    if (shotFrame == 0) {
        eye = wantedEye;
        aim = wantedAim;
    } else {
        follow(&eye, &wantedEye, shotStyles[shot].eyeFollow);
        follow(&aim, &wantedAim, shotStyles[shot].aimFollow);
    }
    shotFrame++;
}

void replayCameras_update(void) {
    int frame = g_Stats.playFrameCounter;

    if (g_Stats.replayInd == 0 || SCRIPT->sceneId != CAM_SCENE_REPLAY_DIRECTED || cutCount == 0) {
        return;
    }
    lastPlayFrame = frame;
    while (currentCut + 1 < cutCount && (currentCut < 0 || cuts[currentCut + 1].frame <= frame)) {
        currentCut++;
        shotFrame = 0;
    }
    if (shotFrame == 0) {
        startShot();
    }
    if (SCRIPT->holdSimulationFrames == 0) {
        turnWay(&ballWay, g_Ball.ballPosition.x - g_Ball.pastCoordinates[0].x,
                g_Ball.ballPosition.z - g_Ball.pastCoordinates[0].z, 0.1f);
    }
    takeShot();

    if (freezeFrame != HOLD_NONE && frame >= freezeFrame) {
        freezeFrame = HOLD_NONE;
        SCRIPT->holdSimulationFrames = freezeLength;
    }
    if (endFrame != 0 && frame >= endFrame) {
        endFrame = 0;
        if (frame + LEAST_LEFT_TO_SKIP < g_Stats.recordedFrames) {
            SCRIPT->cmd += 2; // past the wait
        }
    }

    g_pCamera->eye = eye;
    g_pCamera->target = aim;
    SCRIPT->fov = DEGREES_TO_RADIANS * shotStyles[cuts[currentCut].shot].width;
}
