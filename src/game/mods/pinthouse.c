#include "game/mods/pinthouse.h"
#include "C3/actor.h"
#include "C3/control.h"
#include "C3/geoPalette.h"
#include "Dolphin/stl.h"
#include "HugeAnimStruct.h"
#include "game/fielding/fielder_types.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "game/stadium/sta_c0.h"
#include "game/stadium/stadium_framework.h"
#include "main/mods/new_parks.h"
#include "main/system/memory_stack.h"
#include "string.h"

#define COASTER_X -2.0f
#define COASTER_Z 74.0f
#define COASTER_RADIUS 9.0f
#define COASTER_TURN 0.3f // degrees a frame: a turn takes 20 seconds
#define COASTER_PUSH (COASTER_TURN * 0.0174532925f)

#define MONSTER_END_X -29.0f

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
