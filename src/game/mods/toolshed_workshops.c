#include "game/mods/toolshed_workshops.h"
#include "game/animation/scene_fx.h"
#include "game/ball/ball_physics.h"
#include "game/ball/ball_types.h"
#include "game/fielding/fielder.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/gameplay_tables.h"
#include "game/match_setup/scene_skip.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/hazards_off.h"
#include "game/mods/park_show.h"
#include "game/mods/toolshed_config.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "main/effects/particle_effects.h"
#include "main/mods/new_parks.h"
#include "main/sound/sound_ids.h"
#include "main/system/sub.h"
#include "musyx/musyx.h"

// The outfield wall from the right pole to the left one, as FENCE in tools/mods/stadiums/workshops.py. Places on it are given by
// the side, how far along it they are, and how deep behind its front.
#define SIDE_COUNT 7

typedef enum _WALL_SIDE {
    WALL_SIDE_WOODSHOP_LINE, // from the right pole
    WALL_SIDE_WOODSHOP_ALLEY,
    WALL_SIDE_TOOLSHED_ALLEY, // Triples Alley
    WALL_SIDE_TOOLSHED_CENTER,
    WALL_SIDE_TOOLSHED_LEFT,
    WALL_SIDE_FOUNDRY_ALLEY,
    WALL_SIDE_FOUNDRY_LINE // to the left pole
} WALL_SIDE;

typedef struct _WallSide {
    VecXZ start;
    VecXZ along; // these two have the length 1
    VecXZ out;   // to the field
    f32 length;
    f32 roof; // where the home runs begin
} WallSide;

typedef struct _WallPlace {
    u8 side;
    f32 along;
} WallPlace;

static const VecXZ corners[SIDE_COUNT + 1] = {
    { 56.6090f, 56.6090f }, { 51.2978f, 79.0194f }, { 42.7482f, 89.8489f }, { 32.9032f, 102.3366f },
    { 0.0f, 101.3003f }, { -30.5714f, 98.7095f }, { -50.2615f, 76.6877f }, { -62.1015f, 62.1015f },
};

static const f32 roofs[SIDE_COUNT] = { 7.3152f, 7.3152f, 6.096f, 6.096f, 5.2f, 5.8f, 5.8f };

static WallSide sides[SIDE_COUNT];

// The furnaces, as FURNACES in workshops.py.
#define FURNACE_COUNT 4
#define FURNACE_HALF 1.4f
#define FURNACE_HIGH 2.05f
#define FURNACE_MIDDLE 1.1f
#define FURNACE_SWIRL 0.6f   // how far around the middle it swirls
#define FURNACE_DEPTH 0.7f
#define CHIMNEY_DEPTH 2.2f
#define CHIMNEY_TOP 8.4f

static const WallPlace furnaces[FURNACE_COUNT] = {
    { WALL_SIDE_FOUNDRY_ALLEY, 2.9541f },
    { WALL_SIDE_FOUNDRY_ALLEY, 14.7703f },
    { WALL_SIDE_FOUNDRY_ALLEY, 26.5865f },
    { WALL_SIDE_FOUNDRY_LINE, 9.3933f },
};

// Over the furnaces, and over the low part of the toolshed beside them, is a floor on which the Bros work. A ball that lands
// there is in play: it rolls along the floor to the closest furnace of that floor.
#define FLOOR_HEIGHT 2.46f
#define FLOOR_DEEP 3.7f
#define FLOOR_LANE 1.1f       // how deep it rolls, before the Bros and behind what stands at the edge
#define FLOOR_CORNER 2.0f     // a side's floor goes on around the corner this far
#define FLOOR_MOUTH_DEPTH 1.4f
#define FLOOR_MOUTH_MIDDLE 3.35f
#define FLOOR_SWIRL 0.45f
#define FLOOR_FURNACE_HALF 1.95f

typedef enum _HOT_BALL_STATE {
    HOT_BALL_STATE_NONE,
    HOT_BALL_STATE_ROLL,    // on the upper floor, to a furnace
    HOT_BALL_STATE_FURNACE, // swirls in the mouth
    HOT_BALL_STATE_CHIMNEY, // out of sight
    HOT_BALL_STATE_FLIGHT,  // to an outfielder
    HOT_BALL_STATE_HOLD,    // in the hands
    HOT_BALL_STATE_BOBBLE   // on the way to the next hands
} HOT_BALL_STATE;

static u8 hotState;
static s16 hotFrames;     // in this state
static s16 hotTotal;      // in all states
static s16 hotWay;        // how many frames the flight or the bobble takes
static s8 hotFurnace;
static s8 hotHolder;      // whose hands it is in, or it goes to
static u8 hotBobbles;     // that are left
static Vec hotStart;
static Vec hotGoal;
static BOOL isUpstairs;   // it went into a furnace of the upper floor
static u8 rollSide;       // where it is on that floor
static f32 rollAlong;
static f32 rollDepth;
static f32 rollSpeed;
static f32 rollFall;      // its speed upward
static f32 rollIn;        // and to the back wall, from the hit

// The tapes, as TAPES in workshops.py.
#define TAPE_COUNT 10
#define TAPE_HEIGHT 0.62f // of the slot
#define TAPE_HOOK_HEIGHT 0.95f
#define TAPE_PEEK 0.8f
#define TAPE_BACK_FRAMES 20
#define TAPE_FEET_AWAY 0.35f // the hook sits in front of the fielder's middle
#define TAPE_BEHIND_SLOT 0.3f // so much of it is still in the wall
#define TAPE_SCALE 2.0f // of the model. Its points are made smaller by this, as they can't be far enough apart for a long tape.
#define TAPE_LEAST_LENGTH 1.2f // longer than the hook, so that the far points can be told from the others
#define TAPE_FAR_POINTS 0.3f // and are behind this in the model
#define TAPE_FILE_HIGHEST 0.2f // in the file, the hook is higher than this
#define TAPE_MARKS 1.6f // meters of tape in its picture

static const WallPlace tapePlaces[TAPE_COUNT] = {
    { WALL_SIDE_TOOLSHED_ALLEY, 3.9755f },   { WALL_SIDE_TOOLSHED_ALLEY, 11.9266f },
    { WALL_SIDE_TOOLSHED_CENTER, 4.1149f },  { WALL_SIDE_TOOLSHED_CENTER, 12.3447f },
    { WALL_SIDE_TOOLSHED_CENTER, 20.5746f }, { WALL_SIDE_TOOLSHED_CENTER, 28.8044f },
    { WALL_SIDE_TOOLSHED_LEFT, 3.8351f },    { WALL_SIDE_TOOLSHED_LEFT, 11.5054f },
    { WALL_SIDE_TOOLSHED_LEFT, 19.1756f },   { WALL_SIDE_TOOLSHED_LEFT, 26.8459f },
};

typedef enum _TAPE_STATE {
    TAPE_STATE_IN,
    TAPE_STATE_RATTLE, // about to shoot out
    TAPE_STATE_OUT,    // on its way to the fielder
    TAPE_STATE_YANK,
    TAPE_STATE_BACK
} TAPE_STATE;

// There is one a play.
static struct {
    Control* model;
    DODisplayLayout* layout;
    u8 state;
    s8 place;
    s8 fielder;
    BOOL wasOut;    // in this play
    BOOL isDodged;  // the computer's fielder is going to jump over it
    BOOL isGettingUp; // the fielder, after the yank
    s16 frames;     // in this state
    f32 reach;      // how far out the hook is, or was when it went back
    Vec tip;
} tape;


// The panels of the woodshop, as PANELS in workshops.py. A stud stands at both ends of each.
#define PANEL_TOP 3.6f
#define PANELS_LINE 8
#define PANELS_ALLEY 3
#define PANEL_WIDTH_LINE 2.8789f
#define PANEL_WIDTH_ALLEY 3.3114f
#define PANEL_LEAST 0.004f

typedef enum _PANEL {
    PANEL_THIN,
    PANEL_NORMAL,
    PANEL_THICK,
    PANEL_TARP
} PANEL;

static const u8 linePanels[PANELS_LINE] = { PANEL_NORMAL, PANEL_THICK, PANEL_NORMAL, PANEL_TARP, PANEL_THICK, PANEL_THIN, PANEL_NORMAL, PANEL_THICK };
static const u8 alleyPanels[PANELS_ALLEY] = { PANEL_NORMAL, PANEL_THIN, PANEL_THICK };
static const f32 panelRestitutions[3] = { PANEL_PLYWOOD_THIN, PANEL_PLYWOOD, PANEL_PLYWOOD_THICK };

#define GAME_WALL_KEPT 0.3f // what fairOrFoulBall leaves of a ball's speed at a wall, in stadiumWallHitSpeedKept

// The planks: from home plate's clay to the poles. Their outer edge is the one that the foul lines have always had.
#define PLANK_OUTSIDE -0.21f
#define PLANK_INSIDE 0.45f
#define PLANK_START 2.2f
#define PLANK_HEIGHT 0.3f // the middle of a ball that touches them
#define ROOT_HALF 0.70711f

static f32 plankSpeed; // of the ball in the frame before, or 0
static s16 insideFrames;

static Control* hotBall;
static Control* swirl;

BOOL toolshed_hasHazards(void) {
    return newParks_isIn(STADIUM_HAMMER_TOOLSHED) && !mods_areHazardsOff();
}

BOOL workshops_hasBall(void) {
    return hotState != HOT_BALL_STATE_NONE;
}

static void getPlace(int side, f32 along, f32 depth, f32 y, Vec* out) {
    const WallSide* wall = &sides[side];

    out->x = wall->start.x + along * wall->along.x - depth * wall->out.x;
    out->y = y;
    out->z = wall->start.z + along * wall->along.z - depth * wall->out.z;
}

// Where a point is as seen from a side of the wall. Returns how deep it is behind the front, below 0 on the field.
static f32 findOnSide(int side, f32 x, f32 z, f32* along) {
    const WallSide* wall = &sides[side];

    x -= wall->start.x;
    z -= wall->start.z;
    *along = x * wall->along.x + z * wall->along.z;
    return -(x * wall->out.x + z * wall->out.z);
}

void workshops_burst(const Vec* place, int count, int least, int most) {
    // Fire that flies apart.
    static RotatingParticleParams fire = {
        NULL, 0, 6, { 14, 26 }, { 9000, 16000 }, { -2000000, 2000000 }, { 40000, 80000 }, -200, 0xFFFFFFFF, 0, 12, 1, { 0, 0 }, { 0, 0 }, 1,
    };
    Vec at = *place;

    if (g_SceneEffects.texture == 0) {
        return;
    }
    fire.texture = (void*)g_SceneEffects.texture;
    fire.count = count;
    fire.size[0] = least;
    fire.size[1] = most;
    at.y = -at.y; // y is down for the particles
    spawnRotatingParticles(&at, NULL, &fire);
}

static void sound(int id, const Vec* place) {
    playSoundEffectAtPosition(id, place->x, place->y, place->z);
}

static BOOL isPlaying(void) {
    return g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && g_Ball.deadBallReason == DEAD_BALL_REASON_NONE;
}

static BOOL canCatch(int fielder) {
    return g_Fielders[fielder].knockoutStatus == KNOCKOUT_STATUS_NONE;
}

// Where a fielder can take the ball, always a little away from the walls.
static void getHands(int fielder, Vec* out) {
    int i;

    out->x = g_Fielders[fielder].pos.x;
    out->y = FURNACE_CATCH_HEIGHT;
    out->z = g_Fielders[fielder].pos.z;
    for (i = 0; i < SIDE_COUNT; i++) {
        f32 along;
        f32 depth = findOnSide(i, out->x, out->z, &along);

        if (along > -1.0f && along < sides[i].length + 1.0f && depth > -FURNACE_FIELD_MARGIN && depth < 6.0f) {
            out->x += (depth + FURNACE_FIELD_MARGIN) * sides[i].out.x;
            out->z += (depth + FURNACE_FIELD_MARGIN) * sides[i].out.z;
        }
    }
}

static f32 getDistance(int fielder, const Vec* place) {
    f32 x = g_Fielders[fielder].pos.x - place->x;
    f32 z = g_Fielders[fielder].pos.z - place->z;

    return dolsqrtf2(x * x + z * z);
}

// The one of them who is closest to a place, or -1.
static int findNearest(const Vec* place, int first, int except, f32 most) {
    int best = -1;
    int i;

    for (i = first; i < PLAYERS_PER_TEAM; i++) {
        f32 distance;

        if (i == except || !canCatch(i)) {
            continue;
        }
        distance = getDistance(i, place);
        if (distance < most) {
            most = distance;
            best = i;
        }
    }
    return best;
}

// The game's own panic of someone on fire, for as long as they have the ball.
static void setPanic(int fielder, BOOL isOn) {
    if (fielder < 0) {
        return;
    }
    if (isOn) {
        if (canCatch(fielder)) {
            fielder_setOnFire(fielder, 0);
            g_Fielders[fielder].onFireCountdown = HOT_POTATO_LIMIT;
        }
    } else if (g_Fielders[fielder].onFire != 0) {
        g_Fielders[fielder].onFire = 0;
        g_Fielders[fielder].currentVelocity = 0.0f;
        g_Fielders[fielder].velocityX = 0.0f;
        g_Fielders[fielder].velocityZ = 0.0f;
    }
}

static void setHotState(int state) {
    hotState = state;
    hotFrames = 0;
}

static void stopHotBall(void) {
    if (hotState >= HOT_BALL_STATE_HOLD) {
        setPanic(hotHolder, FALSE);
    }
    setHotState(HOT_BALL_STATE_NONE);
    g_Ball.pauseBallMovementWhenInPlant = 0;
}

// Which furnace the ball is about to go into, or -1.
static int findFurnace(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    const Vec* speed = (const Vec*)&g_Ball.physicsSubstruct.velocity;
    int i;

    for (i = 0; i < FURNACE_COUNT; i++) {
        const WallSide* wall = &sides[furnaces[i].side];
        f32 along, away, closer, share, y;

        away = -findOnSide(furnaces[i].side, ball->x, ball->z, &along);
        closer = -(speed->x * wall->out.x + speed->z * wall->out.z);
        // It gets to the wall in this frame.
        if (closer < FURNACE_SLOWEST || away < -FURNACE_TOUCH || away - closer > FURNACE_TOUCH) {
            continue;
        }
        share = away > FURNACE_TOUCH ? (away - FURNACE_TOUCH) / closer : 0.0f;
        along += share * (speed->x * wall->along.x + speed->z * wall->along.z) - furnaces[i].along;
        y = ball->y + share * speed->y;
        if (along > -FURNACE_HALF && along < FURNACE_HALF && y < FURNACE_HIGH) {
            return i;
        }
    }
    return -1;
}

// A ball that rolls to a furnace too slowly to get there is drawn in.
static void drawSlowBall(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    Vec* speed = (Vec*)&g_Ball.physicsSubstruct.velocity;
    int i;

    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR || ball->y > FURNACE_DRAW_HEIGHT) {
        return;
    }
    for (i = 0; i < FURNACE_COUNT; i++) {
        const WallSide* wall = &sides[furnaces[i].side];
        f32 along;
        f32 away = -findOnSide(furnaces[i].side, ball->x, ball->z, &along);
        f32 closer = -(speed->x * wall->out.x + speed->z * wall->out.z);

        along -= furnaces[i].along;
        if (along > -FURNACE_HALF && along < FURNACE_HALF && away > -FURNACE_TOUCH && away < FURNACE_DRAW_REACH &&
            closer > -FURNACE_DRAW_LEAVES && closer < FURNACE_DRAW_SPEED) {
            speed->x -= FURNACE_DRAW * wall->out.x;
            speed->z -= FURNACE_DRAW * wall->out.z;
            return;
        }
    }
}

// The sides with an upper floor, with the furnace that is the closest one on the way along it.
static int findFloor(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    int i;

    for (i = WALL_SIDE_TOOLSHED_LEFT; i < SIDE_COUNT; i++) {
        f32 along;
        f32 depth = findOnSide(i, ball->x, ball->z, &along);

        if (depth > 0.0f && depth < FLOOR_DEEP + 0.3f && ball->y > FLOOR_HEIGHT - 0.1f && ball->y < sides[i].roof &&
            along > (i == WALL_SIDE_TOOLSHED_LEFT ? 0.0f : -FLOOR_CORNER) &&
            along < sides[i].length + (i == SIDE_COUNT - 1 ? 0.0f : FLOOR_CORNER)) {
            rollSide = i;
            rollAlong = along;
            rollDepth = depth;
            return i;
        }
    }
    return -1;
}

static int findFloorFurnace(void) {
    int side = rollSide == WALL_SIDE_TOOLSHED_LEFT ? WALL_SIDE_FOUNDRY_ALLEY : rollSide;
    f32 along = rollSide == WALL_SIDE_TOOLSHED_LEFT ? 0.0f : rollAlong;
    f32 least = 1000.0f;
    int best = 0;
    int i;

    for (i = 0; i < FURNACE_COUNT; i++) {
        f32 away = furnaces[i].along - along;

        if (away < 0.0f) {
            away = -away;
        }
        if (furnaces[i].side == side && away < least) {
            least = away;
            best = i;
        }
    }
    return best;
}

// Takes the ball out of the game's hands. It counts as a hit off the wall, that nobody can catch for an out any more.
static void takeBall(int furnace) {
    BOOL wasInAir = g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR;

    hotFurnace = furnace;
    hotHolder = -1;
    hotTotal = 0;
    fairOrFoulBall(BALL_COLLISION_TYPE_WALL);
    if (wasInAir) {
        g_Ball.ballHitGrroundDistanceFromHome = g_Ball.ballDistanceFromHome;
    }
    if (g_Ball.framesOnGroundUntilPickedUp == 0) {
        g_Ball.framesOnGroundUntilPickedUp = 1;
    }
    setValsForPlantCatches();
    g_Ball.physicsSubstruct.velocity.x = 0.0f;
    g_Ball.physicsSubstruct.velocity.y = 0.0f;
    g_Ball.physicsSubstruct.velocity.z = 0.0f;
}

static void enterFurnace(void) {
    hotStart = *(Vec*)&g_Ball.ballPosition;
    setHotState(HOT_BALL_STATE_FURNACE);
    workshops_burst(&hotStart, 9, 50000, 90000);
    sound(SFX_MARIO_HAND_FIRE, &hotStart);
}

static void landOnFloor(void) {
    const VecXZ* out = &sides[rollSide].out;

    rollFall = g_Ball.physicsSubstruct.velocity.y;
    rollIn = -(g_Ball.physicsSubstruct.velocity.x * out->x + g_Ball.physicsSubstruct.velocity.z * out->z);
    rollSpeed = FLOOR_ROLL_START;
    takeBall(findFloorFurnace());
    isUpstairs = TRUE;
    setHotState(HOT_BALL_STATE_ROLL);
    sound(SFX_WALL_HIT_YOSHI_PARK, (Vec*)&g_Ball.ballPosition);
}

static f32 approach(f32 from, f32 to, f32 step) {
    if (to > from) {
        return from + step < to ? from + step : to;
    }
    return from - step > to ? from - step : to;
}

// How deep the floor is where the ball is: up to the back wall, or to the front of a furnace.
static f32 getFloorBack(void) {
    int i;

    for (i = 0; i < FURNACE_COUNT; i++) {
        f32 away = rollAlong - furnaces[i].along;

        if (furnaces[i].side == rollSide && away > -FLOOR_FURNACE_HALF && away < FLOOR_FURNACE_HALF) {
            return FLOOR_MOUTH_DEPTH - FLOOR_BALL_SIZE;
        }
    }
    return FLOOR_DEEP - FLOOR_BALL_SIZE;
}

// Falls on the floor, and rolls along it faster and faster until it is before the furnace.
static void rollBall(void) {
    const WallPlace* furnace = &furnaces[hotFurnace];
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    f32 y = ball->y + rollFall;
    f32 back = getFloorBack();

    rollFall -= FLOOR_GRAVITY;
    if (y < FLOOR_HEIGHT + FLOOR_BALL_SIZE) {
        y = FLOOR_HEIGHT + FLOOR_BALL_SIZE;
        rollFall = rollFall < -3.0f * FLOOR_GRAVITY ? -FLOOR_BOUNCE * rollFall : 0.0f;
    }
    if (rollDepth > back) {
        // It came from the side to a furnace that stands farther out.
        back = approach(rollDepth, back, 2.0f * FLOOR_LANE_SPEED);
    }
    rollDepth += rollIn;
    if (rollDepth > back) {
        rollDepth = back;
        if (rollIn > 0.0f) {
            rollIn *= -FLOOR_BOUNCE;
        }
    }
    if (rollDepth < FLOOR_LANE && rollIn < 0.0f) {
        rollIn = 0.0f;
    }
    rollIn *= FLOOR_SLOWS;
    if (rollIn < FLOOR_LANE_SPEED && rollIn > -FLOOR_LANE_SPEED) {
        rollIn = 0.0f;
        rollDepth = approach(rollDepth, FLOOR_LANE, FLOOR_LANE_SPEED);
    }
    if (rollSpeed < FLOOR_ROLL_MOST) {
        rollSpeed += FLOOR_ROLL_FASTER;
    }
    if (rollSide != furnace->side) {
        // Around the corner. How far past the end of a side its floor goes there depends on the depth.
        const WallSide* from = &sides[rollSide];
        const WallSide* to = &sides[furnace->side];
        f32 cross = from->along.x * to->along.z - from->along.z * to->along.x;
        f32 past = rollDepth * cross / (1.0f + from->along.x * to->along.x + from->along.z * to->along.z);

        if (past < 0.0f) {
            past = -past;
        }
        rollAlong += rollSpeed;
        if (rollAlong >= from->length + past) {
            rollAlong = rollAlong - from->length - 2.0f * past;
            rollSide = furnace->side;
        }
    } else {
        rollAlong = approach(rollAlong, furnace->along, rollSpeed);
    }
    getPlace(rollSide, rollAlong, rollDepth, y, ball);
    if (rollSide == furnace->side && rollAlong == furnace->along && rollDepth == FLOOR_LANE && y < FLOOR_HEIGHT + 1.0f) {
        enterFurnace();
    }
}

static f32 getMouthHeight(void) {
    return isUpstairs ? FLOOR_MOUTH_MIDDLE : FURNACE_MIDDLE;
}

// Around and around, closer to the middle and deeper in.
static void swirlBall(void) {
    const WallPlace* furnace = &furnaces[hotFurnace];
    f32 way = (f32)hotFrames / (f32)FURNACE_CAPTURE_DELAY;
    f32 size = (isUpstairs ? FLOOR_SWIRL : FURNACE_SWIRL) * (1.0f - way);
    f32 front = isUpstairs ? FLOOR_MOUTH_DEPTH : 0.0f;
    f32 grab = way < 0.2f ? 5.0f * way : 1.0f;
    f32 side, up;
    Vec place;

    getComponentsFromRad(way * way * 22.0f, &side, &up);
    getPlace(furnace->side, furnace->along + size * side, front + FURNACE_DEPTH * way - 0.2f, getMouthHeight() + size * up,
             &place);
    g_Ball.ballPosition.x = hotStart.x + grab * (place.x - hotStart.x);
    g_Ball.ballPosition.y = hotStart.y + grab * (place.y - hotStart.y);
    g_Ball.ballPosition.z = hotStart.z + grab * (place.z - hotStart.z);
    if (hotFrames % 5 == 0) {
        workshops_burst((Vec*)&g_Ball.ballPosition, 3, 30000, 60000);
    }
}

static void leaveChimney(void) {
    f32 distance;

    hotHolder = findNearest(&hotStart, FIELDING_POSITION_LEFT_FIELD, -1, 1000.0f);
    if (hotHolder < 0) {
        hotHolder = findNearest(&hotStart, FIELDING_POSITION_PITCHER, -1, 1000.0f);
    }
    if (hotHolder < 0) {
        hotHolder = FIELDING_POSITION_LEFT_FIELD; // they are all down
    }
    getHands(hotHolder, &hotGoal);
    distance = getDistance(hotHolder, &hotStart);
    hotWay = (s16)(distance / FURNACE_ARC_SPEED);
    if (hotWay < FURNACE_ARC_FRAMES_MIN) {
        hotWay = FURNACE_ARC_FRAMES_MIN;
    } else if (hotWay > FURNACE_ARC_FRAMES_MAX) {
        hotWay = FURNACE_ARC_FRAMES_MAX;
    }
    hotBobbles = HOT_POTATO_BOBBLES_MIN + RandomInt_Game(HOT_POTATO_BOBBLES_MAX - HOT_POTATO_BOBBLES_MIN + 1);
    setHotState(HOT_BALL_STATE_FLIGHT);
    workshops_burst(&hotStart, 16, 80000, 160000);
    sound(SFX_STAR_SWING_MARIO_LUIGI, &hotStart);
}

// Along a high curve to the hands, wherever these go. Returns TRUE when it is there.
static BOOL flyToHands(f32 height) {
    f32 way = (f32)hotFrames / (f32)hotWay;
    f32 follow = 1.0f / (f32)(hotWay - hotFrames + 1);
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    Vec hands;

    getHands(hotHolder, &hands);
    if (follow < FURNACE_HOMING) {
        follow = FURNACE_HOMING;
    }
    hotGoal.x += follow * (hands.x - hotGoal.x);
    hotGoal.y += follow * (hands.y - hotGoal.y);
    hotGoal.z += follow * (hands.z - hotGoal.z);
    ball->x = hotStart.x + way * (hotGoal.x - hotStart.x);
    ball->y = hotStart.y + way * (hotGoal.y - hotStart.y) + 4.0f * height * way * (1.0f - way);
    ball->z = hotStart.z + way * (hotGoal.z - hotStart.z);
    if (hotFrames % 3 == 0) {
        workshops_burst(ball, 3, 40000, 80000);
    }
    return hotFrames >= hotWay;
}

static void bobble(void) {
    int next;

    hotStart = *(Vec*)&g_Ball.ballPosition;
    next = findNearest(&hotStart, FIELDING_POSITION_PITCHER, hotHolder, HOT_POTATO_HANDOFF_RADIUS);
    hotBobbles--;
    setHotState(HOT_BALL_STATE_BOBBLE);
    hotWay = HOT_POTATO_JUGGLE_FRAMES;
    if (next >= 0) {
        setPanic(hotHolder, FALSE);
        hotHolder = next;
        hotWay = HOT_POTATO_LOB_FRAMES;
    }
    getHands(hotHolder, &hotGoal);
    workshops_burst(&hotStart, 8, 50000, 90000);
    sound(SFX_BOBBLE, &hotStart);
}

// The ball is an ordinary one again.
static void coolDown(void) {
    stopHotBall();
    setBallInactiveVariables();
    g_Ball.AtBat_ContactResult = BALL_RESULT_TYPE_LANDED;
}

static void catchHotBall(void) {
    int fielder = hotHolder;

    coolDown();
    if (g_Ball.framesOnGroundUntilPickedUp == 0) {
        g_Ball.framesOnGroundUntilPickedUp = 1; // no out for the batter
    }
    g_Fielders[fielder].bobble = 0;
    updateVariablesPostCatch(fielder);
    // Choosing new fielders is for a loose ball. With the ball in someone's hands, everyone would stand still until the play ends.
    g_FieldingLogic.fieldersNeedReassignInd = 0;
    sound(SFX_BALL_CAUGHT, (Vec*)&g_Fielders[fielder].pos);
}

static BOOL isLobbed(void) {
    return hotWay == HOT_POTATO_LOB_FRAMES;
}

static void updateHotBall(void) {
    if (!g_Ball.pauseBallMovementWhenInPlant || !isPlaying()) {
        stopHotBall(); // the play is over
        return;
    }
    hotFrames++;
    if (++hotTotal >= HOT_POTATO_LIMIT || (hotHolder >= 0 && !canCatch(hotHolder) && hotState >= HOT_BALL_STATE_HOLD)) {
        // Whoever had it lies on the ground, and so does the ball.
        coolDown();
        return;
    }
    switch (hotState) {
    case HOT_BALL_STATE_ROLL:
        rollBall();
        break;
    case HOT_BALL_STATE_FURNACE:
        swirlBall();
        if (hotFrames >= FURNACE_CAPTURE_DELAY) {
            setHotState(HOT_BALL_STATE_CHIMNEY);
        }
        break;
    case HOT_BALL_STATE_CHIMNEY:
        getPlace(furnaces[hotFurnace].side, furnaces[hotFurnace].along, CHIMNEY_DEPTH,
                 getMouthHeight() + (CHIMNEY_TOP - getMouthHeight()) * (f32)hotFrames / (f32)FURNACE_CHIMNEY_DELAY, &hotStart);
        *(Vec*)&g_Ball.ballPosition = hotStart;
        if (hotFrames >= FURNACE_CHIMNEY_DELAY) {
            leaveChimney();
        }
        break;
    case HOT_BALL_STATE_FLIGHT:
        if (flyToHands(FURNACE_ARC_HEIGHT)) {
            setHotState(HOT_BALL_STATE_HOLD);
            setPanic(hotHolder, TRUE);
        }
        break;
    case HOT_BALL_STATE_HOLD:
        getHands(hotHolder, (Vec*)&g_Ball.ballPosition);
        if (hotFrames >= HOT_POTATO_HOLD_FRAMES) {
            bobble();
        }
        break;
    case HOT_BALL_STATE_BOBBLE:
        if (flyToHands(isLobbed() ? HOT_POTATO_LOB_HEIGHT : HOT_POTATO_JUGGLE_HEIGHT)) {
            if (hotBobbles == 0) {
                catchHotBall();
            } else {
                setHotState(HOT_BALL_STATE_HOLD);
                setPanic(hotHolder, TRUE);
            }
        }
        break;
    }
}

// What the wall of the woodshop does to a ball that has just hit it. The game has already turned the ball around, and has left
// it as much of its speed as every wall does.
static void hitPanel(void) {
    const u8* kinds = linePanels;
    f32 width = PANEL_WIDTH_LINE;
    int side = WALL_SIDE_WOODSHOP_LINE;
    int count = PANELS_LINE;
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    Vec* speed = (Vec*)&g_Ball.physicsSubstruct.velocity;
    f32 along, depth, rest, share;
    int panel;

    depth = findOnSide(side, ball->x, ball->z, &along);
    if (along > sides[side].length) {
        kinds = alleyPanels;
        width = PANEL_WIDTH_ALLEY;
        side = WALL_SIDE_WOODSHOP_ALLEY;
        count = PANELS_ALLEY;
        depth = findOnSide(side, ball->x, ball->z, &along);
    }
    panel = (int)(along / width);
    if (along < 0.0f || panel >= count || depth < -0.6f || depth > 1.5f || ball->y > sides[side].roof) {
        return;
    }
    rest = along - width * (f32)panel;
    if (rest < PANEL_STUD_REACH || rest > width - PANEL_STUD_REACH) {
        share = PANEL_STUD_RESTITUTION / GAME_WALL_KEPT;
        sound(SFX_BALL_HIT_STONE, ball);
    } else if (ball->y > PANEL_TOP) {
        return;
    } else if (kinds[panel] == PANEL_TARP) {
        speed->x *= PANEL_TARP_RESTITUTION / GAME_WALL_KEPT;
        speed->y = -PANEL_TARP_FALL;
        speed->z *= PANEL_TARP_RESTITUTION / GAME_WALL_KEPT;
        g_Ball.physicsSubstruct.acceleration.x = 0.0f;
        g_Ball.physicsSubstruct.acceleration.z = 0.0f;
        g_FieldingLogic.fieldersNeedReassignInd = 1; // it is not where they expected it, as with the things in other stadiums
        sound(SFX_BOUNCE_ROUGH_TERRAIN, ball);
        return;
    } else {
        share = panelRestitutions[kinds[panel]] / GAME_WALL_KEPT;
        sound(SFX_WALL_HIT_YOSHI_PARK, ball);
    }
    speed->x *= share;
    speed->y *= share;
    speed->z *= share;
    g_FieldingLogic.fieldersNeedReassignInd = 1;
}

static BOOL isOnPlanks(void) {
    f32 x = g_Ball.ballPosition.x < 0.0f ? -g_Ball.ballPosition.x : g_Ball.ballPosition.x;
    f32 z = g_Ball.ballPosition.z;
    f32 inside = (z - x) * ROOT_HALF;

    return inside > PLANK_OUTSIDE && inside < PLANK_INSIDE && (x + z) * ROOT_HALF > PLANK_START && g_Ball.ballPosition.y < PLANK_HEIGHT;
}

static void updatePlanks(void) {
    Vec* speed = (Vec*)&g_Ball.physicsSubstruct.velocity;
    f32 now, want;

    if (!isOnPlanks()) {
        plankSpeed = 0.0f;
        return;
    }
    now = dolsqrtf2(speed->x * speed->x + speed->z * speed->z);
    want = now;
    if (g_Ball.ballIsRollingIndicator) {
        // It never gets faster than it was.
        if (now > 0.02f && now < plankSpeed) {
            want = PLANK_ROLLING_KEPT * plankSpeed;
        }
    } else if (g_Ball.framesSinceLastBounce == 0) {
        want = PLANK_BOUNCE_KEPT * now;
        // After the first bounce the ball already keeps nearly all of its speed upward.
        if (g_Ball.framesOnGroundUntilPickedUp == 1 && speed->y > 0.01f) {
            f32 more = PLANK_RESTITUTION * speed->y;

            if (more > PLANK_MOST_BOUNCE) {
                more = speed->y > PLANK_MOST_BOUNCE ? speed->y : PLANK_MOST_BOUNCE;
            }
            speed->y = more;
            sndFXStartEx(SFX_BAT_CONTACT, 40, SOUND_PAN_CENTER, 0);
        }
    }
    if (now > 0.0f && want > now) {
        speed->x *= want / now;
        speed->z *= want / now;
        now = want;
    }
    plankSpeed = now;
}

// A ball that has come into a workshop rolls out again, and never gets stuck there.
static void pushOut(void) {
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    Vec* speed = (Vec*)&g_Ball.physicsSubstruct.velocity;
    int i;

    if (g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_IN_AIR) {
        for (i = 0; i < SIDE_COUNT; i++) {
            const WallSide* wall = &sides[i];
            f32 along;
            f32 depth = findOnSide(i, ball->x, ball->z, &along);
            BOOL isOnFloor = i >= WALL_SIDE_TOOLSHED_LEFT && ball->y > FLOOR_HEIGHT - 0.1f;

            if (along < 0.0f || along > wall->length || depth < 0.1f || depth > 4.0f || ball->y > wall->roof - 0.1f) {
                continue;
            }
            speed->x += WORKSHOP_PUSH * wall->out.x;
            speed->z += WORKSHOP_PUSH * wall->out.z;
            // The upper floor is open and leans to the field, so the ball gets the time to roll down from it.
            if (++insideFrames >= (isOnFloor ? 4 * WORKSHOP_STUCK_FRAMES : WORKSHOP_STUCK_FRAMES) || (depth > 1.6f && !isOnFloor)) {
                insideFrames = 0;
                getPlace(i, along, -0.35f, ball->y, ball);
                speed->x = 5.0f * WORKSHOP_PUSH * wall->out.x;
                speed->z = 5.0f * WORKSHOP_PUSH * wall->out.z;
            }
            return;
        }
    }
    insideFrames = 0;
}

// Nobody has touched the ball since the bat did.
static BOOL isFreshHit(void) {
    return g_Ball.ballState == BALL_STATE_HIT && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FOUL &&
           g_Ball.numFieldersWhoHandledBallDuringPlay == 0;
}

// About how many frames someone needs to meet the ball, which gets slower on the grass.
static int getMeetingTime(const InMemFielder* fielder) {
    f32 x = g_Ball.ballPosition.x - fielder->pos.x;
    f32 z = g_Ball.ballPosition.z - fielder->pos.z;
    f32 speedX = g_Ball.physicsSubstruct.velocity.x;
    f32 speedZ = g_Ball.physicsSubstruct.velocity.z;
    f32 reach = CHASE_REACH;
    int time;

    for (time = 0; time < CHASE_LONGEST && x * x + z * z > reach * reach; time++) {
        x += speedX;
        z += speedZ;
        speedX *= CHASE_BALL_SLOWS;
        speedZ *= CHASE_BALL_SLOWS;
        reach += CHASE_RUN;
    }
    return time;
}

// A ball off the wall can roll far away from the one who went for it. The computer's team then sends whoever gets to it much
// sooner. A player switches with R.
static void sendCloserFielder(void) {
    int selected = g_FieldingLogic.selectedFielder;
    int best = selected;
    int least, i;

    if (g_Ball.framesSinceBallHitWall > CHASE_LAST || g_Ball.framesSinceBallHitWall % CHASE_EVERY != 0 || selected < 0 ||
        !g_GameLogic.fieldingAIInd[g_GameLogic.fieldingTeamIsHome] || !isFreshHit()) {
        return;
    }
    least = getMeetingTime(&g_Fielders[selected]) - CHASE_SOONER;
    for (i = FIELDING_POSITION_FIRST_BASE; i < PLAYERS_PER_TEAM; i++) {
        int time;

        if (i == selected || !canCatch(i)) {
            continue;
        }
        time = getMeetingTime(&g_Fielders[i]);
        if (time < least) {
            least = time;
            best = i;
        }
    }
    if (best != selected) {
        setNewSelectedFielder_determinePriorSelectedFielder_sAutoMovement(best, TRUE);
    }
}

void workshops_updateBall(void) {
    int furnace;

    if (hotState != HOT_BALL_STATE_NONE) {
        updateHotBall();
        return;
    }
    if (g_Ball.pauseBallMovementWhenInPlant || !isPlaying()) {
        plankSpeed = 0.0f;
        return;
    }
    if (g_Ball.ballState == BALL_STATE_THROWN) {
        return;
    }
    if (toolshed_hasHazards() && isFreshHit()) {
        drawSlowBall();
        furnace = findFurnace();
        if (furnace >= 0) {
            takeBall(furnace);
            isUpstairs = FALSE;
            enterFurnace();
            return;
        }
        if (findFloor() >= 0) {
            landOnFloor();
            return;
        }
    }
    pushOut();
    if (!toolshed_hasHazards()) {
        return;
    }
    if (g_Ball.framesSinceBallHitWall > 2) {
        sendCloserFielder();
    }
    if (g_Ball.framesSinceBallHitWall == 2) { // it was in the last frame
        hitPanel();
    }
    updatePlanks();
}

static void getSlot(Vec* out) {
    getPlace(tapePlaces[tape.place].side, tapePlaces[tape.place].along, 0.0f, TAPE_HEIGHT, out);
}

static void setTapeState(int state) {
    tape.state = state;
    tape.frames = 0;
}

// Puts the hook so far out, on the way to the fielder.
static void aimTape(f32 reach) {
    const InMemFielder* fielder = &g_Fielders[tape.fielder];
    Vec slot;
    f32 x, z, distance;

    getSlot(&slot);
    x = fielder->pos.x - slot.x;
    z = fielder->pos.z - slot.z;
    distance = dolsqrtf2(x * x + z * z) + 0.001f;
    tape.reach = reach;
    tape.tip.x = slot.x + reach * x / distance;
    tape.tip.y = TAPE_HEIGHT + (reach < distance ? reach / distance : 1.0f) * (TAPE_HOOK_HEIGHT - TAPE_HEIGHT);
    tape.tip.z = slot.z + reach * z / distance;
}

static BOOL canBeHooked(int i) {
    const InMemFielder* fielder = &g_Fielders[i];

    return fielder->onFire == 0 && fielder->knockoutStatus == KNOCKOUT_STATUS_NONE && fielder->clamberStatus == CLAMBER_STATUS_NONE &&
           fielder->wallJumpStatus == WALL_JUMP_STATUS_NONE;
}

static f32 getTapeDistance(int place, int fielder) {
    Vec slot;

    getPlace(tapePlaces[place].side, tapePlaces[place].along, 0.0f, TAPE_HEIGHT, &slot);
    return getDistance(fielder, &slot);
}

// Somebody can be where a fly ball comes down in time. The tapes stay out of those, so that they never turn an out into a hit.
static BOOL isFlyOut(const Vec* landing) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        int still = g_Fielders[i].lockoutDuration - g_Ball.framesSinceHit; // they only begin to run after this
        int time = g_Ball.framesUntilBallHitsGround - (still > 0 ? still : 0);

        if (getDistance(i, landing) < TAPE_FLY_REACH + TAPE_FLY_RUN * (f32)(time > 0 ? time : 0)) {
            return TRUE;
        }
    }
    return FALSE;
}

// The tape is often out of sight until it is close, so whoever has the fielder also feels it coming.
static void warnPlayer(void) {
    if (!g_GameLogic.teamIsCPU[g_GameLogic.teamFielding]) {
        rumblePlayer(g_GameLogic.teamFielding, 2);
    }
}

// The outfielder who goes for the ball: the selected one, or while that is an infielder, the one who can have it first.
static int findChaser(void) {
    int best = g_FieldingLogic.selectedFielder;
    int least, i;

    if (best >= FIELDING_POSITION_LEFT_FIELD) {
        return best;
    }
    best = FIELDING_POSITION_LEFT_FIELD;
    least = getMeetingTime(&g_Fielders[best]);
    for (i = FIELDING_POSITION_LEFT_FIELD + 1; i < PLAYERS_PER_TEAM; i++) {
        int time = getMeetingTime(&g_Fielders[i]);

        if (time < least) {
            least = time;
            best = i;
        }
    }
    return best;
}

// A hit that comes down in front of the outfielder who runs for it, or goes there through the infield.
static void lookForFielder(void) {
    int fielder;
    f32 least = TAPE_LONGEST_SHOT;
    int best = -1;
    Vec ball;
    f32 along;
    int side, place, time;

    if (!isFreshHit() || g_Ball.framesSinceHit < TAPE_SOONEST) {
        return;
    }
    fielder = findChaser();
    if (!canBeHooked(fielder)) {
        return;
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        ball.x = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.x;
        ball.z = g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot.z;
        if (g_Ball.howFoulTheBallWillBe != HOW_FOUL_BALL_NOT_FOUL || isFlyOut(&ball)) {
            return;
        }
    } else {
        ball.x = g_Ball.ballPosition.x;
        ball.z = g_Ball.ballPosition.z;
    }
    if (ball.x * ball.x + ball.z * ball.z < TAPE_INFIELD * TAPE_INFIELD) {
        return;
    }
    for (place = 0; place < TAPE_COUNT; place++) {
        f32 distance = getTapeDistance(place, fielder);

        if (distance < least) {
            least = distance;
            best = place;
        }
    }
    if (best < 0) {
        return;
    }
    // Never before they can move and jump, and for a ball in the air shortly before it comes down. The picture shows them by then.
    time = TAPE_TELEGRAPH_FRAMES + least / TAPE_SPEED;
    if (g_Ball.framesSinceHit + time < g_Fielders[fielder].lockoutDuration + TAPE_TIME_TO_JUMP ||
        (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR && g_Ball.framesUntilBallHitsGround > time + TAPE_BEFORE_LANDING)) {
        return;
    }
    side = tapePlaces[best].side;
    if (findOnSide(side, g_Fielders[fielder].pos.x, g_Fielders[fielder].pos.z, &along) - findOnSide(side, ball.x, ball.z, &along) <
        TAPE_IN_FRONT) {
        return;
    }
    tape.place = best;
    tape.fielder = fielder;
    tape.wasOut = TRUE;
    tape.isDodged = RandomInt_Game(100) < TAPE_COMPUTER_DODGES;
    setTapeState(TAPE_STATE_RATTLE);
    aimTape(0.0f);
    sndFXStartEx(SFX_CHARGE_RELEASE_NORMAL, 127, SOUND_PAN_CENTER, 0);
    warnPlayer();
}

// Off their feet, and along the ground to the wall. Returns FALSE at the end of the way.
static BOOL yankFielder(void) {
    InMemFielder* fielder = &g_Fielders[tape.fielder];
    Vec slot;
    f32 along;

    getSlot(&slot);
    if (fielder->knockoutStatus != KNOCKOUT_STATUS_SLIDING) {
        return FALSE;
    }
    if (tape.frames >= TAPE_YANK_FRAMES ||
        -findOnSide(tapePlaces[tape.place].side, fielder->pos.x, fielder->pos.z, &along) < TAPE_WALL_CLEARANCE) {
        fielder->knockOutVelo = 0.0f;
        fielder->knockOutCountDown = 1; // the next frame, they begin to get up
        tape.isGettingUp = TRUE;
        return FALSE;
    }
    fielder->knockOutAngle = calculateAngleFromCoordinates(slot.x - fielder->pos.x, slot.z - fielder->pos.z);
    fielder->knockOutVelo = TAPE_YANK_SPEED;
    fielder->knockOutCountDown = 10;
    return TRUE;
}

static void jump(void) {
    InMemFielder* fielder = &g_Fielders[tape.fielder];

    if (fielder->isJump == 0 && fielder->catchAnimKind == CATCH_ANIM_KIND_NONE && g_Ball.framesSinceHit > fielder->lockoutDuration) {
        startFielderJump(tape.fielder);
    }
}

// The game runs to the ball by itself until the player moves the stick, and A only dives before that. With the ball still far
// away, it is for the tape.
static void checkPlayersJump(void) {
    const InMemFielder* fielder = &g_Fielders[tape.fielder];

    if (!g_GameLogic.fieldingAIInd[g_GameLogic.fieldingTeamIsHome] && tape.fielder == g_FieldingLogic.selectedFielder &&
        (g_FieldingLogic.fielderInputsLatestFrame & INPUT_BUTTON_A) && fielder->knockoutStatus == KNOCKOUT_STATUS_NONE &&
        fielder->fielderTrackingBallState == FIELDER_TRACKING_BALL_TRACKING && fielder->distanceFromBall > TAPE_DIVE) {
        jump();
        g_FieldingLogic.jumpDiveStruct->aPressed_decidingWhatActionToTake = FIELDER_ACTION_NONE;
    }
}

static void updateTape(void) {
    f32 distance;

    tape.frames++;
    if (tape.isGettingUp && g_Fielders[tape.fielder].knockoutStatus != KNOCKOUT_STATUS_SLIDING) {
        // Sooner than after the game's own knockouts.
        if (g_Fielders[tape.fielder].knockOutCountDown > TAPE_GET_UP_FRAMES) {
            g_Fielders[tape.fielder].knockOutCountDown = TAPE_GET_UP_FRAMES;
        }
        tape.isGettingUp = FALSE;
    }
    if (tape.state == TAPE_STATE_RATTLE || tape.state == TAPE_STATE_OUT) {
        checkPlayersJump();
    }
    switch (tape.state) {
    case TAPE_STATE_IN:
        if (!tape.wasOut) {
            lookForFielder();
        }
        break;
    case TAPE_STATE_RATTLE:
        // The hook looks out and shakes.
        aimTape((TAPE_PEEK + 0.12f * parkShow_sway(tape.frames, 5)) * (f32)tape.frames / (f32)TAPE_TELEGRAPH_FRAMES);
        if (!isFreshHit() || !canBeHooked(tape.fielder)) {
            setTapeState(TAPE_STATE_BACK);
        } else if (tape.frames >= TAPE_TELEGRAPH_FRAMES) {
            setTapeState(TAPE_STATE_OUT);
            sndFXStartEx(SFX_THROW_FAST, 127, SOUND_PAN_CENTER, 0);
            warnPlayer();
        }
        break;
    case TAPE_STATE_OUT:
        distance = getTapeDistance(tape.place, tape.fielder) - TAPE_FEET_AWAY;
        if (!isFreshHit() || !canBeHooked(tape.fielder) || tape.reach > TAPE_LONGEST) {
            setTapeState(TAPE_STATE_BACK);
            break;
        }
        if (tape.isDodged && distance - tape.reach < TAPE_COMPUTER_JUMPS * TAPE_SPEED) {
            tape.isDodged = FALSE;
            // A player has to do it for the one they have.
            if (g_GameLogic.fieldingAIInd[g_GameLogic.fieldingTeamIsHome] || tape.fielder != g_FieldingLogic.selectedFielder) {
                jump();
            }
        }
        if (tape.reach + TAPE_SPEED < distance) {
            aimTape(tape.reach + TAPE_SPEED);
            break;
        }
        aimTape(distance);
        // A jump at the right time gets over it.
        if (g_Fielders[tape.fielder].jumpY > TAPE_DODGE_HEIGHT ||
            !processFielderKnockout(tape.fielder, g_Fielders[tape.fielder].knockOutAngle)) {
            setTapeState(TAPE_STATE_BACK);
            break;
        }
        setTapeState(TAPE_STATE_YANK);
        yankFielder();
        sound(SFX_BALL_HIT_STONE, &tape.tip);
        break;
    case TAPE_STATE_YANK:
        if (yankFielder()) {
            aimTape(getTapeDistance(tape.place, tape.fielder) - TAPE_FEET_AWAY);
        } else {
            setTapeState(TAPE_STATE_BACK);
            sound(SFX_SWING_SLAP, &tape.tip);
        }
        break;
    case TAPE_STATE_BACK:
        if (tape.frames >= TAPE_BACK_FRAMES) {
            setTapeState(TAPE_STATE_IN);
        } else {
            Vec slot;
            f32 kept = (f32)(TAPE_BACK_FRAMES - tape.frames) / (f32)(TAPE_BACK_FRAMES - tape.frames + 1);

            getSlot(&slot);
            tape.reach *= kept;
            tape.tip.x = slot.x + kept * (tape.tip.x - slot.x);
            tape.tip.y = slot.y + kept * (tape.tip.y - slot.y);
            tape.tip.z = slot.z + kept * (tape.tip.z - slot.z);
        }
        break;
    }
}

static void resetTape(void) {
    tape.state = TAPE_STATE_IN;
    tape.fielder = 0;
    tape.wasOut = FALSE;
    tape.isGettingUp = FALSE;
}

// The file has a short tape, whose points can't go as far away as this one reaches.
static void loadTape(void) {
    ActorBone* bone = parkShow_findBone("tape", 0);
    PositionData* points;
    s16* point;
    f32 unit;
    s16 highest = 0;
    int i;

    tape.model = NULL;
    if (bone == NULL) {
        return;
    }
    tape.model = bone->orientationCtrl;
    tape.layout = parkShow_getLayout(bone);
    points = tape.layout->positionData;
    point = (s16*)points->positionArray;
    unit = (f32)(1 << (points->quantizeInfo & 0xF));
    for (i = 0; i < points->numPositions; i++) {
        if (-point[3 * i + 1] > highest) { // y is down
            highest = -point[3 * i + 1];
        }
    }
    if ((f32)highest > TAPE_FILE_HIGHEST * unit) {
        for (i = 0; i < 3 * points->numPositions; i++) {
            point[i] /= 2; // TAPE_SCALE
        }
        DCStoreRange(point, points->numPositions * 3 * sizeof(s16));
        GXInvalidateVtxCache();
    }
    // It is drawn when this box is in sight.
    ((struct DODisplayObj*)tape.layout)->minX = -TAPE_LONGEST / TAPE_SCALE;
}

// The far end of the tape stays in the wall, however far away the hook is.
static void stretchTape(f32 length) {
    PositionData* points = tape.layout->positionData;
    TextureData* marks = tape.layout->textureData;
    s16* point = (s16*)points->positionArray;
    f32* mark = (f32*)marks->textureCoordArray;
    f32 unit = (f32)(1 << (points->quantizeInfo & 0xF));
    int i;

    for (i = 0; i < points->numPositions; i++) {
        if ((f32)point[3 * i] < -TAPE_FAR_POINTS * unit) {
            point[3 * i] = -length * unit / TAPE_SCALE;
        }
    }
    for (i = 0; i < marks->numTextureCoords; i++) {
        if (mark[2 * i] > 1.0f) {
            mark[2 * i] = length / TAPE_MARKS;
        }
    }
    DCStoreRange(point, points->numPositions * 3 * sizeof(s16));
    DCStoreRange(mark, marks->numTextureCoords * 2 * sizeof(f32));
    GXInvalidateVtxCache();
}

// Climbing along the wall must not lead into a workshop.
static void keepOutside(InMemFielder* fielder) {
    int i;

    for (i = 0; i < SIDE_COUNT; i++) {
        f32 along;
        f32 depth = findOnSide(i, fielder->pos.x, fielder->pos.z, &along);

        if (along > 0.0f && along < sides[i].length && depth > 0.02f && depth < 3.0f) {
            fielder->pos.x += depth * sides[i].out.x;
            fielder->pos.z += depth * sides[i].out.z;
        }
    }
}

void toolshed_moveFielders(void) {
    int i;

    if (!newParks_isIn(STADIUM_HAMMER_TOOLSHED)) {
        return;
    }
    if (!isPlaying()) {
        if (hotState != HOT_BALL_STATE_NONE) {
            stopHotBall();
        }
        resetTape();
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        keepOutside(&g_Fielders[i]);
    }
    if (!toolshed_hasHazards()) {
        return;
    }
    updateTape();
}

void workshops_moveModels(int time) {
    // The fielders stop being moved with the play, so the next play's tape is made ready here.
    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        resetTape();
    }
    if (tape.model != NULL) {
        if (tape.state == TAPE_STATE_IN) {
            CTRLSetTranslation(tape.model, 0.0f, HIDDEN_Y, 0.0f);
        } else {
            f32 length = tape.reach + TAPE_BEHIND_SLOT;
            Vec slot;

            // The hook is at the model's place and looks toward x. The rest of the tape reaches back into the slot.
            getSlot(&slot);
            CTRLSetTranslation(tape.model, tape.tip.x, -tape.tip.y, tape.tip.z);
            CTRLSetRotation(tape.model, 0.0f, game_atan2(tape.tip.x - slot.x, slot.z - tape.tip.z) * TO_DEGREES, 0.0f);
            CTRLSetScale(tape.model, TAPE_SCALE, TAPE_SCALE, TAPE_SCALE);
            stretchTape(length > TAPE_LEAST_LENGTH ? length : TAPE_LEAST_LENGTH);
        }
    }
    if (hotBall != NULL) {
        if (hotState <= HOT_BALL_STATE_ROLL || hotState == HOT_BALL_STATE_CHIMNEY) {
            CTRLSetTranslation(hotBall, 0.0f, HIDDEN_Y, 0.0f);
        } else {
            f32 size = 1.0f + 0.2f * parkShow_sway(time, 9);

            CTRLSetTranslation(hotBall, g_Ball.ballPosition.x, -(g_Ball.ballPosition.y - 0.25f), g_Ball.ballPosition.z);
            CTRLSetRotation(hotBall, 0.0f, (f32)(time * 23 % 360), 0.0f);
            CTRLSetScale(hotBall, 1.0f, size, 1.0f);
        }
    }
    if (swirl != NULL) {
        if (hotState != HOT_BALL_STATE_FURNACE && hotState != HOT_BALL_STATE_CHIMNEY) {
            CTRLSetTranslation(swirl, 0.0f, HIDDEN_Y, 0.0f);
        } else {
            const WallPlace* furnace = &furnaces[hotFurnace];
            f32 size = isUpstairs ? 0.7f : 1.0f;
            Vec place;

            if (hotState == HOT_BALL_STATE_CHIMNEY) {
                size *= 1.0f - (f32)hotFrames / (f32)FURNACE_CHIMNEY_DELAY + 0.01f;
            } else if (hotFrames < 8) {
                size *= (f32)hotFrames / 8.0f + 0.01f;
            }
            getPlace(furnace->side, furnace->along, isUpstairs ? FLOOR_MOUTH_DEPTH - 0.08f : -0.08f, getMouthHeight(), &place);
            CTRLSetTranslation(swirl, place.x, -place.y, place.z);
            // It looks toward -z.
            CTRLSetRotation(swirl, 0.0f, game_atan2(-sides[furnace->side].out.z, -sides[furnace->side].out.x) * TO_DEGREES,
                            (f32)(time * 14 % 360));
            CTRLSetScale(swirl, size, size, size);
        }
    }
}

void workshops_load(void) {
    int i;

    for (i = 0; i < SIDE_COUNT; i++) {
        WallSide* wall = &sides[i];
        f32 x = corners[i + 1].x - corners[i].x;
        f32 z = corners[i + 1].z - corners[i].z;

        wall->start = corners[i];
        wall->length = dolsqrtf2(x * x + z * z);
        wall->along.x = x / wall->length;
        wall->along.z = z / wall->length;
        wall->out.x = -wall->along.z;
        wall->out.z = wall->along.x;
        wall->roof = roofs[i];
    }
    hotState = HOT_BALL_STATE_NONE;
    plankSpeed = 0.0f;
    insideFrames = 0;
    resetTape();
    loadTape();
    hotBall = parkShow_findModel("hot_ball", 0);
    swirl = parkShow_findModel("swirl", 0);
}

#if PARK_TEST
#define TEST_FRAMES 80
#define TEST_HIGH_FRAMES 135
#define TEST_ROLL 14.0f

// A furnace, the floor over it, a tarp, a panel, a stud and a tape, one after the other.
void workshops_aimTestHit(int number) {
    static const WallPlace targets[] = {
        { WALL_SIDE_FOUNDRY_ALLEY, 14.7703f }, { WALL_SIDE_FOUNDRY_ALLEY, 20.7f },  { WALL_SIDE_WOODSHOP_LINE, 10.08f }, { WALL_SIDE_WOODSHOP_LINE, 12.96f },
        { WALL_SIDE_TOOLSHED_CENTER, 12.3f },  { WALL_SIDE_FOUNDRY_LINE, 9.3933f }, { WALL_SIDE_WOODSHOP_LINE, 14.3945f },
    };
    int index = number % (sizeof(targets) / sizeof(targets[0]));
    const WallPlace* target = &targets[index];
    BOOL isFloor = index == 1;
    Vec place;

    getPlace(target->side, target->along, isFloor ? 1.5f : 0.0f, isFloor ? FLOOR_HEIGHT + 0.5f : 1.2f, &place);
    if (index == 0) {
        // Comes down in the grass and rolls in.
        getPlace(target->side, target->along, -TEST_ROLL, 0.0f, &place);
    }
    // The furnace near the pole gets a high ball, which the third baseman can't catch.
    parkShow_aimTestHit(place.x, place.y, place.z,
                         isFloor || target->side == WALL_SIDE_FOUNDRY_LINE ? TEST_HIGH_FRAMES : TEST_FRAMES);
}
#endif
