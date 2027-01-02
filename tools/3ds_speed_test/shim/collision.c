// The ball's way against the stadium's triangles, and boxes against what the camera sees: the same sums as the game's, but
// only as far as each triangle or box needs them.
#include "game/ball/collision_primitives.h"
#include "main/graphics/look_at.h"

typedef struct Flat {
    f32 x, y;
} Flat;

#define ROW(i) (m[i][0] * p->x + m[i][1] * p->y + m[i][2] * p->z + m[i][3])
static inline Flat flatten(const Mtx m, const Vec* p) {
    Flat out = { ROW(0), ROW(1) };
    return out;
}
static inline Vec moved(const Mtx m, const Vec* p, Flat flat) {
    Vec out = { flat.x, flat.y, ROW(2) };
    return out;
}
#define CROSS(a, b) ((a).x * (b).y - (b).x * (a).y)

static BOOL hit(TriangleCollisionStruct* way, Vec a, Vec b, Vec c, u16 type, BOOL isBackwards) {
    Vec first = { b.x - a.x, b.y - a.y, b.z - a.z }, second = { c.x - b.x, c.y - b.y, c.z - b.z }, normal;
    f32 d;

    PSVECCrossProduct(&first, &second, &normal);
    d = -PSVECDotProduct(&normal, &a) / normal.z;
    if (!(d >= 0.0f && way->collisionDistance > d)) {
        return FALSE;
    }
    way->collisionDistance = d;
    way->collisionType = type;
    if (isBackwards) {
        normal.x = -normal.x, normal.y = -normal.y, normal.z = -normal.z;
    }
    way->normal = normal;
    return TRUE;
}

BOOL checkTriangleCollisions(TriangleCollisionStruct* way, TriangleGroup* group) {
    Mtx m;
    BOOL found = FALSE;

    PSMTXCopy(way->mtx1, m);
    for (; group->count != 0;) {
        u32 left = group->count;
        const CollisionTriangle* point = (CollisionTriangle*)group->tris;

        if (!group->isTriangleList) {
            do {
                Flat a = flatten(m, &point[0].trianglePoint), b = flatten(m, &point[1].trianglePoint), c;

                if (CROSS(a, b) >= 0) {
                    c = flatten(m, &point[2].trianglePoint);
                    if (CROSS(b, c) >= 0 && CROSS(c, a) >= 0) {
                        found |= hit(way, moved(m, &point[0].trianglePoint, a), moved(m, &point[1].trianglePoint, b),
                                     moved(m, &point[2].trianglePoint, c), point[2].collisionType, FALSE);
                    }
                }
                point += 3;
            } while (--left);
        } else { // each point after the first two makes a triangle with the two before it
            Flat a = flatten(m, &point[0].trianglePoint), b = flatten(m, &point[1].trianglePoint);
            f32 ab = CROSS(a, b);
            BOOL isBackwards = FALSE;

            point += 2;
            do {
                Flat c = flatten(m, &point->trianglePoint);
                f32 bc = CROSS(b, c);

                if (isBackwards ? ab <= 0.0f && bc <= 0.0f && CROSS(c, a) <= 0.0f : ab >= 0.0f && bc >= 0.0f && CROSS(c, a) >= 0.0f) {
                    found |= hit(way, moved(m, &point[-2].trianglePoint, a), moved(m, &point[-1].trianglePoint, b),
                                 moved(m, &point->trianglePoint, c), point->collisionType, isBackwards);
                }
                a = b, b = c, ab = bc;
                isBackwards = !isBackwards;
                point++;
            } while (--left);
        }
        group = (TriangleGroup*)point;
    }
    return found;
}
