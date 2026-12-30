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
#include "game/match_setup/match_flow.h"
#include "game/math/vec_math.h"
#include "game/mods/match_mods.h"
#include "game/mods/replay_contact.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stadium/stadium_draw.h"
#include "main/model/model.h"
#include "main/system/controller.h"
#include "main/ui/scene_transition.h"
#include "HugeAnimStruct.h"
#include "math.h"

// Positions are in meters from home plate: z to center field, x to right field, y up.
// Every shot looks along or down on the field: no wall may be right behind what it shows.

typedef enum SHOT {
    // The windup and the pitch, in one shot
    SHOT_HOME_LOW,     // low behind the batter, past them to the pitcher and the field
    SHOT_CENTER_FIELD, // over the pitcher to the plate, as games are shown on television
    SHOT_HOME_HIGH,    // over the batter to the pitcher and the whole field
    SHOT_SIDELINE,     // from beside the infield, with the pitcher and the batter
    SHOT_PITCHER,      // in front of the pitcher, after a strikeout
    // The swing
    SHOT_SWING_ORBIT,  // the play stops at contact, and the camera goes around the batter
    SHOT_SWING_LOW,    // from the ground beside the plate, up past the batter
    SHOT_SWING_BEHIND, // from behind the plate, then up to follow the ball
    // The ball's flight
    SHOT_OUTFIELD,     // from the outfield grass, with the infield behind the ball
    SHOT_AHEAD,        // in front of the ball, with the field behind it
    SHOT_CHASE,        // behind and over the ball, with the outfield under it
    SHOT_DRONE,        // beside the ball, high up
    SHOT_PRESS_BOX,    // from high behind home plate, over the whole field
    SHOT_OUTFIELDER,   // over the outfielder who watches it go
    // How it ends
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
    { 43.0f, 0.20f, 0.10f }, // SHOT_HOME_LOW
    { 27.0f, 0.20f, 0.10f }, // SHOT_CENTER_FIELD
    { 46.0f, 0.20f, 0.10f }, // SHOT_HOME_HIGH
    { 66.0f, 0.20f, 0.10f }, // SHOT_SIDELINE
    { 44.0f, 0.15f, 0.20f }, // SHOT_PITCHER
    { 50.0f, 0.50f, 0.50f }, // SHOT_SWING_ORBIT
    { 52.0f, 0.20f, 0.20f }, // SHOT_SWING_LOW
    { 58.0f, 0.15f, 0.30f }, // SHOT_SWING_BEHIND
    { 62.0f, 0.20f, 0.25f }, // SHOT_OUTFIELD
    { 58.0f, 0.30f, 0.45f }, // SHOT_AHEAD
    { 62.0f, 0.12f, 0.35f }, // SHOT_CHASE
    { 62.0f, 0.12f, 0.35f }, // SHOT_DRONE
    { 46.0f, 0.20f, 0.20f }, // SHOT_PRESS_BOX
    { 60.0f, 0.10f, 0.25f }, // SHOT_OUTFIELDER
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

// The play stands still for some time.
typedef struct Freeze {
    int frame; // of the play
    int length;
} Freeze;

#define MOST_CUTS 10
#define MOST_FREEZES 2 // the contact, and a catch
#define SHORTEST_SHOT 30

#define SWING_LEAD 5 // the shot of the swing starts this long before contact
#define ORBIT_FREEZE_FRAMES 55
#define CONTACT_FREEZE_FRAMES 10 // in the other shots of the swing, so that the bat can be seen meeting the ball
#define CATCH_FREEZE_FRAMES 40
#define STRIKE_WATCH_FRAMES 45 // before the call; earlier, the ball could still be anywhere
#define STRIKE_CUT_DISTANCE 4.0f    // of the ball from the plate, when the camera goes to the batter
#define STRIKE_FREEZE_DISTANCE 0.4f // and when the play stops
#define PITCHER_AFTER_STRIKE 30
#define LANDING_LEAD 70
#define TROT_DELAY 40
#define SHOW_AFTER_RUN 100
#define SHOW_AFTER_CATCH 130
#define LEAST_LEFT_TO_SKIP 20 // of the recording, when the replay ends early
#define FIRST_SKIP_FRAME 30

#define FIRST_OUTFIELDER 6
#define OUTFIELD_DISTANCE 54.0f // from home plate; the walls of the outfield begin at 73
#define OUTFIELDER_AIM_PART 0.2f
#define FARTHEST_EYE 32.0f      // from home plate, or a wall could fill the picture

#define BODY_PART 4 // of the model

#define QUARTER_TURN 1.5707964f
#define ANGLE4K_TO_RADIANS (QUARTER_TURN / 1024.0f)
#define DEGREES_TO_RADIANS (QUARTER_TURN / 90.0f)

#define CAMERA_LOWEST 0.4f
#define CLEAR_STEP 2.0f // a blocked camera goes up by this much at a time
#define CLEAR_STEPS 4

// Of the way from the middle of the picture to its top or bottom edge
#define BALL_PLACE 0.65f      // the ball is this far up
#define HIGHEST_HORIZON 0.15f // and the horizon at least this far down, so that the field stays in the picture
#define PICTURE_HEIGHT 0.72f // for a width of 1

#define OPEN_DEPTH 15.0f // no wall may be closer than this behind a person
#define VIEW_ANGLES 11
#define VIEW_ANGLE_STEP 0.45f
#define VIEW_HEIGHTS 3
#define VIEW_DISTANCES 3 // each shorter than the one before, for people who are close to a wall
#define VIEW_DISTANCE_PART 0.7f
#define VIEW_HEIGHT_STEP 1.8f
#define VIEW_CHECK_FRAMES 6
#define VIEW_SEARCH_FRAMES 24 // before looking at all the angles again
#define VIEW_TURN_PART 0.08f

#define WALL_STEPS 5
#define WALL_STEP_PART 0.18f
#define WALL_STEP_UP 0.35f
#define WALL_MARGIN 0.25f

#define SCRIPT (&g_pCamera->scripts[0])

static Cut cuts[MOST_CUTS];
static int cutCount;
static int currentCut;
static int shotFrame; // of the screen; it goes on while the play is stopped
static int endFrame;  // of the play, 0 to show all of it
static Freeze freezes[MOST_FREEZES]; // in the order of the play
static int freezeCount;
static int nextFreeze;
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
static f32 viewAngle; // of the camera around a person
static f32 viewHeight;
static f32 wantedViewAngle;
static f32 wantedViewHeight;
static f32 viewNearness; // the part of the shot's distance that the camera keeps
static f32 wantedViewNearness;
static int nextViewCheck; // in frames of the shot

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

static void addFreeze(int frame, int length) {
    if (freezeCount < MOST_FREEZES) {
        freezes[freezeCount].frame = frame;
        freezes[freezeCount].length = length;
        freezeCount++;
    }
}

// When the bat meets the ball: a frame later the ball is already a meter away.
static void freezeContact(SHOT swing) {
    if (SCRIPT->contactFrame != 0) {
        addFreeze(replayContact_getFrame(), swing == SHOT_SWING_ORBIT ? ORBIT_FREEZE_FRAMES : CONTACT_FREEZE_FRAMES);
    }
}

static void planPitch(void) {
    addCut(0, choose(SHOT_CENTER_FIELD, 3));
}

// In frames after contact.
static int getSwingLength(SHOT swing) {
    switch (swing) {
        case SHOT_SWING_ORBIT:
            return 26; // and the time the play stops
        case SHOT_SWING_BEHIND:
            return 80;
        default:
            return 40;
    }
}

static void planFlight(int start, int end) {
    // Before the ball is over the camera in the outfield
    int middle = start + 2 * (end - start) / 5;

    if (end - start < 2 * SHORTEST_SHOT) {
        return;
    }
    if (end - start < 150) {
        addCut(start, choose(SHOT_CHASE, 3));
        return;
    }
    addCut(start, choose(SHOT_OUTFIELD, 2));
    addCut(middle, choose(SHOT_CHASE, 2));
}

static void planHomeRun(BOOL isSecond) {
    int contact = SCRIPT->contactFrame;
    int gone = SCRIPT->deadBallFrame != 0 ? SCRIPT->deadBallFrame : g_Stats.recordedFrames;
    SHOT swing = isSecond ? (SHOT)(SHOT_SWING_LOW + getRandom(2)) : SHOT_SWING_ORBIT;

    planPitch();
    addCut(contact - SWING_LEAD, swing);
    freezeContact(swing);
    planFlight(contact + getSwingLength(swing), gone - LANDING_LEAD);
    addCut(gone - LANDING_LEAD, choose(SHOT_PRESS_BOX, 2));
    if (gone + TROT_DELAY + SHORTEST_SHOT < g_Stats.recordedFrames) {
        addCut(gone + TROT_DELAY, SHOT_TROT);
    }
}

static void planSwingAndFlight(int end) {
    int contact = SCRIPT->contactFrame;
    SHOT swing = choose(SHOT_SWING_LOW, 2);

    planPitch();
    addCut(contact - SWING_LEAD, swing);
    freezeContact(swing);
    planFlight(contact + getSwingLength(swing), end);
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
    addFreeze(held, CATCH_FREEZE_FRAMES);
    endFrame = held + SHOW_AFTER_CATCH;
}

static void planStrikeout(void) {
    int strikeout = SCRIPT->strikeoutFrame;

    addCut(0, SHOT_HOME_LOW);
    addCut(strikeout - SWING_LEAD, SHOT_SWING_ORBIT);
    addFreeze(strikeout, ORBIT_FREEZE_FRAMES);
    addCut(strikeout + PITCHER_AFTER_STRIKE, SHOT_PITCHER);
}

static void plan(BOOL isSecond) {
    cutCount = 0;
    endFrame = 0;
    freezeCount = 0;
    nextFreeze = 0;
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

// Some characters celebrate far from where they stand.
static void getPitcher(VecXYZ* chest) {
    VecXYZ body;

    getFielder(FIELDING_POSITION_PITCHER, chest);
    if (getCharacterPartPosition(ACTOR_SLOT_PITCHER, BODY_PART, &body)) {
        // y points down there
        setVec(chest, body.x, g_Fielders[FIELDING_POSITION_PITCHER].actionYOffset - body.y, body.z);
    }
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
    // The catcher would be right in front of these cameras.
    cutscene_setActorDisplayState(FIELDING_POSITION_CATCHER,
                                  shot < SHOT_SWING_ORBIT || shot > SHOT_SWING_BEHIND);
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
    f32 open = getOpenSide();
    f32 closer = ease((f32)shotFrame / 150.0f);
    f32 bigger;
    VecXYZ pitcher;

    getFielder(FIELDING_POSITION_PITCHER, &pitcher);
    switch (shot) {
        case SHOT_HOME_LOW:
            // On the batter's own side, because the catcher would hide them from the other one. A big batter would hide the
            // pitcher, so it's farther back for them, and high enough to look over them.
            bigger = getBodyHeight(g_Runners[RUNNER_SLOT_BATTER].charID) - 2.0f;
            bigger = bigger < 0.0f ? 0.0f : bigger > 1.0f ? 1.0f : bigger;
            setVec(&wantedEye, -open * (3.2f - 0.8f * bigger - 0.2f * closer), 1.9f + 3.2f * bigger,
                   -6.4f - 3.1f * bigger + 0.6f * closer);
            setVec(&wantedAim, 0.0f, 1.1f, 9.0f);
            break;
        case SHOT_CENTER_FIELD:
            setVec(&wantedEye, -open * 3.0f, 5.2f - 0.6f * closer, 42.0f - 4.0f * closer);
            setVec(&wantedAim, 0.0f, 0.9f, 6.0f);
            break;
        case SHOT_HOME_HIGH:
            setVec(&wantedEye, -open * 1.9f, 3.9f, -9.0f + 0.8f * closer);
            setVec(&wantedAim, 0.0f, 1.0f, 12.0f);
            break;
        case SHOT_SIDELINE:
            setVec(&wantedEye, open * (16.5f - 1.0f * closer), 3.6f, 7.0f + closer);
            setVec(&wantedAim, 0.0f, 0.8f, 8.6f);
            break;
        default:
            orbit(&pitcher, 2.0f * QUARTER_TURN + side * (0.75f - 0.004f * shotFrame), 8.0f, 1.6f);
            getPitcher(&wantedAim);
            break;
    }
}

static void takeSwingShot(SHOT shot) {
    VecXYZ ball;
    f32 open = getOpenSide();
    BOOL isHit = g_Stats.playFrameCounter > SCRIPT->contactFrame;
    VecXYZ batter;
    f32 done;

    getBatter(&batter);
    replayContact_getBall(&ball);
    switch (shot) {
        case SHOT_SWING_ORBIT:
            // From the free side, across the back, to the batter's side: the field is always behind them.
            done = ease((f32)shotFrame / (SWING_LEAD + ORBIT_FREEZE_FRAMES + 12));
            orbit(&batter, open * (1.75f + 2.6f * done), 7.0f, 1.1f + 1.4f * done);
            wantedAim = batter;
            wantedAim.x *= 0.6f;
            break;
        case SHOT_SWING_LOW:
            orbit(&batter, open * (2.1f + 0.005f * shotFrame), 6.5f, 1.5f);
            wantedAim = batter;
            wantedAim.y += 0.2f;
            break;
        default:
            done = isHit ? ease((f32)(g_Stats.playFrameCounter - SCRIPT->contactFrame) / 120.0f) : 0.0f;
            setVec(&wantedEye, open * 2.4f, 2.6f + 11.0f * done, -7.0f - 2.0f * done);
            wantedAim = ball;
            break;
    }
}

// The outfielders share the picture with the ball.
static void aimTowardOutfielder(void) {
    VecXYZ outfielder;

    getFielder(findOutfielder(), &outfielder);
    wantedAim.x += OUTFIELDER_AIM_PART * (outfielder.x - wantedAim.x);
    wantedAim.z += OUTFIELDER_AIM_PART * (outfielder.z - wantedAim.z);
}

// Keeps the camera over the field when the ball goes to the wall and past it.
static void stayOverField(f32 farthest) {
    f32 distance = getLength(wantedEye.x, wantedEye.z);

    if (distance > farthest) {
        wantedEye.x *= farthest / distance;
        wantedEye.z *= farthest / distance;
    }
}

static void takeFlightShot(SHOT shot, f32 side) {
    const VecXYZ* ball = &g_Ball.ballPosition;
    VecXYZ outfielder;
    VecXZ way; // from home plate

    wantedAim = *ball;
    switch (shot) {
        case SHOT_OUTFIELD:
            if (shotFrame == 0) {
                VecXYZ home = { 0.0f, 0.0f, 0.0f };

                place(&home, &ballWay, OUTFIELD_DISTANCE, side * 7.0f, 4.0f);
                shotStart = wantedEye;
            }
            wantedEye = shotStart;
            break;
        case SHOT_AHEAD:
            place(ball, &ballWay, 14.0f, 4.0f * side, ball->y + 5.0f);
            break;
        case SHOT_CHASE:
            place(ball, &ballWay, -16.0f, 2.5f * side, ball->y + 6.0f);
            stayOverField(FARTHEST_EYE);
            aimTowardOutfielder();
            break;
        case SHOT_DRONE:
            place(ball, &ballWay, -11.0f, 14.0f * side, ball->y + 8.0f);
            stayOverField(FARTHEST_EYE);
            aimTowardOutfielder();
            break;
        case SHOT_PRESS_BOX:
            setVec(&wantedEye, 6.0f * side, 13.0f, -6.0f + 0.03f * shotFrame);
            break;
        default:
            getFielder(watchedFielder, &outfielder);
            way.x = 0.0f;
            way.z = 1.0f;
            turnWay(&way, outfielder.x, outfielder.z, 1.0f);
            place(&outfielder, &way, -15.0f, 4.0f * side, 6.5f);
            stayOverField(FARTHEST_EYE);
            aimTowardOutfielder();
            break;
    }
}

static BALL_COLLISION_TYPE findSurface(const VecXYZ* from, const VecXYZ* to) {
    VecSrcDst line;
    CollisionStruct hit;

    // The stadium's own y points down.
    line.src.x = from->x;
    line.src.y = -from->y;
    line.src.z = from->z;
    line.dst.x = to->x;
    line.dst.y = -to->y;
    line.dst.z = to->z;
    return (BALL_COLLISION_TYPE)(checkCollision(&line, &hit, COLLISION_CHECK_BOUNDING_BOXES, FALSE) & ~BALL_COLLISION_TYPE_FOUL);
}

static BOOL isBlocked(const VecXYZ* from, const VecXYZ* to) {
    return findSurface(from, to) != BALL_COLLISION_TYPE_NONE;
}

static BOOL isGround(BALL_COLLISION_TYPE surface) {
    switch (surface) {
        case BALL_COLLISION_TYPE_NONE:
        case BALL_COLLISION_TYPE_GRASS:
        case BALL_COLLISION_TYPE_FOUL_LINE:
        case BALL_COLLISION_TYPE_DIRT:
        case BALL_COLLISION_TYPE_ROUGH_TERRAIN:
        case BALL_COLLISION_TYPE_WATER:
            return TRUE;
        default:
            return FALSE;
    }
}

// Whether the camera sees the person, and field instead of a wall behind them.
static BOOL isOpenView(const VecXYZ* person, const VecXYZ* from) {
    f32 x = person->x - from->x;
    f32 z = person->z - from->z;
    f32 distance = getLength(x, z);
    f32 far = 1.0f + OPEN_DEPTH / distance;
    VecXYZ end;
    int i;

    if (isBlocked(person, from)) {
        return FALSE;
    }
    // Through the middle of the picture and both of its sides
    for (i = -1; i <= 1; i++) {
        f32 turn = 0.3f * i;

        setVec(&end, from->x + far * (x + turn * z), from->y + far * (person->y - from->y), from->z + far * (z - turn * x));
        if (!isGround(findSurface(from, &end))) {
            return FALSE;
        }
    }
    return TRUE;
}

static void placeAround(const VecXYZ* person, const VecXZ* front, f32 angle, f32 distance, f32 height) {
    place(person, front, distance * COSF(angle), distance * SINF(angle), height);
}

// Puts the camera near an angle around a person, or the closest one with an open view. Angle 0 is in front.
static void viewPerson(const VecXYZ* person, const VecXZ* front, f32 angle, f32 distance, f32 height) {
    BOOL isStart = shotFrame == 0;
    int i;

    if (isStart) {
        wantedViewAngle = angle;
        wantedViewHeight = height;
        wantedViewNearness = 1.0f;
    }
    if (isStart || shotFrame >= nextViewCheck) {
        nextViewCheck = shotFrame + VIEW_CHECK_FRAMES;
        placeAround(person, front, wantedViewAngle, distance * wantedViewNearness, wantedViewHeight);
        if (!isOpenView(person, &wantedEye)) {
            nextViewCheck = shotFrame + VIEW_SEARCH_FRAMES;
            for (i = 0; i < VIEW_ANGLES * VIEW_HEIGHTS * VIEW_DISTANCES; i++) {
                int turns = i % VIEW_ANGLES;
                int step = i / VIEW_ANGLES;
                f32 tryAngle = angle + VIEW_ANGLE_STEP * (turns % 2 == 0 ? turns / 2 : -(turns / 2 + 1));
                f32 tryHeight = height + VIEW_HEIGHT_STEP * (step % VIEW_HEIGHTS);
                f32 tryNearness = 1.0f;

                for (step /= VIEW_HEIGHTS; step > 0; step--) {
                    tryNearness *= VIEW_DISTANCE_PART;
                }
                placeAround(person, front, tryAngle, distance * tryNearness, tryHeight);
                if (isOpenView(person, &wantedEye)) {
                    wantedViewAngle = tryAngle;
                    wantedViewHeight = tryHeight;
                    wantedViewNearness = tryNearness;
                    break;
                }
            }
        }
    }
    if (isStart) {
        viewAngle = wantedViewAngle;
        viewHeight = wantedViewHeight;
        viewNearness = wantedViewNearness;
    }
    viewAngle += (wantedViewAngle - viewAngle) * VIEW_TURN_PART;
    viewHeight += (wantedViewHeight - viewHeight) * VIEW_TURN_PART;
    viewNearness += (wantedViewNearness - viewNearness) * VIEW_TURN_PART;
    placeAround(person, front, viewAngle, distance * viewNearness, viewHeight);
    // While the camera still turns to an open view, it stays on the person's side of the wall.
    for (i = 0; i < WALL_STEPS; i++) {
        VecXYZ behind;

        behind.x = wantedEye.x + WALL_MARGIN * (wantedEye.x - person->x);
        behind.y = wantedEye.y;
        behind.z = wantedEye.z + WALL_MARGIN * (wantedEye.z - person->z);
        if (!isBlocked(person, &behind)) {
            break;
        }
        wantedEye.x -= WALL_STEP_PART * (wantedEye.x - person->x);
        wantedEye.y += WALL_STEP_UP;
        wantedEye.z -= WALL_STEP_PART * (wantedEye.z - person->z);
    }
    wantedAim = *person;
}

static void takePersonShot(SHOT shot, f32 side) {
    VecXYZ person;
    VecXZ out; // from home plate
    f32 distance;

    if (shot == SHOT_FIELDER || shot == SHOT_CATCH) {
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
        case SHOT_FIELDER:
            viewPerson(&person, &out, 0.35f * side, 9.0f, 2.6f + person.y);
            break;
        case SHOT_CATCH:
            distance = 9.5f - 0.02f * shotFrame;
            if (distance < 7.5f) {
                distance = 7.5f;
            }
            viewPerson(&person, &out, 0.8f * side, distance, 1.7f + 0.8f * person.y);
            break;
        case SHOT_RUNNER:
            viewPerson(&person, &runnerWay, 0.42f * side, 8.5f, 2.2f);
            break;
        case SHOT_HOME_PLATE:
            setVec(&wantedEye, 4.2f, 2.6f, -6.5f);
            wantedAim = person;
            // A runner who has scored goes on to the dugout.
            if (g_Stats.playFrameCounter > SCRIPT->runnerScoredFrame + 25 && getLength(person.x, person.z) > 6.0f) {
                wantedAim = aim;
            }
            break;
        default:
            viewPerson(&person, &runnerWay, 0.48f * side, 8.5f - 0.005f * shotFrame, 2.3f);
            break;
    }
}

// ---- Each frame ----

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

// Puts the ball in the upper part of the picture and the field in the lower one.
static void frameBall(f32 width) {
    f32 half = 0.5f * DEGREES_TO_RADIANS * width;
    f32 edge = PICTURE_HEIGHT * SINF(half) / COSF(half);
    f32 distance = getLength(wantedAim.x - wantedEye.x, wantedAim.z - wantedEye.z);
    f32 slope;

    if (distance < 1.0f) {
        distance = 1.0f;
    }
    slope = (wantedAim.y - wantedEye.y) / distance - BALL_PLACE * edge;
    if (slope > HIGHEST_HORIZON * edge) {
        slope = HIGHEST_HORIZON * edge;
    }
    wantedAim.y = wantedEye.y + slope * distance;
}

static void follow(VecXYZ* at, const VecXYZ* wanted, f32 part) {
    at->x += (wanted->x - at->x) * part;
    at->y += (wanted->y - at->y) * part;
    at->z += (wanted->z - at->z) * part;
}

static void takeShot(void) {
    SHOT shot = (SHOT)cuts[currentCut].shot;
    f32 side = cuts[currentCut].side;

    if (shot <= SHOT_PITCHER) {
        takePitchShot(shot, side);
    } else if (shot <= SHOT_SWING_BEHIND) {
        takeSwingShot(shot);
    } else if (shot <= SHOT_OUTFIELDER) {
        takeFlightShot(shot, side);
    } else {
        takePersonShot(shot, side);
    }
    if (wantedEye.y < CAMERA_LOWEST) {
        wantedEye.y = CAMERA_LOWEST;
    }
    if (shot >= SHOT_OUTFIELD && shot <= SHOT_OUTFIELDER) {
        clearView();
    }
    if (shot >= SHOT_SWING_BEHIND && shot <= SHOT_OUTFIELDER) {
        frameBall(shotStyles[shot].width);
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

// The call can come well after a missed swing, so the ball itself tells when it is at the plate.
static void watchLastStrike(int frame) {
    f32 distance = g_Ball.ballPosition.z;

    if (g_Stats.replayReason != REPLAY_REASON_STRIKEOUT || nextFreeze >= freezeCount || cutCount < 2 ||
        frame + STRIKE_WATCH_FRAMES < SCRIPT->strikeoutFrame) {
        return;
    }
    if (distance < STRIKE_CUT_DISTANCE && currentCut == 0 && cuts[1].frame > frame) {
        cuts[1].frame = frame;
    }
    if (distance < STRIKE_FREEZE_DISTANCE && freezes[nextFreeze].frame > frame) {
        freezes[nextFreeze].frame = frame;
    }
}

// The game itself only looks at the buttons in the middle of a replay, and not while the play is stopped.
static void checkSkip(int frame) {
    int pressed = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        pressed |= g_PadInput[port].trg;
    }
    if ((pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) && g_Stats.replayPending == REPLAY_PENDING_PLAYING &&
        frame >= FIRST_SKIP_FRAME && frame + LEAST_LEFT_TO_SKIP < g_Stats.recordedFrames) {
        g_Stats.replayPending = REPLAY_PENDING_SKIP_FADE_OUT;
        nextFreeze = freezeCount;
        SCRIPT->holdSimulationFrames = 0;
        changeScene(SCENE_TRANSITION_FADE_OUT, 6);
    }
}

BOOL replayCameras_isFrozen(void) {
    return g_Stats.replayInd != 0 && SCRIPT->sceneId == CAM_SCENE_REPLAY_DIRECTED && SCRIPT->holdSimulationFrames != 0;
}

void replayCameras_update(void) {
    int frame = g_Stats.playFrameCounter;

    if (g_Stats.replayInd == 0 || SCRIPT->sceneId != CAM_SCENE_REPLAY_DIRECTED || cutCount == 0) {
        return;
    }
    lastPlayFrame = frame;
    checkSkip(frame);
    watchLastStrike(frame);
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

    if (nextFreeze < freezeCount && frame >= freezes[nextFreeze].frame) {
        SCRIPT->holdSimulationFrames = freezes[nextFreeze].length;
        nextFreeze++;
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
