#include "game/mods/magic_house.h"
#include "C3/control.h"
#include "C3/geoPalette.h"
#include "C3/geoPalette/DisplayObject.h"
#include "Dolphin/gx.h"
#include "HugeAnimStruct.h"
#include "game/ball/ball_physics.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder.h"
#include "game/fielding/fielder_types.h"
#include "game/math/game_math.h"
#include "game/math/vec_math.h"
#include "game/mods/park_show.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "main/mods/new_parks.h"
#include "main/system/sub.h"
#include "musyx/musyx.h"
#include "string.h"

// The spots in the wall. The pipes come first, from the pole toward right center, and then the others.
#define PIPE_COUNT 8
#define SPOT_FIREPLACE PIPE_COUNT
#define SPOT_HAT (PIPE_COUNT + 1)
#define SPOT_COUNT (PIPE_COUNT + 2)
#define SPOT_NONE (-1)

#define SPOT_TOUCH 0.3f     // this far from the wall the ball goes in
#define SPOT_SLOWEST 0.05f  // a ball that only just gets to the wall stays outside
#define SPOT_GO_IN 6        // frames
#define SPOT_BEHIND 1.6f    // how far behind the wall the ball waits
#define SPOT_IN_FRONT 0.9f  // where it comes out
#define SPOT_BALL_HEIGHT 1.0f

typedef struct _Spot {
    VecXZ middle;
    VecXZ out; // from the wall to the field
    f32 half;  // of the opening
    f32 height;
    s16 frames; // that the ball is inside
} Spot;

#define ORGAN_OUT { -0.83500f, -0.55024f }

static const Spot spots[SPOT_COUNT] = {
    { { 57.85f, 60.73f }, ORGAN_OUT, 2.08f, 2.5f, 44 },
    { { 55.56f, 64.20f }, ORGAN_OUT, 2.08f, 2.5f, 44 },
    { { 53.27f, 67.68f }, ORGAN_OUT, 2.08f, 2.5f, 56 },
    { { 50.98f, 71.15f }, ORGAN_OUT, 2.08f, 2.5f, 56 },
    { { 48.69f, 74.63f }, ORGAN_OUT, 2.08f, 2.5f, 56 },
    { { 46.40f, 78.10f }, ORGAN_OUT, 2.08f, 2.5f, 62 },
    { { 44.11f, 81.58f }, ORGAN_OUT, 2.08f, 2.5f, 62 },
    { { 41.82f, 85.05f }, ORGAN_OUT, 2.08f, 2.5f, 62 },
    { { -49.19f, 72.24f }, { 0.86314f, -0.50497f }, 3.2f, 2.9f, 56 },
    { { 0.0f, 103.89f }, { 0.0f, -1.0f }, 4.0f, 4.3f, 60 },
};

// What a pipe does with the ball: it lands this far in front of the wall, after so many frames.
typedef struct _PipeBlast {
    s16 distance;
    s16 frames;
} PipeBlast;

static const PipeBlast pipeBlasts[PIPE_COUNT] = {
    { 4, 30 }, { 6, 34 },               // a puff
    { 30, 46 }, { 36, 52 }, { 42, 58 }, // a line drive toward the infield
    { 14, 165 }, { 16, 180 }, { 18, 195 } // up in the air
};

#define FIRST_TALL_PIPE 5
#define PIPE_SHAKE_FRAMES 36 // before the ball comes out
#define PIPE_RING_FRAMES 26  // after that
#define PIPE_SLOT_HEIGHT 1.0f // over the foot of the pipe
#define HOMER_CHORD_APART 7  // frames from one pipe to the next, when a home run goes over them

// The whistle of a high fly ball, with a pitch for each pipe. The game bends it the same way.
#define NOTE_HIGHEST 15800
#define NOTE_STEP 1950
#define NOTE_FRAMES 24
#define NOTE_VOLUME 120

#define CHIMNEY_BACK 2.6f
#define CHIMNEY_TOP 16.0f // a little over the bricks
#define CHIMNEY_CLIMB 16  // the last frames of those inside
#define CHIMNEY_FLIGHT 115
#define CHIMNEY_NEAREST 12 // where the ball comes down: this far in front of the wall
#define CHIMNEY_FARTHEST 30
#define CHIMNEY_SIDE 14
#define SMOKE_APART 5

#define FAKE_COUNT 2
#define HAT_WAYS (FAKE_COUNT + 1)
#define HAT_FLIGHT 58
#define FAKE_LIFE 260
#define FAKE_TOUCH 1.7f // from a fielder
#define FAKE_BALL_SIZE 0.17f // as big as the real one
#define FAKE_SHADOW_SIZE 0.4f
#define FAKE_BOUNCE 0.45f
#define FAKE_BOUNCE_KEPT 0.75f
#define FAKE_ROLL_KEPT 0.975f
#define BALL_WAIT 3 // setBallInactiveVariables

// So close together that the camera, which follows the real one, shows all of them.
static const VecXZ hatLandings[HAT_WAYS] = { { -6.0f, 94.0f }, { 0.0f, 90.0f }, { 6.0f, 94.0f } };

typedef struct _FakeBall {
    Control* model;
    Control* shadow;
    Vec place;
    Vec speed;
    s16 left; // frames, 0: there is none
} FakeBall;

static s8 spotIn; // where the ball is
static s8 lastSpot;
static s16 spotFrames;
static s16 sinceOut; // frames
static Vec spotStart;
static FakeBall fakes[FAKE_COUNT];

// The chandelier over right center field, and the dark.
#define CHANDELIER_X 6.0f
#define CHANDELIER_Y 17.5f
#define CHANDELIER_Z 82.0f
#define CHANDELIER_REACH 4.9f // its ring and the ball
#define CHANDELIER_LOW 3.6f
#define CHANDELIER_HIGH 2.4f
#define CHANDELIER_KEPT 0.35f // of the ball's speed
#define CHANDELIER_CHAIN 14.0f
#define DARK_COMES 10 // frames
#define DARK_GOES 45
#define DARK_MOST 0.7f
#define DARK_EDGES 0.4f // the floor around the bases
#define CEILING_DARK 0.7f
#define FOG_NEAR 1.0f // the numbers that setStadiumFog has
#define FOG_FAR 512.0f
#define FOG_LENGTH 4000.0f // so long that near and far are the same

static BOOL lightsOut;
static f32 darkness; // 0.0 to 1.0
static s16 chandelierSwing; // frames that it still swings
static f32 chandelierWayX;
static f32 chandelierWayZ;

// How dark each bone of the park's file gets.
#define MOST_BONES 320
static f32 shades[MOST_BONES];
static const ActorLayoutFile* parkLayout;

static const char* const glowNames[] = { "field_lines", "crystal_ball", "fake_ball", "puff", "shine" };

// The show around the field
#define BUBBLE_COUNT 8
#define CANDLE_COUNT 12
#define FIRE_COUNT 3
#define PUFF_COUNT 10
#define PUFF_FRAMES 34
#define SHINE_COUNT 2
#define CAULDRON_X 27.79f
#define CAULDRON_Z 104.37f
#define CAULDRON_TOP 9.6f
#define CAULDRON_REACH 5.6f
#define ERUPT_FRAMES 260
#define BUBBLE_FRAMES 170
#define FOUNTAIN_FRAMES 64
#define FOUNTAIN_HEIGHT 13.0f
#define CRYSTAL_FRAMES 900 // for a turn

typedef struct _PlacedModel {
    Control* model;
    Vec home; // y down, as in the file
} PlacedModel;

typedef struct _Puff {
    Control* model;
    Vec place; // y up
    f32 size;
    s16 time; // 0: there is none
} Puff;

static const f32 fireSizes[FIRE_COUNT] = { 1.5f, 1.95f, 1.4f };

static PlacedModel pipes[PIPE_COUNT];
static s16 pipeTime[PIPE_COUNT]; // above 0: it shakes for so long. Below 0: until it plays its note.
static PlacedModel bubbles[BUBBLE_COUNT];
static PlacedModel candles[CANDLE_COUNT];
static PlacedModel candleFlames[CANDLE_COUNT];
static PlacedModel fires[FIRE_COUNT];
static PlacedModel wallFlames;
static PlacedModel chandelier;
static PlacedModel chandelierFlames;
static PlacedModel crystalBall;
static Puff puffs[PUFF_COUNT];
static u8 nextPuff;
static Control* shines[SHINE_COUNT];
static SND_VOICEID noteVoice;
static s16 noteTime;
static s16 eruptTime; // that is left
static s16 fireRoar;  // frames that the fire is bigger
static s16 lastHitTime; // the ball's framesSinceHit when it was last looked at
static BOOL hasCelebrated;
static int houseTime; // frames since the park was loaded

static BOOL isCelebrating(void) {
    return g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_END || g_GameLogic.gameStatus == GAME_STATUS_HOMERUN_LAP ||
           g_GameLogic.gameStatus == GAME_STATUS_CHAMPIONSHIP;
}

// How far a model that looks toward -z has to turn to look this way.
static f32 getTurn(f32 x, f32 z) {
    return game_atan2(-z, -x) * TO_DEGREES;
}

static void find(PlacedModel* found, const char* name, int copy) {
    found->model = parkShow_findModel(name, copy);
    if (found->model != NULL) {
        CTRLGetTranslation(found->model, &found->home.x, &found->home.y, &found->home.z);
    }
}

static void place(const PlacedModel* placed, f32 x, f32 down, f32 z) {
    if (placed->model != NULL) {
        CTRLSetTranslation(placed->model, placed->home.x + x, placed->home.y + down, placed->home.z + z);
    }
}

// Flames go out in the dark.
static BOOL isLit(void) {
    return darkness < 0.35f;
}

static void burn(const PlacedModel* flame, f32 size, int number, f32 rise) {
    int time = houseTime + number * 29;
    f32 height = 1.0f + 0.1f * parkShow_sway(time, 31) + 0.07f * parkShow_sway(time, 13);

    if (flame->model == NULL) {
        return;
    }
    place(flame, 0.0f, isLit() ? -rise : HIDDEN_Y, 0.0f);
    CTRLSetRotation(flame->model, 0.0f, (time / 9) & 1 ? 180.0f : 0.0f, 0.0f);
    CTRLSetScale(flame->model, size, size * height, size);
}

static void startPuff(f32 x, f32 y, f32 z, f32 size) {
    Puff* puff = &puffs[nextPuff];

    nextPuff = (nextPuff + 1) % PUFF_COUNT;
    puff->place.x = x;
    puff->place.y = y;
    puff->place.z = z;
    puff->size = size;
    puff->time = PUFF_FRAMES;
}

static void stopNote(void) {
    if (noteVoice != -1) {
        sndFXKeyOff(noteVoice);
        noteVoice = -1;
    }
}

static void playNote(int pipe) {
    stopNote();
    noteVoice = playSoundEffect(SFX_BALL_IN_AIR);
    sndFXCtrl(noteVoice, SND_MIDICTRL_VOLUME, NOTE_VOLUME);
    sndFXCtrl14(noteVoice, SND_MIDICTRL_PITCHBEND, NOTE_HIGHEST - NOTE_STEP * pipe);
    noteTime = NOTE_FRAMES;
}

static f32 getPipeTop(int pipe) {
    return 4.6f + 0.6f * (f32)pipe;
}

static void ringPipe(int pipe) {
    pipeTime[pipe] = PIPE_RING_FRAMES;
    playNote(pipe);
    startPuff(pipes[pipe].home.x, getPipeTop(pipe), pipes[pipe].home.z, 1.2f);
}

static void movePipes(void) {
    BOOL isRally = g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL || g_RunningLogic.nOffensivePlayersOnField > 1;
    int i;

    for (i = 0; i < PIPE_COUNT; i++) {
        f32 shake = 0.0f;
        f32 swell = 1.0f;

        if (pipes[i].model == NULL) {
            continue;
        }
        if (pipeTime[i] < 0 && ++pipeTime[i] == 0) {
            ringPipe(i);
        }
        if (pipeTime[i] > 0) {
            pipeTime[i]--;
            shake = pipeTime[i] & 2 ? 0.09f : -0.09f;
            swell = 1.08f;
        } else if (isRally && ((parkShow_crowdTime >> 4) * 5) % PIPE_COUNT == i) {
            swell = 1.03f; // the organ plays by itself
        }
        place(&pipes[i], shake, 0.0f, -shake);
        CTRLSetScale(pipes[i].model, swell, 2.0f - swell, swell);
    }
    if (noteTime > 0 && --noteTime == 0) {
        stopNote();
    }
}

static void showShine(int number, f32 x, f32 y, f32 z, const VecXZ* way, f32 size) {
    if (shines[number] != NULL) {
        CTRLSetTranslation(shines[number], x, -y, z);
        CTRLSetRotation(shines[number], 0.0f, getTurn(way->x, way->z), 0.0f);
        CTRLSetScale(shines[number], size, size, size);
    }
}

// A light where the ball will come out.
static void moveShines(void) {
    int i;

    for (i = 0; i < SHINE_COUNT; i++) {
        if (shines[i] != NULL) {
            CTRLSetTranslation(shines[i], 0.0f, HIDDEN_Y, 0.0f);
        }
    }
    if (spotIn != SPOT_NONE && spotFrames > SPOT_GO_IN) {
        const Spot* spot = &spots[spotIn];
        f32 pulse = 0.8f + 0.2f * parkShow_sway(houseTime, 16);

        if (spotIn == SPOT_FIREPLACE) {
            showShine(0, spot->middle.x + 0.3f * spot->out.x, 1.6f, spot->middle.z + 0.3f * spot->out.z, &spot->out, 1.2f * pulse);
        } else if (spotIn == SPOT_HAT) {
            showShine(0, spot->middle.x + 0.3f * spot->out.x, 2.2f, spot->middle.z + 0.3f * spot->out.z, &spot->out, 1.5f * pulse);
        } else {
            showShine(0, spot->middle.x + 0.3f * spot->out.x, 1.1f, spot->middle.z + 0.3f * spot->out.z, &spot->out, pulse);
            showShine(1, pipes[spotIn].home.x + 1.4f * spot->out.x, -pipes[spotIn].home.y + PIPE_SLOT_HEIGHT,
                      pipes[spotIn].home.z + 1.4f * spot->out.z, &spot->out, 0.8f * pulse);
        }
    }
}

static void movePuffs(void) {
    int i;

    for (i = 0; i < PUFF_COUNT; i++) {
        Puff* puff = &puffs[i];
        f32 way, size;

        if (puff->model == NULL) {
            continue;
        }
        if (puff->time == 0) {
            CTRLSetTranslation(puff->model, 0.0f, HIDDEN_Y, 0.0f);
            continue;
        }
        puff->time--;
        // Grows fast, and is gone at the end.
        way = 1.0f - (f32)puff->time / (f32)PUFF_FRAMES;
        size = puff->size * (way < 0.4f ? 0.4f + 1.5f * way : (1.0f - way) / 0.6f) + 0.01f;
        CTRLSetTranslation(puff->model, puff->place.x, -puff->place.y - 1.6f * way, puff->place.z);
        CTRLSetScale(puff->model, size, 0.85f * size, size);
    }
}

static void moveBubbles(void) {
    int i;

    if (eruptTime > 0) {
        eruptTime--;
    }
    for (i = 0; i < BUBBLE_COUNT; i++) {
        f32 way, side, size;
        f32 c, s;

        if (bubbles[i].model == NULL) {
            continue;
        }
        getComponentsFromRad(2.4f * (f32)i, &c, &s);
        if (eruptTime > 0) {
            way = (f32)((houseTime + i * (FOUNTAIN_FRAMES / BUBBLE_COUNT)) % FOUNTAIN_FRAMES) / (f32)FOUNTAIN_FRAMES;
            side = 6.0f * way;
            size = 1.5f * (1.0f - 0.6f * way);
            CTRLSetTranslation(bubbles[i].model, CAULDRON_X + side * c, -CAULDRON_TOP - 4.0f * FOUNTAIN_HEIGHT * way * (1.0f - way),
                               CAULDRON_Z + side * s);
        } else {
            way = (f32)((houseTime + i * 53) % BUBBLE_FRAMES) / (f32)BUBBLE_FRAMES;
            side = 1.2f + 0.3f * (f32)i;
            size = way < 0.85f ? 0.2f + 0.7f * way : 0.01f; // it bursts
            CTRLSetTranslation(bubbles[i].model, CAULDRON_X + side * c, -CAULDRON_TOP - 3.4f * way, CAULDRON_Z + side * s);
        }
        CTRLSetScale(bubbles[i].model, size, size, size);
    }
}

static void moveChandelier(void) {
    f32 lean = 0.7f * parkShow_sway(houseTime, 260);
    f32 x, z;

    if (chandelierSwing > 0) {
        chandelierSwing--;
        lean += 14.0f * ((f32)chandelierSwing / 240.0f) * parkShow_sway(240 - chandelierSwing, 80);
    }
    // It hangs from the ceiling, so it moves to the side as it leans.
    x = CHANDELIER_CHAIN * lean / TO_DEGREES * chandelierWayX;
    z = CHANDELIER_CHAIN * lean / TO_DEGREES * chandelierWayZ;
    place(&chandelier, x, 0.0f, z);
    place(&chandelierFlames, x, isLit() ? 0.0f : HIDDEN_Y, z);
    if (chandelier.model != NULL) {
        CTRLSetRotation(chandelier.model, -lean * chandelierWayZ, 0.0f, lean * chandelierWayX);
    }
    if (chandelierFlames.model != NULL) {
        CTRLSetRotation(chandelierFlames.model, -lean * chandelierWayZ, 0.0f, lean * chandelierWayX);
    }
}

static void moveFlames(void) {
    int i;

    if (fireRoar > 0) {
        fireRoar--;
    }
    for (i = 0; i < CANDLE_COUNT; i++) {
        f32 rise = 0.8f * parkShow_sway(houseTime + 47 * i, 330 + 20 * i);

        place(&candles[i], 0.0f, -rise, 0.0f);
        burn(&candleFlames[i], 2.3f, i, rise);
    }
    for (i = 0; i < FIRE_COUNT; i++) {
        burn(&fires[i], fireSizes[i] * (fireRoar > 0 ? 1.5f : 1.0f), i, 0.0f);
    }
    place(&wallFlames, 0.0f, isLit() ? 0.0f : HIDDEN_Y, 0.0f);
}

static void moveFakes(void) {
    int i;

    for (i = 0; i < FAKE_COUNT; i++) {
        if (fakes[i].model == NULL || fakes[i].shadow == NULL) {
            continue;
        }
        if (fakes[i].left > 0) {
            CTRLSetTranslation(fakes[i].shadow, fakes[i].place.x, -0.05f, fakes[i].place.z);
            CTRLSetScale(fakes[i].shadow, FAKE_SHADOW_SIZE, 1.0f, FAKE_SHADOW_SIZE);
            CTRLSetTranslation(fakes[i].model, fakes[i].place.x, -fakes[i].place.y, fakes[i].place.z);
            CTRLSetScale(fakes[i].model, FAKE_BALL_SIZE, FAKE_BALL_SIZE, FAKE_BALL_SIZE);
            CTRLSetRotation(fakes[i].model, (f32)((houseTime * 13) % 360), 40.0f * (f32)i, 0.0f);
        } else {
            CTRLSetTranslation(fakes[i].model, 0.0f, HIDDEN_Y, 0.0f);
            CTRLSetTranslation(fakes[i].shadow, 0.0f, HIDDEN_Y, 0.0f);
        }
    }
}

static void clearPlay(void) {
    int i;

    spotIn = SPOT_NONE;
    lastSpot = SPOT_NONE;
    lightsOut = FALSE;
    hasCelebrated = FALSE;
    for (i = 0; i < FAKE_COUNT; i++) {
        fakes[i].left = 0;
    }
}

static void moveModels(StadiumObject* object) {
    houseTime++;
    // The play is over once the next batter comes.
    if (g_Ball.framesSinceHit < 0 || g_GameLogic.gameStatus == GAME_STATUS_AT_BAT || isCelebrating()) {
        clearPlay();
    }
    if (lightsOut) {
        darkness += 1.0f / (f32)DARK_COMES;
        if (darkness > 1.0f) {
            darkness = 1.0f;
        }
    } else {
        darkness -= 1.0f / (f32)DARK_GOES;
        if (darkness < 0.0f) {
            darkness = 0.0f;
        }
    }
    movePipes();
    moveShines();
    movePuffs();
    moveBubbles();
    moveChandelier();
    moveFlames();
    moveFakes();
    if (crystalBall.model != NULL) {
        CTRLSetRotation(crystalBall.model, 0.0f, (f32)(houseTime % CRYSTAL_FRAMES) * (360.0f / (f32)CRYSTAL_FRAMES), 0.0f);
    }
}

static void findShades(void) {
    u8* file = (u8*)hugeAnimStruct.stadiumFileHeader;
    ActorLayoutFile* layout = (ActorLayoutFile*)(file + *(u32*)file);
    DODisplayDataPtr models = (DODisplayDataPtr)layout->header.geoPaletteName;
    int i, k;

    parkLayout = layout;
    for (i = 0; i < layout->header.totalBones && i < MOST_BONES; i++) {
        const char* name;

        shades[i] = DARK_MOST;
        if (layout->bones[i].geoFileID == U16_MAX) {
            continue;
        }
        name = models->descriptorArray[layout->bones[i].geoFileID].name;
        if (strcmp(name, "field_edges") == 0) {
            shades[i] = DARK_EDGES;
        }
        for (k = 0; k < ARRAY_COUNT(glowNames); k++) {
            if (strcmp(name, glowNames[k]) == 0) {
                shades[i] = 0.0f;
            }
        }
    }
}

void magicHouse_load(void) {
    char pipeName[] = "pipe0";
    int i;

    houseTime = 0;
    clearPlay();
    darkness = 0.0f;
    chandelierSwing = 0;
    chandelierWayX = 1.0f;
    chandelierWayZ = 0.0f;
    eruptTime = 0;
    fireRoar = 0;
    noteTime = 0;
    noteVoice = -1;
    nextPuff = 0;
    lastHitTime = 0x7FFF;
    for (i = 0; i < PIPE_COUNT; i++) {
        pipeName[4] = '0' + i;
        find(&pipes[i], pipeName, 0);
        pipeTime[i] = 0;
    }
    for (i = 0; i < BUBBLE_COUNT; i++) {
        find(&bubbles[i], "bubble", i);
    }
    for (i = 0; i < CANDLE_COUNT; i++) {
        find(&candles[i], "candle", i);
        find(&candleFlames[i], "candle_flame", i);
    }
    for (i = 0; i < FIRE_COUNT; i++) {
        find(&fires[i], "fire", i);
    }
    find(&wallFlames, "flames", 0);
    find(&chandelier, "chandelier", 0);
    find(&chandelierFlames, "chandelier_flames", 0);
    find(&crystalBall, "crystal_ball", 0);
    for (i = 0; i < PUFF_COUNT; i++) {
        puffs[i].model = parkShow_findModel("puff", i);
        puffs[i].time = 0;
    }
    for (i = 0; i < SHINE_COUNT; i++) {
        shines[i] = parkShow_findModel("shine", i);
    }
    for (i = 0; i < FAKE_COUNT; i++) {
        fakes[i].model = parkShow_findModel("fake_ball", i);
        fakes[i].shadow = parkShow_findModel("fake_shadow", i);
    }
    findShades();
    parkShow_start(moveModels);
}

// The dark is a fog that is as thick everywhere. The players and the ball are drawn without it.
void magicHouse_shadeModel(const ActorLayoutFile* layout, int model) {
    GXColor color;
    f32 share;

    if (darkness == 0.0f || !newParks_isIn(STADIUM_MAGIC_HOUSE)) {
        return;
    }
    color.r = 6;
    color.g = 5;
    color.b = 18;
    color.a = 0;
    if (layout != parkLayout) {
        share = CEILING_DARK;
    } else {
        share = model < MOST_BONES ? shades[model] : DARK_MOST;
    }
    share *= darkness;
    if (share == 0.0f) {
        SetFog(GX_FOG_NONE, 0.0f, 0.0f, FOG_NEAR, FOG_FAR, color);
    } else {
        SetFog(GX_FOG_LINEAR, -share * FOG_LENGTH, (1.0f - share) * FOG_LENGTH, FOG_NEAR, FOG_FAR, color);
    }
}

void magicHouse_endShade(void) {
    GXColor color = { 0, 0, 0, 0 };

    if (darkness != 0.0f && newParks_isIn(STADIUM_MAGIC_HOUSE)) {
        SetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, color);
    }
}

// Which spot the ball is about to go into.
static int findSpot(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    const Vec* speed = (const Vec*)&g_Ball.physicsSubstruct.velocity;
    int i;

    for (i = 0; i < SPOT_COUNT; i++) {
        const Spot* spot = &spots[i];
        f32 x = ball->x - spot->middle.x;
        f32 z = ball->z - spot->middle.z;
        f32 away = x * spot->out.x + z * spot->out.z;
        f32 closer = -(speed->x * spot->out.x + speed->z * spot->out.z);
        f32 share, along;

        // It gets to the wall in this frame.
        if (closer < SPOT_SLOWEST || away < -SPOT_TOUCH || away - closer > SPOT_TOUCH) {
            continue;
        }
        share = away > SPOT_TOUCH ? (away - SPOT_TOUCH) / closer : 0.0f;
        along = (x + share * speed->x) * spot->out.z - (z + share * speed->z) * spot->out.x;
        if (along > -spot->half && along < spot->half && ball->y + share * speed->y < spot->height) {
            return i;
        }
    }
    return SPOT_NONE;
}

// It counts as a hit off the wall.
static void landHit(void) {
    BOOL wasInAir = g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR;

    fairOrFoulBall(BALL_COLLISION_TYPE_WALL);
    if (wasInAir) {
        g_Ball.framesOnGroundUntilPickedUp = 1;
        g_Ball.ballHitGrroundDistanceFromHome = g_Ball.ballDistanceFromHome;
    }
}

static void enterSpot(int spot) {
    spotIn = spot;
    spotFrames = 0;
    spotStart = *(Vec*)&g_Ball.ballPosition;
    landHit();
    setValsForPlantCatches();
    g_Ball.physicsSubstruct.velocity.x = 0.0f;
    g_Ball.physicsSubstruct.velocity.y = 0.0f;
    g_Ball.physicsSubstruct.velocity.z = 0.0f;
    if (spot < PIPE_COUNT) {
        pipeTime[spot] = 0;
    } else if (spot == SPOT_FIREPLACE) {
        fireRoar = spots[spot].frames + 30;
    }
}

static void throwBall(const Vec* to, int frames) {
    parkShow_getThrow((const Vec*)&g_Ball.ballPosition, to, frames, (Vec*)&g_Ball.physicsSubstruct.velocity);
    g_Ball.ballIsRollingIndicator = 0;
    setBallInactiveVariables();
}

// Three balls hop out of the hat, in the order of hatLandings. The real one is any of them.
static void leaveHat(void) {
    int real = RandomInt_Game(HAT_WAYS);
    int fake = 0;
    int i;
    Vec to;

    to.y = FAKE_BALL_SIZE;
    for (i = 0; i < HAT_WAYS; i++) {
        to.x = hatLandings[i].x;
        to.z = hatLandings[i].z;
        if (i == real) {
            throwBall(&to, HAT_FLIGHT);
        } else {
            fakes[fake].place = *(Vec*)&g_Ball.ballPosition;
            parkShow_getThrow(&fakes[fake].place, &to, HAT_FLIGHT, &fakes[fake].speed);
            fakes[fake].left = FAKE_LIFE + BALL_WAIT;
            fake++;
        }
    }
}

static void leaveSpot(void) {
    const Spot* spot = &spots[spotIn];
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    Vec to;

    lastSpot = spotIn;
    spotIn = SPOT_NONE;
    sinceOut = 0;
    to.y = 0.3f;
    if (lastSpot < PIPE_COUNT) {
        const PipeBlast* blast = &pipeBlasts[lastSpot];

        to.x = spot->middle.x + (f32)blast->distance * spot->out.x;
        to.z = spot->middle.z + (f32)blast->distance * spot->out.z;
        throwBall(&to, blast->frames);
        ringPipe(lastSpot);
        startPuff(ball->x, ball->y, ball->z, 0.9f);
        startPuff(ball->x + spot->out.x, ball->y + 0.5f, ball->z + spot->out.z, 0.7f);
    } else if (lastSpot == SPOT_FIREPLACE) {
        f32 away = (f32)(CHIMNEY_NEAREST + RandomInt_Game(CHIMNEY_FARTHEST - CHIMNEY_NEAREST + 1));
        f32 side = (f32)(RandomInt_Game(2 * CHIMNEY_SIDE + 1) - CHIMNEY_SIDE);

        to.x = spot->middle.x + away * spot->out.x - side * spot->out.z;
        to.z = spot->middle.z + away * spot->out.z + side * spot->out.x;
        throwBall(&to, CHIMNEY_FLIGHT);
        startPuff(ball->x, ball->y, ball->z, 2.2f);
        startPuff(ball->x, ball->y + 1.5f, ball->z, 1.6f);
    } else {
        leaveHat();
        startPuff(ball->x, ball->y, ball->z, 1.8f);
    }
    playSoundEffectAtPosition(lastSpot == SPOT_HAT ? SFX_GARLIC_SPLIT : SFX_BAT_CONTACT, ball->x, ball->y, ball->z);
}

static void moveInside(void) {
    const Spot* spot = &spots[spotIn];
    Vec* ball = (Vec*)&g_Ball.ballPosition;
    f32 behindX = spot->middle.x - SPOT_BEHIND * spot->out.x;
    f32 behindZ = spot->middle.z - SPOT_BEHIND * spot->out.z;
    int left = spot->frames - spotFrames;

    if (spotFrames <= SPOT_GO_IN) {
        f32 share = (f32)spotFrames / (f32)SPOT_GO_IN;

        ball->x = spotStart.x + (behindX - spotStart.x) * share;
        ball->y = spotStart.y + (SPOT_BALL_HEIGHT - spotStart.y) * share;
        ball->z = spotStart.z + (behindZ - spotStart.z) * share;
    } else if (spotIn == SPOT_FIREPLACE) {
        ball->x = spot->middle.x - CHIMNEY_BACK * spot->out.x;
        ball->z = spot->middle.z - CHIMNEY_BACK * spot->out.z;
        if (left < CHIMNEY_CLIMB) {
            ball->y = CHIMNEY_TOP - (CHIMNEY_TOP - SPOT_BALL_HEIGHT) * (f32)left / (f32)CHIMNEY_CLIMB;
        }
        if (spotFrames % 12 == 0) {
            startPuff(ball->x, CHIMNEY_TOP, ball->z, 0.8f + 0.02f * (f32)spotFrames);
        }
    } else if (left == 0) {
        ball->x = spot->middle.x + SPOT_IN_FRONT * spot->out.x;
        ball->z = spot->middle.z + SPOT_IN_FRONT * spot->out.z;
    }
    if (spotIn < PIPE_COUNT && left == PIPE_SHAKE_FRAMES) {
        pipeTime[spotIn] = PIPE_SHAKE_FRAMES;
    }
}

static void removeFake(FakeBall* fake) {
    fake->left = 0;
    startPuff(fake->place.x, fake->place.y, fake->place.z, 1.1f);
    playSoundEffectAtPosition(SFX_GARLIC_SPLIT, fake->place.x, fake->place.y, fake->place.z);
}

// The fakes fly like the ball, and go when somebody has any of the three.
static void updateFakes(void) {
    f32 air = parkShow_getAirFactor();
    int i, k;

    for (i = 0; i < FAKE_COUNT; i++) {
        FakeBall* fake = &fakes[i];

        if (fake->left == 0) {
            continue;
        }
        if (--fake->left == 0 || g_Ball.ballState != BALL_STATE_HIT) {
            removeFake(fake);
            continue;
        }
        if (fake->left >= FAKE_LIFE) {
            continue; // the real one waits too
        }
        fake->speed.x *= air;
        fake->speed.y = (fake->speed.y - g_Ball.physicsSubstruct.gravity) * air;
        fake->speed.z *= air;
        fake->place.x += fake->speed.x;
        fake->place.y += fake->speed.y;
        fake->place.z += fake->speed.z;
        if (fake->place.y < FAKE_BALL_SIZE) {
            fake->place.y = FAKE_BALL_SIZE;
            if (fake->speed.y < -0.03f) {
                fake->speed.x *= FAKE_BOUNCE_KEPT;
                fake->speed.y *= -FAKE_BOUNCE;
                fake->speed.z *= FAKE_BOUNCE_KEPT;
            } else {
                fake->speed.x *= FAKE_ROLL_KEPT;
                fake->speed.y = 0.0f;
                fake->speed.z *= FAKE_ROLL_KEPT;
            }
        }
        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            f32 x = g_Fielders[k].pos.x - fake->place.x;
            f32 z = g_Fielders[k].pos.z - fake->place.z;

            if (x * x + z * z < FAKE_TOUCH * FAKE_TOUCH && fake->place.y < 2.5f) {
                removeFake(fake);
                break;
            }
        }
    }
}

static BOOL isHomerOnItsWay(void) {
    return g_Ball.wallClearanceLevel != WALL_CLEARANCE_NONE;
}

static void updateChandelier(void) {
    Vec* speed = (Vec*)&g_Ball.physicsSubstruct.velocity;
    f32 x = g_Ball.ballPosition.x - CHANDELIER_X;
    f32 y = g_Ball.ballPosition.y - CHANDELIER_Y;
    f32 z = g_Ball.ballPosition.z - CHANDELIER_Z;
    f32 length;

    if (lightsOut || x * x + z * z > CHANDELIER_REACH * CHANDELIER_REACH || y < -CHANDELIER_LOW || y > CHANDELIER_HIGH) {
        return;
    }
    lightsOut = TRUE;
    chandelierSwing = 240;
    length = dolsqrtf2(speed->x * speed->x + speed->z * speed->z);
    if (length > 0.01f) {
        chandelierWayX = speed->x / length;
        chandelierWayZ = speed->z / length;
    }
    playSoundEffectAtPosition(SFX_BALL_HIT_STONE, g_Ball.ballPosition.x, g_Ball.ballPosition.y, g_Ball.ballPosition.z);
    if (isHomerOnItsWay()) {
        return; // nobody loses a home run to it
    }
    landHit();
    cancelAllFielderCatches();
    g_Ball.hitStadiumObjectInd = 1;
    g_Ball.currentStarSwing = CAPTAIN_STAR_TYPE_NONE;
    speed->x *= CHANDELIER_KEPT;
    speed->z *= CHANDELIER_KEPT;
    speed->y = -0.04f;
    g_Ball.physicsSubstruct.acceleration.x = 0.0f;
    g_Ball.physicsSubstruct.acceleration.y = 0.0f;
    g_Ball.physicsSubstruct.acceleration.z = 0.0f;
    g_FieldingLogic.fieldersNeedReassignInd = 1;
}

// A home run over the organ plays all of its pipes, and one into the cauldron makes it erupt.
static void updateHomer(void) {
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    f32 x = ball->x - CAULDRON_X;
    f32 z = ball->z - CAULDRON_Z;
    int i;

    if (hasCelebrated || g_Ball.numFieldersWhoHandledBallDuringPlay != 0 || g_Ball.framesSinceLastBounce >= 0) {
        return;
    }
    if (x * x + z * z < CAULDRON_REACH * CAULDRON_REACH && ball->y < CAULDRON_TOP + 1.8f && ball->y > CAULDRON_TOP - 3.0f) {
        hasCelebrated = TRUE;
        eruptTime = ERUPT_FRAMES;
        for (i = 0; i < 4; i++) {
            startPuff(CAULDRON_X + (f32)(2 * i - 3), CAULDRON_TOP + 1.0f, CAULDRON_Z, 2.6f);
        }
        playSoundEffectAtPosition(SFX_BALL_SPLASH, ball->x, ball->y, ball->z);
        return;
    }
    // Behind the pipes' wall, between the pole and right center.
    x = ball->x - spots[0].middle.x;
    z = ball->z - spots[0].middle.z;
    if (g_Ball.deadBallReason == DEAD_BALL_REASON_HOME_RUN && x * spots[0].out.x + z * spots[0].out.z < 0.0f) {
        f32 along = x * spots[0].out.z - z * spots[0].out.x; // toward right center

        if (along > -3.0f && along < 32.0f) {
            hasCelebrated = TRUE;
            for (i = 0; i < PIPE_COUNT; i++) {
                pipeTime[i] = -1 - HOMER_CHORD_APART * i;
            }
        }
    }
}

// After the chimney or a tall pipe: smoke shows where the ball is.
static void followHighBall(void) {
    const Spot* spot = &spots[lastSpot];
    const Vec* ball = (const Vec*)&g_Ball.ballPosition;
    int flight = lastSpot == SPOT_FIREPLACE ? CHIMNEY_FLIGHT : pipeBlasts[lastSpot].frames;

    if (++sinceOut < flight && sinceOut % SMOKE_APART == 0) {
        startPuff(ball->x, ball->y, ball->z, 0.7f);
    }
    // The chimney stands behind the wall. A ball that has landed and is over the seats for two frames
    // would be a ground rule double.
    if ((ball->x - spot->middle.x) * spot->out.x + (ball->z - spot->middle.z) * spot->out.z < SPOT_IN_FRONT &&
        sinceOut < flight) {
        g_Ball.collisionCode = BALL_COLLISION_TYPE_GRASS;
        g_Ball.matchFramesAndBallAngle.ballOverWallFrames = 0;
    }
}

void magicHouse_updateBall(void) {
    int spot;

    if (!newParks_isIn(STADIUM_MAGIC_HOUSE)) {
        return;
    }
    if (g_Ball.framesSinceHit < lastHitTime) {
        clearPlay(); // a new hit, or the replay of one
    }
    lastHitTime = g_Ball.framesSinceHit;
    updateFakes();
    if (spotIn != SPOT_NONE) {
        if (!g_Ball.pauseBallMovementWhenInPlant || g_Ball.deadBallReason != DEAD_BALL_REASON_NONE) {
            spotIn = SPOT_NONE; // the play is over
            return;
        }
        spotFrames++;
        moveInside();
        if (spotFrames >= spots[spotIn].frames) {
            leaveSpot();
        }
        return;
    }
    if (g_Ball.ballState != BALL_STATE_HIT) {
        return;
    }
    if (lastSpot == SPOT_FIREPLACE || (lastSpot >= FIRST_TALL_PIPE && lastSpot < PIPE_COUNT)) {
        followHighBall();
    }
    if (g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_IN_AIR) {
        updateChandelier();
        updateHomer();
    }
    if (g_Ball.deadBallReason != DEAD_BALL_REASON_NONE || g_Ball.pauseBallMovementWhenInPlant ||
        g_Ball.AtBat_ContactResult == BALL_RESULT_TYPE_FOUL) {
        return;
    }
    spot = findSpot();
    if (spot != SPOT_NONE) {
        enterSpot(spot);
    }
}

#if PARK_TEST
#define SPOT_TEST_FRAMES 85
#define CHANDELIER_TEST_FRAMES 180 // like a real hit of about 345 feet
#define TEST_COUNT 6

// Into a short pipe, a middle one, a tall one, the fireplace, the hat and the chandelier, one after the other.
void magicHouse_aimTestHit(void) {
    static const s8 targets[TEST_COUNT] = { 1, 3, 6, SPOT_FIREPLACE, SPOT_HAT, SPOT_NONE };
    static int next;
    static int target;
    const Spot* spot;

    if (!newParks_isIn(STADIUM_MAGIC_HOUSE) || !parkShow_isTestHit()) {
        return;
    }
    // A replay plays the hit again, and it has to go to the same place.
    if (g_Stats.replayInd == 0) {
        target = targets[next++ % TEST_COUNT];
    }
    if (target == SPOT_NONE) {
        parkShow_aimTestHit(CHANDELIER_X, CHANDELIER_Y, CHANDELIER_Z, CHANDELIER_TEST_FRAMES);
    } else {
        spot = &spots[target];
        parkShow_aimTestHit(spot->middle.x, 1.4f, spot->middle.z, SPOT_TEST_FRAMES);
    }
}
#else
void magicHouse_aimTestHit(void) {
}
#endif
