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
#include "main/system/main.h"
#include "main/system/memory_stack.h"
#include "main/system/sub.h"
#include "string.h"

#define COASTER_COUNT 2
#define COASTER_RADIUS 7.5f
#define COASTER_TURN 0.8f // degrees a frame. At the edge that is about as fast as a slow fielder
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

// The crowd: three pictures of a row, put together again and again from a sheet with four pictures of each fan.
// tools/mods/stadiums/pinthouse.py puts these four textures first in the file.
#define CROWD_ROW_COUNT 3
#define CROWD_SHEET 3 // the texture after the rows
#define FANS_PER_ROW 7
#define CROWD_WIDTH 256
#define FAN_HEIGHT 64
#define FAN_POSES 6
#define FAN_FLOOR 5    // how far down they stand, to have room for a hop
#define HOP_LENGTH 32  // in crowdTime, as long as the rest between two hops
#define HOP_HEIGHT(time, height) ((time) * (HOP_LENGTH - (time)) * (height) / (HOP_LENGTH * HOP_LENGTH / 4))
// A picture with 256 colors is stored in blocks of 8 by 4.
#define BLOCK_ROW(y) (((y) & ~3) * CROWD_WIDTH + ((y) & 3) * 8)
#define BLOCK_COLUMN(x) (((x) & ~7) * 4 + ((x) & 7))

typedef enum _FAN_KIND {
    FAN_KIND_PINK_PIANTA,
    FAN_KIND_BLUE_PIANTA,
    FAN_KIND_YELLOW_PIANTA,
    FAN_KIND_SHY_GUY,
    FAN_KIND_RED_TOAD,
    FAN_KIND_BLUE_TOAD,
    FAN_KIND_NOKI,
    FAN_KIND_COUNT
} FAN_KIND;

typedef struct _FanSprite {
    s16 x;
    s16 y;
    s16 width; // of one of its four pictures, which are side by side. 0: nobody
} FanSprite;

typedef struct _Fan {
    s16 x;
    u8 kind;
    u8 phase; // so that they don't all move at once
} Fan;

static const FanSprite fanSprites[FAN_KIND_COUNT] = {
    { 0, 0, 64 }, { 0, 64, 64 }, { 0, 128, 64 }, { 0, 192, 32 }, { 128, 192, 32 }, { 0, 256, 32 }, { 128, 256, 32 },
};

static const Fan crowdRows[CROWD_ROW_COUNT][FANS_PER_ROW] = {
    { { -11, FAN_KIND_PINK_PIANTA, 0 },
      { 38, FAN_KIND_SHY_GUY, 40 },
      { 68, FAN_KIND_BLUE_PIANTA, 21 },
      { 113, FAN_KIND_YELLOW_PIANTA, 52 },
      { 158, FAN_KIND_PINK_PIANTA, 33 },
      { 199, FAN_KIND_BLUE_PIANTA, 9 },
      { 0, FAN_KIND_COUNT, 0 } },
    { { -9, FAN_KIND_BLUE_PIANTA, 44 },
      { 30, FAN_KIND_PINK_PIANTA, 15 },
      { 84, FAN_KIND_RED_TOAD, 3 },
      { 111, FAN_KIND_YELLOW_PIANTA, 28 },
      { 160, FAN_KIND_BLUE_PIANTA, 58 },
      { 201, FAN_KIND_PINK_PIANTA, 36 },
      { 0, FAN_KIND_COUNT, 0 } },
    { { -6, FAN_KIND_YELLOW_PIANTA, 12 },
      { 33, FAN_KIND_BLUE_PIANTA, 50 },
      { 74, FAN_KIND_PINK_PIANTA, 25 },
      { 128, FAN_KIND_BLUE_TOAD, 60 },
      { 156, FAN_KIND_YELLOW_PIANTA, 41 },
      { 204, FAN_KIND_NOKI, 18 },
      { 218, FAN_KIND_BLUE_PIANTA, 5 } },
};

static const u8 fanPoses[FAN_POSES] = { 0, 1, 2, 3, 2, 1 };

static int crowdTime;
static u8 crowdRow;
static u8 crowdLastBuffer;

static u8 rowdyState;
static s16 rowdyFrames;

static const VecXZ coasterPlaces[COASTER_COUNT] = { { -19.0f, 76.0f }, { 19.0f, 76.0f } }; // the gaps in the outfield
static const f32 coasterTurns[COASTER_COUNT] = { COASTER_TURN, -COASTER_TURN };
static Control* coasters[COASTER_COUNT];
static f32 coasterAngle;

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

static void turnCoasters(StadiumObject* object) {
    int i;

    coasterAngle += COASTER_TURN;
    if (coasterAngle >= 360.0f) {
        coasterAngle -= 360.0f;
    }
    for (i = 0; i < COASTER_COUNT; i++) {
        if (coasters[i] != NULL) {
            CTRLSetRotation(coasters[i], 0.0f, coasterTurns[i] > 0.0f ? coasterAngle : -coasterAngle, 0.0f);
        }
    }
}

// Puts one picture of a fan in a row. The row goes around: what sticks out on one side comes back on the other.
static void drawFan(u8* row, const u8* sheet, int sheetX, int sheetY, int width, int x, int top) {
    int y;

    for (y = top < 0 ? -top : 0; y < FAN_HEIGHT && top + y < FAN_HEIGHT; y++) {
        const u8* from = sheet + BLOCK_ROW(sheetY + y);
        u8* to = row + BLOCK_ROW(top + y);
        int i;

        for (i = 0; i < width; i++) {
            u8 color = from[BLOCK_COLUMN(sheetX + i)];

            if (color != 0) {
                int column = (x + i) & (CROWD_WIDTH - 1);

                to[BLOCK_COLUMN(column)] = color;
            }
        }
    }
}

// Redraws one of the three rows each frame.
static void moveCrowd(void) {
    TextureBody* textures;
    const u8* sheet;
    u8* row;
    int speed, height, i;

    // The game calls this more than once for some frames, and until the next park, also when this one is gone.
    if (stadiumObjectCollision.objects == NULL || drawBufferIndex == crowdLastBuffer) {
        return;
    }
    crowdLastBuffer = drawBufferIndex;

    switch (g_GameLogic.gameStatus) {
    case GAME_STATUS_HOMERUN_END:
    case GAME_STATUS_HOMERUN_LAP:
    case GAME_STATUS_BATTER_CELEBRATION:
    case GAME_STATUS_CHAMPIONSHIP:
        speed = 3;
        height = 9;
        break;
    case GAME_STATUS_LIVE_BALL:
        speed = 2;
        height = 7;
        break;
    default:
        speed = 1;
        height = 4;
        break;
    }
    crowdTime += speed;

    textures = (TextureBody*)g_StadiumDetails.textures;
    sheet = textures[CROWD_SHEET].pixels;
    row = textures[crowdRow].pixels;
    memset(row, 0, CROWD_WIDTH * FAN_HEIGHT);
    for (i = 0; i < FANS_PER_ROW; i++) {
        const Fan* fan = &crowdRows[crowdRow][i];

        if (fan->kind != FAN_KIND_COUNT) {
            const FanSprite* sprite = &fanSprites[fan->kind];
            int time = crowdTime + fan->phase;
            int hop = time & (2 * HOP_LENGTH - 1);
            int top = FAN_FLOOR - (hop < HOP_LENGTH ? HOP_HEIGHT(hop, height) : 0);
            int pose = fanPoses[(time >> 3) % FAN_POSES];

            drawFan(row, sheet, sprite->x + pose * sprite->width, sprite->y, sprite->width, fan->x, top);
        }
    }
    DCStoreRange(row, CROWD_WIDTH * FAN_HEIGHT);
    crowdRow = (crowdRow + 1) % CROWD_ROW_COUNT;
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

    coasters[0] = findModel("coaster0");
    coasters[1] = findModel("coaster1");
    coasterAngle = 0.0f;
    object->update = turnCoasters;

    crowdTime = 0;
    crowdRow = 0;
    setCrowdTextureSwapFunc((int)moveCrowd);
}

void pinthouse_moveFielders(void) {
    int i, k;

    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL || !newParks_isIn(STADIUM_PIANTA_PINTHOUSE)) {
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        InMemFielder* fielder = &g_Fielders[i];

        for (k = 0; k < COASTER_COUNT; k++) {
            f32 x = fielder->pos.x - coasterPlaces[k].x;
            f32 z = fielder->pos.z - coasterPlaces[k].z;

            if (x * x + z * z < COASTER_RADIUS * COASTER_RADIUS) {
                f32 push = coasterTurns[k] > 0.0f ? COASTER_PUSH : -COASTER_PUSH;

                fielder->pos.x += push * z;
                fielder->pos.z -= push * x;
            }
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
