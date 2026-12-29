/* compiler: ee-gcc2.96-no-strict-aliasing */
/* The point of a course line t metres round the course, and its heading there. */
#include "rygar.h"
#include "ai_race.h"
extern "C" int func_0046B480(void *, int, int, float *, float *, float *, int *, int *, float); /* GT4 port: its float comes last (a register of its own on the EE) */
extern "C" int func_0046B7B8(void *, int, int, float, float *, float *, float *, int *, int *);
extern "C" float func_0057D118(float, float);
static inline float root(float x) { return __builtin_sqrtf(x); }
extern "C" float func_004649F0(void *obj, int key, int idx, float *ox, float *oy, float *oz, float t) {
    float x, y, z;
    float xx, yy, zz;
    float dx, dy;
    const float at = t; /* GT4 port */
    if (key != 4) func_0046B480(obj, key, idx, &x, &y, &z, 0, 0, t);
    else func_0046B7B8(obj, key, idx, t, &x, &y, &z, 0, 0);
    for (int i = 0; i < 10; i++) {
        t += 0.5f;
        if (key != 4) func_0046B480(obj, key, idx, &xx, &yy, &zz, 0, 0, t);
        else func_0046B7B8(obj, key, idx, t, &xx, &yy, &zz, 0, 0);
        dx = xx - x;
        dy = yy - y;
        if (root(dx * dx + dy * dy) >= 0.2f) break;
    }
    *ox = x;
    *oy = y;
    *oz = z;
    dx = func_0057D118(-dx, dy); /* GT4 port: the point moves where the car's file is (Rygar Edition's rolling start) */
    gt4_rygar_roll_point(key, at, dx, ox, oy);
    gt4_ai_point(key, at, dx, ox, oy);
    return dx;
}
