// The matrix, vector and quaternion functions of the GameCube's SDK that are written in its own vector instructions,
// in plain C for the 3DS's processor, which has none.
#include "Dolphin/mtx.h"

#define ROOT(x) __builtin_sqrtf(x)

extern f32 sinf(f32);
extern f32 cosf(f32);

void PSVECAdd(const Vec* a, const Vec* b, Vec* out) {
    f32 x = a->x + b->x, y = a->y + b->y, z = a->z + b->z;
    out->x = x, out->y = y, out->z = z;
}

void PSVECSubtract(const Vec* a, const Vec* b, Vec* out) {
    f32 x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;
    out->x = x, out->y = y, out->z = z;
}

void PSVECScale(const Vec* in, f32 by, Vec* out) {
    f32 x = in->x * by, y = in->y * by, z = in->z * by;
    out->x = x, out->y = y, out->z = z;
}

f32 PSVECDotProduct(const Vec* a, const Vec* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

f32 PSVECMag(const Vec* v) {
    return ROOT(v->x * v->x + v->y * v->y + v->z * v->z);
}

void PSVECNormalize(const Vec* in, Vec* out) {
    f32 by = 1.0f / ROOT(in->x * in->x + in->y * in->y + in->z * in->z);
    PSVECScale(in, by, out);
}

void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* out) {
    f32 x = a->y * b->z - a->z * b->y, y = a->z * b->x - a->x * b->z, z = a->x * b->y - a->y * b->x;
    out->x = x, out->y = y, out->z = z;
}

f32 PSVECSquareDistance(const Vec* a, const Vec* b) {
    f32 x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;
    return x * x + y * y + z * z;
}

f32 PSVECDistance(const Vec* a, const Vec* b) {
    return ROOT(PSVECSquareDistance(a, b));
}

void PSMTXIdentity(Mtx m) {
    f32 one = 1.0f, zero = 0.0f;

    m[0][0] = one, m[0][1] = zero, m[0][2] = zero, m[0][3] = zero;
    m[1][0] = zero, m[1][1] = one, m[1][2] = zero, m[1][3] = zero;
    m[2][0] = zero, m[2][1] = zero, m[2][2] = one, m[2][3] = zero;
}

void PSMTXCopy(const Mtx from, Mtx to) {
    if (from != to) {
        __builtin_memcpy(to, from, sizeof(Mtx));
    }
}

void PSMTXConcat(const Mtx a, const Mtx b, Mtx out) { // all of b is read before the first write, as out may be a or b
    f32 b00 = b[0][0], b01 = b[0][1], b02 = b[0][2], b03 = b[0][3];
    f32 b10 = b[1][0], b11 = b[1][1], b12 = b[1][2], b13 = b[1][3];
    f32 b20 = b[2][0], b21 = b[2][1], b22 = b[2][2], b23 = b[2][3];

#define ROW(i) { \
        f32 x = a[i][0], y = a[i][1], z = a[i][2], w = a[i][3]; \
        out[i][0] = x * b00 + y * b10 + z * b20; \
        out[i][1] = x * b01 + y * b11 + z * b21; \
        out[i][2] = x * b02 + y * b12 + z * b22; \
        out[i][3] = x * b03 + y * b13 + z * b23 + w; \
    }
    ROW(0)
    ROW(1)
    ROW(2)
#undef ROW
}

void PSMTXTranspose(const Mtx in, Mtx out) {
    Mtx result;
    int i, j;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            result[i][j] = in[j][i];
        }
        result[i][3] = 0.0f;
    }
    PSMTXCopy(result, out);
}

u32 PSMTXInverse(const Mtx m, Mtx out) {
    Mtx r;
    f32 a = m[1][1] * m[2][2] - m[1][2] * m[2][1];
    f32 b = m[1][2] * m[2][0] - m[1][0] * m[2][2];
    f32 c = m[1][0] * m[2][1] - m[1][1] * m[2][0];
    f32 size = m[0][0] * a + m[0][1] * b + m[0][2] * c;
    int i;

    if (size == 0.0f) {
        return 0;
    }
    size = 1.0f / size;
    r[0][0] = a * size;
    r[1][0] = b * size;
    r[2][0] = c * size;
    r[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * size;
    r[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * size;
    r[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * size;
    r[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * size;
    r[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * size;
    r[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * size;
    for (i = 0; i < 3; i++) {
        r[i][3] = -(r[i][0] * m[0][3] + r[i][1] * m[1][3] + r[i][2] * m[2][3]);
    }
    PSMTXCopy(r, out);
    return 1;
}

void PSMTXMultVec(const Mtx m, const Vec* in, Vec* out) {
    f32 x = in->x, y = in->y, z = in->z;
    out->x = m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3];
    out->y = m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3];
    out->z = m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3];
}

void PSMTXMultVecArray(const Mtx m, const Vec* in, Vec* out, u32 count) {
    while (count-- != 0) {
        PSMTXMultVec(m, in++, out++);
    }
}

void PSMTXMultVecSR(const Mtx m, const Vec* in, Vec* out) {
    f32 x = in->x, y = in->y, z = in->z;
    out->x = m[0][0] * x + m[0][1] * y + m[0][2] * z;
    out->y = m[1][0] * x + m[1][1] * y + m[1][2] * z;
    out->z = m[2][0] * x + m[2][1] * y + m[2][2] * z;
}

void PSMTXQuat(Mtx m, const Quaternion* q) {
    f32 x = q->x, y = q->y, z = q->z, w = q->w;
    f32 s = 2.0f / (x * x + y * y + z * z + w * w);
    f32 xs = x * s, ys = y * s, zs = z * s;
    f32 wx = w * xs, wy = w * ys, wz = w * zs, xx = x * xs, xy = x * ys, xz = x * zs, yy = y * ys, yz = y * zs, zz = z * zs;
    m[0][0] = 1.0f - (yy + zz), m[0][1] = xy - wz, m[0][2] = xz + wy, m[0][3] = 0.0f;
    m[1][0] = xy + wz, m[1][1] = 1.0f - (xx + zz), m[1][2] = yz - wx, m[1][3] = 0.0f;
    m[2][0] = xz - wy, m[2][1] = yz + wx, m[2][2] = 1.0f - (xx + yy), m[2][3] = 0.0f;
}

void PSMTXRotTrig(Mtx m, char axis, f32 s, f32 c) {
    PSMTXIdentity(m);
    switch (axis | 0x20) {
    case 'x':
        m[1][1] = c, m[1][2] = -s, m[2][1] = s, m[2][2] = c;
        break;
    case 'y':
        m[0][0] = c, m[0][2] = s, m[2][0] = -s, m[2][2] = c;
        break;
    case 'z':
        m[0][0] = c, m[0][1] = -s, m[1][0] = s, m[1][1] = c;
        break;
    }
}

void PSMTXRotRad(Mtx m, char axis, f32 angle) {
    PSMTXRotTrig(m, axis, sinf(angle), cosf(angle));
}

void PSMTXRotAxisRad(Mtx m, const Vec* axis, f32 angle) {
    Vec v;
    f32 s = sinf(angle), c = cosf(angle), t = 1.0f - c;

    PSVECNormalize(axis, &v);
    m[0][0] = t * v.x * v.x + c, m[0][1] = t * v.x * v.y - s * v.z, m[0][2] = t * v.x * v.z + s * v.y, m[0][3] = 0.0f;
    m[1][0] = t * v.x * v.y + s * v.z, m[1][1] = t * v.y * v.y + c, m[1][2] = t * v.y * v.z - s * v.x, m[1][3] = 0.0f;
    m[2][0] = t * v.x * v.z - s * v.y, m[2][1] = t * v.y * v.z + s * v.x, m[2][2] = t * v.z * v.z + c, m[2][3] = 0.0f;
}

void PSMTXTrans(Mtx m, f32 x, f32 y, f32 z) {
    PSMTXIdentity(m);
    m[0][3] = x, m[1][3] = y, m[2][3] = z;
}

void PSMTXTransApply(const Mtx in, Mtx out, f32 x, f32 y, f32 z) {
    PSMTXCopy(in, out);
    out[0][3] += x, out[1][3] += y, out[2][3] += z;
}

void PSMTXScale(Mtx m, f32 x, f32 y, f32 z) {
    PSMTXIdentity(m);
    m[0][0] = x, m[1][1] = y, m[2][2] = z;
}

void PSMTXScaleApply(const Mtx in, Mtx out, f32 x, f32 y, f32 z) {
    int i;
    for (i = 0; i < 4; i++) {
        out[0][i] = in[0][i] * x, out[1][i] = in[1][i] * y, out[2][i] = in[2][i] * z;
    }
}

void PSMTX44Identity(Mtx44 m) {
    int i;
    for (i = 0; i < 16; i++) {
        m[0][i] = i % 5 ? 0.0f : 1.0f;
    }
}

void PSMTX44Copy(const Mtx44 from, Mtx44 to) {
    if (from != to) {
        __builtin_memcpy(to, from, sizeof(Mtx44));
    }
}

void PSMTX44Concat(const Mtx44 a, const Mtx44 b, Mtx44 out) {
    Mtx44 result;
    int i, j;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            result[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
        }
    }
    PSMTX44Copy(result, out);
}

void PSMTX44MultVec(const Mtx44 m, const Vec* in, Vec* out) {
    f32 x = in->x, y = in->y, z = in->z;
    f32 w = 1.0f / (m[3][0] * x + m[3][1] * y + m[3][2] * z + m[3][3]);
    out->x = (m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3]) * w;
    out->y = (m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3]) * w;
    out->z = (m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3]) * w;
}

void PSMTX44MultVecArray(const Mtx44 m, const Vec* in, Vec* out, u32 count) {
    while (count-- != 0) {
        PSMTX44MultVec(m, in++, out++);
    }
}

void PSMTX44RotRad(Mtx44 m, char axis, f32 angle) {
    Mtx small;
    PSMTXRotRad(small, axis, angle);
    PSMTX44Identity(m);
    __builtin_memcpy(m, small, sizeof(small));
}

void PSQUATAdd(const Quaternion* a, const Quaternion* b, Quaternion* out) {
    out->x = a->x + b->x, out->y = a->y + b->y, out->z = a->z + b->z, out->w = a->w + b->w;
}

void PSQUATScale(const Quaternion* in, f32 by, Quaternion* out) {
    out->x = in->x * by, out->y = in->y * by, out->z = in->z * by, out->w = in->w * by;
}

f32 PSQUATDotProduct(const Quaternion* a, const Quaternion* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
}

void PSQUATMultiply(const Quaternion* a, const Quaternion* b, Quaternion* out) {
    f32 x = a->w * b->x + a->x * b->w + a->y * b->z - a->z * b->y;
    f32 y = a->w * b->y + a->y * b->w + a->z * b->x - a->x * b->z;
    f32 z = a->w * b->z + a->z * b->w + a->x * b->y - a->y * b->x;
    f32 w = a->w * b->w - a->x * b->x - a->y * b->y - a->z * b->z;
    out->x = x, out->y = y, out->z = z, out->w = w;
}

void PSQUATNormalize(const Quaternion* in, Quaternion* out) {
    f32 size = PSQUATDotProduct(in, in);
    if (size >= 0.00001f) {
        PSQUATScale(in, 1.0f / ROOT(size), out);
    } else {
        PSQUATScale(in, 0.0f, out);
    }
}
