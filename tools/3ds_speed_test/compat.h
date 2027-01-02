#define __declspec(x)
struct _CastleLightningDraw; struct _HazardParticle; struct _HazardParticleGroup; struct _StadiumObject; struct UIKeyframe; struct SND_FVECTOR; struct _CastleObj; struct _YoshiPlantObj; struct ANIMAnimTrack;
#define __fabs __builtin_fabs
#define __abs __builtin_abs
#define __cntlzw(x) ((x) ? __builtin_clz(x) : 32)
// Used without a declaration in some files
void* memcpy(void*, const void*, unsigned long);
void* memset(void*, int, unsigned long);
typedef unsigned short Loose_u16 __attribute__((aligned(1)));
typedef unsigned long Loose_u32 __attribute__((aligned(1)));
// A step without a picture, when the game runs at 60 steps and 30 pictures a second (shim/picture.c)
extern int noPicture;
void buildLateMatrices(void* actor);
void showLateMatrices(void* actor);
extern int posesAreLate;
void poseLateBones(void* actor);
void poseLateChain(void* actor, int bone);
int isResting(void* actor);
extern int posesOnlyShow;
void scrollNoise(signed char* texture);
void morphBytes(unsigned char* to, const void* a, const void* b, int count, const int* shares, int bias);
void morphHalves(short* to, const void* a, const void* b, int count, const int* shares, int bias);
// How much of each of two turns makes one between them, without sines: David Eberly, "A Fast and Accurate Algorithm for
// Computing SLERP". cosine is that of the angle between the two and isn't negative.
static inline void quickTurnShares(float cosine, float time, float* first, float* second) {
    static const float u[8] = { 1.0f / 3, 1.0f / 10, 1.0f / 21, 1.0f / 36, 1.0f / 55, 1.0f / 78, 1.0f / 105, 1.85298109240830f / 136 };
    static const float v[8] = { 1.0f / 3, 2.0f / 5, 3.0f / 7, 4.0f / 9, 5.0f / 11, 6.0f / 13, 7.0f / 15, 1.85298109240830f * 8 / 17 };
    float less = cosine - 1.0f, rest = 1.0f - time, tt = time * time, rr = rest * rest, a = 1.0f, b = 1.0f;
    int i;

    for (i = less > -0.01f ? 2 : less > -0.1f ? 4 : 7; i >= 0; i--) {
        a = 1.0f + (u[i] * rr - v[i]) * less * a;
        b = 1.0f + (u[i] * tt - v[i]) * less * b;
    }
    *first = rest * a;
    *second = time * b;
}
