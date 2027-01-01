// The GameCube draws every step. A 3DS would draw every second one, so the steps between do without the work that only
// shows. prepare.py leaves the same out of the game's own files.
#include "C3/charPipeline.h"
#include "C3/actor/act.h"
#include "stl/math.h"
#include "host.h"

void ACTBuildMatricesNow(Actor* actor);
void AnimateActorBonesNow(void* actor);
int ACTGetVisibilityNow(s32 view, Actor* actor, Mtx camera);
void applyMorphTrackNow(void* actor, void* set, void* track, s32 slot);

#define ANIM_TYPE_MTX (1 << 4) // as in animPipe.c

int noPicture;

// ---- The bones. Most models' bones are only drawn, so how they are posed and where they are is left until something
// asks for it. Most are never asked for before the next step poses them anew.
typedef struct Late {
    Actor* actor;
    sBone** bones; // to notice that the model is gone
    int step, files;
    BOOL pose, build;
} Late;
static Late late[64];
static int lateCount;
int stepNumber;
int posesAreLate; // ANIMTick then only moves the time on

static Late* find(Actor* actor) {
    int i;

    for (i = 0; i < lateCount; i++) {
        if (late[i].actor == actor) {
            return &late[i];
        }
    }
    return NULL;
}

static Late* add(Actor* actor) { // NULL if there is no room
    Late* it = find(actor);

    if (it == NULL && lateCount < ARRAY_COUNT(late)) {
        it = &late[lateCount++];
        it->actor = actor;
        it->pose = it->build = FALSE;
    }
    if (it != NULL) {
        it->bones = actor->boneArray;
        it->step = stepNumber;
        it->files = filesRead;
    }
    return it;
}

static void pose(Actor* actor) {
    int i;

    for (i = 0; i < actor->totalBones; i++) {
        struct ANIMPipe* pipe = actor->boneArray[i]->animPipe;

        if (pipe != NULL && pipe->currentTrack != NULL && !(pipe->currentTrack->animType & ANIM_TYPE_MTX)) {
            f32 next = pipe->time;

            pipe->time = pipe->unk04; // the time it had
            ANIMTick(pipe, actor->blendScale);
            pipe->time = next;
        }
    }
}

static void finish(Late* it) {
    Late what = *it;

    *it = late[--lateCount];
    if (what.pose) {
        pose(what.actor);
    }
    if (what.build) {
        ACTBuildMatricesNow(what.actor);
    }
}

void AnimateActorBones(void* actor) {
    Late* it = add(actor);

    if (it != NULL) {
        it->pose = TRUE;
        it->build = FALSE;
    }
    posesAreLate = it != NULL;
    AnimateActorBonesNow(actor);
    posesAreLate = FALSE;
}

void poseLateBones(void* actor) {
    Late* it = lateCount != 0 ? find(actor) : NULL;

    if (it != NULL && it->pose) {
        it->pose = FALSE;
        pose(actor);
    }
}

void buildLateMatrices(void* actor) {
    Late* it = lateCount != 0 ? find(actor) : NULL;

    if (it != NULL) {
        finish(it);
    }
}

void buildAllLateMatrices(void) { // before drawing
    int i;

    for (i = lateCount - 1; i >= 0; i--) {
        if ((late[i].step != stepNumber && late[i].files != filesRead) || late[i].actor->boneArray != late[i].bones) {
            late[i] = late[--lateCount]; // it may be gone
        } else if (late[i].actor->skinObject == NULL || late[i].actor->drawFlags & ACT_DRAW_ANY_VIEW(ACT_DRAW_VISIBILITY_MASK)) {
            finish(&late[i]);
        }
    }
}

void ACTBuildMatrices(Actor* actor) {
    Late* it = add(actor);

    if (it == NULL) {
        ACTBuildMatricesNow(actor);
        return;
    }
    it->build = TRUE;
}

void ACTGetBonePosition(void* actor, u16 bone, Vec* out) {
    Mtx* places;

    buildLateMatrices(actor);
    places = (Mtx*)((Actor*)actor)->forwardMtxArray;
    out->x = places[bone][0][3], out->y = places[bone][1][3], out->z = places[bone][2][3];
}

void ACTGetBoneMtx(Actor* actor, u16 bone, Mtx out) {
    buildLateMatrices(actor);
    PSMTXCopy(((Mtx*)actor->forwardMtxArray)[bone], out);
}

// A player who isn't in the picture needs only the bones up to the one that says so.
static void buildBounds(Actor* actor) {
    Mtx place;

    if (actor->skinObject == NULL || actor->mirrorBoneMap != NULL || actor->blendWeight < 1.0f) {
        buildLateMatrices(actor);
        return;
    }
    poseLateBones(actor);
    CTRLBuildMatrix(&actor->worldControl, place);
    ACTBuildBoneChainMatrices(actor, actor->boneArray[actor->boundsBone], place);
}

int ACTGetVisibility(s32 view, Actor* actor, Mtx camera) {
    if (noPicture) {
        return actor->drawFlags >> (view * 3) & ACT_DRAW_VISIBILITY_MASK;
    }
    if (lateCount != 0 && find(actor) != NULL) {
        int seen;

        buildBounds(actor);
        seen = ACTGetVisibilityNow(view, actor, camera);
        if (seen == 0) {
            return 0;
        }
        buildLateMatrices(actor);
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
    Mtx a;
    int i;

    if (type & CTRL_MTX) {
        PSMTXCopy(control->controlParams.m, m);
        return;
    }
    if (type & CTRL_ROT_QUAT) {
        PSMTXQuat(a, &srt->r);
    } else if (type & CTRL_ROT_EULER) {
        turnByAngles(&srt->r, a);
    } else {
        PSMTXIdentity(a);
    }
    if (type & CTRL_TRANS) {
        a[0][3] = srt->t.x, a[1][3] = srt->t.y, a[2][3] = srt->t.z;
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
            PSMTXConcat(a, back, m);
            return;
        }
        for (i = 0; i < 3; i++) {
            a[i][0] *= srt->s.x, a[i][1] *= srt->s.y, a[i][2] *= srt->s.z;
        }
    }
    PSMTXCopy(a, m);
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

// The blends of applyMorphTrack, between the same points of two shapes
void morphBytes(u8* to, const void* a, const void* b, int count, const int* shares, int bias) {
    const u8 *from = a, *other = b;
    int first = shares[0], second = shares[1];

    for (bias <<= 24; count > 0; count--) {
        *to++ = (first * *from++ + second * *other++ + bias) / 0x1000000;
    }
}
void morphHalves(s16* to, const void* a, const void* b, int count, const int* shares, int bias) {
    const s16 *from = a, *other = b;
    int first = shares[0], second = shares[1];

    for (bias <<= 16; count > 0; count--) {
        *to++ = (first * *from++ + second * *other++ + bias) / 0x10000;
    }
}
