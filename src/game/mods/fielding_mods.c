#include "game/mods/fielding_mods.h"
#include "game/mods/base_award.h"
#include "game/ball/ball_types.h"
#include "game/fielding/fielder.h"
#include "game/fielding/fielder_types.h"
#include "game/replay/replay_inputs.h"
#include "game/math/vec_math.h"
#include "game/mods/match_mods.h"
#include "main/system/input_types.h"

#define THROW_CLEAR_DISTANCE 5.0f // from here on the fielder who threw the ball can't catch it again at once
#define THROW_STOPPED_FRAMES 60
#define THROW_STOPPED_SPEED 0.18f

#define PICK_LOCKED_FRAMES 15 // after the hit, as in the Gecko code

static int pickedFielder = FIELDING_POSITION_NONE;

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

static int findClosestToBall(void) {
    f32 closestDistance = 0.0f;
    int closest = FIELDING_POSITION_NONE;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        f32 distance = VEC_DISTANCE_XZ(&g_Ball.ballPosition, &g_Fielders[i].pos);

        if (closest < 0 || distance < closestDistance) {
            closest = i;
            closestDistance = distance;
        }
    }
    return closest;
}

int mods_getPickedFielder(void) {
    int buttons = g_FieldingLogic.fielderInputsLatestFrame;

    if (!mods_isMatch() || !isHumanFielding() || g_Ball.framesSinceHit <= PICK_LOCKED_FRAMES ||
        (g_Ball.ballState != BALL_STATE_HIT && g_Ball.ballState != BALL_STATE_LOOSE)) {
        pickedFielder = FIELDING_POSITION_NONE;
    } else if (buttons & INPUT_BUTTON_X) {
        pickedFielder = FIELDING_POSITION_CATCHER;
    } else if (buttons & (INPUT_TRIGGER_L | INPUT_TRIGGER_Z)) {
        pickedFielder = FIELDING_POSITION_NONE;
    } else if (buttons & INPUT_BUTTON_Y) {
        pickedFielder = FIELDING_POSITION_PITCHER;
    } else if (buttons & INPUT_TRIGGER_R) {
        pickedFielder = findClosestToBall();
    }
    return pickedFielder;
}
