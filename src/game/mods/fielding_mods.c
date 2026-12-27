#include "game/mods/fielding_mods.h"
#include "game/mods/base_award.h"
#include "game/ball/ball_types.h"
#include "game/fielding/fielder.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "game/math/vec_math.h"
#include "game/mods/match_mods.h"
#include "main/system/input_types.h"

#define THROW_CLEAR_DISTANCE 5.0f // from here on the fielder who threw the ball can't catch it again at once
#define THROW_STOPPED_FRAMES 60
#define THROW_STOPPED_SPEED 0.18f

#define PICK_FIRST_FRAME 15
#define PICK_PATH_FRAMES 240
#define PICK_PATH_STEP 5
#define PICK_REACH_ABOVE_HEAD 1.0f

static BOOL isPicked;
static u8 throwsWhenPicked;
static u16 triedFielders; // a bit for each one that R has given, until all have been tried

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

// The frames until this fielder can have the ball, if it goes on as it does now.
static int getFramesToBall(int index) {
    InMemFielder* fielder = &g_Fielders[index];
    int frame;

    if (fielder->onFire != 0 || fielder->knockoutStatus != KNOCKOUT_STATUS_NONE) {
        return 2 * PICK_PATH_FRAMES;
    }
    for (frame = 0; frame < PICK_PATH_FRAMES; frame += PICK_PATH_STEP) {
        CoordAndDist* ball = &g_Ball.physicsSubstruct.futureCoordsAndDist[frame];

        if (ball->pos.y <= fielder->hitbox[3] + PICK_REACH_ABOVE_HEAD &&
            VEC_DISTANCE_XZ(&ball->pos, &fielder->pos) <= fielder->hitbox[0] + frame * fielder->joggingSpeed) {
            break;
        }
    }
    return frame;
}

static int findNextFielder(void) {
    int selected = g_FieldingLogic.selectedFielder;
    int best = FIELDING_POSITION_NONE;
    int bestFrames = 0;
    f32 bestDistance = 0.0f;
    int i;

    if (selected >= 0) {
        triedFielders |= 1 << selected;
    }
    if (triedFielders == (1 << PLAYERS_PER_TEAM) - 1) {
        triedFielders = 1 << selected;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        int frames;

        if (triedFielders & (1 << i)) {
            continue;
        }
        frames = getFramesToBall(i);
        if (best < 0 || frames < bestFrames ||
            (frames == bestFrames && g_Fielders[i].distanceFromBall < bestDistance)) {
            best = i;
            bestFrames = frames;
            bestDistance = g_Fielders[i].distanceFromBall;
        }
    }
    return best;
}

BOOL mods_pickFielder(int* fielder) {
    int buttons = g_FieldingLogic.fielderInputsLatestFrame;
    int picked = MODS_FIELDER_KEPT;

    *fielder = MODS_FIELDER_KEPT;
    if (!mods_isMatch() || !isHumanFielding()) {
        return FALSE;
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
