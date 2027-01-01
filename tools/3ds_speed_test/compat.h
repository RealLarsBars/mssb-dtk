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
extern int posesAreLate;
void poseLateBones(void* actor);
void scrollNoise(signed char* texture);
void morphBytes(unsigned char* to, const void* a, const void* b, int count, const int* shares, int bias);
void morphHalves(short* to, const void* a, const void* b, int count, const int* shares, int bias);
