#include "game/mods/pinthouse.h"
#include "C3/actor.h"
#include "C3/control.h"
#include "C3/geoPalette.h"
#include "Dolphin/stl.h"
#include "HugeAnimStruct.h"
#include "game/ball/ball_physics.h"
#include "game/ball/ball_types.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "game/stadium/sta_c0.h"
#include "game/stadium/stadium_framework.h"
#include "main/mods/new_parks.h"
#include "main/sound/sound_ids.h"
#include "main/system/memory_stack.h"
#include "string.h"

#define COASTER_X -2.0f
#define COASTER_Z 74.0f
#define COASTER_RADIUS 9.0f
#define COASTER_TURN 0.3f // degrees a frame: a turn takes 20 seconds
#define COASTER_PUSH (COASTER_TURN * 0.0174532925f)

#define MONSTER_END_X -29.0f

// The rowdy Piantas sit in rows that rise behind this line, from right field to center field.
#define ROWDY_CORNERS 3
#define ROWDY_FIRST_ROW 3.6f
#define ROWDY_RISE (8.0f / 13.2f)
#define ROWDY_REACH 3.0f        // from a row's floor to their hands
#define ROWDY_SHALLOW_DEPTH 9.0f // only the front rows throw the ball back
#define ROWDY_CHANCE 20          // percent
#define ROWDY_LOOK_AHEAD 180

#define ROWDY_WIND_UP 40
#define ROWDY_WAIT 150 // for somebody to get to first base. After that they keep the ball
#define ROWDY_THROW_SPEED 1.4f // a fielder's best throws are about 1.2
#define ROWDY_THROW_FRAMES 240
#define ROWDY_THROW_HEIGHT 0.6f // of the height that the receiver reaches

typedef enum _ROWDY_STATE {
    ROWDY_STATE_WATCH,
    ROWDY_STATE_LET_GO, // this one is a home run
    ROWDY_STATE_REACH,  // the ball is on its way to them
    ROWDY_STATE_HOLD,
    ROWDY_STATE_THROWN
} ROWDY_STATE;

static const VecXZ rowdyFront[ROWDY_CORNERS] = {
    { 54.5f, 90.5f }, // 2 m in, so that no throw goes through the seats around the foul pole
    { 36.8f, 102.3f },
    { 22.8f, 114.0f },
};

static u8 rowdyState;
static s16 rowdyFrames;

static Control* coaster;

static Control* findModel(const char* name) {
    u8* file = (u8*)hugeAnimStruct.stadiumFileHeader;
    ActorLayoutFile* layout = (ActorLayoutFile*)(file + *(u32*)file);
    DODisplayDataPtr models = (DODisplayDataPtr)layout->header.geoPaletteName;
    int i;

    for (i = 0; i < layout->header.totalBones; i++) {
        if (strcmp(models->descriptorArray[layout->bones[i].geoFileID].name, name) == 0) {
            return layout->bones[i].orientationCtrl;
        }
    }
    return NULL;
}

static void turnCoaster(StadiumObject* object) {
    f32 x, angle, z;

    CTRLGetRotation(coaster, &x, &angle, &z);
    angle += COASTER_TURN;
    CTRLSetRotation(coaster, 0.0f, angle >= 360.0f ? angle - 360.0f : angle, 0.0f);
}

void pinthouse_load(void) {
    StadiumObject* object;

    // The game's own code always looks at one object at least. This one is never drawn.
    object = _OSAllocFromHeap(0x20, sizeof(StadiumObject));
    memset(object, 0, sizeof(StadiumObject));
    object->cameraBone = -1;
    stadiumObjectCollision.objects = object;
    stadiumObjectCollision.objectCount = 1;
    stadiumObjectCollision.savedObjects = _OSAllocFromHeap(0x20, sizeof(StadiumObject));
    memset(stadiumObjectCollision.savedObjects, 0, sizeof(StadiumObject));

    stadiumObjectCollision.preUpdateFunc = updateGameStatusFlag;
    marioStadium_startSounds();

    coaster = findModel("coaster");
    if (coaster != NULL) {
        CTRLSetRotation(coaster, 0.0f, 0.0f, 0.0f);
        object->update = turnCoaster;
    }
}

void pinthouse_moveFielders(void) {
    int i;

    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL || !newParks_isIn(STADIUM_PIANTA_PINTHOUSE)) {
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        InMemFielder* fielder = &g_Fielders[i];
        f32 x = fielder->pos.x - COASTER_X;
        f32 z = fielder->pos.z - COASTER_Z;

        if (x * x + z * z < COASTER_RADIUS * COASTER_RADIUS) {
            // The speed of the coaster under them, as far as it goes their way. Someone who stands still goes no way.
            f32 push = COASTER_PUSH * (z * fielder->xMovementDir - x * fielder->zMovementDir);

            fielder->pos.x += push * fielder->xMovementDir;
            fielder->pos.z += push * fielder->zMovementDir;
        }
    }
}

BOOL pinthouse_isMonster(const Vec* point) {
    return point->x < MONSTER_END_X && newParks_isIn(STADIUM_PIANTA_PINTHOUSE);
}

// How far a point is behind the front row, or -1 if it is not over the seats.
static f32 getRowdyDepth(f32 x, f32 z) {
    int i;

    for (i = 0; i < ROWDY_CORNERS - 1; i++) {
        f32 sideX = rowdyFront[i + 1].x - rowdyFront[i].x;
        f32 sideZ = rowdyFront[i + 1].z - rowdyFront[i].z;
        f32 length = dolsqrtf2(sideX * sideX + sideZ * sideZ);
        f32 along = ((x - rowdyFront[i].x) * sideX + (z - rowdyFront[i].z) * sideZ) / length;
        f32 depth = ((x - rowdyFront[i].x) * sideZ - (z - rowdyFront[i].z) * sideX) / length;

        if (along >= 0.0f && along <= length && depth >= 0.0f) {
            return depth;
        }
    }
    return -1.0f;
}

static BOOL isInRowdyHands(f32 x, f32 y, f32 z) {
    f32 depth = getRowdyDepth(x, z);

    return depth >= 0.0f && depth <= ROWDY_SHALLOW_DEPTH && y <= ROWDY_FIRST_ROW + depth * ROWDY_RISE + ROWDY_REACH;
}

static f32 getAirFactor(void) {
    return 1.0f - (f32)g_Ball.airResistance / 10000.0f;
}

// Whether the ball comes down in the front rows.
static BOOL isShallowHomeRun(void) {
    Vec position = *(Vec*)&g_Ball.ballPosition;
    Vec velocity = *(Vec*)&g_Ball.physicsSubstruct.velocity;
    f32 air = getAirFactor();
    int i;

    for (i = 0; i < ROWDY_LOOK_AHEAD; i++) {
        if (isInRowdyHands(position.x, position.y, position.z)) {
            return TRUE;
        }
        velocity.x *= air;
        velocity.y = (velocity.y - g_Ball.physicsSubstruct.gravity) * air;
        velocity.z *= air;
        position.x += velocity.x;
        position.y += velocity.y;
        position.z += velocity.z;
    }
    return FALSE;
}

static int getFirstBaseFielder(void) {
    return g_FieldingLogic.fielderAssignedLocationIndex[COVER_LOCATION_FIRST];
}

static void catchHomeRun(void) {
    rowdyState = ROWDY_STATE_HOLD;
    rowdyFrames = 0;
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
    if (!newParks_isIn(STADIUM_PIANTA_PINTHOUSE)) {
        return FALSE;
    }
    if (rowdyState == ROWDY_STATE_WATCH) {
        rowdyState = ROWDY_STATE_LET_GO;
        if (g_Ball.numFieldersWhoHandledBallDuringPlay == 0 && getFirstBaseFielder() >= 0 && isShallowHomeRun() &&
            RandomInt_Game(100) < ROWDY_CHANCE) {
            rowdyState = ROWDY_STATE_REACH;
        }
    }
    if (rowdyState != ROWDY_STATE_REACH) {
        return FALSE;
    }
    if (isInRowdyHands(g_Ball.ballPosition.x, g_Ball.ballPosition.y, g_Ball.ballPosition.z)) {
        catchHomeRun();
    } else if (hasLanded) {
        rowdyState = ROWDY_STATE_LET_GO;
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
    f32 air = getAirFactor();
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

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.matchFramesAndBallAngle.ballOverWallFrames == 0) {
        rowdyState = ROWDY_STATE_WATCH;
    }
    if (rowdyState != ROWDY_STATE_HOLD) {
        return;
    }
    if (!g_Ball.pauseBallMovementWhenInPlant || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
        rowdyState = ROWDY_STATE_LET_GO; // the play is over
        return;
    }
    rowdyFrames++;
    receiver = getFirstBaseFielder();
    if (rowdyFrames >= ROWDY_WIND_UP && receiver >= 0 && g_Fielders[receiver].baseCurrentlyOn == BASE_FIRST) {
        throwToFirstBase(receiver);
    } else if (rowdyFrames >= ROWDY_WAIT) {
        rowdyState = ROWDY_STATE_LET_GO;
        g_Ball.pauseBallMovementWhenInPlant = 0;
        setDeadBall_homeRun();
    }
}
