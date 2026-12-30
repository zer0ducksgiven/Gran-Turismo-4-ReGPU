/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
struct V2 {
    float x, y;
};

struct Point {
    V2 pos;                 /* 0x00 */
    V2 norm;                /* 0x08 */
    V2 world;               /* 0x10 */
    char pad18[0x44 - 0x18];
};

struct Obj {
    char pad0[8];
    Point points[8];        /* 0x008 */
    char pad228[0x390 - 0x228];
    V2 pos;                 /* 0x390 */
    float z;                /* 0x398 */
    char pad39c[0x430 - 0x39C];
    int active;             /* 0x430 */
    char pad434[0x4A8 - 0x434];
    Obj *objects;           /* 0x4A8 */
    char pad4ac[0x4C4 - 0x4AC];
    float radius[8];        /* 0x4C4 */
    char pad4e4[0x4F0 - 0x4E4];
};

/* GT4 port: grid > 6 cars: item i >= 6 lives in overflow storage (keyed by its conductor offset 0xDA78) */
static inline Obj *gt4_item(Obj *base, int i)
{
    if (i < GT4_GRID_GAME)
        return &base[i];
    return (Obj *)gt4_grid_slot((char *)base - 0xDA78, 0xDA78, 0x4F0, i);
}

extern "C" void func_0045CBB8(Obj *, float, float) throw();
extern "C" int gt4_sift_check(void) throw();
extern "C" void gt4_sift_told(int which, int wrong) throw();
extern "C" int gt4_sift_overlap(const void *self, const void *other) throw(); /* src/hal/car_pool.cpp */

/* GT4 port: how far the two overlap and which way, told apart from moving them: func_0045BB60 asks it of every pair on several
   cores first, and pushes them apart in the game's order */
static bool overlap(Obj *self, int index, Obj *&other, V2 &apart)
{
    if (!self->active) return false;
    other = gt4_item(self->objects, index);
    if (!other->active) return false;
    if (__builtin_fabsf(self->z - other->z) > 4.0f) return false;
    float dx = other->pos.x - self->pos.x, dy = other->pos.y - self->pos.y;
    /* GT4 port: grid > 6 cars: radius table is N x N, item index at +0x4AC (see func_0045C438) */
    float rsq = gt4_grid_on() ? *(float *)gt4_grid_pair((void *)self->objects, 0xDA6C + 0x4C4, 4, *(int *)((char *)self + 0x4AC), index) : self->radius[index];
    if (rsq < dx * dx + dy * dy) return false;
    /* (port: its corners that may be inside; the others are outside for certain) */
    const int may = gt4_sift_overlap(self, other);
    const bool check = gt4_sift_check() != 0;
    if (!may && !check) return false;
    float by = 0.0f, bx = 0.0f, best = 0.0f;
    Point *p = other->points;
    for (int i = 0; i < 8; i++, p++) {
        const bool out = !(may >> i & 1);
        if (out && !check) continue;
        float px = p->world.x, py = p->world.y;
        float ny = 0.0f, nx = 0.0f, depth = 0.0f;
        Point *prev = &self->points[7];
        Point *cur = &self->points[0];
        int j;
        /* (port: first whether the point is inside at all, as nearly none is: what follows counts only then) */
        for (j = 0; j < 8; j++, prev = cur++) {
            float ex = cur->world.x - prev->world.x, ey = cur->world.y - prev->world.y;
            float ax = px - prev->world.x, ay = py - prev->world.y;
            if (ex * ay - ey * ax < 0.0f) break;
        }
        if (out) gt4_sift_told(1, j == 8);
        if (j != 8) continue;
        prev = &self->points[7];
        cur = &self->points[0];
        for (j = 0; j < 8; j++, prev = cur++) {
            float ex = cur->world.x - prev->world.x, ey = cur->world.y - prev->world.y;
            float ax = px - prev->world.x, ay = py - prev->world.y;
            float c1 = dx * ay - dy * ax;
            if (c1 < 0.0f) continue;
            float bx_ = px - cur->world.x, by_ = py - cur->world.y;
            float c2 = dx * by_ - dy * bx_;
            if (c2 > 0.0f) continue;
            float den = c1 - c2;
            float t = 0.0f;
            if (den != 0.0f) t = c1 / den;
            nx = t * ex - ax;
            ny = t * ey - ay;
            depth = nx * dx + ny * dy;
            break;
        }
        if (best < depth) {
            best = depth;
            bx = nx;
            by = ny;
        }
    }
    if (!(best > 0.0f)) return false;
    apart.x = bx;
    apart.y = by;
    return true;
}

extern "C" int gt4_items_overlap(Obj *self, int index)
{
    Obj *other;
    V2 apart;
    return overlap(self, index, other, apart);
}

/* (1: they were moved) */
extern "C" int func_0045FAD0(Obj *self, int index)
{
    Obj *other;
    V2 apart;
    if (!overlap(self, index, other, apart)) return 0;
    float bx = apart.x * 0.5f, by = apart.y * 0.5f;
    func_0045CBB8(other, bx, by);
    func_0045CBB8(self, -bx, -by);
    return 1;
}
