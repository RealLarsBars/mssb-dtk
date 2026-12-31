#include "game/mods/boneyard.h"
#include "game/ball/ball_physics.h"
#include "game/batting/batter.h"
#include "game/fielding/fielder.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/boneyard_config.h"
#include "game/mods/hazards_off.h"
#include "game/mods/park_show.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "main/effects/dust.h"
#include "main/mods/new_parks.h"
#include "main/system/sub.h"
#include "string.h"

// Three things happen to the ball here. The wall in left field is the rim of a pit, which spits tar onto the outfield
// during a play. It lies there for a while, and slows down the ball and the players. The ribs in right field are round, so the ball comes off
// them to the side that it hit. And tumbleweeds roll through the outfield, which slow down a low ball or a player and burst. The
// places are y up; only the models have y down.

#define NO_HIT 0x7FFF

// The tar. It flies from the bubbles in the pit behind the wall in left field to the grass in left field.
#define PUDDLE_COUNT 6
#define PUDDLE_RADIUS 3.2f
#define GLOB_COUNT 4
#define BUBBLE_COUNT 5
#define SPOT_COUNT 10
#define TAR_Y 3.08f // of the pit
#define PIT_LINE 121.5f // z - x of what is over it

static const VecXZ bubbles[BUBBLE_COUNT] = {
    { -34.06f, 90.49f }, { -39.02f, 86.31f }, { -43.19f, 81.42f }, { -48.57f, 76.77f }, { -52.57f, 71.69f },
};
static const f32 bubbleSizes[BUBBLE_COUNT] = { 2.1f, 1.5f, 2.5f, 1.7f, 2.1f };
static const VecXZ tarSpots[SPOT_COUNT] = {
    { -48.0f, 64.0f }, { -42.0f, 70.0f }, { -36.0f, 76.0f }, { -30.0f, 82.0f }, { -25.0f, 78.0f },
    { -43.0f, 57.0f }, { -36.0f, 63.0f }, { -30.0f, 69.0f }, { -24.0f, 70.0f }, { -34.0f, 54.0f },
};

typedef struct _Puddle {
    VecXZ place;
    f32 turn;       // in degrees, to where the tar flew
    f32 size;       // from 0 to 1
    s8 batters;     // that it stays for. 0: it is dry
    BOOL isWaiting; // the tar for it is still in the air
} Puddle;

typedef struct _Glob {
    Vec from;
    Vec to;
    s16 frames; // since it left the pit, less than 0 before that, or GLOB_GONE
    s8 bubble;  // that it comes out of
    s8 puddle;  // that it makes, or -1
} Glob;

#define GLOB_GONE 0x7FFF

// Everything that a replay has to find as it was.
typedef struct _Tar {
    Puddle puddles[PUDDLE_COUNT];
    Glob globs[GLOB_COUNT];
    u32 random;
    s16 wait; // frames until the pit spits again
    s16 left; // how often it still does in this play
} Tar;

static Tar tar;
static Tar tarAtHit;
static Tar tarInGame;
static Control* puddleModels[PUDDLE_COUNT];
static Control* globModels[GLOB_COUNT];
static Control* globShadows[GLOB_COUNT];
static Control* weedShadows[3];
static Control* bubbleModels[BUBBLE_COUNT];
static int lastBatter;
static BOOL hasErupted;
static BOOL isBallSunk;
static s8 tarredBy;   // the puddle that the ball is in, or -1
static s16 tarFrames; // that it has been in there

// The ribs.
#define RIB_COUNT 8
#define RIB_RADIUS 1.05f

static const VecXZ ribs[RIB_COUNT] = {
    { 57.44f, 62.58f }, { 51.63f, 67.09f }, { 46.36f, 72.24f }, { 41.29f, 77.60f }, { 36.19f, 82.92f }, { 31.12f, 88.28f },
    { 26.02f, 93.60f }, { 20.84f, 98.85f },
};

// The tumbleweeds come over the low wall in center field, roll in a wide bow through the outfield and leave where they came in.
#define WEED_COUNT 3
#define WEED_RADIUS 1.05f
#define WAY_POINTS 9
#define LEDGE_Z 104.5f // behind here the ground is as high as the wall
#define LEDGE_HEIGHT 1.85f
#define WEED_GROW 0.35f // of the first and the last part of the way, in which it comes out of the bushes

static const VecXZ weedWays[WEED_COUNT][WAY_POINTS] = {
    { { -7.0f, 108.0f }, { -9.0f, 95.0f }, { -20.0f, 84.0f }, { -34.0f, 74.0f }, { -39.0f, 60.0f }, { -28.0f, 53.0f }, { -16.0f, 65.0f },
      { -7.0f, 82.0f }, { -2.0f, 108.0f } },
    { { 6.0f, 108.0f }, { 13.0f, 94.0f }, { 24.0f, 84.0f }, { 36.0f, 73.0f }, { 40.0f, 60.0f }, { 29.0f, 53.0f }, { 17.0f, 65.0f },
      { 9.0f, 82.0f }, { 3.0f, 108.0f } },
    { { 0.0f, 108.0f }, { 3.0f, 94.0f }, { 14.0f, 80.0f }, { 16.0f, 66.0f }, { 3.0f, 57.0f }, { -12.0f, 60.0f }, { -17.0f, 72.0f },
      { -9.0f, 88.0f }, { -4.0f, 108.0f } },
};

typedef struct _Weed {
    f32 way; // which part of its way it is on, and how far. Less than 0: frames until it comes, as a negative number
    f32 rolled; // degrees
    Vec place;
    f32 heading; // degrees
    f32 size;
} Weed;

static Weed weeds[WEED_COUNT];
static Weed weedsAtHit[WEED_COUNT];
static Control* weedModels[WEED_COUNT];
static s16 slowed[PLAYERS_PER_TEAM]; // frames left for each player
static s16 frozen[PLAYERS_PER_TEAM]; // the same, for a player that tar has landed on
static s16 weedRest;                 // frames until one can touch the ball again
static BOOL isBallTime;              // the ball has moved them in this frame

static s16 hitTime; // the ball's framesSinceHit when it was last looked at
static int parkTime;
static int shownReplay;

// Twigs and drops of tar that fly around.
#define PIECE_COUNT 8
#define PIECE_KINDS 2
#define PIECE_FRAMES 90
#define PIECES_TWIGS 0
#define PIECES_DROPS 1
#define DROPS_PER_SPLASH 5

typedef struct _Piece {
    Control* model;
    Vec place;
    Vec speed;
    s16 frames; // that are left, or -1
} Piece;

static Piece pieces[PIECE_KINDS][PIECE_COUNT];

static Control* eyes[2];
static f32 eyeSize;

// Five fans in a row, as CROWD_ROWS in boneyard.py.
#define YARD_FANS_PER_ROW 5
static const CrowdFan yardRows[CROWD_ROW_COUNT][YARD_FANS_PER_ROW] = {
    { { 0, FAN_KIND_WIDE_1, 0 }, { 64, FAN_KIND_WIDE_2, 21 }, { 128, FAN_KIND_WIDE_1, 40 }, { 192, FAN_KIND_NARROW_4, 3 }, { 224, FAN_KIND_NARROW_1, 11 } },
    { { 0, FAN_KIND_WIDE_3, 36 }, { 64, FAN_KIND_WIDE_1, 58 }, { 128, FAN_KIND_WIDE_1, 5 }, { 192, FAN_KIND_NARROW_2, 45 }, { 224, FAN_KIND_NARROW_3, 18 } },
    { { 0, FAN_KIND_WIDE_1, 15 }, { 64, FAN_KIND_WIDE_3, 44 }, { 128, FAN_KIND_WIDE_1, 25 }, { 192, FAN_KIND_NARROW_1, 33 }, { 224, FAN_KIND_NARROW_2, 9 } },
};

static BOOL isHere(void) {
    return newParks_isIn(STADIUM_DRY_BONES_BONEYARD);
}

static f32 clamp(f32 value, f32 least, f32 most) {
    return value < least ? least : value > most ? most : value;
}

static void hide(Control* model) {
    if (model != NULL) {
        CTRLSetTranslation(model, 0.0f, HIDDEN_Y, 0.0f);
    }
}

static void playAt(int id, const Vec* place) {
    playSoundEffectAtPosition(id, place->x, place->y, place->z);
}

static void raiseDust(f32 x, f32 y, f32 z) {
    Vec place;

    place.x = x;
    place.y = -y; // y is down for the particles
    place.z = z;
    spawnDust(&place);
}

static BOOL isLiveHit(void) {
    return g_Ball.ballState == BALL_STATE_HIT && g_Ball.fielderWBallIndex < 0 && g_Ball.deadBallReason == DEAD_BALL_REASON_NONE &&
           g_Ball.hitStadiumObjectInd == 0;
}

static void throwPieces(int kind, const Vec* from, f32 wayX, f32 wayZ, f32 width) {
    // Drops that still fly are left alone, and some are kept for the next splash.
    int left = kind == PIECES_DROPS ? DROPS_PER_SPLASH : PIECE_COUNT;
    int i;

    for (i = 0; i < PIECE_COUNT; i++) {
        Piece* piece = &pieces[kind][i];
        f32 side = (f32)i / (f32)(PIECE_COUNT - 1) - 0.5f;
        f32 out = 0.03f + 0.02f * (f32)(i * 3 % 5); // so that they don't land in a row

        if (left == 0 || (kind == PIECES_DROPS && piece->frames >= 0)) {
            continue;
        }
        left--;
        piece->place.x = from->x + width * side * wayZ;
        piece->place.y = from->y + 0.2f * (f32)(i * 5 % 4);
        piece->place.z = from->z - width * side * wayX;
        piece->speed.x = out * wayX + 0.08f * side * wayZ;
        piece->speed.y = 0.05f + 0.012f * (f32)(i * 3 % 4);
        piece->speed.z = out * wayZ - 0.08f * side * wayX;
        piece->frames = PIECE_FRAMES + 4 * i;
    }
}

static void movePieces(void) {
    int kind, i;

    for (kind = 0; kind < PIECE_KINDS; kind++) {
        for (i = 0; i < PIECE_COUNT; i++) {
            Piece* piece = &pieces[kind][i];
            f32 size;
            int turn;

            if (piece->model == NULL || piece->frames < 0) {
                continue;
            }
            if (piece->frames-- == 0) {
                hide(piece->model);
                continue;
            }
            piece->speed.y -= kind == PIECES_TWIGS ? 0.002f : 0.004f;
            piece->place.x += piece->speed.x;
            piece->place.y += piece->speed.y;
            piece->place.z += piece->speed.z;
            if (piece->place.y < 0.13f && kind == PIECES_DROPS) {
                // Tar stays where it falls.
                piece->place.y = 0.06f;
                piece->speed.x = piece->speed.y = piece->speed.z = 0.0f;
                piece->frames = MIN(piece->frames, 24);
            } else if (piece->place.y < 0.13f) {
                piece->place.y = 0.13f;
                piece->speed.x *= 0.6f;
                piece->speed.y *= -0.4f;
                piece->speed.z *= 0.6f;
            }
            turn = piece->frames * 11 % 360;
            size = clamp((f32)piece->frames / 15.0f, 0.05f, 1.0f);
            CTRLSetTranslation(piece->model, piece->place.x, -piece->place.y, piece->place.z);
            CTRLSetRotation(piece->model, piece->place.y > 0.14f ? (f32)turn : 0.0f, (f32)(47 * i), 0.0f);
            if (kind == PIECES_DROPS && piece->place.y < 0.1f) {
                CTRLSetScale(piece->model, 1.7f * size, 0.3f * size, 1.4f * size);
            } else {
                CTRLSetScale(piece->model, size, size, size);
            }
        }
    }
}

// The tar.

// Its own dice, which a replay throws again.
static int roll(int count) {
    tar.random = tar.random * 1103515245 + 12345;
    return (tar.random >> 16) % count;
}

static f32 getDistance(f32 x, f32 z) {
    return dolsqrtf2(x * x + z * z);
}

// Whether tar may land there: on the fair grass of left field, and not on other tar.
static BOOL isFree(const VecXZ* spot) {
    f32 away = getDistance(spot->x, spot->z);
    int i;

    if (away < TAR_NEAREST || away > TAR_FARTHEST || spot->z < -spot->x + 7.0f || spot->z - spot->x > PIT_LINE - 7.0f ||
        spot->x > -TAR_LEFT * spot->z) {
        return FALSE;
    }
    for (i = 0; i < PUDDLE_COUNT; i++) {
        if (tar.puddles[i].batters > 0 && getDistance(tar.puddles[i].place.x - spot->x, tar.puddles[i].place.z - spot->z) < TAR_APART) {
            return FALSE;
        }
    }
    return TRUE;
}

// Somewhere around the place that the ball is going to, if that is in left field, or anywhere there.
static BOOL findSpot(VecXZ* spot) {
    int first = roll(SPOT_COUNT);
    int i;

    if (roll(100) < TAR_AIMED && isLiveHit()) {
        f32 x, z, away = 1.0f + 0.01f * (f32)roll(100 * (int)TAR_AROUND);

        getComponentsFromRad(0.01f * (f32)roll(628), &x, &z);
        if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
            spot->x = g_Ball.landingSpotLocation.x + away * x;
            spot->z = g_Ball.landingSpotLocation.z + away * z;
        } else {
            spot->x = g_Ball.ballPosition.x + TAR_LEAD * g_Ball.physicsSubstruct.velocity.x + away * x;
            spot->z = g_Ball.ballPosition.z + TAR_LEAD * g_Ball.physicsSubstruct.velocity.z + away * z;
        }
        if (isFree(spot)) {
            return TRUE;
        }
    }
    for (i = 0; i < SPOT_COUNT; i++) {
        *spot = tarSpots[(first + i) % SPOT_COUNT];
        if (isFree(spot)) {
            return TRUE;
        }
    }
    return FALSE;
}

static void throwTar(Glob* glob, int bubble, f32 x, f32 y, f32 z) {
    glob->from.x = bubbles[bubble].x;
    glob->from.y = TAR_Y + 0.6f;
    glob->from.z = bubbles[bubble].z;
    glob->to.x = x;
    glob->to.y = y;
    glob->to.z = z;
    glob->bubble = bubble;
    glob->frames = -TAR_SWELL_FRAMES;
}

static void spit(void) {
    VecXZ spot;
    int i, k;

    for (i = 0; i < PUDDLE_COUNT && tar.puddles[i].batters > 0; i++) {
    }
    for (k = 0; k < GLOB_COUNT && tar.globs[k].frames != GLOB_GONE; k++) {
    }
    if (i == PUDDLE_COUNT || k == GLOB_COUNT || !findSpot(&spot)) {
        return;
    }
    tar.puddles[i].place = spot;
    tar.puddles[i].size = 0.0f;
    tar.puddles[i].batters = TAR_BATTERS;
    tar.puddles[i].isWaiting = TRUE;
    throwTar(&tar.globs[k], roll(BUBBLE_COUNT), spot.x, 0.0f, spot.z);
    tar.puddles[i].turn = -game_atan2(spot.x - tar.globs[k].from.x, spot.z - tar.globs[k].from.z) * TO_DEGREES;
    tar.globs[k].puddle = i;
}

// For a home run into the pit: the tar goes straight up and comes down where it was.
static void erupt(void) {
    int i;

    if (hasErupted) {
        return;
    }
    hasErupted = TRUE;
    for (i = 0; i < GLOB_COUNT; i++) {
        Glob* glob = &tar.globs[i];

        if (glob->frames == GLOB_GONE) {
            throwTar(glob, i, bubbles[i + 1].x, TAR_Y, bubbles[i + 1].z);
            glob->frames -= 12 * i;
            glob->puddle = -1;
        }
    }
}

// Whoever stands where it lands can't move for a moment.
static void hitFielders(const Vec* place) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const InMemFielder* fielder = &g_Fielders[i];

        if (fielder->pos.y < TAR_HIT_HEIGHT && getDistance(fielder->pos.x - place->x, fielder->pos.z - place->z) < TAR_HIT) {
            frozen[i] = TAR_FREEZE_FRAMES;
        }
    }
}

// Once a frame, and during a play once for every frame of the ball.
static void moveTar(BOOL isPlay) {
    int i;

    if (isPlay && tar.left > 0 && g_Ball.AtBat_ContactResult != BALL_RESULT_TYPE_FOUL && tar.wait-- <= 0) {
        spit();
        tar.left--;
        tar.wait = TAR_WAIT + roll(TAR_WAIT_MORE);
    }
    for (i = 0; i < GLOB_COUNT; i++) {
        Glob* glob = &tar.globs[i];
        Puddle* puddle = glob->puddle >= 0 ? &tar.puddles[glob->puddle] : NULL;

        if (glob->frames == GLOB_GONE) {
            continue;
        }
        glob->frames++;
        if (glob->frames == 0) {
            playAt(SFX_BALL_SPLASH, &glob->from);
        }
        if (glob->frames == TAR_FLY_FRAMES) {
            throwPieces(PIECES_DROPS, &glob->to, 0.7071f, -0.7071f, 2.0f);
            playAt(SFX_BALL_SPLASH, &glob->to);
            if (puddle != NULL) {
                puddle->isWaiting = FALSE;
                puddle->size = TAR_LANDS;
                hitFielders(&glob->to);
            }
        }
        if (glob->frames >= TAR_FLY_FRAMES + (puddle != NULL ? TAR_SINK_FRAMES : 0)) {
            glob->frames = GLOB_GONE;
        }
    }
    for (i = 0; i < PUDDLE_COUNT; i++) {
        Puddle* puddle = &tar.puddles[i];

        if (!puddle->isWaiting) {
            f32 goal = puddle->batters == 0 ? 0.0f : puddle->batters == 1 ? 0.75f : 1.0f;

            // Most of it splats at once. What is left oozes out, slower and slower.
            if (puddle->size < TAR_SPLAT * goal) {
                puddle->size += MAX((TAR_SPLAT * goal - puddle->size) * 0.35f, 0.004f);
            } else {
                puddle->size += MAX((goal - puddle->size) * TAR_CREEP, -0.004f);
            }
        }
    }
}

// With every new batter the tar dries a little.
static void startBatter(void) {
    int i;

    hasErupted = FALSE;
    for (i = 0; i < PUDDLE_COUNT; i++) {
        if (tar.puddles[i].batters > 0 && !tar.puddles[i].isWaiting) {
            tar.puddles[i].batters--;
        }
    }
}

static void showTar(void) {
    f32 swell[BUBBLE_COUNT];
    int i;

    memset(swell, 0, sizeof(swell));
    for (i = 0; i < GLOB_COUNT; i++) {
        const Glob* glob = &tar.globs[i];
        f32 height = glob->puddle >= 0 ? TAR_FLY_HEIGHT : TAR_ERUPT_HEIGHT;
        f32 t = (f32)MIN(glob->frames, TAR_FLY_FRAMES) / (f32)TAR_FLY_FRAMES;
        f32 sunk = (f32)MAX(glob->frames - TAR_FLY_FRAMES, 0) / (f32)TAR_SINK_FRAMES; // into its own puddle, from 0 to 1
        f32 size, wide, x, z, rise, away;
        Quaternion turn;

        if (glob->frames != GLOB_GONE && glob->frames < 0 && glob->frames > -TAR_SWELL_FRAMES) {
            swell[glob->bubble] = 1.0f + t * (f32)TAR_FLY_FRAMES / (f32)TAR_SWELL_FRAMES;
        }
        if (globModels[i] == NULL) {
            continue;
        }
        if (glob->frames == GLOB_GONE || glob->frames < 0) {
            hide(globModels[i]);
            hide(globShadows[i]);
            continue;
        }
        // It bursts at once, and only a low lump of it takes its time.
        sunk = 1.0f - (1.0f - sunk) * (1.0f - sunk) * (1.0f - sunk);
        // It leaves the pit as a long string, gathers at the top, and gets longer again as it falls. Its thick end goes first.
        rise = height * (4.0f - 8.0f * t) + glob->to.y - glob->from.y;
        away = getDistance(glob->to.x - glob->from.x, glob->to.z - glob->from.z);
        parkShow_makeTurn(0.0f, -game_atan2(MAX(away, 0.1f), rise) * TO_DEGREES,
                          -game_atan2(glob->to.x - glob->from.x, glob->to.z - glob->from.z) * TO_DEGREES, &turn);
        size = 1.0f - 2.0f * t;
        size = TAR_SIZE * (0.82f + 0.32f * size * size + 0.09f * parkShow_sway(glob->frames, 46)); // it wobbles
        wide = 0.5f * (3.0f * TAR_SIZE - size) * (1.0f + 0.5f * sunk);
        CTRLSetTranslation(globModels[i], glob->from.x + (glob->to.x - glob->from.x) * t,
                           -(glob->from.y + (glob->to.y - glob->from.y) * t + 4.0f * height * t * (1.0f - t) - TAR_SINK * sunk),
                           glob->from.z + (glob->to.z - glob->from.z) * t);
        CTRLSetQuat(globModels[i], turn.x, turn.y, turn.z, turn.w);
        CTRLSetScale(globModels[i], size * (1.0f - 0.35f * sunk), wide, wide);
        // It has a shadow under it, once it is over the field.
        x = glob->from.x + (glob->to.x - glob->from.x) * t;
        z = glob->from.z + (glob->to.z - glob->from.z) * t;
        if (globShadows[i] == NULL) {
            continue;
        }
        if (glob->puddle < 0 || sunk > 0.0f || z - x > PIT_LINE - 2.0f) {
            hide(globShadows[i]);
        } else {
            CTRLSetTranslation(globShadows[i], x, 0.0f, z);
        }
    }
    for (i = 0; i < PUDDLE_COUNT; i++) {
        const Puddle* puddle = &tar.puddles[i];
        f32 height;

        if (puddleModels[i] == NULL) {
            continue;
        }
        if (puddle->size < 0.03f) {
            hide(puddleModels[i]);
            continue;
        }
        CTRLSetTranslation(puddleModels[i], puddle->place.x, 0.0f, puddle->place.z);
        CTRLSetRotation(puddleModels[i], 0.0f, puddle->turn, 0.0f);
        // A thick lump at first, that sinks as it creeps on.
        height = puddle->batters > 0 ? 1.0f + 3.0f * MAX(0.75f - puddle->size, 0.0f) : MIN(4.0f * puddle->size, 1.0f);
        CTRLSetScale(puddleModels[i], puddle->size, height, puddle->size);
    }
    // They come up slowly and pop. The one that spits next swells first.
    for (i = 0; i < BUBBLE_COUNT; i++) {
        int period = 290 + 40 * i;
        f32 share = (f32)((parkTime + 67 * i) % period) / (f32)period;
        f32 size = share < 0.9f ? 1.1f * share * (2.0f - share) : 1.1f + 1.5f * (share - 0.9f);
        f32 height = share < 0.97f ? size : 0.3f;

        if (swell[i] > 0.0f) {
            size = MAX(size, 1.35f * swell[i]);
            height = size;
        }
        if (bubbleModels[i] != NULL) {
            CTRLSetScale(bubbleModels[i], bubbleSizes[i] * size, bubbleSizes[i] * height, bubbleSizes[i] * size);
        }
    }
}

// Which tar somebody or something stands in, or -1.
static int findPuddle(f32 x, f32 z) {
    int i;

    for (i = 0; i < PUDDLE_COUNT; i++) {
        const Puddle* puddle = &tar.puddles[i];

        if (puddle->batters > 0 && !puddle->isWaiting &&
            getDistance(puddle->place.x - x, puddle->place.z - z) < PUDDLE_RADIUS * puddle->size) {
            return i;
        }
    }
    return -1;
}

// Tar never stops the ball. It takes the bounce out of it, and most of its speed.
static void slowBall(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    int puddle = ball->y < TAR_REACH ? findPuddle(ball->x, ball->z) : -1;
    f32 pace;

    if (puddle < 0) {
        if (tarredBy >= 0) {
            g_FieldingLogic.fieldersNeedReassignInd = 1; // it isn't where they expected it
        }
        tarredBy = -1;
        return;
    }
    if (tarredBy != puddle) {
        tarredBy = puddle;
        tarFrames = 0;
        playAt(SFX_BALL_SPLASH, ball);
        throwPieces(PIECES_DROPS, ball, 0.0f, 1.0f, 0.8f);
    }
    if (tarFrames++ % 30 == 0) {
        g_FieldingLogic.fieldersNeedReassignInd = 1;
    }
    if (speed->y > TAR_BOUNCE) {
        speed->y = TAR_BOUNCE;
    }
    pace = getDistance(speed->x, speed->z);
    if (pace > TAR_LEAST) {
        f32 kept = MAX(TAR_LEAST / pace, TAR_KEPT);

        speed->x *= kept;
        speed->z *= kept;
    } else if (pace < TAR_OOZE && pace > 0.0f) {
        speed->x *= TAR_OOZE / pace;
        speed->z *= TAR_OOZE / pace;
    }
}

// A home run into the pit goes under, and the pit answers.
static void sinkBall(void) {
    Vec place;

    if (isBallSunk || g_Ball.ballPosition.y > TAR_Y || g_Ball.ballPosition.y < TAR_Y - 2.0f ||
        g_Ball.ballPosition.z - g_Ball.ballPosition.x < PIT_LINE || g_Ball.ballPosition.x < -60.0f || g_Ball.ballPosition.x > -28.0f) {
        return;
    }
    isBallSunk = TRUE;
    place.x = g_Ball.ballPosition.x;
    place.y = TAR_Y;
    place.z = g_Ball.ballPosition.z;
    throwPieces(PIECES_DROPS, &place, 0.5f, -0.87f, 1.5f);
    playAt(SFX_BALL_SPLASH, &place);
}

void boneyard_hitWall(BALL_COLLISION_TYPE collType) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    int i;

    // Only a ball off the bat. A wild throw bounces as in every park.
    if (!isHere() || mods_areHazardsOff() || !isLiveHit()) {
        return;
    }
    if (collType == BALL_COLLISION_TYPE_UNCLIMBABLE_WALL) {
        for (i = 0; i < RIB_COUNT; i++) {
            f32 x = ball->x - ribs[i].x;
            f32 z = ball->z - ribs[i].z;
            f32 away;

            if (x * x + z * z > (RIB_RADIUS + 0.45f) * (RIB_RADIUS + 0.45f)) {
                continue;
            }
            speed->x *= RIB_KEPT;
            speed->z *= RIB_KEPT;
            // The wall there goes from the pole to center field at about 45 degrees.
            away = -0.7071f * (speed->x + speed->z);
            if (away < RIB_LEAST) {
                speed->x -= 0.7071f * (RIB_LEAST - away);
                speed->z -= 0.7071f * (RIB_LEAST - away);
            }
            raiseDust(ball->x, ball->y, ball->z);
            g_FieldingLogic.fieldersNeedReassignInd = 1; // it isn't where they expected it
            return;
        }
    }
}

// The tumbleweeds.

static f32 bend(f32 a, f32 b, f32 c, f32 d, f32 t) {
    return 0.5f * (2.0f * b + t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * b - a - 3.0f * c + d))));
}

static void placeWeed(int number, f32 way, VecXZ* place) {
    const VecXZ* points = weedWays[number];
    int i = clamp(way, 0.0f, (f32)(WAY_POINTS - 2));
    f32 t = way - (f32)i;
    int last = i + 2 < WAY_POINTS ? i + 2 : WAY_POINTS - 1;
    int first = i > 0 ? i - 1 : 0;

    place->x = bend(points[first].x, points[i].x, points[i + 1].x, points[last].x, t);
    place->z = bend(points[first].z, points[i].z, points[i + 1].z, points[last].z, t);
}

static void moveWeed(int number, BOOL isPlay) {
    Weed* weed = &weeds[number];
    const VecXZ* points = weedWays[number];
    VecXZ now, next;
    f32 x, z, length, jump, height;
    int i;

    if (weed->way < 0.0f) {
        weed->way += 1.0f;
        if (weed->way >= 0.0f) {
            weed->way = 0.0f;
        }
        weed->size = 0.0f;
        return;
    }
    // Every part of the way takes as long as it is.
    i = weed->way;
    x = points[i + 1].x - points[i].x;
    z = points[i + 1].z - points[i].z;
    placeWeed(number, weed->way, &now);
    // The wind comes in gusts.
    weed->way += WEED_SPEED * (1.0f + 0.5f * parkShow_sway((int)(weed->way * 300.0f), 370)) / dolsqrtf2(x * x + z * z);
    if (weed->way >= (f32)(WAY_POINTS - 1)) {
        weed->way = -(f32)(120 + 90 * number);
        weed->size = 0.0f;
        return;
    }
    placeWeed(number, weed->way, &next);
    x = next.x - now.x;
    z = next.z - now.z;
    length = dolsqrtf2(x * x + z * z);
    if (length > 0.0001f) {
        weed->heading = -game_atan2(x, z) * TO_DEGREES;
        weed->rolled += length / WEED_RADIUS * TO_DEGREES;
        if (weed->rolled >= 360.0f) {
            weed->rolled -= 360.0f;
        }
    }
    weed->size = clamp(MIN(weed->way, (f32)(WAY_POINTS - 1) - weed->way) / WEED_GROW, 0.0f, 1.0f);
    // Light as it is, it hops all the time. Over the edge of center field it goes in a bow.
    height = LEDGE_HEIGHT * clamp((next.z - LEDGE_Z + 6.0f) / 5.0f, 0.0f, 1.0f);
    jump = parkShow_sway((int)(weed->way * 300.0f), 2 * WEED_HOP);
    height += (0.25f + 0.3f * (f32)((int)(weed->way * 300.0f) / WEED_HOP * 7 % 4)) * (jump < 0.0f ? -jump : jump);
    if (!isPlay) {
        // Before the pitch it goes over whoever stands there.
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            f32 awayX = g_Fielders[i].pos.x - next.x;
            f32 awayZ = g_Fielders[i].pos.z - next.z;
            f32 near = 1.0f - (awayX * awayX + awayZ * awayZ) / (WEED_JUMP_ROOM * WEED_JUMP_ROOM);

            if (near > 0.0f && height < WEED_JUMP * near) {
                height = WEED_JUMP * near;
            }
        }
    }
    weed->place.x = next.x;
    // Down again as fast as it falls.
    weed->place.y = MAX(height + WEED_RADIUS, weed->place.y - 0.14f);
    weed->place.z = next.z;
}

static void moveWeeds(BOOL isPlay) {
    int i;

    for (i = 0; i < WEED_COUNT; i++) {
        moveWeed(i, isPlay);
    }
}

static void burstWeed(int number) {
    Weed* weed = &weeds[number];
    f32 x, z;

    getComponentsFromRad(-weed->heading / TO_DEGREES, &x, &z);
    throwPieces(PIECES_TWIGS, &weed->place, x, z, 1.6f);
    weed->way = -(f32)WEED_AWAY;
    weed->size = 0.0f;
}

static BOOL isWeedThere(const Weed* weed) {
    return weed->size > 0.8f;
}

// A tumbleweed is mostly air. A low ball goes right through it, a little slower, and leaves a cloud of twigs. A fly ball stays one.
static void hitWeeds(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    VecXYZ* speed = &g_Ball.physicsSubstruct.velocity;
    int i;

    if (weedRest > 0) {
        weedRest--;
        return;
    }
    if (ball->y > WEED_HEIGHT) {
        return;
    }
    for (i = 0; i < WEED_COUNT; i++) {
        f32 x = ball->x - weeds[i].place.x;
        f32 y = ball->y - weeds[i].place.y;
        f32 z = ball->z - weeds[i].place.z;

        if (!isWeedThere(&weeds[i]) || x * x + y * y + z * z > WEED_REACH * WEED_REACH) {
            continue;
        }
        speed->x *= WEED_KEPT;
        speed->y *= WEED_KEPT;
        speed->z *= WEED_KEPT;
        playAt(SFX_BOUNCE_YOSHI_GRASS, ball);
        burstWeed(i);
        weedRest = 20;
        g_FieldingLogic.fieldersNeedReassignInd = 1; // it isn't where they expected it
        return;
    }
}

void boneyard_moveFielders(void) {
    int i, j;

    if (!isHere() || mods_areHazardsOff()) {
        return;
    }
    if (g_GameLogic.gameStatus != GAME_STATUS_LIVE_BALL) {
        memset(slowed, 0, sizeof(slowed));
        memset(frozen, 0, sizeof(frozen));
        return;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        InMemFielder* fielder = &g_Fielders[i];

        if (frozen[i] > 0) {
            frozen[i]--;
            fielder->pos.x -= fielder->velocityX;
            fielder->pos.z -= fielder->velocityZ;
            continue;
        }
        if (slowed[i] > 0) {
            slowed[i]--;
            fielder->pos.x -= WEED_SLOW * fielder->velocityX;
            fielder->pos.z -= WEED_SLOW * fielder->velocityZ;
            continue;
        }
        if (fielder->pos.y < 0.3f && findPuddle(fielder->pos.x, fielder->pos.z) >= 0) {
            fielder->pos.x -= TAR_SLOW * fielder->velocityX;
            fielder->pos.z -= TAR_SLOW * fielder->velocityZ;
            continue;
        }
        for (j = 0; j < WEED_COUNT; j++) {
            f32 x = fielder->pos.x - weeds[j].place.x;
            f32 z = fielder->pos.z - weeds[j].place.z;

            if (isWeedThere(&weeds[j]) && weeds[j].place.y < 2.0f && x * x + z * z < WEED_BODY * WEED_BODY) {
                burstWeed(j);
                playAt(SFX_BOUNCE_YOSHI_GRASS, (const Vec*)&fielder->pos);
                slowed[i] = WEED_SLOW_FRAMES;
                break;
            }
        }
    }
}

static void showWeeds(void) {
    int i;

    for (i = 0; i < WEED_COUNT; i++) {
        const Weed* weed = &weeds[i];
        Quaternion turn;

        if (weedModels[i] == NULL) {
            continue;
        }
        if (weed->size < 0.05f) {
            hide(weedModels[i]);
            hide(weedShadows[i]);
            continue;
        }
        parkShow_makeTurn(0.0f, weed->rolled, weed->heading, &turn);
        CTRLSetTranslation(weedModels[i], weed->place.x, -(weed->place.y - WEED_RADIUS * (1.0f - weed->size)), weed->place.z);
        CTRLSetQuat(weedModels[i], turn.x, turn.y, turn.z, turn.w);
        CTRLSetScale(weedModels[i], weed->size, weed->size, weed->size);
        if (weed->place.z > LEDGE_Z - 6.0f) {
            hide(weedShadows[i]);
        } else if (weedShadows[i] != NULL) {
            // Smaller the higher it hops.
            f32 size = weed->size * clamp(1.15f - 0.22f * weed->place.y, 0.3f, 0.95f);

            CTRLSetTranslation(weedShadows[i], weed->place.x, 0.0f, weed->place.z);
            CTRLSetScale(weedShadows[i], size, 1.0f, size);
        }
    }
}

void boneyard_updateBall(void) {
    if (!isHere() || mods_areHazardsOff()) {
        return;
    }
    if (g_Ball.framesSinceHit < hitTime) {
        // A replay starts with everything where it was.
        if (g_Stats.replayInd == 0) {
            tar.wait = TAR_FIRST;
            tar.left = TAR_SPITS;
            tarAtHit = tar;
            memcpy(weedsAtHit, weeds, sizeof(weeds));
        } else {
            tar = tarAtHit;
            memcpy(weeds, weedsAtHit, sizeof(weeds));
        }
        weedRest = 0;
        tarredBy = -1;
        isBallSunk = FALSE;
        hasErupted = FALSE;
    }
    hitTime = g_Ball.framesSinceHit;
    moveWeeds(TRUE);
    moveTar(TRUE);
    isBallTime = TRUE;
    if (isLiveHit()) {
        hitWeeds();
        slowBall();
    }
    sinkBall();
}

// They burn all the time, blink now and then, and flare up for a home run.
static void moveEyes(void) {
    int status = g_GameLogic.gameStatus;
    BOOL isHomer = status == GAME_STATUS_HOMERUN_END || status == GAME_STATUS_HOMERUN_LAP;
    f32 goal = isHomer ? 1.9f + 0.35f * parkShow_sway(parkTime, 22) : 1.0f + 0.07f * parkShow_sway(parkTime, 90);
    f32 lid = !isHomer && parkTime % 430 < 14 ? 0.08f : 1.0f;
    int i;

    eyeSize += 0.12f * (goal - eyeSize);
    for (i = 0; i < 2; i++) {
        if (eyes[i] != NULL) {
            CTRLSetScale(eyes[i], eyeSize, eyeSize * lid, eyeSize);
        }
    }
}

static void moveModels(StadiumObject* object) {
    if (g_GameLogic.gameStatus == GAME_STATUS_PAUSED) {
        return;
    }
    parkTime++;
    moveEyes();
    if (mods_areHazardsOff()) {
        return;
    }
    if (g_Stats.replayInd != shownReplay) {
        shownReplay = g_Stats.replayInd;
        hitTime = NO_HIT;
        if (shownReplay == 0) {
            tar = tarInGame;
        }
    }
    if (shownReplay == 0) {
        int batter = g_GameLogic.teamBatting * PLAYERS_PER_TEAM + g_Batter.rosterID;

        if (batter != lastBatter && g_GameLogic.gameStatus == GAME_STATUS_AT_BAT) {
            lastBatter = batter;
            startBatter();
        }
        tarInGame = tar;
    }
    if (isBallSunk && (g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_END || g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP)) {
        erupt();
    }
    if (!isBallTime) {
        moveWeeds(FALSE);
        moveTar(g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL);
    }
    isBallTime = FALSE;
    showTar();
    showWeeds();
    movePieces();
}

#if PARK_TEST
#define TEST_HITS 6

// The nearest tar on the ground and from the air, a home run into the pit, a rib, the corner beside one, and a tumbleweed.
void boneyard_aimTestHit(void) {
    static const f32 goals[TEST_HITS][4] = {
        { 0.0f, 0.1f, 0.0f, 60.0f },   { 0.0f, 0.1f, 0.0f, 110.0f },  { -45.0f, 3.0f, 82.0f, 130.0f },
        { 41.0f, 2.0f, 77.0f, 90.0f }, { 43.0f, 1.0f, 75.8f, 90.0f }, { 0.0f, 0.0f, 0.0f, 70.0f },
    };
    static int next;
    static int target;
    static Vec goal;
    int i;

    if (!isHere() || !parkShow_isTestHit()) {
        return;
    }
    // A replay plays the hit again, and it has to go to the same place.
    if (g_Stats.replayInd == 0) {
        target = next++ % TEST_HITS;
        goal.x = goals[target][0];
        goal.y = goals[target][1];
        goal.z = goals[target][2];
        if (target < 2) {
            // Tar that is already there.
            tar.puddles[0].place.x = goal.x = -27.0f;
            tar.puddles[0].place.z = goal.z = 72.0f;
            tar.puddles[0].size = 1.0f;
            tar.puddles[0].batters = 1;
            tar.puddles[0].isWaiting = FALSE;
        }
        for (i = 0; target == TEST_HITS - 1 && i < WEED_COUNT; i++) {
            if (isWeedThere(&weeds[i]) && weeds[i].place.z < 95.0f) {
                VecXZ place;

                placeWeed(i, MIN(weeds[i].way + 0.35f, (f32)(WAY_POINTS - 1)), &place);
                goal.x = place.x;
                goal.y = 1.0f;
                goal.z = place.z;
            }
        }
    }
    if (goal.z > 1.0f) {
        parkShow_aimTestHit(goal.x, goal.y, goal.z, (int)goals[target][3]);
    }
}
#else
void boneyard_aimTestHit(void) {
}
#endif

void boneyard_load(void) {
    static const char* const pieceNames[PIECE_KINDS] = { "twig", "drop" };
    int kind, i;

    parkTime = 0;
    shownReplay = 0;
    hitTime = NO_HIT; // so that the first hit is a new one
    lastBatter = -1;
    hasErupted = FALSE;
    isBallSunk = FALSE;
    tarredBy = -1;
    weedRest = 0;
    isBallTime = FALSE;
    memset(slowed, 0, sizeof(slowed));
    memset(frozen, 0, sizeof(frozen));
    memset(&tar, 0, sizeof(tar));
    tar.random = RandomInt_Game(0x7FFF);
    for (i = 0; i < PUDDLE_COUNT; i++) {
        puddleModels[i] = parkShow_findModel(i % 2 == 0 ? "puddle" : "puddle2", i / 2);
        hide(puddleModels[i]);
    }
    for (i = 0; i < GLOB_COUNT; i++) {
        globModels[i] = parkShow_findModel("glob", i);
        tar.globs[i].frames = GLOB_GONE;
        hide(globModels[i]);
        globShadows[i] = parkShow_findModel("glob_shadow", i);
        hide(globShadows[i]);
    }
    for (i = 0; i < BUBBLE_COUNT; i++) {
        bubbleModels[i] = parkShow_findModel("bubble", i);
    }
    tarAtHit = tarInGame = tar;
    memset(weeds, 0, sizeof(weeds));
    for (i = 0; i < WEED_COUNT; i++) {
        weedModels[i] = parkShow_findModel("tumbleweed", i);
        weedShadows[i] = parkShow_findModel("glob_shadow", GLOB_COUNT + i);
        hide(weedShadows[i]);
        weeds[i].way = -(f32)(60 + 500 * i);
        hide(weedModels[i]);
    }
    for (kind = 0; kind < PIECE_KINDS; kind++) {
        for (i = 0; i < PIECE_COUNT; i++) {
            pieces[kind][i].model = parkShow_findModel(pieceNames[kind], i);
            pieces[kind][i].frames = -1;
            hide(pieces[kind][i].model);
        }
    }
    eyes[0] = parkShow_findModel("eyes", 0);
    eyes[1] = parkShow_findModel("far_eye", 0);
    eyeSize = 1.0f;
    parkShow_start(moveModels);
    parkShow_setCrowd(&yardRows[0][0], YARD_FANS_PER_ROW);
}
