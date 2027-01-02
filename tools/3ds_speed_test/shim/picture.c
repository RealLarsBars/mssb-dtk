// The GameCube draws every step. A 3DS would draw every second one, so the steps between do without the work that only
// shows. prepare.py leaves the same out of the game's own files.
#include "C3/charPipeline.h"
#include "C3/actor/act.h"
#include "C3/control/frustum.h"
#include "stl/math.h"
#include "game/replay/replay_inputs.h"
#include "host.h"

void ACTBuildMatricesNow(Actor* actor);
void AnimateActorBonesNow(void* actor);
int ACTGetVisibilityNow(s32 view, Actor* actor, Mtx camera);
void applyMorphTrackNow(void* actor, void* set, void* track, s32 slot);
void morphPairs(s16* to, const s16* a, const s16* b, int pairs, u32 shares);
void DOSetWorldMatrix(struct DODisplayObj* object, MtxPtr m);

#define ANIM_TYPE_MTX (1 << 4) // as in animPipe.c

int noPicture;

// ---- The bones. Most models' bones are only drawn, so how they are posed and where they are is left until something
// asks for it. Most are never asked for before the next step poses them anew. Who asks for one bone's place gets that bone
// and those above it, not the whole body.
#define MOST_BONES 256
typedef struct Late {
    Actor* actor;
    sBone** bones; // to notice that the model is gone
    int step, shown, files;
    BOOL pose, build, hasWorld;
    BOOL isStarted; // some bones have their places, so the rest get theirs in the same way
    BOOL isShown; // all is done, but some bones only for the picture
    u32 posed[MOST_BONES / 32], built[MOST_BONES / 32];
    u32 rough[MOST_BONES / 32]; // posed for the picture only: the play gets better ones if it asks
    Mtx world;
} Late;
static Late late[64];
static int lateCount, lastFound;
int stepNumber;
int posesAreLate; // ANIMTick then only moves the time on
int posesOnlyShow; // the pose is for a picture, so it may be off by 2 in 100,000

#define HAS(bits, i) ((bits)[(i) >> 5] >> ((i) & 31) & 1)
#define SET(bits, i) ((bits)[(i) >> 5] |= 1u << ((i) & 31))

static inline Late* find(Actor* actor) {
    int i;

    if (lastFound < lateCount && late[lastFound].actor == actor) {
        return &late[lastFound];
    }
    for (i = 0; i < lateCount; i++) {
        if (late[i].actor == actor) {
            lastFound = i;
            return &late[i];
        }
    }
    return NULL;
}

static inline void clearBits(u32* bits) {
    int i;

    for (i = 0; i < MOST_BONES / 32; i++) {
        bits[i] = 0;
    }
}

// ---- Someone small, far from the camera, keeps the last picture's pose for every second one. Where they are is drawn apart
// from the pose, so they still move in each picture. The play asks for its own bones, so nothing changes there.
#ifndef SMALL
#define SMALL 30.0f // how tall, in the 3DS's points
#endif
#define SMALL_IN_PLAY 16.0f // with the ball in play everybody looks at a fielder, and 15 poses a second would show
typedef struct Far {
    Actor* actor;
    sBone** bones;
    int posed;  // the step of its last picture with a new pose
    int step;   // in which it was last asked about
    int turn;   // they take turns, so that each picture has about as much to do
    BOOL isResting;
} Far;
static Far fars[32];
static int farCount;
extern Frustum cullFrustums[];

static Far* farOf(const Actor* actor) { // NULL: it was never small
    int i;

    for (i = 0; i < farCount; i++) {
        if (fars[i].actor == actor) return fars[i].bones == actor->boneArray ? &fars[i] : NULL;
    }
    return NULL;
}

static void decideRest(s32 view, Actor* actor, Mtx camera) {
    f32 distance = -camera[2][3], small = g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL ? SMALL_IN_PLAY : SMALL;
    BOOL isSmall = actor->skinObject != NULL && distance > 1.0f
                   && (actor->skinObject->maxY - actor->skinObject->minY) * cullFrustums[view].proj[1][1] * 120.0f < small * distance;
    Far* far = farOf(actor);

    if (far == NULL) {
        static int turns;
        int i;

        if (!isSmall) return;
        for (i = 0; i < farCount && fars[i].actor != actor && stepNumber - fars[i].step < 60; i++) {}
        if (i == ARRAY_COUNT(fars)) return;
        if (i == farCount) farCount++;
        far = &fars[i];
        far->actor = actor, far->bones = actor->boneArray, far->posed = -100, far->turn = turns++, far->step = 0, far->isResting = FALSE;
    }
    if (far->step == stepNumber) { // seen from a second camera: a close one decides
        if (!isSmall && far->isResting) far->isResting = FALSE, far->posed = stepNumber;
        return;
    }
    far->step = stepNumber;
    far->isResting = isSmall && ((stepNumber >> 1) + far->turn & 1) && stepNumber - far->posed <= 2;
    if (!far->isResting) far->posed = stepNumber;
}
int isResting(void* actor) {
    const Far* far = farOf(actor);

    return far != NULL && far->isResting && far->step == stepNumber;
}

static Late* add(Actor* actor) { // NULL if there is no room
    Late* it = find(actor);

    if (it == NULL && lateCount < ARRAY_COUNT(late) && actor->totalBones <= MOST_BONES) {
        it = &late[lateCount++];
        it->actor = actor;
        it->pose = it->build = FALSE;
        clearBits(it->rough);
    }
    if (it != NULL) {
        it->bones = actor->boneArray;
        it->step = stepNumber;
        it->files = filesRead;
        it->hasWorld = it->isStarted = it->isShown = FALSE;
        clearBits(it->built);
    }
    return it;
}

static inline BOOL isGoodEnough(const Late* it, int i) { return posesOnlyShow || !HAS(it->rough, i); }

static void poseBone(Late* it, int i) {
    Actor* actor = it->actor;
    struct ANIMPipe* pipe = actor->boneArray[i]->animPipe;

    SET(it->posed, i);
    if (posesOnlyShow) {
        SET(it->rough, i);
    } else {
        it->rough[i >> 5] &= ~(1u << (i & 31));
    }
    if (pipe != NULL && pipe->currentTrack != NULL && !(pipe->currentTrack->animType & ANIM_TYPE_MTX)) {
        f32 next = pipe->time;

        pipe->time = pipe->unk04; // the time it had
        ANIMTick(pipe, actor->blendScale);
        pipe->time = next;
    }
}

static void poseAll(Late* it) {
    int i;

    it->pose = FALSE;
    for (i = 0; i < it->actor->totalBones; i++) {
        if (!HAS(it->posed, i) || !isGoodEnough(it, i)) {
            poseBone(it, i);
        }
    }
}

// Not while a body goes over from one animation to another, which changes the poses themselves, and not in a mirror.
static inline BOOL isSimple(const Late* it) {
    const Actor* actor = it->actor;

    return it->isStarted || (actor->blendWeight >= 1.0f && actor->mirrorBoneMap == NULL);
}

static inline int indexOf(const Actor* actor, const sBone* bone) { return (Mtx*)bone->forwardMtx - (Mtx*)actor->forwardMtxArray; }

// ACTBuildMatricesNow for one bone of a simple body
static void placeBone(Late* it, int i) {
    Actor* actor = it->actor;
    sBone* bone = actor->boneArray[i];
    sBone* parent = (sBone*)bone->branch.Parent;
    MtxPtr from;
    Mtx local, own;

    if (HAS(it->built, i) && isGoodEnough(it, i)) {
        return;
    }
    SET(it->built, i);
    it->isStarted = TRUE;
    if (bone->inheritanceFlag == 1 && parent != NULL) {
        placeBone(it, indexOf(actor, parent));
        from = parent->forwardMtx;
    } else {
        if (!it->hasWorld) {
            it->hasWorld = TRUE;
            CTRLBuildMatrix(&actor->worldControl, it->world);
        }
        from = it->world;
    }
    if (it->pose && (!HAS(it->posed, i) || !isGoodEnough(it, i))) {
        poseBone(it, i);
    }
    if (bone->blendFlags & BONE_BLEND_SNAP_ACTIVE) {
        if (bone->blendFlags & BONE_BLEND_SNAP_X) {
            bone->blendFromCtrl.controlParams.srt.t.x = bone->animationCtrl.controlParams.srt.t.x;
        }
        if (bone->blendFlags & BONE_BLEND_SNAP_Y) {
            bone->blendFromCtrl.controlParams.srt.t.y = bone->animationCtrl.controlParams.srt.t.y;
        }
        if (bone->blendFlags & BONE_BLEND_SNAP_Z) {
            bone->blendFromCtrl.controlParams.srt.t.z = bone->animationCtrl.controlParams.srt.t.z;
        }
    }
    if (bone->animationCtrl.type != 0) {
        CTRLBuildMatrix(&bone->animationCtrl, local);
        if (bone->animPipe->replaceHierarchyCtrl == 0) {
            CTRLBuildMatrix(&bone->orientationCtrl, own);
            PSMTXConcat(own, local, local);
        }
    } else {
        CTRLBuildMatrix(&bone->orientationCtrl, local);
    }
    PSMTXConcat(from, local, bone->forwardMtx);
}

static void finish(Late* it) {
    Actor* actor = it->actor;
    BOOL isRough = posesOnlyShow;
    int i;

    if (it->isShown && isRough) {
        return;
    }
    if (it->build && isSimple(it)) {
        for (i = 0; i < actor->totalBones; i++) {
            sBone* bone = actor->boneArray[i];

            placeBone(it, i);
            if (bone->dispObj != NULL) {
                DOSetWorldMatrix(bone->dispObj, bone->forwardMtx);
            }
            if (actor->skinObject != NULL) {
                PSMTXConcat(bone->forwardMtx, bone->orientationInvMtx, bone->skinMtx);
            }
        }
        if (isRough && it->pose) {
            it->isShown = TRUE;
            it->shown = stepNumber;
            return;
        }
    } else {
        posesOnlyShow = FALSE;
        if (it->pose) {
            poseAll(it);
        }
        if (it->build) {
            ACTBuildMatricesNow(actor);
        }
        posesOnlyShow = isRough;
    }
    *it = late[--lateCount];
}

void AnimateActorBones(void* actor) {
    Late* it = add(actor);

    if (it != NULL) {
        it->pose = TRUE;
        it->build = FALSE;
        clearBits(it->posed);
        clearBits(it->rough);
    }
    posesAreLate = it != NULL;
    AnimateActorBonesNow(actor);
    posesAreLate = FALSE;
}

void poseLateBones(void* actor) {
    Late* it = lateCount != 0 ? find(actor) : NULL;

    if (it != NULL && it->pose) {
        poseAll(it);
    }
}

void poseLateChain(void* actor, int i) { // a bone and those above it
    Late* it = lateCount != 0 ? find(actor) : NULL;
    sBone* bone;

    if (it == NULL || !it->pose) {
        return;
    }
    if (it->actor->mirrorBoneMap != NULL) {
        poseAll(it);
        return;
    }
    for (bone = it->bones[i]; bone != NULL; bone = (sBone*)bone->branch.Parent) {
        i = indexOf(actor, bone);
        if (!HAS(it->posed, i) || !isGoodEnough(it, i)) {
            poseBone(it, i);
        }
    }
}

void buildLateMatrices(void* actor) {
    Late* it = lateCount != 0 ? find(actor) : NULL;

    if (it != NULL) {
        finish(it);
    }
}

// An effect is posed while it is drawn, after all others are done. Without this it would show as it ended the last time.
void showLateMatrices(void* actor) {
    Late* it = lateCount != 0 ? find(actor) : NULL;

    if (it != NULL && !isResting(actor)) {
        posesOnlyShow = TRUE;
        finish(it);
        posesOnlyShow = FALSE;
    }
}

void buildAllLateMatrices(void) { // before drawing
    int i;

    posesOnlyShow = TRUE;
    for (i = lateCount - 1; i >= 0; i--) {
        if ((late[i].step != stepNumber && late[i].files != filesRead) || late[i].actor->boneArray != late[i].bones) {
            late[i] = late[--lateCount]; // it may be gone
        } else if (isResting(late[i].actor)) {
            continue;
        } else if (late[i].isShown && late[i].shown != stepNumber) { // not animated since the last picture
            posesOnlyShow = FALSE;
            finish(&late[i]);
            posesOnlyShow = TRUE;
        } else if (late[i].actor->skinObject == NULL || late[i].actor->drawFlags & ACT_DRAW_ANY_VIEW(ACT_DRAW_VISIBILITY_MASK)) {
            finish(&late[i]);
        }
    }
    posesOnlyShow = FALSE;
}

void ACTBuildMatrices(Actor* actor) {
    Late* it = add(actor);

    if (it == NULL) {
        ACTBuildMatricesNow(actor);
        return;
    }
    it->build = TRUE;
}

static void buildForBone(Actor* actor, u16 bone) {
    Late* it = lateCount != 0 ? find(actor) : NULL;

    if (it == NULL) {
        return;
    }
    if (it->build && isSimple(it) && bone < actor->totalBones) {
        placeBone(it, bone);
    } else {
        finish(it);
    }
}

void ACTGetBonePosition(void* actor, u16 bone, Vec* out) {
    Mtx* places;

    buildForBone(actor, bone);
    places = (Mtx*)((Actor*)actor)->forwardMtxArray;
    out->x = places[bone][0][3], out->y = places[bone][1][3], out->z = places[bone][2][3];
}

void ACTGetBoneMtx(Actor* actor, u16 bone, Mtx out) {
    buildForBone(actor, bone);
    PSMTXCopy(((Mtx*)actor->forwardMtxArray)[bone], out);
}

// A player who isn't in the picture needs only the bones up to the one that says so.
static void buildBounds(Late* it) {
    Actor* actor = it->actor;
    Mtx place;

    if (actor->skinObject == NULL || !isSimple(it)) {
        finish(it);
    } else if (it->build) {
        placeBone(it, actor->boundsBone);
    } else {
        poseLateChain(actor, actor->boundsBone);
        CTRLBuildMatrix(&actor->worldControl, place);
        ACTBuildBoneChainMatrices(actor, actor->boneArray[actor->boundsBone], place);
    }
}

int ACTGetVisibility(s32 view, Actor* actor, Mtx camera) {
    Late* it;

    if (noPicture) {
        return actor->drawFlags >> (view * 3) & ACT_DRAW_VISIBILITY_MASK;
    }
    decideRest(view, actor, camera);
    it = lateCount != 0 ? find(actor) : NULL;
    if (it != NULL && !it->isShown) {
        int seen;

        posesOnlyShow = TRUE;
        buildBounds(it);
        seen = ACTGetVisibilityNow(view, actor, camera);
        if (seen != 0 && !isResting(actor)) {
            buildLateMatrices(actor);
        }
        posesOnlyShow = FALSE;
        if (seen == 0) {
            return 0;
        }
    }
    return ACTGetVisibilityNow(view, actor, camera);
}

void applyMorphTrack(void* actor, void* set, void* track, s32 slot) {
    if (!noPicture) {
        applyMorphTrackNow(actor, set, track, slot);
    }
}

// ---- A bone's own matrix. libs/C3 multiplies five matrices, most of which change nothing.
#define RADIANS 0.0174532925f

static void turnByAngles(const Quaternion* angles, Mtx a) {
    f32 s, c, temp;

    PSMTXIdentity(a);
    if (angles->x != 0.0f) {
        s = sin(RADIANS * angles->x), c = cos(RADIANS * angles->x);
        a[1][1] = c, a[1][2] = -s, a[2][1] = s, a[2][2] = c;
    }
    if (angles->y != 0.0f) {
        s = sin(RADIANS * angles->y), c = cos(RADIANS * angles->y);
        a[0][0] = c, a[0][1] = a[2][1] * s, a[0][2] = a[2][2] * s;
        a[2][0] = -s, a[2][1] *= c, a[2][2] *= c;
    }
    if (angles->z != 0.0f) {
        s = sin(RADIANS * angles->z), c = cos(RADIANS * angles->z);
        a[1][0] = a[0][0] * s, a[0][0] *= c;
        temp = a[1][1];
        a[1][1] = a[0][1] * s + a[1][1] * c, a[0][1] = a[0][1] * c - temp * s;
        a[1][2] = a[0][2] * s + a[1][2] * c, a[0][2] = a[0][2] * c; // libs/C3 takes a zero for what should be subtracted
    }
}

void CTRLBuildMatrix(Control* control, Mtx m) {
    const Srt* srt = &control->controlParams.srt;
    u8 type = control->type;
    int i;

    if (type & CTRL_MTX) {
        PSMTXCopy(control->controlParams.m, m);
        return;
    }
    if (type & CTRL_ROT_QUAT) {
        PSMTXQuat(m, &srt->r);
    } else if (type & CTRL_ROT_EULER) {
        turnByAngles(&srt->r, m);
    } else {
        PSMTXIdentity(m);
    }
    if (type & CTRL_TRANS) {
        m[0][3] = srt->t.x, m[1][3] = srt->t.y, m[2][3] = srt->t.z;
    }
    if (type & CTRL_SCALE) {
        if (type & CTRL_SCALE_QUAT) {
            Mtx turned, back, scale;

            PSMTXIdentity(back);
            PSMTXQuat(turned, &control->controlParams.q);
            PSMTXInverse(turned, back);
            PSMTXScale(scale, srt->s.x, srt->s.y, srt->s.z);
            PSMTXConcat(scale, back, back);
            PSMTXConcat(turned, back, back);
            PSMTXConcat(m, back, m);
            return;
        }
        for (i = 0; i < 3; i++) {
            m[i][0] *= srt->s.x, m[i][1] *= srt->s.y, m[i][2] *= srt->s.z;
        }
    }
}

// Peach Garden's fountain: moves each column of a 128 by 128 texture down by one, the last point to the top. The texture
// has tiles of 4 by 4 points of 2 bytes, and the first byte is the one that moves.
#define MOVING 0xFF00FF00
void scrollNoise(signed char* texture) {
    int column, tile, row;

    for (column = 0; column < 32 * 2; column++) {
        u32* word = (u32*)texture + (column / 2 * 8 + column % 2);
        u32 above = word[31 * 256 + 6];

        for (tile = 0; tile < 32; tile++, word += 256) {
            for (row = 0; row < 8; row += 2) {
                u32 old = word[row];

                word[row] = (old & ~MOVING) | (above & MOVING);
                above = old;
            }
        }
    }
}

// The blends of applyMorphTrack, between the same points of two shapes; fast.S has morphHalves
void morphBytes(u8* to, const void* a, const void* b, int count, const int* shares, int bias) {
    const u8 *from = a, *other = b;
    int first = shares[0], second = shares[1];

    for (bias <<= 24; count > 0; count--) {
        *to++ = (first * *from++ + second * *other++ + bias) / 0x1000000;
    }
}
void morphHalves(s16* to, const void* a, const void* b, int count, const int* shares, int bias) {
    const s16 *from = a, *other = b;

    // two at a time, with shares out of 16384
    if (count >= 2) {
        morphPairs(to, from, other, count >> 1, (shares[0] + 2) >> 2 << 16 | (shares[1] + 2) >> 2);
    }
    if (count & 1) {
        count--;
        to[count] = (shares[0] * from[count] + shares[1] * other[count] + (bias << 16)) / 0x10000;
    }
}
