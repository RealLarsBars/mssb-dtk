#include "game/mods/toolshed.h"
#include "Dolphin/os.h"
#include "game/ball/ball_physics.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/park_show.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "main/effects/ball_water.h"
#include "main/mods/new_parks.h"
#include "main/system/sub.h"
#include "string.h"

// The arches, from the pole toward center field. toolshed.py has them as arches().
#define ARCH_COUNT 12
#define FIRST_SIDE_ARCHES 5 // the wall has a bend after these
#define ARCH_HALF 1.27f     // of the opening
#define ARCH_HEIGHT 2.7f
#define ARCH_LAMP_HEIGHT 4.18f
#define ARCH_LAMP_OUT 0.32f

#define TRICK_FRAMES 72   // from one arch to the other
#define TRICK_LAMP 8      // after these the lamp goes on
#define TRICK_ROLL_OUT 8  // the last ones: from behind the wall to its front
#define TRICK_BEHIND 1.3f // how far behind the wall the ball rolls
#define TRICK_IN_FRONT 0.9f
#define TRICK_BALL_HEIGHT 1.1f
#define TRICK_TOUCH 0.3f // this far from the wall it goes in
#define TRICK_SLOWEST 0.12f // a ball that only rolls up to the wall stays outside
#define TRICK_SPEED 0.45f
#define TRICK_RISE 0.12f
#define TRICK_ANGLE 25 // degrees to each side
#define LAMP_LINGER 40

typedef enum _TRICK_STATE {
    TRICK_STATE_NONE,
    TRICK_STATE_INSIDE,
    TRICK_STATE_OUT
} TRICK_STATE;

static const VecXZ arches[ARCH_COUNT] = {
    { 55.28f, 62.21f }, { 54.40f, 65.95f }, { 53.51f, 69.68f }, { 52.63f, 73.42f },
    { 51.74f, 77.15f }, { 50.23f, 80.37f }, { 48.09f, 83.08f }, { 45.95f, 85.79f },
    { 41.52f, 91.41f }, { 39.06f, 94.53f }, { 36.60f, 97.65f }, { 34.13f, 100.78f },
};

// From the wall to the field, for the two sides.
static const VecXZ archWays[2] = { { -0.97305f, -0.23061f }, { -0.78488f, -0.61964f } };

// Where the ball gets around the bend, TRICK_BEHIND behind the wall.
static const VecXZ archBend = { 52.50f, 79.60f };

static u8 trickState;
static s16 trickFrames;
static s8 trickIn;
static s8 trickOut;
static Vec trickStart;

// Hits into the bay. Between the brick wall and the water is a walkway, and a home run only counts as a splash hit if the
// water is the first thing that it touches. The walkway and all else there is higher than this, so a low ball to the right of
// the shore is in the water.
#define SHORE_X 56.0f
#define WATER_TOUCH_HEIGHT 0.6f // the middle of the ball. The game doesn't let it fall under the ground.
#define SPLASH_SIZE 5.0f
#define SPLASH_HEIGHT 6.0f
#define MOST_SPLASH_HITS 99

typedef enum _SPLASH_STATE {
    SPLASH_STATE_WATCH,   // the hit has touched nothing yet
    SPLASH_STATE_TOUCHED, // something else than the water
    SPLASH_STATE_FLOAT
} SPLASH_STATE;

static u8 splashState;
static s16 splashHitTime; // the ball's framesSinceHit when it was last looked at
static int splashHits;    // in this match

// The two digits on the sign are pictures of their own, with the ten that they can show after them (FIRST in toolshed.py).
#define COUNT_TEXTURE 5
#define COUNT_DIGITS 2
#define DIGIT_TEXTURE (COUNT_TEXTURE + COUNT_DIGITS)
#define DIGIT_BYTES (32 * 56 / 2)

// Water that shoots up over the brick wall, and fire on the chimneys and beside the park's sign, as in build_elements().
#define JETS_MOST 5
#define JET_FRAMES 420 // after a splash hit
#define JET_RISE 24
#define JET_APART 9 // from one to the next
#define FLAMES_MOST 4
#define STEAM_MOST 3
#define STEAM_FRAMES 330
#define STEAM_RISE 15.0f
#define STEAM_DRIFT 5.0f
#define STEAM_SIZE 2.4f

static const f32 flameSizes[FLAMES_MOST] = { 5.2f, 5.2f, 2.7f, 2.7f };

static Control* jets[JETS_MOST];
static Vec jetHomes[JETS_MOST]; // y down
static u8 jetCount;
static s16 jetTime; // that is left
static Control* flames[FLAMES_MOST];
static u8 flameCount;
static Control* steam[STEAM_MOST];
static Vec steamHome;
static u8 steamCount;

// The Bros on the Brick Blocks, as in build_bros().
#define BRO_COLORS 3
#define BRO_PAIRS 2
#define BRO_MOST 4
#define HAMMER_MOST 4
#define BRO_SHOULDER_SIDE 0.319f
#define BRO_SHOULDER_HEIGHT 1.697f
#define BRO_ARM 0.75f
#define ROW_RISE 5.2f
#define BRO_SPACING 3.0f
#define HOP_FRAMES 44 // from one row to the other
#define HOP_REST 260
#define HOP_REST_EXCITED 40
#define TOSS_FRAMES 100 // of which the hammer is in the air for these
#define TOSS_FLIGHT 62
#define TOSS_WIND_UP 16
#define TOSS_HEIGHT 4.2f
#define ARM_DOWN 100.0f
#define ARM_UP -15.0f
#define HAMMER_REACH 0.55f // from the hand to the middle of the hammer

typedef struct _MovingBro {
    Control* body;
    Control* arm;
    u8 pair;
    u8 side; // of the row: 0 or 1, and at first also which row
} MovingBro;

typedef struct _BlockRows {
    VecXZ middle;
    f32 low;    // the top of the lower row
    VecXZ side; // along the rows
} BlockRows;

static const char* const broNames[BRO_COLORS][2] = {
    { "bro_green", "bro_green_arm" },
    { "bro_red", "bro_red_arm" },
    { "bro_blue", "bro_blue_arm" },
};

static const BlockRows blockRows[BRO_PAIRS] = {
    { { 66.0f, 92.0f }, 11.0f, { 0.81254f, -0.58291f } },
    { { -64.0f, 98.0f }, 13.0f, { 0.83727f, 0.54679f } },
};

static MovingBro bros[BRO_MOST];
static u8 broCount;
static Control* hammers[HAMMER_MOST];
static s16 hopTime[BRO_PAIRS]; // below 0: until they hop
static u8 hasSwapped[BRO_PAIRS];

// The Magikoopas in their kayaks, as in build_kayaks(). They wait in the bay, and all paddle to a ball that falls into it.
#define KAYAK_COLORS 4
#define KAYAKS_MOST 5
#define KAYAK_SPEED 0.16f
#define KAYAK_TURN 2.0f // degrees in a frame
#define KAYAK_CLOSE 0.4f
#define CRANE_X 92.0f // they go around its raft
#define CRANE_Z 72.0f
#define CRANE_ROOM 9.5f
#define CHASE_FRAMES 720
#define LANDING_FRAMES 60 // how long they still wait when a ball doesn't come down there after all
#define WAVE_REACH 6.0f
#define STROKE_FRAMES 96 // one on each side
#define WAVE_EVERY 1100  // of those who are not on the way to a ball
#define WAVE_FRAMES 170
#define HEAD_TURN 65.0f

// The Magikoopas in meters, from the waist: ahead, down, to the left.
#define KOOPA_SIZE 1.25f
#define SEAT_HEIGHT 0.42f
#define NECK_HEIGHT (0.69f * KOOPA_SIZE)
#define SHOULDER_HEIGHT (0.58f * KOOPA_SIZE)
#define SHOULDER_SIDE (0.33f * KOOPA_SIZE)
#define GRIP_AHEAD (0.44f * KOOPA_SIZE)
#define GRIP_HEIGHT (0.34f * KOOPA_SIZE)
#define GRIP_SIDE (0.36f * KOOPA_SIZE)

enum { ARM_LEFT, ARM_RIGHT, ARM_COUNT };

typedef struct _Frame {
    Quaternion turn;
    Vec place;
} Frame;

typedef struct _Kayak {
    Control* boat;
    Control* body;
    Control* head;
    Control* arms[ARM_COUNT];
    Control* paddle;
    VecXZ home;
    VecXZ place;
    f32 height;  // y down
    f32 heading; // degrees
    f32 stroke;  // how far along it is with paddling, in frames
    f32 effort;  // 0 to 1, how hard it paddles
    f32 wave;    // 0 to 1, how far the right arm is up
    f32 lookTurn; // of the head on the body, degrees
    f32 lean;    // of the boat into its turns, degrees
} Kayak;

static const char* const kayakNames[KAYAK_COLORS][5] = {
    { "kayak_blue", "koopa_body_blue", "koopa_head_blue", "koopa_left_blue", "koopa_right_blue" },
    { "kayak_red", "koopa_body_red", "koopa_head_red", "koopa_left_red", "koopa_right_red" },
    { "kayak_green", "koopa_body_green", "koopa_head_green", "koopa_left_green", "koopa_right_green" },
    { "kayak_yellow", "koopa_body_yellow", "koopa_head_yellow", "koopa_left_yellow", "koopa_right_yellow" },
};

// Where they stop around the ball. All of these are on the side of it that is away from the walkway.
static const VecXZ kayakGoals[KAYAKS_MOST] = { { 5.5f, 2.5f }, { 10.0f, -5.0f }, { 1.0f, 8.0f }, { 12.5f, 5.0f }, { 7.0f, 12.0f } };

static Kayak kayaks[KAYAKS_MOST];
static u8 kayakCount;
static VecXZ chasePlace;
static s16 chaseTime; // that is left

#define FLAG_COLORS 3
#define FLAGS_MOST 12
#define BLADE_FRAMES 360 // for a turn
#define CAN_FRAMES 900   // from one time that the oil can tips over to the next
#define CAN_TIPS 200

static const char* const flagNames[FLAG_COLORS] = { "flag_green", "flag_red", "flag_blue" };

static Control* flags[FLAGS_MOST];
static u8 flagCount;
static Control* blade;
static Control* oilCan;
static Control* hook;
static Control* lamp;
static int parkTime; // frames since the park was loaded

static BOOL isCelebrating(void) {
    return g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_END || g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP ||
           g_GameLogic.gameStatus == GAME_STATUS_CHAMPIONSHIP;
}

// Both of a pair hop at once, and end up in each other's row.
static void updateHops(void) {
    int i;

    for (i = 0; i < BRO_PAIRS; i++) {
        if (hopTime[i] < -HOP_REST_EXCITED && isCelebrating()) {
            hopTime[i] = -HOP_REST_EXCITED;
        }
        if (++hopTime[i] >= HOP_FRAMES) {
            hopTime[i] = -HOP_REST - 70 * i;
            hasSwapped[i] ^= 1;
        }
    }
}

static void moveBro(int number) {
    const MovingBro* bro = &bros[number];
    const BlockRows* rows = &blockRows[bro->pair];
    int hop = hopTime[bro->pair];
    int row = (bro->side ^ bro->pair ^ hasSwapped[bro->pair]) & 1;
    int toss = (parkTime + number * 37) % TOSS_FRAMES;
    f32 along = (bro->side != 0 ? BRO_SPACING : -BRO_SPACING) + 1.1f * parkShow_sway(parkTime + number * 90, 380);
    f32 armAngle, height, distance;
    Vec place;

    place.x = rows->middle.x + along * rows->side.x;
    place.z = rows->middle.z + along * rows->side.z;
    place.y = rows->low + ROW_RISE * (f32)row;
    if (hop > 0) {
        f32 way = (f32)hop / (f32)HOP_FRAMES;

        // The one from the lower row has to get over the edge of the upper one.
        height = row != 0 ? 2.5f : 5.5f;
        place.y += (row != 0 ? -ROW_RISE : ROW_RISE) * way + 4.0f * height * way * (1.0f - way);
    }

    if (toss < TOSS_WIND_UP) {
        armAngle = ARM_DOWN + (ARM_UP - ARM_DOWN) * (f32)toss / (f32)TOSS_WIND_UP;
    } else if (toss < TOSS_WIND_UP + TOSS_FLIGHT) {
        armAngle = ARM_UP;
    } else {
        armAngle = ARM_UP + (ARM_DOWN - ARM_UP) * (f32)(toss - TOSS_WIND_UP - TOSS_FLIGHT) / (f32)(TOSS_FRAMES - TOSS_WIND_UP - TOSS_FLIGHT);
    }
    parkShow_poseFigure(bro->body, bro->arm, &place, 0.0f, 0.0f, BRO_SHOULDER_SIDE, BRO_SHOULDER_HEIGHT, armAngle);

    if (number < HAMMER_MOST && hammers[number] != NULL) {
        f32 up, forward, reach, turn;
        f32 spin = armAngle;

        distance = dolsqrtf2(place.x * place.x + place.z * place.z);
        turn = game_atan2(place.z, place.x) * TO_DEGREES;
        getComponentsFromRad(armAngle / TO_DEGREES, &up, &forward);
        reach = BRO_ARM + HAMMER_REACH;
        height = BRO_SHOULDER_HEIGHT + reach * up;
        toss -= TOSS_WIND_UP;
        if (toss > 0 && toss < TOSS_FLIGHT) {
            f32 way = (f32)toss / (f32)TOSS_FLIGHT;

            height += 4.0f * TOSS_HEIGHT * way * (1.0f - way);
            spin -= 720.0f * way;
        }
        forward *= reach;
        CTRLSetTranslation(hammers[number], place.x + (BRO_SHOULDER_SIDE * place.z - forward * place.x) / distance, -place.y - height,
                           place.z - (BRO_SHOULDER_SIDE * place.x + forward * place.z) / distance);
        CTRLSetRotation(hammers[number], spin, turn, 0.0f);
    }
}

static void showLamp(int arch) {
    const VecXZ* way = &archWays[arch < FIRST_SIDE_ARCHES ? 0 : 1];

    CTRLSetTranslation(lamp, arches[arch].x + ARCH_LAMP_OUT * way->x, -ARCH_LAMP_HEIGHT, arches[arch].z + ARCH_LAMP_OUT * way->z);
    CTRLSetRotation(lamp, 0.0f, game_atan2(-way->z, -way->x) * TO_DEGREES, 0.0f);
}

static void moveLamp(void) {
    if (lamp == NULL) {
        return;
    }
    if (trickState == TRICK_STATE_OUT && ++trickFrames >= LAMP_LINGER) {
        trickState = TRICK_STATE_NONE;
    }
    if ((trickState == TRICK_STATE_INSIDE && trickFrames >= TRICK_LAMP) || trickState == TRICK_STATE_OUT) {
        showLamp(trickOut);
    } else if (isCelebrating()) {
        showLamp((parkTime >> 3) % ARCH_COUNT); // runs along the wall
    } else {
        CTRLSetTranslation(lamp, 0.0f, HIDDEN_Y, 0.0f);
    }
}

static void moveJets(void) {
    int i;

    if (jetTime > 0) {
        jetTime--;
    }
    for (i = 0; i < jetCount; i++) {
        int time = JET_FRAMES - jetTime - i * JET_APART;
        int left = jetTime - (jetCount - 1 - i) * JET_APART;
        f32 height;

        if (jetTime == 0 || time <= 0 || left <= 0) {
            CTRLSetTranslation(jets[i], 0.0f, HIDDEN_Y, 0.0f);
            continue;
        }
        height = 1.0f + 0.14f * parkShow_sway(parkTime + i * 13, 23);
        if (time < JET_RISE) {
            height *= (f32)time / (f32)JET_RISE;
        }
        if (left < JET_RISE) {
            height *= (f32)left / (f32)JET_RISE;
        }
        CTRLSetTranslation(jets[i], jetHomes[i].x, jetHomes[i].y, jetHomes[i].z);
        CTRLSetRotation(jets[i], 0.0f, ((parkTime >> 2) + i) & 1 ? 180.0f : 0.0f, 0.0f);
        CTRLSetScale(jets[i], 1.0f, height, 1.0f);
    }
}

static void moveFireAndSteam(void) {
    f32 blaze = jetTime > 0 || isCelebrating() ? 1.35f : 1.0f;
    int i;

    for (i = 0; i < flameCount; i++) {
        int time = parkTime + i * 29;
        f32 height = blaze * (1.0f + 0.1f * parkShow_sway(time, 31) + 0.07f * parkShow_sway(time, 13));

        // Half a turn swaps its sides.
        CTRLSetRotation(flames[i], 0.0f, (time / 9) & 1 ? 180.0f : 0.0f, 0.0f);
        CTRLSetScale(flames[i], flameSizes[i], flameSizes[i] * height, flameSizes[i]);
    }
    for (i = 0; i < steamCount; i++) {
        f32 way = (f32)((parkTime + i * (STEAM_FRAMES / STEAM_MOST)) % STEAM_FRAMES) / (f32)STEAM_FRAMES;
        // Grows fast, and is gone at the top.
        f32 size = STEAM_SIZE * (way < 0.6f ? 0.2f + way : 0.8f * (1.0f - way) / 0.4f) + 0.01f;

        CTRLSetTranslation(steam[i], steamHome.x + STEAM_DRIFT * way * way, steamHome.y - STEAM_RISE * way, steamHome.z);
        CTRLSetScale(steam[i], size, 0.85f * size, size);
    }
}

static void showSplashHits(void) {
    TextureBody* textures = (TextureBody*)g_StadiumDetails.textures;
    int value = splashHits;
    int i;

    for (i = COUNT_DIGITS - 1; i >= 0; i--) {
        u8* pixels = textures[COUNT_TEXTURE + i].pixels;

        memcpy(pixels, textures[DIGIT_TEXTURE + value % 10].pixels, DIGIT_BYTES);
        DCStoreRange(pixels, DIGIT_BYTES);
        value /= 10;
    }
}

static void multiplyTurns(const Quaternion* a, const Quaternion* b, Quaternion* out) {
    Quaternion q;

    q.x = a->w * b->x + a->x * b->w + a->y * b->z - a->z * b->y;
    q.y = a->w * b->y - a->x * b->z + a->y * b->w + a->z * b->x;
    q.z = a->w * b->z + a->x * b->y - a->y * b->x + a->z * b->w;
    q.w = a->w * b->w - a->x * b->x - a->y * b->y - a->z * b->z;
    *out = q;
}

// What turning around x (the left side up), then z (the front down), then y (to the right) makes, in degrees.
static void makeTurn(f32 roll, f32 pitch, f32 yaw, Quaternion* out) {
    Quaternion x = { 0.0f, 0.0f, 0.0f, 1.0f };
    Quaternion y = { 0.0f, 0.0f, 0.0f, 1.0f };
    Quaternion z = { 0.0f, 0.0f, 0.0f, 1.0f };

    getComponentsFromRad(0.5f * roll / TO_DEGREES, &x.w, &x.x);
    getComponentsFromRad(0.5f * yaw / TO_DEGREES, &y.w, &y.y);
    getComponentsFromRad(0.5f * pitch / TO_DEGREES, &z.w, &z.z);
    multiplyTurns(&z, &x, &x);
    multiplyTurns(&y, &x, out);
}

// The turn that brings the arm from where it is in the model to a direction.
static void aimArm(const Vec* rest, const Vec* aim, Quaternion* out) {
    f32 size;

    out->x = rest->y * aim->z - rest->z * aim->y;
    out->y = rest->z * aim->x - rest->x * aim->z;
    out->z = rest->x * aim->y - rest->y * aim->x;
    out->w = rest->x * aim->x + rest->y * aim->y + rest->z * aim->z;
    out->w += dolsqrtf2((rest->x * rest->x + rest->y * rest->y + rest->z * rest->z) * (aim->x * aim->x + aim->y * aim->y + aim->z * aim->z));
    size = dolsqrtf2(out->x * out->x + out->y * out->y + out->z * out->z + out->w * out->w);
    if (size < 0.0001f) {
        out->w = 1.0f;
        return;
    }
    out->x /= size;
    out->y /= size;
    out->z /= size;
    out->w /= size;
}

// Puts a model on another one, at a place and with a turn that are as seen from that one.
static void hang(Control* model, const Frame* parent, f32 x, f32 y, f32 z, const Quaternion* turn, Frame* out) {
    const Quaternion* q = &parent->turn;
    f32 a = 2.0f * (q->y * z - q->z * y);
    f32 b = 2.0f * (q->z * x - q->x * z);
    f32 c = 2.0f * (q->x * y - q->y * x);
    Frame frame;

    frame.place.x = parent->place.x + x + q->w * a + q->y * c - q->z * b;
    frame.place.y = parent->place.y + y + q->w * b + q->z * a - q->x * c;
    frame.place.z = parent->place.z + z + q->w * c + q->x * b - q->y * a;
    multiplyTurns(q, turn, &frame.turn);
    CTRLSetTranslation(model, frame.place.x, frame.place.y, frame.place.z);
    CTRLSetQuat(model, frame.turn.x, frame.turn.y, frame.turn.z, frame.turn.w);
    if (out != NULL) {
        *out = frame;
    }
}

static f32 keepAngle(f32 angle) {
    if (angle > 180.0f) {
        return angle - 360.0f;
    }
    if (angle < -180.0f) {
        return angle + 360.0f;
    }
    return angle;
}

static f32 keepWithin(f32 value, f32 most) {
    if (value > most) {
        return most;
    }
    return value < -most ? -most : value;
}

// The whole body goes with each stroke: the shoulders turn, the arms follow the paddle, and the head stays on what it looks at.
static void poseKayaker(Kayak* kayak, int time) {
    static const Vec rests[ARM_COUNT] = {
        { GRIP_AHEAD, SHOULDER_HEIGHT - GRIP_HEIGHT, GRIP_SIDE - SHOULDER_SIDE },
        { GRIP_AHEAD, SHOULDER_HEIGHT - GRIP_HEIGHT, SHOULDER_SIDE - GRIP_SIDE },
    };
    f32 pull = 0.35f + 0.65f * kayak->effort;
    f32 wave = kayak->wave;
    f32 paddling = pull * (1.0f - wave);
    f32 up, ahead, paddleTurn, paddleRoll, holdAhead, holdDown, holdSide, holdWidth;
    f32 bounce = wave * parkShow_sway(time, 34);
    Frame boat, body;
    Quaternion turn;
    Vec aim;
    int i;

    getComponentsFromRad(kayak->stroke / (f32)STROKE_FRAMES * 360.0f / TO_DEGREES, &ahead, &up);

    boat.turn.x = boat.turn.y = boat.turn.z = 0.0f;
    boat.turn.w = 1.0f;
    boat.place.x = boat.place.y = boat.place.z = 0.0f;
    makeTurn(3.0f * parkShow_sway(time, 210) + 4.0f * paddling * up + kayak->lean + 3.0f * bounce,
             1.5f * parkShow_sway(time, 170) - 3.0f * kayak->effort, kayak->heading, &turn);
    hang(kayak->boat, &boat, kayak->place.x, kayak->height + 0.06f * parkShow_sway(time, 170), kayak->place.z, &turn, &boat);

    makeTurn(-5.0f * paddling * up - kayak->lean, 3.0f + 11.0f * kayak->effort - 8.0f * wave, -20.0f * paddling * ahead, &turn);
    hang(kayak->body, &boat, 0.0f, -SEAT_HEIGHT + 0.03f * bounce, 0.0f, &turn, &body);

    // The head turns back what the body turns.
    makeTurn(5.0f * parkShow_sway(time, 130) + 7.0f * bounce, -8.0f * kayak->effort + 3.0f * parkShow_sway(time, STROKE_FRAMES / 2),
             kayak->lookTurn + 20.0f * paddling * ahead, &turn);
    hang(kayak->head, &body, 0.0f, -NECK_HEIGHT, 0.0f, &turn, NULL);

    // To wave, the left hand takes the paddle in the middle and holds it upright.
    paddleTurn = -18.0f * paddling * ahead;
    paddleRoll = 28.0f * paddling * up + 62.0f * wave;
    holdAhead = GRIP_AHEAD;
    holdDown = -GRIP_HEIGHT - 0.05f * paddling * up * up;
    holdSide = wave * (GRIP_SIDE + 0.08f);
    holdWidth = GRIP_SIDE * (1.0f - wave);
    makeTurn(paddleRoll, 0.0f, paddleTurn, &turn);
    hang(kayak->paddle, &body, holdAhead, holdDown, holdSide, &turn, NULL);

    for (i = 0; i < ARM_COUNT; i++) {
        f32 side = i == ARM_LEFT ? 1.0f : -1.0f;
        f32 cosTurn, sinTurn, cosRoll, sinRoll;

        getComponentsFromRad(paddleTurn / TO_DEGREES, &cosTurn, &sinTurn);
        getComponentsFromRad(paddleRoll / TO_DEGREES, &cosRoll, &sinRoll);
        aim.x = holdAhead + side * holdWidth * cosRoll * sinTurn;
        aim.y = holdDown - side * holdWidth * sinRoll + SHOULDER_HEIGHT;
        aim.z = holdSide + side * holdWidth * cosRoll * cosTurn - side * SHOULDER_SIDE;
        if (i == ARM_RIGHT) {
            aim.x += wave * (0.15f - aim.x);
            aim.y += wave * (-0.55f - aim.y);
            aim.z += wave * (-0.42f + 0.3f * parkShow_sway(time, 34) - aim.z);
        }
        aimArm(&rests[i], &aim, &turn);
        hang(kayak->arms[i], &body, 0.0f, -SHOULDER_HEIGHT, side * SHOULDER_SIDE, &turn, NULL);
    }
}

static void moveKayaks(void) {
    int i;

    if (chaseTime > 0) {
        chaseTime--;
    }
    for (i = 0; i < kayakCount; i++) {
        Kayak* kayak = &kayaks[i];
        int time = parkTime + i * 230;
        BOOL waving = time % WAVE_EVERY < WAVE_FRAMES;
        f32 x, z, distance, craneX, craneZ, ahead, up;
        f32 speed = 0.0f;
        f32 turn = 0.0f;
        f32 look = 25.0f * parkShow_sway(time, 430);

        if (chaseTime > 0) {
            x = chasePlace.x + kayakGoals[i].x;
            z = chasePlace.z + kayakGoals[i].z;
        } else {
            // Slowly up and down around its place.
            x = kayak->home.x + 3.0f * parkShow_sway(time, 1100);
            z = kayak->home.z;
        }
        x -= kayak->place.x;
        z -= kayak->place.z;
        distance = dolsqrtf2(x * x + z * z);
        if (chaseTime > 0) {
            waving = distance < WAVE_REACH && chaseTime > LANDING_FRAMES; // once it has fallen in
        }
        if (distance > KAYAK_CLOSE) {
            // Each stroke gives a push.
            getComponentsFromRad(kayak->stroke / (f32)STROKE_FRAMES * 720.0f / TO_DEGREES, &ahead, &up);
            speed = 0.03f * distance;
            if (speed > KAYAK_SPEED) {
                speed = KAYAK_SPEED;
            }
            speed *= 1.0f - 0.3f * ahead;
            kayak->place.x += speed * x / distance;
            kayak->place.z += speed * z / distance;
            craneX = kayak->place.x - CRANE_X;
            craneZ = kayak->place.z - CRANE_Z;
            distance = dolsqrtf2(craneX * craneX + craneZ * craneZ);
            if (distance < CRANE_ROOM) {
                kayak->place.x = CRANE_X + CRANE_ROOM * craneX / distance;
                kayak->place.z = CRANE_Z + CRANE_ROOM * craneZ / distance;
            }
            // The model looks toward x.
            turn = keepWithin(keepAngle(game_atan2(x, -z) * TO_DEGREES - kayak->heading), KAYAK_TURN);
            kayak->heading = keepAngle(kayak->heading + turn);
        }
        if (chaseTime > 0 || waving) {
            // At the ball, or at the batter.
            x = (chaseTime > 0 ? chasePlace.x : 0.0f) - kayak->place.x;
            z = (chaseTime > 0 ? chasePlace.z : 0.0f) - kayak->place.z;
            look = keepWithin(keepAngle(game_atan2(x, -z) * TO_DEGREES - kayak->heading), HEAD_TURN);
        }
        kayak->lookTurn += 0.08f * (look - kayak->lookTurn);
        kayak->lean += 0.06f * (3.0f * turn - kayak->lean);
        kayak->effort += 0.05f * (speed / KAYAK_SPEED - kayak->effort);
        kayak->wave += 0.09f * ((waving ? 1.0f : 0.0f) - kayak->wave);
        kayak->stroke += 0.6f + 1.0f * kayak->effort;
        if (kayak->stroke >= (f32)STROKE_FRAMES) {
            kayak->stroke -= (f32)STROKE_FRAMES;
        }
        poseKayaker(kayak, time);
    }
}

static void moveModels(StadiumObject* object) {
    int i;

    parkTime++;
    updateHops();
    for (i = 0; i < broCount; i++) {
        moveBro(i);
    }
    for (i = 0; i < flagCount; i++) {
        CTRLSetRotation(flags[i], 0.0f, 14.0f * parkShow_sway(parkTime + i * 37, 150) + 6.0f * parkShow_sway(parkTime + i * 11, 41), 0.0f);
    }
    if (blade != NULL) {
        CTRLSetRotation(blade, 0.0f, 0.0f, (f32)(parkTime % BLADE_FRAMES) * (360.0f / (f32)BLADE_FRAMES));
    }
    if (hook != NULL) {
        CTRLSetRotation(hook, 4.0f * parkShow_sway(parkTime, 310), 30.0f * parkShow_sway(parkTime, 1300), 5.0f * parkShow_sway(parkTime, 270));
    }
    if (oilCan != NULL) {
        int time = parkTime % CAN_FRAMES;

        // Over to its spout and back.
        CTRLSetRotation(oilCan, 0.0f, 0.0f, time < CAN_TIPS ? 32.0f * parkShow_sway(time, 2 * CAN_TIPS) : 0.0f);
    }
    moveKayaks();
    moveLamp();
    moveJets();
    moveFireAndSteam();
}

static u8 findAll(Control** found, int most, const char* name, int count) {
    int copy;

    for (copy = 0; count < most && (found[count] = parkShow_findModel(name, copy)) != NULL; copy++) {
        count++;
    }
    return count;
}

static void findBros(void) {
    static const u8 places[BRO_MOST][2] = { { 0, 0 }, { 1, 1 }, { 1, 0 }, { 0, 1 } }; // pair and side, as the file has them
    int color, copy;

    broCount = 0;
    for (color = 0; color < BRO_COLORS; color++) {
        for (copy = 0; broCount < BRO_MOST; copy++) {
            MovingBro* bro = &bros[broCount];

            bro->body = parkShow_findModel(broNames[color][0], copy);
            bro->arm = parkShow_findModel(broNames[color][1], copy);
            if (bro->body == NULL || bro->arm == NULL) {
                break;
            }
            bro->pair = places[broCount][0];
            bro->side = places[broCount][1];
            broCount++;
        }
    }
    for (copy = 0; copy < HAMMER_MOST; copy++) {
        hammers[copy] = parkShow_findModel("hammer", copy);
    }
    for (copy = 0; copy < BRO_PAIRS; copy++) {
        hopTime[copy] = -HOP_REST / 2 - 90 * copy;
        hasSwapped[copy] = 0;
    }
}

static void findKayaks(void) {
    int color, copy;

    chaseTime = 0;
    kayakCount = 0;
    for (color = 0; color < KAYAK_COLORS; color++) {
        for (copy = 0; kayakCount < KAYAKS_MOST; copy++) {
            Kayak* kayak = &kayaks[kayakCount];

            kayak->boat = parkShow_findModel(kayakNames[color][0], copy);
            kayak->body = parkShow_findModel(kayakNames[color][1], copy);
            kayak->head = parkShow_findModel(kayakNames[color][2], copy);
            kayak->arms[ARM_LEFT] = parkShow_findModel(kayakNames[color][3], copy);
            kayak->arms[ARM_RIGHT] = parkShow_findModel(kayakNames[color][4], copy);
            kayak->paddle = parkShow_findModel("paddle", kayakCount);
            if (kayak->boat == NULL || kayak->body == NULL || kayak->head == NULL || kayak->arms[ARM_LEFT] == NULL ||
                kayak->arms[ARM_RIGHT] == NULL || kayak->paddle == NULL) {
                break;
            }
            CTRLGetTranslation(kayak->boat, &kayak->home.x, &kayak->height, &kayak->home.z);
            kayak->place = kayak->home;
            kayak->heading = 150.0f - 40.0f * (f32)kayakCount;
            kayak->stroke = 20.0f * (f32)kayakCount;
            kayak->effort = kayak->wave = kayak->lookTurn = kayak->lean = 0.0f;
            kayakCount++;
        }
    }
}

void toolshed_load(void) {
    int i;

    parkTime = 0;
    trickState = TRICK_STATE_NONE;
    findBros();
    flagCount = 0;
    for (i = 0; i < FLAG_COLORS; i++) {
        flagCount = findAll(flags, FLAGS_MOST, flagNames[i], flagCount);
    }
    findKayaks();
    blade = parkShow_findModel("blade", 0);
    oilCan = parkShow_findModel("oil_can", 0);
    hook = parkShow_findModel("hook", 0);
    lamp = parkShow_findModel("arch_lamp", 0);
    splashState = SPLASH_STATE_TOUCHED;
    splashHitTime = 0x7FFF; // so that the first hit is a new one
    splashHits = 0; // as the file has it
    jetTime = 0;
    jetCount = findAll(jets, JETS_MOST, "jet", 0);
    for (i = 0; i < jetCount; i++) {
        CTRLGetTranslation(jets[i], &jetHomes[i].x, &jetHomes[i].y, &jetHomes[i].z);
    }
    flameCount = findAll(flames, FLAMES_MOST, "flame", 0);
    steamCount = findAll(steam, STEAM_MOST, "steam", 0);
    if (steamCount != 0) {
        CTRLGetTranslation(steam[0], &steamHome.x, &steamHome.y, &steamHome.z);
    }
    parkShow_start(moveModels);
}

// Which arch the ball is about to go into, or -1.
static int findArch(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    const Vec* speed = (const Vec*)&g_Ball.physicsSubstruct.velocity;
    int i;

    for (i = 0; i < ARCH_COUNT; i++) {
        const VecXZ* way = &archWays[i < FIRST_SIDE_ARCHES ? 0 : 1];
        f32 x = ball->x - arches[i].x;
        f32 z = ball->z - arches[i].z;
        f32 away = x * way->x + z * way->z;
        f32 closer = -(speed->x * way->x + speed->z * way->z);
        f32 share, along;

        // It gets to the wall in this frame.
        if (closer < TRICK_SLOWEST || away < -TRICK_TOUCH || away - closer > TRICK_TOUCH) {
            continue;
        }
        share = away > TRICK_TOUCH ? (away - TRICK_TOUCH) / closer : 0.0f;
        along = (x + share * speed->x) * way->z - (z + share * speed->z) * way->x;
        if (along > -ARCH_HALF && along < ARCH_HALF && ball->y + share * speed->y < ARCH_HEIGHT) {
            return i;
        }
    }
    return -1;
}

static void enterArch(int arch) {
    BOOL wasInAir = g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR;

    trickState = TRICK_STATE_INSIDE;
    trickFrames = 0;
    trickIn = arch;
    trickOut = RandomInt_Game(ARCH_COUNT - 1);
    if (trickOut >= trickIn) {
        trickOut++;
    }
    trickStart = *(Vec*)&g_Ball.ballPosition;

    // It counts as a hit off the wall.
    fairOrFoulBall(BALL_COLLISION_TYPE_WALL);
    if (wasInAir) {
        g_Ball.framesOnGroundUntilPickedUp = 1;
        g_Ball.ballHitGrroundDistanceFromHome = g_Ball.ballDistanceFromHome;
    }
    setValsForPlantCatches();
    g_Ball.physicsSubstruct.velocity.x = 0.0f;
    g_Ball.physicsSubstruct.velocity.y = 0.0f;
    g_Ball.physicsSubstruct.velocity.z = 0.0f;
}

static void leaveArch(void) {
    const VecXZ* way = &archWays[trickOut < FIRST_SIDE_ARCHES ? 0 : 1];
    f32 angle = (f32)(RandomInt_Game(2 * TRICK_ANGLE + 1) - TRICK_ANGLE) / TO_DEGREES;
    f32 c, s;

    getComponentsFromRad(angle, &c, &s);
    trickState = TRICK_STATE_OUT;
    trickFrames = 0;
    g_Ball.physicsSubstruct.velocity.x = TRICK_SPEED * (c * way->x - s * way->z);
    g_Ball.physicsSubstruct.velocity.y = TRICK_RISE;
    g_Ball.physicsSubstruct.velocity.z = TRICK_SPEED * (s * way->x + c * way->z);
    g_Ball.ballIsRollingIndicator = 0;
    setBallInactiveVariables();
    playSoundEffectAtPosition(SFX_WALL_HIT, g_Ball.ballPosition.x, g_Ball.ballPosition.y, g_Ball.ballPosition.z);
}

// The ball's place on the way behind the wall. share: 0.0 to 1.0. Between arches of both sides it goes around the bend,
// because the straight way there leads through the field.
static void moveBehindWall(Vec* ball, f32 fromX, f32 fromZ, f32 toX, f32 toZ, f32 share) {
    if ((trickIn < FIRST_SIDE_ARCHES) != (trickOut < FIRST_SIDE_ARCHES)) {
        f32 before = dolsqrtf2((archBend.x - fromX) * (archBend.x - fromX) + (archBend.z - fromZ) * (archBend.z - fromZ));
        f32 after = dolsqrtf2((toX - archBend.x) * (toX - archBend.x) + (toZ - archBend.z) * (toZ - archBend.z));
        f32 way = share * (before + after);

        if (way < before) {
            toX = archBend.x;
            toZ = archBend.z;
            share = way / before;
        } else {
            fromX = archBend.x;
            fromZ = archBend.z;
            share = (way - before) / after;
        }
    }
    ball->x = fromX + (toX - fromX) * share;
    ball->z = fromZ + (toZ - fromZ) * share;
}

// Rolls the ball along behind the wall.
static void moveInside(void) {
    const VecXZ* wayIn = &archWays[trickIn < FIRST_SIDE_ARCHES ? 0 : 1];
    const VecXZ* wayOut = &archWays[trickOut < FIRST_SIDE_ARCHES ? 0 : 1];
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    f32 share;

    if (trickFrames <= TRICK_LAMP) {
        // Into the first arch.
        share = (f32)trickFrames / (f32)TRICK_LAMP;
        ball->x = trickStart.x + (arches[trickIn].x - TRICK_BEHIND * wayIn->x - trickStart.x) * share;
        ball->y = trickStart.y + (TRICK_BALL_HEIGHT - trickStart.y) * share;
        ball->z = trickStart.z + (arches[trickIn].z - TRICK_BEHIND * wayIn->z - trickStart.z) * share;
    } else if (trickFrames <= TRICK_FRAMES - TRICK_ROLL_OUT) {
        share = (f32)(trickFrames - TRICK_LAMP) / (f32)(TRICK_FRAMES - TRICK_ROLL_OUT - TRICK_LAMP);
        ball->y = TRICK_BALL_HEIGHT;
        moveBehindWall(ball, arches[trickIn].x - TRICK_BEHIND * wayIn->x, arches[trickIn].z - TRICK_BEHIND * wayIn->z,
                       arches[trickOut].x - TRICK_BEHIND * wayOut->x, arches[trickOut].z - TRICK_BEHIND * wayOut->z, share);
    } else {
        f32 out = -TRICK_BEHIND + (TRICK_BEHIND + TRICK_IN_FRONT) * (f32)(trickFrames - TRICK_FRAMES + TRICK_ROLL_OUT) / (f32)TRICK_ROLL_OUT;

        ball->x = arches[trickOut].x + out * wayOut->x;
        ball->y = TRICK_BALL_HEIGHT;
        ball->z = arches[trickOut].z + out * wayOut->z;
    }
}

static BOOL isInBay(void) {
    return g_Ball.ballPosition.x > SHORE_X && g_Ball.ballPosition.z > g_Ball.ballPosition.x && g_Ball.ballPosition.y < WATER_TOUCH_HEIGHT;
}

// Looks at what the last frame did to the ball.
static void updateSplash(void) {
    BOOL isNewHit = g_Ball.framesSinceHit < splashHitTime;
    const VecXZ* landing;
    Vec place;

    splashHitTime = g_Ball.framesSinceHit;
    if (isNewHit) {
        splashState = SPLASH_STATE_WATCH;
    }
    if (splashState == SPLASH_STATE_FLOAT) {
        // It stays where it fell in.
        g_Ball.physicsSubstruct.velocity.x = 0.0f;
        g_Ball.physicsSubstruct.velocity.y = 0.0f;
        g_Ball.physicsSubstruct.velocity.z = 0.0f;
        return;
    }
    if (g_Ball.framesSinceLastBounce < 0 && g_Ball.numFieldersWhoHandledBallDuringPlay == 0) {
        // Still in the air. The Magikoopas see where it will come down and go there.
        landing = &g_Ball.physicsSubstruct.ballLandingSpotOrHeldSpot;
        if (g_Ball.ballState == BALL_STATE_HIT && g_Ball.framesSinceHit > 0 && landing->x > SHORE_X && landing->z > landing->x) {
            chasePlace = *landing;
            chaseTime = LANDING_FRAMES;
        }
        return;
    }
    if (isInBay()) {
        place.x = g_Ball.ballPosition.x;
        place.y = 0.0f;
        place.z = g_Ball.ballPosition.z;
        spawnScaledWaterSplash(&place, TRUE, SPLASH_SIZE, SPLASH_HEIGHT);
        playSoundEffectAtPosition(SFX_BALL_SPLASH, place.x, place.y, place.z);
        chasePlace.x = place.x;
        chasePlace.z = place.z;
        chaseTime = CHASE_FRAMES;
        if (splashState == SPLASH_STATE_WATCH && g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN &&
            g_Ball.numFieldersWhoHandledBallDuringPlay == 0) {
            // A replay plays the hit again, but it is the same one.
            if (g_Stats.replayInd == 0 && splashHits < MOST_SPLASH_HITS) {
                splashHits++;
            }
            showSplashHits();
            jetTime = JET_FRAMES;
        }
        splashState = SPLASH_STATE_FLOAT;
    } else {
        splashState = SPLASH_STATE_TOUCHED;
    }
}

void toolshed_updateBall(void) {
    int arch;

    if (!newParks_isIn(STADIUM_HAMMER_TOOLSHED)) {
        return;
    }
    if (g_Ball.ballState == BALL_STATE_HIT) {
        updateSplash();
    }
    if (trickState == TRICK_STATE_INSIDE) {
        if (!g_Ball.pauseBallMovementWhenInPlant || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
            trickState = TRICK_STATE_NONE; // the play is over
            return;
        }
        trickFrames++;
        moveInside();
        if (trickFrames >= TRICK_FRAMES) {
            leaveArch();
        }
        return;
    }
    if (g_Ball.ballState != BALL_STATE_HIT || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE || g_Ball.pauseBallMovementWhenInPlant ||
        g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
        return;
    }
    arch = findArch();
    if (arch >= 0) {
        enterArch(arch);
    }
}

#if PARK_TEST
#define TRICK_TEST_FRAMES 80
#define SPLASH_TEST_FRAMES 190

// Into an arch in right field, into the bay, into an arch in right center, into the bay, and so on.
void toolshed_aimTestHit(void) {
    static int next;
    static int target;
    const VecXZ* arch;

    if (!newParks_isIn(STADIUM_HAMMER_TOOLSHED) || !parkShow_isTestHit()) {
        return;
    }
    // A replay plays the hit again, and it has to go to the same place.
    if (g_Stats.replayInd == 0) {
        target = next++ & 3;
    }
    if (target & 1) {
        parkShow_aimTestHit(74.0f, 0.0f, 92.0f, SPLASH_TEST_FRAMES);
    } else {
        arch = &arches[target != 0 ? 9 : 3];
        parkShow_aimTestHit(arch->x, 1.4f, arch->z, TRICK_TEST_FRAMES);
    }
}
#else
void toolshed_aimTestHit(void) {
}
#endif
