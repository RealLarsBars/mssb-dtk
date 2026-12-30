#include "game/mods/fielding_mods.h"
#include "game/mods/base_award.h"
#include "game/ball/ball_types.h"
#include "game/fielding/fielder.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "game/math/saturating_increment.h"
#include "game/math/vec_math.h"
#include "game/mods/match_mods.h"
#include "main/system/input_types.h"

#define THROW_CLEAR_DISTANCE 5.0f // from here on the fielder who threw the ball can't catch it again at once
#define THROW_STOPPED_FRAMES 60
#define THROW_STOPPED_SPEED 0.18f

#define PICK_FIRST_FRAME 15
#define PICK_PATH_FRAMES 360 // all of futureCoordsAndDist
#define PICK_PATH_STEP 5
#define PICK_REACH_ABOVE_HEAD 1.0f
#define PICK_NEVER 10000              // for a fielder who can't move
#define PICK_ROW_FRAMES 45            // presses of R this close together go down the list, a later one starts again
#define PICK_WORSE_FRAMES 45          // R leaves out fielders who get to the ball this much later than the first
#define PICK_REACTION_FRAMES 12       // the game switched so shortly before R that the player hadn't seen it
#define PICK_CLOSE_FRAMES 20          // for a ball between two fielders, who get to it this close together
#define PICK_RUNS_BACK_FRAMES 60      // an infielder who has to chase the ball into the outfield counts as this much later
#define PICK_RUNS_BACK_DISTANCE 8.0f
#define PICK_AHEAD_FRAMES 30       // how far a rolling ball gets until a fielder has turned to it
#define PICK_LOW_BALL 2.5f         // low enough to be caught
#define PICK_FRAMES_PER_METER 5.0f // for the infield, where the distance counts
#define PICK_WORSE_INFIELD 30      // 6 m farther away than the closest one
#define PICK_CLOSE_INFIELD 10      // 2 m
#define PICK_OLD_PATH_DISTANCE 2.0f

static BOOL isPicked;
static u8 throwsWhenPicked;
static u16 triedFielders; // a bit for each one that R has given in this row of presses
static s16 framesSincePick;
static s16 lastSelected;
static s16 framesSinceSwitch;

static BOOL isHumanFielding(void) {
    return g_GameLogic.fieldingAIInd[g_GameLogic.fieldingTeamIsHome] == 0;
}

static void makeThrowLoose(void) {
    g_Ball.looseThrowState = LOOSE_THROW_STATE_SHORT_OF_TARGET;
    g_Ball.ballIsLooseInd_unused = 1;
    g_Ball.ballState = BALL_STATE_LOOSE;
    findClosestFieldersToLooseBallAndAssignToGoGetIt();
    g_FieldingLogic.locationThrownTo = COVER_LOCATION_NONE;
    g_Ball.fielderBeingThrownTo = FIELDING_POSITION_NONE;
    g_Ball.looseBall_5FrameCountdown = 5;
}

static BOOL isThrownToBase(void) {
    return g_FieldingLogic.locationThrownTo >= COVER_LOCATION_HOME && g_FieldingLogic.locationThrownTo <= COVER_LOCATION_THIRD;
}

static int getCoveringFielder(void) {
    int location = g_FieldingLogic.locationThrownTo;
    int fielder;

    if (!isThrownToBase()) {
        return FIELDING_POSITION_NONE;
    }
    fielder = g_FieldingLogic.fielderAssignedLocationIndex[location];
    return fielder != g_Ball.throwingFielder ? fielder : FIELDING_POSITION_NONE;
}

// Nobody is going to catch the throw.
static void followLostThrow(void) {
    if (isThrownToBase()) {
        if (g_Ball.framesUntilThrowReachesDest < 1 && !baseAward_give()) {
            makeThrowLoose();
        }
    } else if (VEC_DISTANCE_XZ(&g_Ball.ballPosition, &g_Ball.throwStartingLocation) > THROW_CLEAR_DISTANCE) {
        makeThrowLoose();
    }
}

void mods_followThrow(void) {
    baseAward_isGiven(); // forgets the last play's
    if (!mods_isMatch() || g_Ball.ballState != BALL_STATE_THROWN || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE ||
        g_Ball.catchAnimationTotalFrames != 0) {
        return;
    }
    if (g_Ball.fielderBeingThrownTo < 0) {
        g_Ball.fielderBeingThrownTo = getCoveringFielder();
        if (g_Ball.fielderBeingThrownTo < 0) {
            followLostThrow();
        }
        return;
    }
    // The game only asks this when the receiver is walking or standing, not when they are knocked down.
    checkForAndHandleLooseBalls();
    if (g_Ball.ballState == BALL_STATE_THROWN && g_Ball.framesUntilThrowReachesDest < 1 &&
        g_Ball.framesSinceThrowStarted > THROW_STOPPED_FRAMES && g_Ball.ballVelocity < THROW_STOPPED_SPEED &&
        g_Fielders[g_Ball.fielderBeingThrownTo].catchAnimation == CATCH_ANIMATION_NONE) {
        makeThrowLoose(); // it stopped within the receiver's reach, which the game takes for a catch to come
    }
}

void mods_handOverDash(void) {
    FielderDash* dash = g_FieldingLogic.dashPtr;

    if (mods_isMatch() && isHumanFielding() && dash->sprintingState != DASH_STATE_NONE &&
        dash->dashingFielderIndex >= 0 && g_FieldingLogic.selectedFielder >= 0) {
        dash->dashingFielderIndex = g_FieldingLogic.selectedFielder;
    }
}

// The frames until this fielder can have the ball, if it goes on as it does now. The ball's path has no walls in it, so
// from the wall on the ball counts as lying there.
static int getFramesToBall(int index) {
    InMemFielder* fielder = &g_Fielders[index];
    CoordAndDist* ball = &g_Ball.physicsSubstruct.futureCoordsAndDist[0];
    BOOL isAtWall = FALSE;
    f32 distance;
    int frames;
    int frame;

    if (fielder->onFire != 0 || fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
        return PICK_NEVER;
    }
    for (frame = 0; frame < PICK_PATH_FRAMES; frame += PICK_PATH_STEP) {
        CoordAndDist* next = &g_Ball.physicsSubstruct.futureCoordsAndDist[frame];

        if (next->dist > g_Ball.wallAndBallIntersectionDistFromHome) {
            isAtWall = TRUE;
        }
        if (!isAtWall) {
            ball = next;
        }
        if ((isAtWall || ball->pos.y <= fielder->hitbox[3] + PICK_REACH_ABOVE_HEAD) &&
            VEC_DISTANCE_XZ(&ball->pos, &fielder->pos) <= fielder->hitbox[0] + frame * fielder->joggingSpeed) {
            break;
        }
    }
    frames = frame;
    if (frame >= PICK_PATH_FRAMES) {
        distance = VEC_DISTANCE_XZ(&ball->pos, &fielder->pos) - fielder->hitbox[0];
        if (distance > frame * fielder->joggingSpeed) {
            frames = distance / fielder->joggingSpeed;
        }
    }
    if (index < FIELDING_POSITION_LEFT_FIELD &&
        VEC_LENGTH_XZ(&ball->pos) > fielder->distanceFromHomePlate + PICK_RUNS_BACK_DISTANCE) {
        frames += PICK_RUNS_BACK_FRAMES;
    }
    return frames;
}

static BOOL isInInfield(const VecXYZ* spot) {
    return getBallZoneAwayFromHome(spot->x, spot->z) <= BALL_ZONE_IF_DIRT;
}

// Where the infielders should go for a ball that is in the infield: under a pop fly, or a little ahead of a ball on the
// ground. FALSE: the ball isn't in the infield, or it flies on into the outfield.
static BOOL findInfieldSpot(VecXYZ* spot) {
    const CoordAndDist* path = g_Ball.physicsSubstruct.futureCoordsAndDist;
    BOOL isFly = g_Ball.ballState == BALL_STATE_HIT && g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR;
    int frame = 0;
    int last;

    *spot = g_Ball.ballPosition;
    if (!isInInfield(spot)) {
        return FALSE;
    }
    if (VEC_DISTANCE_XZ(&path->pos, spot) > PICK_OLD_PATH_DISTANCE) {
        return TRUE; // a loose ball that the path isn't for
    }
    while (frame < PICK_PATH_FRAMES - PICK_AHEAD_FRAMES && path[frame].pos.y > PICK_LOW_BALL) {
        frame += PICK_PATH_STEP;
    }
    if (isFly && frame != 0) {
        *spot = path[frame].pos;
        return isInInfield(spot);
    }
    for (last = frame + PICK_AHEAD_FRAMES; frame <= last && isInInfield(&path[frame].pos); frame += PICK_PATH_STEP) {
        *spot = path[frame].pos;
    }
    return TRUE;
}

// In the infield R goes by who is closest to the ball, and leaves the outfielders out.
static int getInfieldFrames(int index, const VecXYZ* spot) {
    const InMemFielder* fielder = &g_Fielders[index];

    if (index >= FIELDING_POSITION_LEFT_FIELD || fielder->onFire != 0 || fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
        return PICK_NEVER;
    }
    return VEC_DISTANCE_XZ(spot, &fielder->pos) * PICK_FRAMES_PER_METER;
}

static int findFirstToBall(int* frames, int skipped) {
    int best = FIELDING_POSITION_NONE;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (!(skipped & (1 << i)) && (best < 0 || frames[i] < frames[best])) {
            best = i;
        }
    }
    return best;
}

static int findNextFielder(void) {
    int frames[PLAYERS_PER_TEAM];
    int selected = g_FieldingLogic.selectedFielder;
    int current = selected >= 0 ? 1 << selected : 0;
    BOOL isFirstPress;
    BOOL isInfield;
    VecXYZ spot;
    int worse;
    int close;
    int first;
    int next;
    int i;

    isInfield = findInfieldSpot(&spot);
    worse = isInfield ? PICK_WORSE_INFIELD : PICK_WORSE_FRAMES;
    close = isInfield ? PICK_CLOSE_INFIELD : PICK_CLOSE_FRAMES;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        frames[i] = isInfield ? getInfieldFrames(i, &spot) : getFramesToBall(i);
    }
    first = findFirstToBall(frames, 0);
    if (framesSincePick > PICK_ROW_FRAMES) {
        triedFielders = 0;
    }
    isFirstPress = triedFielders == 0;
    triedFielders |= current;
    next = findFirstToBall(frames, triedFielders);
    // The first press asks for the fielder who gets there first, so it doesn't leave them for one who is much later.
    if (isFirstPress && selected == first &&
        (framesSinceSwitch < PICK_REACTION_FRAMES || frames[next] > frames[first] + close)) {
        return selected;
    }
    if (next < 0 || frames[next] > frames[first] + worse) {
        // Everyone who has a chance had a turn, so it starts again. If only one has, every press keeps that one.
        triedFielders = current;
        next = findFirstToBall(frames, current);
        if (frames[next] > frames[first] + worse) {
            next = first;
        }
    }
    return next;
}

BOOL mods_pickFielder(int* fielder) {
    int buttons = g_FieldingLogic.fielderInputsLatestFrame;
    int picked = MODS_FIELDER_KEPT;

    *fielder = MODS_FIELDER_KEPT;
    if (!mods_isMatch() || !isHumanFielding()) {
        return FALSE;
    }
    SATURATING_INCREMENT(framesSincePick);
    SATURATING_INCREMENT(framesSinceSwitch);
    if (g_FieldingLogic.selectedFielder != lastSelected) {
        lastSelected = g_FieldingLogic.selectedFielder;
        framesSinceSwitch = 0;
    }
    // A throw, a catch or a fielder who drops the ball ends the choice.
    if (g_Ball.framesSinceHit < PICK_FIRST_FRAME || g_Ball.numberOfThrowsDuringPlay != throwsWhenPicked ||
        g_FieldingLogic.fieldersNeedReassignInd != 0) {
        isPicked = FALSE;
        triedFielders = 0;
        throwsWhenPicked = g_Ball.numberOfThrowsDuringPlay;
    }
    if (g_Ball.framesSinceHit < PICK_FIRST_FRAME ||
        (g_Ball.ballState != BALL_STATE_HIT && g_Ball.ballState != BALL_STATE_LOOSE)) {
        return FALSE;
    }
    if (buttons & INPUT_TRIGGER_Z) {
        isPicked = FALSE;
        triedFielders = 0;
    } else if (buttons & INPUT_TRIGGER_R) {
        picked = findNextFielder();
        framesSincePick = 0;
    } else if (buttons & INPUT_BUTTON_Y) {
        picked = g_FieldingLogic.selectedFielder == FIELDING_POSITION_PITCHER ? FIELDING_POSITION_CATCHER
                                                                              : FIELDING_POSITION_PITCHER;
    } else if (buttons & INPUT_BUTTON_X) {
        picked = FIELDING_POSITION_CATCHER;
    }
    if (picked >= 0) {
        isPicked = TRUE;
        *fielder = picked;
    }
    return isPicked;
}
