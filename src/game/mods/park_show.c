#include "game/mods/stretch.h"
#include "game/mods/park_show.h"
#include "game/mods/homer_distance.h"
#include "HugeAnimStruct.h"
#include "game/baserunning/runner.h"
#include "main/system/input_types.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/replay/replay_inputs.h"
#include "game/stadium/sta_c0.h"
#include "main/system/main.h"
#include "main/system/memory_stack.h"
#include "main/system/sub.h"
#include "main/team_management/roster_data.h"
#include "string.h"

// The crowd: three pictures with four places for fans, put together again and again from a sheet with four pictures of each fan.
// The parks' files begin with these four textures (CROWD in
// tools/mods/stadiums/pinthouse.py and toolshed.py).
#define CROWD_SHEET 3 // the texture after the rows
#define FANS_PER_ROW 5
#define CROWD_WIDTH 256
#define FAN_HEIGHT 64
#define FAN_POSES 6
#define FAN_FLOOR 5    // how far down they stand, to have room for a hop
#define HOP_LENGTH 32  // in crowdTime, as long as the rest between two hops
#define HOP_HEIGHT(time, height) ((time) * (HOP_LENGTH - (time)) * (height) / (HOP_LENGTH * HOP_LENGTH / 4))
// A picture with 256 colors is stored in blocks of 8 by 4.
#define BLOCK_ROW(y, width) (((y) & ~3) * (width) + ((y) & 3) * 8)
#define BLOCK_COLUMN(x) (((x) & ~7) * 4 + ((x) & 7))

// The fans are upright shapes that face the camera: four points each, the two on the left first.
typedef struct _CrowdModel {
    const char* name;
    f32 width;
} CrowdModel;

#define CROWD_MODELS 2
#define POINTS_PER_FAN 4

typedef struct _FanSprite {
    s16 x;
    s16 y;
    s16 width; // of one of its four pictures, which are side by side
} FanSprite;

static const FanSprite fanSprites[FAN_KIND_COUNT] = {
    { 0, 0, 64 }, { 0, 64, 64 }, { 0, 128, 64 }, { 0, 192, 32 }, { 128, 192, 32 }, { 0, 256, 32 }, { 128, 256, 32 },
};

static const CrowdFan usualRows[CROWD_ROW_COUNT][FANS_PER_ROW] = {
    { { 0, FAN_KIND_WIDE_1, 0 },
      { 64, FAN_KIND_WIDE_2, 21 },
      { 128, FAN_KIND_WIDE_3, 52 },
      { 192, FAN_KIND_NARROW_1, 40 },
      { 224, FAN_KIND_NARROW_2, 3 } },
    { { 0, FAN_KIND_WIDE_1, 36 },
      { 64, FAN_KIND_WIDE_2, 58 },
      { 128, FAN_KIND_WIDE_3, 28 },
      { 192, FAN_KIND_NARROW_3, 60 },
      { 224, FAN_KIND_NARROW_4, 18 } },
    { { 0, FAN_KIND_WIDE_1, 15 },
      { 64, FAN_KIND_WIDE_2, 44 },
      { 128, FAN_KIND_WIDE_3, 12 },
      { 192, FAN_KIND_NARROW_2, 33 },
      { 224, FAN_KIND_NARROW_1, 9 } },
};

static const CrowdFan* crowdRows; // the rows one after the other
static int fansPerRow;

// A park can leave some of these out.
static const CrowdModel crowdModels[CROWD_MODELS] = { { "crowd_2.3", 2.3f }, { "crowd_3.9", 3.9f } };

static PositionData* crowdPoints[CROWD_MODELS];
static s16 crowdHalfX[CROWD_MODELS]; // from a fan's middle to its right side, as it is now
static s16 crowdHalfZ[CROWD_MODELS];
static Vec crowdPlaces[CROWD_MODELS]; // of the models

static const u8 fanPoses[FAN_POSES] = { 0, 1, 2, 3, 2, 1 };

int parkShow_crowdTime;
static u8 crowdRow;
static u8 crowdLastBuffer;

// The scoreboard. Its texture has the digits and lamps under the picture, and pinthouse_textures.py has the same numbers
// for all parks.
#define BOARD_TEXTURE 4 // after those of the crowd
#define BOARD_WIDTH 512
#define BOARD_HEIGHT 128
#define BOARD_INNINGS 9 // after these it starts over with the first slate
#define SLATE_COUNT (BOARD_INNINGS + 3) // and the runs, hits and errors
#define SLATE_X(slate) (148 + 27 * (slate) + ((slate) >= BOARD_INNINGS ? 9 : 0))
#define SLATE_Y(row) (32 + 31 * (row))
#define SLATE_WIDTH 23
#define SLATE_HEIGHT 27
#define SLATE_EDGE 2
#define DIGIT_WIDTH 14
#define NARROW_DIGIT_WIDTH 10
#define DIGIT_HEIGHT 24
#define DIGIT_Y ((SLATE_HEIGHT - DIGIT_HEIGHT) / 2)
#define DIGITS_X(isTotal) ((isTotal) ? 10 * DIGIT_WIDTH : 0)
#define NARROW_DIGITS_X(isTotal) (20 * DIGIT_WIDTH + ((isTotal) ? 10 * NARROW_DIGIT_WIDTH : 0))
#define LAMPS_X (20 * (DIGIT_WIDTH + NARROW_DIGIT_WIDTH))
#define LAMP_SIZE 12
#define LAMP_Y 98
#define NOT_PLAYED (-1)

typedef struct _LampRow {
    s16 x;
    u8 count;
    u8 color;
} LampRow;

typedef struct _BoardState {
    s16 slates[TEAMS_PER_GAME][SLATE_COUNT]; // the visitors, then the home team
    u8 lamps[3];
} BoardState;

static const LampRow lampRows[3] = { { 150, 3, 1 }, { 280, 2, 2 }, { 400, 2, 3 } }; // balls, strikes and outs

static BoardState shownBoard;

// The wave: a part of the crowd that stands up goes around the park.
#define WAVE_FRAMES 300
#define WAVE_TURNS 1.5f
#define WAVE_REST 3600 // between two, when nothing else happens
#define WAVE_HEIGHT 0.7f
#define WAVE_EDGE 0.9f // the cosine of half of how wide it is
#define WAVE_MIDDLE_Z 45.0f

static s16 waveTime; // up to WAVE_FRAMES, or less than 0 while there is none

// The place of a model in the park, or of its next copy. NULL: there are no more.
ActorBone* parkShow_findBone(const char* name, int copy) {
    u8* file = (u8*)hugeAnimStruct.stadiumFileHeader;
    ActorLayoutFile* layout = (ActorLayoutFile*)(file + *(u32*)file);
    DODisplayDataPtr models = (DODisplayDataPtr)layout->header.geoPaletteName;
    int i;

    for (i = 0; i < layout->header.totalBones; i++) {
        if (strcmp(models->descriptorArray[layout->bones[i].geoFileID].name, name) == 0 && copy-- == 0) {
            return &layout->bones[i];
        }
    }
    return NULL;
}

Control* parkShow_findModel(const char* name, int copy) {
    ActorBone* bone = parkShow_findBone(name, copy);

    return bone != NULL ? bone->orientationCtrl : NULL;
}

DODisplayLayout* parkShow_getLayout(const ActorBone* bone) {
    u8* file = (u8*)hugeAnimStruct.stadiumFileHeader;
    ActorLayoutFile* layout = (ActorLayoutFile*)(file + *(u32*)file);
    DODisplayDataPtr models = (DODisplayDataPtr)layout->header.geoPaletteName;

    return models->descriptorArray[bone->geoFileID].layout;
}

// From -1 to 1 and back, once in so many frames.
f32 parkShow_sway(int time, int period) {
    f32 x, y;

    getComponentsFromRad((f32)(time % period) * (2.0f * 3.14159265f) / (f32)period, &x, &y);
    return y;
}

void parkShow_poseFigure(Control* body, Control* arm, const Vec* place, f32 lookX, f32 lookZ, f32 shoulderSide, f32 shoulderHeight,
                         f32 armAngle) {
    f32 x = place->x - lookX;
    f32 z = place->z - lookZ;
    f32 distance = dolsqrtf2(x * x + z * z);
    f32 turn = game_atan2(z, x) * TO_DEGREES;

    // The models' y is down.
    CTRLSetTranslation(body, place->x, -place->y, place->z);
    CTRLSetRotation(body, 0.0f, turn, 0.0f);
    CTRLSetTranslation(arm, place->x + shoulderSide * z / distance, -place->y - shoulderHeight, place->z - shoulderSide * x / distance);
    CTRLSetRotation(arm, armAngle, turn, 0.0f);
}

static void multiplyTurns(const Quaternion* a, const Quaternion* b, Quaternion* out) {
    Quaternion q;

    q.x = a->w * b->x + a->x * b->w + a->y * b->z - a->z * b->y;
    q.y = a->w * b->y - a->x * b->z + a->y * b->w + a->z * b->x;
    q.z = a->w * b->z + a->x * b->y - a->y * b->x + a->z * b->w;
    q.w = a->w * b->w - a->x * b->x - a->y * b->y - a->z * b->z;
    *out = q;
}

void parkShow_makeTurn(f32 roll, f32 pitch, f32 yaw, Quaternion* out) {
    Quaternion x = { 0.0f, 0.0f, 0.0f, 1.0f };
    Quaternion y = { 0.0f, 0.0f, 0.0f, 1.0f };
    Quaternion z = { 0.0f, 0.0f, 0.0f, 1.0f };

    getComponentsFromRad(0.5f * roll / TO_DEGREES, &x.w, &x.x);
    getComponentsFromRad(0.5f * yaw / TO_DEGREES, &y.w, &y.y);
    getComponentsFromRad(0.5f * pitch / TO_DEGREES, &z.w, &z.z);
    multiplyTurns(&z, &x, &x);
    multiplyTurns(&y, &x, out);
}

void parkShow_hang(Control* model, const ParkFrame* parent, f32 x, f32 y, f32 z, const Quaternion* turn, ParkFrame* out) {
    const Quaternion* q = &parent->turn;
    f32 a = 2.0f * (q->y * z - q->z * y);
    f32 b = 2.0f * (q->z * x - q->x * z);
    f32 c = 2.0f * (q->x * y - q->y * x);
    ParkFrame frame;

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

f32 parkShow_getAirFactor(void) {
    return 1.0f - (f32)g_Ball.airResistance / 10000.0f;
}

void parkShow_getThrow(const Vec* from, const Vec* to, int frames, Vec* speed) {
    f32 air = parkShow_getAirFactor();
    f32 kept = 1.0f;
    f32 reach = 0.0f; // how far the ball gets for each unit of its first speed
    f32 fallSpeed = 0.0f;
    f32 fall = 0.0f;
    int i;

    for (i = 0; i < frames; i++) {
        kept *= air;
        reach += kept;
        fallSpeed = (fallSpeed + g_Ball.physicsSubstruct.gravity) * air;
        fall += fallSpeed;
    }
    speed->x = (to->x - from->x) / reach;
    speed->y = (to->y - from->y + fall) / reach;
    speed->z = (to->z - from->z) / reach;
}

#if PARK_TEST
BOOL parkShow_isTestHit(void) {
    return (g_Controls[g_GameLogic.teamPort[g_GameLogic.teamBatting]].buttonInput & INPUT_TRIGGER_Z) != 0;
}

void parkShow_aimTestHit(f32 x, f32 y, f32 z, int frames) {
    Vec to;

    if (!parkShow_isTestHit()) {
        return;
    }
    to.x = x;
    to.y = y;
    to.z = z;
    parkShow_getThrow((const Vec*)&g_Ball.ballPosition, &to, frames, (Vec*)&g_Ball.physicsSubstruct.velocity);
    g_Ball.physicsSubstruct.acceleration.x = 0.0f;
    g_Ball.physicsSubstruct.acceleration.y = 0.0f;
    g_Ball.physicsSubstruct.acceleration.z = 0.0f;
    g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
    mods_measureHit(); // it was measured with the speed that it had before
}
#endif

// Turns the fans toward the camera around their middles, so that nobody looks flat from the side.
static void turnCrowd(void) {
    const camera_803c639c_s* camera = getDrawCamera(0);
    f32 x = camera->target.x - camera->eye.x;
    f32 z = camera->target.z - camera->eye.z;
    f32 length = dolsqrtf2(x * x + z * z);
    BOOL hasTurned = FALSE;
    int i, k;

    if (length < 0.01f) {
        return; // it looks straight down
    }
    for (i = 0; i < CROWD_MODELS; i++) {
        PositionData* points = crowdPoints[i];
        f32 half;
        s16 halfX, halfZ, moveX, moveZ;
        s16* point;

        if (points == NULL) {
            continue;
        }
        half = 0.5f * crowdModels[i].width * (f32)(1 << (points->quantizeInfo & 0xF)) / length;
        halfX = half * z;
        halfZ = -half * x;
        moveX = halfX - crowdHalfX[i];
        moveZ = halfZ - crowdHalfZ[i];
        if (moveX == 0 && moveZ == 0) {
            continue;
        }
        crowdHalfX[i] = halfX;
        crowdHalfZ[i] = halfZ;
        point = (s16*)points->positionArray;
        for (k = points->numPositions / POINTS_PER_FAN; k > 0; k--) {
            point[0] -= moveX;
            point[2] -= moveZ;
            point[3] -= moveX;
            point[5] -= moveZ;
            point[6] += moveX;
            point[8] += moveZ;
            point[9] += moveX;
            point[11] += moveZ;
            point += 3 * POINTS_PER_FAN;
        }
        DCStoreRange(points->positionArray, points->numPositions * 3 * sizeof(s16));
        hasTurned = TRUE;
    }
    if (hasTurned) {
        GXInvalidateVtxCache();
    }
}

// How far up the fans at some place are, in the numbers of their points. frontX, frontZ: from the middle to the wave.
static int getWaveRise(f32 x, f32 z, f32 frontX, f32 frontZ, f32 height) {
    f32 along = x * frontX + z * frontZ;
    f32 square = x * x + z * z;

    if (along <= 0.0f || along * along <= WAVE_EDGE * WAVE_EDGE * square) {
        return 0; // most of them, so no root for these
    }
    return height * (along / dolsqrtf2(square) - WAVE_EDGE) / (1.0f - WAVE_EDGE);
}

static void getWaveFront(int time, f32* x, f32* z, f32* height) {
    // It grows and fades, so that it ends without a jump.
    f32 share = (f32)time / (f32)WAVE_FRAMES;

    getComponentsFromRad(2.0f * 3.14159265f * WAVE_TURNS * share, z, x);
    *height = 4.0f * WAVE_HEIGHT * share;
    if (share > 0.5f) {
        *height = 4.0f * WAVE_HEIGHT * (1.0f - share);
    }
    if (*height > WAVE_HEIGHT) {
        *height = WAVE_HEIGHT;
    }
}

// Moves the fans from where the wave had them to where it has them now. Both come from their places alone, so that they
// are back in their seats when it is over.
static void moveWave(void) {
    f32 oldX, oldZ, oldHeight, newX, newZ, newHeight;
    BOOL isParty = g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP || g_GameLogic.gameStatus == GAME_STATUS_CHAMPIONSHIP ||
                   stretch_isOn();
    int i, k;

    if (waveTime < 0) {
        waveTime++;
        if (isParty && waveTime < 0) {
            waveTime = 0;
        }
        return;
    }
    getWaveFront(waveTime, &oldX, &oldZ, &oldHeight);
    waveTime++;
    getWaveFront(waveTime, &newX, &newZ, &newHeight);
    for (i = 0; i < CROWD_MODELS; i++) {
        PositionData* points = crowdPoints[i];
        f32 unit, middleZ;
        s16* point;

        if (points == NULL) {
            continue;
        }
        unit = (f32)(1 << (points->quantizeInfo & 0xF));
        middleZ = WAVE_MIDDLE_Z * unit - crowdPlaces[i].z * unit;
        point = (s16*)points->positionArray;
        for (k = points->numPositions / POINTS_PER_FAN; k > 0; k--) {
            // The middle of a fan stays where it is when they turn.
            f32 x = 0.5f * (f32)(point[0] + point[6]) + crowdPlaces[i].x * unit;
            f32 z = 0.5f * (f32)(point[2] + point[8]) - middleZ;
            int rise = getWaveRise(x, z, newX, newZ, newHeight * unit) - getWaveRise(x, z, oldX, oldZ, oldHeight * unit);

            if (rise != 0) {
                // The models' y is down.
                point[1] -= rise;
                point[4] -= rise;
                point[7] -= rise;
                point[10] -= rise;
            }
            point += 3 * POINTS_PER_FAN;
        }
        DCStoreRange(points->positionArray, points->numPositions * 3 * sizeof(s16));
    }
    GXInvalidateVtxCache();
    if (waveTime >= WAVE_FRAMES) {
        waveTime = -WAVE_REST;
    }
}

// Puts one picture of a fan into a row. All of them begin at a block and are whole blocks wide.
static void drawFan(u8* row, const u8* sheet, int sheetX, int sheetY, int width, int x, int top) {
    int y;

    for (y = top < 0 ? -top : 0; y < FAN_HEIGHT && top + y < FAN_HEIGHT; y++) {
        const u32* from = (const u32*)(sheet + BLOCK_ROW(sheetY + y, CROWD_WIDTH) + BLOCK_COLUMN(sheetX));
        u32* to = (u32*)(row + BLOCK_ROW(top + y, CROWD_WIDTH) + BLOCK_COLUMN(x));
        int i;

        for (i = width / 8; i > 0; i--) {
            to[0] = from[0];
            to[1] = from[1];
            from += 8;
            to += 8;
        }
    }
}

static void copyOnBoard(u8* board, int fromX, int fromY, int width, int height, int x, int y) {
    int i, k;

    for (k = 0; k < height; k++) {
        const u8* from = board + BLOCK_ROW(fromY + k, BOARD_WIDTH);
        u8* to = board + BLOCK_ROW(y + k, BOARD_WIDTH);

        for (i = 0; i < width; i++) {
            to[BLOCK_COLUMN(x + i)] = from[BLOCK_COLUMN(fromX + i)];
        }
    }
}

static void writeSlate(u8* board, int row, int slate, int value) {
    BOOL isTotal = slate >= BOARD_INNINGS;
    int x = SLATE_X(slate);
    int y = SLATE_Y(row);
    int i;

    // Wipe it with the top line of a digit, which has only the color of the slate.
    for (i = 0; i < SLATE_HEIGHT - 2 * SLATE_EDGE; i++) {
        copyOnBoard(board, DIGITS_X(isTotal), BOARD_HEIGHT, NARROW_DIGIT_WIDTH, 1, x + SLATE_EDGE, y + SLATE_EDGE + i);
        copyOnBoard(board, DIGITS_X(isTotal), BOARD_HEIGHT, NARROW_DIGIT_WIDTH, 1,
                    x + SLATE_WIDTH - SLATE_EDGE - NARROW_DIGIT_WIDTH, y + SLATE_EDGE + i);
    }
    if (value == NOT_PLAYED) {
        return;
    }
    if (value < 10) {
        copyOnBoard(board, DIGITS_X(isTotal) + value * DIGIT_WIDTH, BOARD_HEIGHT + 1, DIGIT_WIDTH, DIGIT_HEIGHT - 2,
                    x + (SLATE_WIDTH - DIGIT_WIDTH + 1) / 2, y + DIGIT_Y + 1);
    } else {
        if (value > 99) {
            value = 99;
        }
        for (i = 0; i < 2; i++) {
            copyOnBoard(board, NARROW_DIGITS_X(isTotal) + (i == 0 ? value / 10 : value % 10) * NARROW_DIGIT_WIDTH, BOARD_HEIGHT + 1,
                        NARROW_DIGIT_WIDTH, DIGIT_HEIGHT - 2, x + SLATE_EDGE + i * NARROW_DIGIT_WIDTH, y + DIGIT_Y + 1);
        }
    }
}

static void readBoard(BoardState* state) {
    int first = (g_Scores.Inning - 1) / BOARD_INNINGS * BOARD_INNINGS;
    int team, i;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        // The batting stats go by the side of the screen.
        int side = team == g_GameLogic.battingTeamIsHome ? g_GameLogic.teamBatting : 1 - g_GameLogic.teamBatting;
        int errors = 0;

        for (i = 0; i < BOARD_INNINGS; i++) {
            int inning = first + i + 1;
            BOOL wasPlayed = inning < g_Scores.Inning || (inning == g_Scores.Inning && team <= g_Scores.halfInning);

            state->slates[team][i] = wasPlayed && inning <= MAX_INNINGS ? g_Scores.scores[team].byInning[inning - 1] : NOT_PLAYED;
        }
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            errors += BatterStats_P1_P2[side][i].runnersAdvancedAgainst;
        }
        state->slates[team][BOARD_INNINGS] = g_Scores.scores[team].total;
        state->slates[team][BOARD_INNINGS + 1] = g_Scores.hits[team].total;
        state->slates[team][BOARD_INNINGS + 2] = errors;
    }
    state->lamps[0] = g_BallsStrikesOuts.balls;
    state->lamps[1] = g_BallsStrikesOuts.strikes;
    state->lamps[2] = g_BallsStrikesOuts.outs;
}

// Keeps the scoreboard up to date. Like the one in Mario Stadium, it waits while a home run is celebrated.
static void updateBoard(u8* board) {
    BoardState state;
    BOOL hasChanged = FALSE;
    int row, i;

    if (g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_END || g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP) {
        return;
    }
    readBoard(&state);
    for (row = 0; row < TEAMS_PER_GAME; row++) {
        for (i = 0; i < SLATE_COUNT; i++) {
            if (state.slates[row][i] != shownBoard.slates[row][i]) {
                writeSlate(board, row, i, state.slates[row][i]);
                hasChanged = TRUE;
            }
        }
    }
    for (row = 0; row < ARRAY_COUNT(lampRows); row++) {
        if (state.lamps[row] != shownBoard.lamps[row]) {
            for (i = 0; i < lampRows[row].count; i++) {
                int picture = i < state.lamps[row] ? lampRows[row].color : 0;

                copyOnBoard(board, LAMPS_X + (picture & 1) * LAMP_SIZE, BOARD_HEIGHT + (picture >> 1) * LAMP_SIZE, LAMP_SIZE,
                            LAMP_SIZE, lampRows[row].x + i * (LAMP_SIZE + 3), LAMP_Y);
            }
            hasChanged = TRUE;
        }
    }
    if (hasChanged) {
        shownBoard = state;
        DCStoreRange(board, BOARD_WIDTH * BOARD_HEIGHT);
    }
}

// The crowd and the scoreboard. Redraws one of the three rows of fans each frame.
static void updateTextures(void) {
    TextureBody* textures;
    const u8* sheet;
    u8* row;
    int speed, height, i;

    // The game calls this more than once for some frames, and until the next park, also when this one is gone.
    if (stadiumObjectCollision.objects == NULL || drawBufferIndex == crowdLastBuffer) {
        return;
    }
    crowdLastBuffer = drawBufferIndex;

    switch (stretch_isOn() ? GAME_STATUS_CHAMPIONSHIP : g_GameLogic.gameStatus) {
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
    parkShow_crowdTime += speed;
    turnCrowd();
    moveWave();

    textures = (TextureBody*)g_StadiumDetails.textures;
    sheet = textures[CROWD_SHEET].pixels;
    row = textures[crowdRow].pixels;
    memset(row, 0, CROWD_WIDTH * FAN_HEIGHT);
    for (i = 0; i < fansPerRow; i++) {
        const CrowdFan* fan = &crowdRows[crowdRow * fansPerRow + i];
        const FanSprite* sprite = &fanSprites[fan->kind];
        int time = parkShow_crowdTime + fan->phase;
        int hop = time & (2 * HOP_LENGTH - 1);
        int top = FAN_FLOOR - (hop < HOP_LENGTH ? HOP_HEIGHT(hop, height) : 0);
        int pose = fanPoses[(time >> 3) % FAN_POSES];

        drawFan(row, sheet, sprite->x + pose * sprite->width, sprite->y, sprite->width, fan->x, top);
    }
    DCStoreRange(row, CROWD_WIDTH * FAN_HEIGHT);
    crowdRow = (crowdRow + 1) % CROWD_ROW_COUNT;

    updateBoard(textures[BOARD_TEXTURE].pixels);
}

static void findCrowd(void) {
    u8* file = (u8*)hugeAnimStruct.stadiumFileHeader;
    ActorLayoutFile* layout = (ActorLayoutFile*)(file + *(u32*)file);
    DODisplayDataPtr models = (DODisplayDataPtr)layout->header.geoPaletteName;
    int i;

    for (i = 0; i < CROWD_MODELS; i++) {
        ActorBone* bone = parkShow_findBone(crowdModels[i].name, 0);

        crowdPoints[i] = NULL;
        if (bone != NULL) {
            crowdPoints[i] = models->descriptorArray[bone->geoFileID].layout->positionData;
            // The file has them looking toward -z.
            crowdHalfX[i] = 0.5f * crowdModels[i].width * (f32)(1 << (crowdPoints[i]->quantizeInfo & 0xF));
            crowdHalfZ[i] = 0;
            CTRLGetTranslation(bone->orientationCtrl, &crowdPlaces[i].x, &crowdPlaces[i].y, &crowdPlaces[i].z);
        }
    }
}

void parkShow_setCrowd(const CrowdFan* rows, int perRow) {
    crowdRows = rows;
    fansPerRow = perRow;
}

void parkShow_start(void (*moveModels)(StadiumObject* object)) {
    StadiumObject* object;

    // The game's own code always looks at one object at least. This one is never drawn.
    object = _OSAllocFromHeap(0x20, sizeof(StadiumObject));
    memset(object, 0, sizeof(StadiumObject));
    object->cameraBone = -1;
    object->update = moveModels;
    stadiumObjectCollision.objects = object;
    stadiumObjectCollision.objectCount = 1;
    stadiumObjectCollision.savedObjects = _OSAllocFromHeap(0x20, sizeof(StadiumObject));
    memset(stadiumObjectCollision.savedObjects, 0, sizeof(StadiumObject));

    stadiumObjectCollision.preUpdateFunc = updateGameStatusFlag;
    marioStadium_startSounds();

    findCrowd();
    parkShow_setCrowd(&usualRows[0][0], FANS_PER_ROW);
    waveTime = -WAVE_REST / 3;
    parkShow_crowdTime = 0;
    crowdRow = 0;
    // The file has empty slates and dark lamps.
    memset(&shownBoard, 0, sizeof(shownBoard));
    memset(shownBoard.slates, NOT_PLAYED, sizeof(shownBoard.slates));
    setCrowdTextureSwapFunc((int)updateTextures);
}
