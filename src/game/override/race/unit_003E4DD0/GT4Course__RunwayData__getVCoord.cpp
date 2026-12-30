/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef unsigned short u16;
struct Vec3 { float x, y, z; };
struct Result { float u, v, height; };
struct Query {
    Result r;
    char pad[0x20];
    short a;
    short b;
};
struct Bytes4 { char b[4]; };
struct Hint { short a; short b; };
struct Section { short pad0; short count; short start; };
struct Vert { Vec3 a, b, c; float f24; };
struct Obj {
    char pad[0x14];
    float period;
    char pad18[0x24];
    u16 wrap;
    char pad3E[0x22];
    Vert *verts;
    short *index;
    char pad68[0x14];
    char *sections;
};
extern "C" int GT4Course__RunwayData__search(Obj *, void *, const Vec3 *) throw();
extern "C" int func_003E6610(Result *, const Vec3 *, void *, void *, void *, void *);
extern "C" float fabsf(float);
extern float D_006A39F8;

extern "C" int gt4_race_on_mod_course(void); /* src/host/events.cpp */

/* GT4 port: the place of a point no row of its section holds, on a mod's track. A generated course can leave a row out
   of the sections' lists (Odawara Pikes Peak: 12 m of road, halfway round), and 0 there counts a lap. Every row of
   the course is asked instead, then the nearest of the section's own. */
static float gt4_far_row(Obj *o, const Vec3 *pt, const Section *sec) {
    float best = D_006A39F8, res = 0.0f;
    for (int i = 0; i < o->wrap; i++) {
        Vert *a = o->verts + i, *b = o->verts + (i + 1 == o->wrap ? 0 : i + 1);
        Result r;
        if (!func_003E6610(&r, pt, &a->a, &b->a, &a->b, &b->b) && !func_003E6610(&r, pt, &a->b, &b->b, &a->c, &b->c)) continue;
        const float d = fabsf(r.height);
        if (d >= best) continue;
        best = d;
        res = a->f24 + ((b->f24 < a->f24 ? b->f24 + o->period : b->f24) - a->f24) * r.u;
        if (o->period < res) res -= o->period;
    }
    if (best != D_006A39F8) return res;
    for (int i = sec->start; i < sec->start + sec->count; i++) {
        const Vert *a = o->verts + o->index[i];
        const float x = pt->x - a->b.x, y = pt->y - a->b.y, z = pt->z - a->b.z, d = x * x + y * y + z * z;
        if (i == sec->start || d < best) best = d, res = a->f24;
    }
    return res;
}

extern "C" float GT4Course__RunwayData__getVCoord(Obj *o, const Vec3 *pt, Hint *hint) {
    short hb = hint->b;
    if (hint->b < 0 || hb == 0) {
        Query q;
        short *pa = &q.a;
        *pa = -1;
        q.b = -1;
        if (GT4Course__RunwayData__search(o, &q, pt)) {
            *(Bytes4 *)hint = *(Bytes4 *)pa;
        } else {
            return 0.0f;
        }
    }
    Section *sec = (Section *)(o->sections + hint->b * 16);
    float best = D_006A39F8;
    float res = 0.0f;
    int end = sec->start + sec->count;
    int i = sec->start;
    Query q2;
    if (i < end) do {
        int idx = o->index[i];
        Vert *base = o->verts;
        Vert *s3 = base + idx;
        ++idx;
        Vert *s0 = base;
        if (idx != o->wrap) s0 += idx;
        if (func_003E6610(&q2.r, pt, s3, s0, &s3->b, &s0->b)) {
            float d = fabsf(q2.r.height);
            if (d < best) {
                float f2;
                float f3 = s3->f24;
                best = d;
                float f0 = s0->f24;
                f2 = o->period;
                if (f0 < f3) f0 += f2;
                res = f3 + (f0 - f3) * q2.r.u;
                if (f2 < res) res -= f2;
            }
        } else if (func_003E6610(&q2.r, pt, &s3->b, &s0->b, &s3->c, &s0->c)) {
            float d = fabsf(q2.r.height);
            if (d < best) {
                float f2;
                float f3 = s3->f24;
                best = d;
                float f0 = s0->f24;
                f2 = o->period;
                if (f0 < f3) f0 += f2;
                res = f3 + (f0 - f3) * q2.r.u;
                if (f2 < res) res -= f2;
            }
        }
    } while (++i < end);
    if (best == D_006A39F8 && gt4_race_on_mod_course()) return gt4_far_row(o, pt, sec);
    return res;
}
