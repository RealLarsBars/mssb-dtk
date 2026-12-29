#include "game/mods/stretch.h"
#include "game/mods/toolshed.h"
#include "Dolphin/os.h"
#include "game/ball/ball_physics.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/park_show.h"
#include "game/mods/toolshed_workshops.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "main/effects/ball_water.h"
#include "main/graphics/camera_projection.h"
#include "main/mods/new_parks.h"
#include "main/system/sub.h"
#include "string.h"

// Hits into the bay. Between the brick wall and the water is a walkway, and a home run only counts as a splash hit if the
// water is the first thing that it touches. The walkway and all else there is higher than this, so a low ball to the right of
// the shore is in the water.
#define SHORE_X 56.0f
#define WATER_TOUCH_HEIGHT 0.6f // the middle of the ball. The game doesn't let it fall under the ground.
#define SPLASH_SIZE 5.0f
#define SPLASH_HEIGHT 6.0f
#define MOST_SPLASH_HITS 99
// The game keeps the ball on top of the ground that is there instead of water, so only the picture of the ball sinks.
#define SINK_SPEED 0.34f // when it falls in
#define SINK_SLOWS 0.88f
#define SINK_SLOWEST 0.03f
#define SINK_DEPTH 6.0f
#define BUBBLE_FRAMES 26 // after that the water closes over it with a small splash
#define BUBBLE_SIZE 1.6f
#define BUBBLE_HEIGHT 1.2f
// Water behind the seats in right field, where fouls come down.
#define FOUL_BAY_X 77.0f
#define FOUL_BAY_Z 35.0f

typedef enum _SPLASH_STATE {
    SPLASH_STATE_WATCH,   // the hit has touched nothing yet
    SPLASH_STATE_TOUCHED, // something else than the water
    SPLASH_STATE_SINK
} SPLASH_STATE;

static u8 splashState;
static f32 sinkDepth;
static f32 sinkSpeed;
static s16 sinkFrames;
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
#define FLAMES_MOST 8
#define STEAM_MOST 3
#define STEAM_FRAMES 330
#define STEAM_RISE 15.0f
#define STEAM_DRIFT 5.0f
#define STEAM_SIZE 2.4f

static const f32 flameSizes[FLAMES_MOST] = { 5.2f, 5.2f, 2.7f, 2.7f, 1.7f, 1.7f, 1.7f, 1.7f };

static Control* jets[JETS_MOST];
static Vec jetHomes[JETS_MOST]; // y down
static u8 jetCount;
static s16 jetTime; // that is left
static Control* flames[FLAMES_MOST];
static u8 flameCount;
static Control* steam[STEAM_MOST];
static Vec steamHome;
static u8 steamCount;

// The Bros at work in the workshops, as in build_bros() of workshops.py. They are made of paper: the body is one card, and the
// hand with a hammer or a blowpipe is another one before it. On both, the Bro looks to the left as seen from home plate.
#define BRO_COLORS 3
#define BRO_MOST 14
#define HAND_X -0.54f // where the drawings have the hand, from the middle of the soles
#define HAND_Y 0.93f
#define HAND_BEFORE 0.12f
#define FLIP_FRAMES 16   // to turn around like a page
#define PACE_FRAMES 620  // some walk up and down with their work: there, a look at it, back, and a look at it again
#define PACE_REST 130
#define PACE_REACH 1.5f  // to both sides
#define PACE_STEP 26     // frames for a step
#define ANVIL_SPARKS 4
#define STRIKE_FRAMES 48 // from one stroke to the next
#define STRIKE_LIFT 26
#define STRIKE_FALL 5
#define STRIKE_ROW 5     // strokes, and then a look around
#define STRIKE_REACH 1.25f
#define STRIKE_HEIGHT 1.05f
#define BLOW_FRAMES 560
#define BLOW_START 200   // before that, the glass hangs down and turns
#define BLOW_MOVE 24

typedef enum _BRO_JOB {
    BRO_JOB_HAMMER,
    BRO_JOB_GLASS,
    BRO_JOB_CARRY // walks with it
} BRO_JOB;

typedef struct _WorkingBro {
    Control* body;
    Control* hand;
    Vec home; // y up
    u8 job;
    u8 looksRight;
} WorkingBro;

// How a paper Bro is held. Angles in degrees; they lift what is on the left.
typedef struct _PaperPose {
    f32 handX;
    f32 handY;
    f32 handAngle;
    f32 handSize;
    f32 lean;
    f32 height; // 1: as tall as drawn. The width goes the other way
    f32 flip;   // 0: looks to the left, 1: to the right
} PaperPose;

static const char* const broNames[BRO_COLORS][2] = {
    { "bro_green", "bro_green_hand" },
    { "bro_red", "bro_red_hand" },
    { "bro_blue", "bro_blue_hand" },
};

static WorkingBro bros[BRO_MOST];
static u8 broCount;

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

// For foul balls the camera goes back over the roof of the stands, so these are away as long as it is there: the roof with the
// wall behind it, and its flags.
#define ROOF_CORNERS 5
#define ROOF_BEFORE 3.5f // how far behind the front of the stands the camera is when they go
#define ROOF_HEIGHT 19.95f // of the flags' feet
#define HIDDEN_DEPTH 500.0f
// The front of the stands, from the outfield to behind home plate: FOUL in toolshed.py, the same on both sides.
static const f32 standsFront[ROOF_CORNERS][2] = {
    { 51.0f, 42.0f }, { 37.0f, 15.0f }, { 29.0f, -5.0f }, { 19.0f, -17.0f }, { 7.0f, -22.0f },
};
static Control* standsRoof;
static int parkTime; // frames since the park was loaded

static BOOL isCelebrating(void) {
    return g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_END || g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP ||
           g_GameLogic.gameStatus == GAME_STATUS_CHAMPIONSHIP || stretch_isOn();
}

static void makeTurn(f32 roll, f32 pitch, f32 yaw, Quaternion* out);

static f32 absolute(f32 value) {
    return value < 0.0f ? -value : value;
}

// From 0 to 1 between two frames, softly at both ends.
static f32 ease(int time, int start, int frames) {
    f32 part;

    if (time <= start) {
        return 0.0f;
    }
    if (time >= start + frames) {
        return 1.0f;
    }
    part = (f32)(time - start) / (f32)frames;
    return part * part * (3.0f - 2.0f * part);
}

static void moveHand(PaperPose* pose, f32 share, f32 x, f32 y, f32 angle) {
    pose->handX += share * (x - pose->handX);
    pose->handY += share * (y - pose->handY);
    pose->handAngle += share * (angle - pose->handAngle);
}

static void poseHammering(PaperPose* pose, int time) {
    int stroke = time % STRIKE_FRAMES;
    int row = time % ((STRIKE_ROW + 2) * STRIKE_FRAMES);
    f32 lift, down;

    if (row >= STRIKE_ROW * STRIKE_FRAMES) {
        // The hammer rests, and the Bro looks the other way for a moment.
        int rest = row - STRIKE_ROW * STRIKE_FRAMES;

        moveHand(pose, 1.0f - ease(rest, 0, 12) + ease(rest, 2 * STRIKE_FRAMES - 12, 12), -0.78f, 1.38f, -32.0f);
        pose->flip += ease(rest, 14, FLIP_FRAMES) - ease(rest, 2 * STRIKE_FRAMES - 14 - FLIP_FRAMES, FLIP_FRAMES);
        return;
    }
    lift = ease(stroke, 0, STRIKE_LIFT);
    if (stroke > STRIKE_LIFT) {
        down = (f32)(stroke - STRIKE_LIFT) / (f32)STRIKE_FALL;
        lift = down < 1.0f ? 1.0f - down * down : 0.0f;
    }
    moveHand(pose, 1.0f, -0.78f, 1.38f, -32.0f);
    moveHand(pose, lift, -0.72f, 2.0f, 62.0f);
    pose->lean = 7.0f * lift - 4.0f;
    pose->height += 0.04f * lift;
    if (stroke > STRIKE_LIFT + STRIKE_FALL) {
        // The stroke goes through all of the paper.
        pose->height -= 0.06f * (1.0f - ease(stroke, STRIKE_LIFT + STRIKE_FALL, 12));
    }
}

static void poseBlowing(PaperPose* pose, int time) {
    int part = time % BLOW_FRAMES;
    f32 up = ease(part, BLOW_START, BLOW_MOVE) - ease(part, BLOW_FRAMES - BLOW_MOVE, BLOW_MOVE);
    f32 breath = up * absolute(parkShow_sway(time, 120));

    pose->handAngle = 12.0f + 7.0f * parkShow_sway(time, 90);
    moveHand(pose, up, -1.14f, 1.5f, 4.0f * parkShow_sway(time, 120));
    pose->handSize += 0.12f * breath;
    pose->height += 0.05f * breath;
    pose->lean = 3.0f * up;
}

// Where a Bro who walks is on the way from -1 to 1. way: where to, or 0 while the Bro stands still.
static f32 getPace(int time, int* way) {
    int half = PACE_FRAMES / 2;
    int part = time % half;
    f32 place = part < half - PACE_REST ? 2.0f * (f32)part / (f32)(half - PACE_REST) - 1.0f : 1.0f;

    *way = part < half - PACE_REST;
    if (time / half % 2 != 0) {
        *way = -*way;
        return -place;
    }
    return place;
}

// Puts both cards where a pose wants them.
static void showPaper(const WorkingBro* bro, const Vec* place, const PaperPose* pose) {
    f32 distance = dolsqrtf2(place->x * place->x + place->z * place->z);
    f32 turn = game_atan2(place->z, place->x) * TO_DEGREES + 180.0f * pose->flip;
    f32 across, away, ahead, up, side, down;
    Quaternion q;

    // The models' y is down.
    makeTurn(0.0f, pose->lean, turn, &q);
    CTRLSetTranslation(bro->body, place->x, -place->y, place->z);
    CTRLSetQuat(bro->body, q.x, q.y, q.z, q.w);
    CTRLSetScale(bro->body, 2.0f - pose->height, pose->height, 1.0f);

    getComponentsFromRad(pose->lean / TO_DEGREES, &ahead, &up);
    getComponentsFromRad(turn / TO_DEGREES, &across, &away);
    side = pose->handX * ahead + pose->handY * pose->height * up;
    down = pose->handX * up - pose->handY * pose->height * ahead;
    makeTurn(0.0f, pose->handAngle, turn, &q);
    CTRLSetTranslation(bro->hand, place->x + side * across - HAND_BEFORE * place->x / distance, -place->y + down,
                       place->z - side * away - HAND_BEFORE * place->z / distance);
    CTRLSetQuat(bro->hand, q.x, q.y, q.z, q.w);
    CTRLSetScale(bro->hand, pose->handSize, pose->handSize, 1.0f);
}

static void moveBro(int number) {
    const WorkingBro* bro = &bros[number];
    int time = parkTime + number * 67;
    f32 distance = dolsqrtf2(bro->home.x * bro->home.x + bro->home.z * bro->home.z);
    Vec place = bro->home;
    PaperPose pose = { HAND_X, HAND_Y, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f };

    pose.flip = bro->looksRight;
    pose.height += 0.012f * parkShow_sway(time, 110);
    if (isCelebrating()) {
        // Hops with the tool in the air, and every third time all the way around.
        int hop = time % 120;

        place.y += 0.5f * absolute(parkShow_sway(time, 80));
        moveHand(&pose, 1.0f, -0.85f, 1.9f, 40.0f + 25.0f * parkShow_sway(time, 40));
        pose.lean = 6.0f * parkShow_sway(time, 80);
        pose.flip += 2.0f * ease(hop, 80, 36);
    } else if (bro->job == BRO_JOB_CARRY) {
        int half = PACE_FRAMES / 2;
        int part = time % half;
        int way;
        f32 pace = PACE_REACH * getPace(time, &way);

        place.x += pace * bro->home.z / distance;
        place.z -= pace * bro->home.x / distance;
        pose.flip = time / half % 2 == 0 ? ease(part, 0, FLIP_FRAMES) : 1.0f - ease(part, 0, FLIP_FRAMES);
        pose.handAngle = 14.0f;
        if (way != 0) {
            f32 step = parkShow_sway(time, 2 * PACE_STEP);

            place.y += 0.1f * absolute(step);
            pose.lean = 5.0f * step;
            pose.handAngle += 5.0f * absolute(step);
        } else {
            pose.handAngle += 6.0f * parkShow_sway(time, 90);
        }
    } else if (bro->job == BRO_JOB_GLASS) {
        poseBlowing(&pose, time);
    } else {
        poseHammering(&pose, time);
        if (time / STRIKE_FRAMES % (STRIKE_ROW + 2) < STRIKE_ROW && time % STRIKE_FRAMES == STRIKE_LIFT + STRIKE_FALL &&
            g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
            // Sparks fly from what the hammer hits. Not while the ball is in play, when there is enough to draw.
            f32 reach = (bro->looksRight ? STRIKE_REACH : -STRIKE_REACH) / distance;
            Vec sparks;

            sparks.x = place.x + reach * place.z;
            sparks.y = place.y + STRIKE_HEIGHT;
            sparks.z = place.z - reach * place.x;
            workshops_burst(&sparks, ANVIL_SPARKS, 9000, 18000);
        }
    }
    showPaper(bro, &place, &pose);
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

static BOOL isCameraBehindRoof(void) {
    const camera_803c639c_s* camera = getDrawCamera(0);
    f32 x = absolute(camera->eye.x);
    f32 z = camera->eye.z;
    int i;

    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL && g_GameLogic.gameStatus != GAME_STATUS_PAUSED && g_Stats.replayInd == 0) {
        return FALSE;
    }
    if (z < standsFront[ROOF_CORNERS - 1][1] - ROOF_BEFORE) {
        return TRUE;
    }
    for (i = 0; i < ROOF_CORNERS - 1; i++) {
        f32 sideX = standsFront[i][0] - standsFront[i + 1][0];
        f32 sideZ = standsFront[i][1] - standsFront[i + 1][1];
        f32 behind = (x - standsFront[i + 1][0]) * sideZ - (z - standsFront[i + 1][1]) * sideX;

        if (z < standsFront[0][1] && behind > ROOF_BEFORE * dolsqrtf2(sideX * sideX + sideZ * sideZ)) {
            return TRUE;
        }
    }
    return FALSE;
}

static void moveRoof(void) {
    f32 down = isCameraBehindRoof() ? HIDDEN_DEPTH : 0.0f;
    int i;

    if (standsRoof == NULL) {
        return;
    }
    CTRLSetTranslation(standsRoof, 0.0f, down, 0.0f);
    for (i = 0; i < flagCount; i++) {
        f32 x, y, z;

        CTRLGetTranslation(flags[i], &x, &y, &z);
        CTRLSetTranslation(flags[i], x, down - ROOF_HEIGHT, z);
    }
}

static void moveModels(StadiumObject* object) {
    int i;

    parkTime++;
    moveRoof();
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
    workshops_moveModels(parkTime);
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
    int color, copy;

    broCount = 0;
    for (color = 0; color < BRO_COLORS; color++) {
        for (copy = 0; broCount < BRO_MOST; copy++) {
            WorkingBro* bro = &bros[broCount];

            // Every other Fire Bro carries the glass around.
            bro->job = color != 1 ? BRO_JOB_HAMMER : copy % 2 == 0 ? BRO_JOB_GLASS : BRO_JOB_CARRY;
            bro->body = parkShow_findModel(broNames[color][0], copy);
            bro->hand = parkShow_findModel(broNames[color][1], copy);
            if (bro->body == NULL || bro->hand == NULL) {
                break;
            }
            bro->looksRight = copy % 2 == 0;
            CTRLGetTranslation(bro->body, &bro->home.x, &bro->home.y, &bro->home.z);
            bro->home.y = -bro->home.y;
            broCount++;
        }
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
    findBros();
    flagCount = 0;
    for (i = 0; i < FLAG_COLORS; i++) {
        flagCount = findAll(flags, FLAGS_MOST, flagNames[i], flagCount);
    }
    findKayaks();
    blade = parkShow_findModel("blade", 0);
    oilCan = parkShow_findModel("oil_can", 0);
    hook = parkShow_findModel("hook", 0);
    standsRoof = parkShow_findModel("stands_roof", 0);
    workshops_load();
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

static BOOL isInBay(void) {
    return g_Ball.ballPosition.x > SHORE_X && g_Ball.ballPosition.z > g_Ball.ballPosition.x && g_Ball.ballPosition.y < WATER_TOUCH_HEIGHT;
}

static BOOL isInFoulBay(void) {
    return g_Ball.ballPosition.x > FOUL_BAY_X && g_Ball.ballPosition.z > FOUL_BAY_Z && g_Ball.ballPosition.y < WATER_TOUCH_HEIGHT;
}

static void sink(void) {
    Vec place;

    // It stays where it fell in, and goes down.
    g_Ball.physicsSubstruct.velocity.x = 0.0f;
    g_Ball.physicsSubstruct.velocity.y = 0.0f;
    g_Ball.physicsSubstruct.velocity.z = 0.0f;
    if (sinkDepth < SINK_DEPTH) {
        sinkDepth += sinkSpeed;
        sinkSpeed *= SINK_SLOWS;
        if (sinkSpeed < SINK_SLOWEST) {
            sinkSpeed = SINK_SLOWEST;
        }
    }
    if (++sinkFrames == BUBBLE_FRAMES) {
        place.x = g_Ball.ballPosition.x;
        place.y = 0.0f;
        place.z = g_Ball.ballPosition.z;
        spawnScaledWaterSplash(&place, TRUE, BUBBLE_SIZE, BUBBLE_HEIGHT);
    }
}

f32 toolshed_getSinkDepth(void) {
    // Only for the hit that fell in, not for the next pitch.
    if (!newParks_isIn(STADIUM_HAMMER_TOOLSHED) || splashState != SPLASH_STATE_SINK || g_Ball.ballState != BALL_STATE_HIT ||
        g_Ball.framesSinceHit < splashHitTime || g_Ball.framesSinceHit > splashHitTime + 1) {
        return 0.0f;
    }
    return sinkDepth;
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
    if (splashState == SPLASH_STATE_SINK) {
        sink();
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
    if (isInBay() || isInFoulBay()) {
        place.x = g_Ball.ballPosition.x;
        place.y = 0.0f;
        place.z = g_Ball.ballPosition.z;
        spawnScaledWaterSplash(&place, TRUE, SPLASH_SIZE, SPLASH_HEIGHT);
        playSoundEffectAtPosition(SFX_BALL_SPLASH, place.x, place.y, place.z);
        if (isInBay()) {
            chasePlace.x = place.x;
            chasePlace.z = place.z;
            chaseTime = CHASE_FRAMES;
        }
        if (splashState == SPLASH_STATE_WATCH && g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN &&
            g_Ball.numFieldersWhoHandledBallDuringPlay == 0) {
            // A replay plays the hit again, but it is the same one.
            if (g_Stats.replayInd == 0 && splashHits < MOST_SPLASH_HITS) {
                splashHits++;
            }
            showSplashHits();
            jetTime = JET_FRAMES;
        }
        splashState = SPLASH_STATE_SINK;
        sinkDepth = 0.0f;
        sinkSpeed = SINK_SPEED;
        sinkFrames = 0;
        sink();
    } else {
        splashState = SPLASH_STATE_TOUCHED;
    }
}

void toolshed_updateBall(void) {
    if (!newParks_isIn(STADIUM_HAMMER_TOOLSHED)) {
        return;
    }
    if (g_Ball.ballState == BALL_STATE_HIT && !workshops_hasBall()) {
        updateSplash();
    }
    workshops_updateBall();
}

#if PARK_TEST
#define SPLASH_TEST_FRAMES 190
#define SPLASH_TEST_EVERY 4

// The workshops one after the other, and now and then the bay.
void toolshed_aimTestHit(void) {
    static int next;
    static int target;

    if (!newParks_isIn(STADIUM_HAMMER_TOOLSHED) || !parkShow_isTestHit()) {
        return;
    }
    // A replay plays the hit again, and it has to go to the same place.
    if (g_Stats.replayInd == 0) {
        target = next++;
    }
    if (target % SPLASH_TEST_EVERY == SPLASH_TEST_EVERY - 1) {
        parkShow_aimTestHit(74.0f, 0.0f, 92.0f, SPLASH_TEST_FRAMES);
    } else {
        workshops_aimTestHit(target - target / SPLASH_TEST_EVERY);
    }
}
#else
void toolshed_aimTestHit(void) {
}
#endif
