#include "game/mods/replay_contact.h"
#include "game/animation/anim_object.h"
#include "game/ball/ball_types.h"
#include "game/batting/batter_types.h"
#include "game/camera/camera_script.h"
#include "game/camera/camera.h"
#include "game/math/vec_math.h"
#include "game/replay/replay_state.h"
#include "main/model/character_model.h"
#include "main/model/model.h"
#include "HugeAnimStruct.h"
#include "C3/geoPalette.h"
#include "C3/skinning.h"
#include "Dolphin/mtx.h"
#include "math.h"

#define SCRIPT (&g_pCamera->scripts[0])

#define AXES 3
#define BALL_RADIUS 0.16f
#define OUTER_HALF 0.5f
#define BARREL_START 0.4f // part of the way from the hand to the tip of the bat
#define BARREL_END 0.85f
#define POSE_DELAY 2          // the camera sees the pose of a play frame this many frames later
#define MOST_FRAMES_LATE 4    // of the bat
#define BETTER_BY 0.05f       // meters; or else the earlier frame is as good
#define FARTHEST_SPOT 1.2f    // from where the game hits the ball
#define HIGH_ENOUGH 0.6f
#define BLEND_FRAMES 6        // until the ball is back on its real way

typedef struct Bat {
    VecXYZ hand;
    VecXYZ tip;
    f32 radius;
} Bat;

static VecXYZ hitPlace; // where the game hits the ball
static VecXYZ spot;     // the ball touching the bat
static f32 spotDistance;
static BOOL hasSpot;
static int framesLate;
static VecXYZ spotOffset; // of the drawn ball from the real one

static f32 getCoordinate(const PositionData* data, int index) {
    f32 scale = 1.0f / (1 << (data->quantizeInfo & 0xF));

    switch (data->quantizeInfo >> 4) {
        case GX_U8:
            return scale * ((u8*)data->positionArray)[index];
        case GX_S8:
            return scale * ((s8*)data->positionArray)[index];
        case GX_U16:
            return scale * ((u16*)data->positionArray)[index];
        case GX_S16:
            return scale * ((s16*)data->positionArray)[index];
        default:
            return ((f32*)data->positionArray)[index];
    }
}

// The longest side of a hand model, as an axis and a direction. The bat is part of the hand that holds it, which makes that
// model longer than its box says: the box is still the one of the empty hand.
static f32 measureHand(const struct DODisplayObj* hand, int* longAxis, f32* tip) {
    const PositionData* data = hand->positionData;
    const f32* box = &hand->minX;
    f32 most = 0.0f;
    int i, axis;

    for (i = 0; i < data->numPositions; i++) {
        for (axis = 0; axis < AXES; axis++) {
            f32 at = getCoordinate(data, i * data->compCount + axis);
            f32 longer = at < 0.0f ? box[2 * axis] - at : at - box[2 * axis + 1];

            if (longer > most) {
                most = longer;
                *longAxis = axis;
                *tip = at;
            }
        }
    }
    return most;
}

static void moveToField(const AnimObject* batter, const sBone* bone, const f32* local, VecXYZ* place) {
    Vec from;
    Vec to;

    from.x = local[0];
    from.y = local[1];
    from.z = local[2];
    PSMTXMultVec(bone->forwardMtx, &from, &to);
    place->x = batter->pos.x + to.x;
    place->y = -(batter->pos.y + to.y); // models have y down
    place->z = batter->pos.z + to.z;
}

static BOOL findBat(Bat* bat) {
    static const u8 hands[] = { PART_LEFT_HAND, PART_RIGHT_HAND, 0x14, 0x1A, 0x4A, 0x4B, 0x3C, 0x3D };
    AnimObject* batter = (AnimObject*)hugeAnimStruct.objects[ACTOR_SLOT_BATTER];
    Actor* actor;
    const sBone* batBone = NULL;
    const PositionData* data;
    f32 most = 0.0f;
    f32 tip;
    int longAxis;
    f32 low[AXES];
    f32 high[AXES];
    f32 local[AXES];
    int outerCount;
    int i, axis;

    if (batter == NULL) {
        return FALSE;
    }
    actor = getAnimObjectActor((CharacterModel*)batter)->actor;
    for (i = 0; i < ARRAY_COUNT(hands); i++) {
        u16 boneIndex = batter->partBones[hands[i]];
        const sBone* bone = boneIndex != 0xFFFF ? actor->boneArray[boneIndex] : NULL;

        if (bone != NULL && bone->dispObj != NULL) {
            int handAxis;
            f32 handTip;
            f32 longer = measureHand(bone->dispObj, &handAxis, &handTip);

            if (longer > most) {
                most = longer;
                batBone = bone;
                longAxis = handAxis;
                tip = handTip;
            }
        }
    }
    if (batBone == NULL) {
        return FALSE;
    }

    // Where the middle of the outer half is.
    data = batBone->dispObj->positionData;
    for (axis = 0; axis < AXES; axis++) {
        low[axis] = 1000.0f;
        high[axis] = -1000.0f;
        for (i = 0; i < data->numPositions; i++) {
            f32 at = getCoordinate(data, i * data->compCount + axis);

            if (getCoordinate(data, i * data->compCount + longAxis) / tip < OUTER_HALF) {
                continue;
            }
            if (at < low[axis]) {
                low[axis] = at;
            }
            if (at > high[axis]) {
                high[axis] = at;
            }
        }
        local[axis] = 0.5f * (low[axis] + high[axis]);
    }

    // How thick it is, on average: the spikes on Bowser's bat stick out.
    bat->radius = 0.0f;
    outerCount = 0;
    for (i = 0; i < data->numPositions; i++) {
        if (getCoordinate(data, i * data->compCount + longAxis) / tip >= OUTER_HALF) {
            f32 across = getCoordinate(data, i * data->compCount + (longAxis + 1) % AXES) - local[(longAxis + 1) % AXES];
            f32 up = getCoordinate(data, i * data->compCount + (longAxis + 2) % AXES) - local[(longAxis + 2) % AXES];

            bat->radius += dolsqrtf2(across * across + up * up);
            outerCount++;
        }
    }
    bat->radius /= outerCount; // at least the tip counts

    local[longAxis] = 0.0f;
    moveToField(batter, batBone, local, &bat->hand);
    local[longAxis] = tip;
    moveToField(batter, batBone, local, &bat->tip);
    return TRUE;
}

// How far the ball is from the middle of the barrel. `touching` is the place next to it.
static f32 getDistance(const Bat* bat, const VecXYZ* ball, VecXYZ* touching) {
    VecXYZ way;
    VecXYZ off;
    VecXYZ middle;
    f32 lengthSquared;
    f32 part;
    f32 distance;
    f32 length;

    VEC_SUB(&way, &bat->tip, &bat->hand);
    VEC_SUB(&off, ball, &bat->hand);
    lengthSquared = way.x * way.x + way.y * way.y + way.z * way.z;
    part = (off.x * way.x + off.y * way.y + off.z * way.z) / lengthSquared;
    if (part < BARREL_START) {
        part = BARREL_START;
    } else if (part > BARREL_END) {
        part = BARREL_END;
    }
    middle.x = bat->hand.x + part * way.x;
    middle.y = bat->hand.y + part * way.y;
    middle.z = bat->hand.z + part * way.z;
    VEC_SUB(&off, ball, &middle);
    distance = VEC_LENGTH(&off);

    // On the side of the bat that looks to the field, and high enough to be seen over it from behind.
    if (off.z < bat->radius) {
        off.z = bat->radius;
    }
    if (off.y < HIGH_ENOUGH * bat->radius) {
        off.y = HIGH_ENOUGH * bat->radius;
    }
    part = (off.x * way.x + off.y * way.y + off.z * way.z) / lengthSquared;
    off.x -= part * way.x;
    off.y -= part * way.y;
    off.z -= part * way.z;
    length = VEC_LENGTH(&off);
    if (length > 0.001f) {
        VEC_SCALE(&off, &off, (bat->radius + BALL_RADIUS) / length);
    }
    VEC_ADD(touching, &middle, &off);
    return distance;
}

void replayContact_watch(void) {
    int contact = SCRIPT->contactFrame;
    int late = g_Stats.playFrameCounter - contact - POSE_DELAY;
    Bat bat;
    VecXYZ touching;
    f32 distance;

    if (g_Stats.replayInd != 0 || contact == 0) {
        return;
    }
    if (g_Stats.playFrameCounter == contact) {
        VEC_COPY(&hitPlace, &g_Ball.ballPosition);
        hasSpot = FALSE;
        framesLate = 0;
    }
    // The star swings of the captains stop the play for longer, and their balls do what they want.
    if (late < 0 || late > MOST_FRAMES_LATE || g_Batter.captainStarSwingActivated != CAPTAIN_STAR_TYPE_NONE || !findBat(&bat)) {
        return;
    }
    distance = getDistance(&bat, &hitPlace, &touching);
    if ((!hasSpot || distance < spotDistance - BETTER_BY) && VEC_DISTANCE(&touching, &hitPlace) < FARTHEST_SPOT) {
        spot = touching;
        spotDistance = distance;
        framesLate = late;
        hasSpot = TRUE;
    }
}

int replayContact_getFrame(void) {
    return SCRIPT->contactFrame + framesLate;
}

void replayContact_getBall(VecXYZ* place) {
    int after = g_Stats.playFrameCounter - replayContact_getFrame();

    VEC_COPY(place, &g_Ball.ballPosition);
    if (g_Stats.replayInd == 0 || !hasSpot || SCRIPT->contactFrame == 0 || SCRIPT->sceneId != CAM_SCENE_REPLAY_DIRECTED ||
        g_Stats.playFrameCounter < SCRIPT->contactFrame || after >= BLEND_FRAMES) {
        return;
    }
    if (after <= 0) {
        VEC_SUB(&spotOffset, &spot, place);
        VEC_COPY(place, &spot);
    } else {
        f32 left = 1.0f - (f32)after / BLEND_FRAMES;

        place->x += left * spotOffset.x;
        place->y += left * spotOffset.y;
        place->z += left * spotOffset.z;
    }
}
