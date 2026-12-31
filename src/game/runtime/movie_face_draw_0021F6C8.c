// func_0021F6C8: mMovieFace's draw (vtable slot after mMovieFace__virtual_69). Updates the face's
// shared state (func_002A2608, told whether the movie has nothing to show), then, when active and the
// movie (self+0x114) is ready, draws it as a quad over the face: position (0,0)-(w,h) from
// func_0025B498, texture coordinates (0,0)-(u,v) from the movie's own size ratios, and the face's
// colour (one colour, or four corner colours). Written from the EE code; it had no decomp source,
// so the vtable pointed nowhere native and the movie never reached the screen.
#include <stdint.h>

typedef struct { int16_t delta, index; void *fn; } VEntry;
typedef struct { int base; char *vt; } VObj;

static VEntry *Ent(VObj *o, int off) { return (VEntry *)(o->vt + off); }
static int CallI(VObj *o, int off) { VEntry *e = Ent(o, off); return ((int (*)(void *))e->fn)((char *)o + e->delta); }
static float CallF(VObj *o, int off) { VEntry *e = Ent(o, off); return ((float (*)(void *))e->fn)((char *)o + e->delta); }
static void CallV(VObj *o, int off) { VEntry *e = Ent(o, off); ((void (*)(void *))e->fn)((char *)o + e->delta); }
static void CallV1(VObj *o, int off, void *a) { VEntry *e = Ent(o, off); ((void (*)(void *, void *))e->fn)((char *)o + e->delta, a); }

typedef struct { float v[4]; } Vec;
void func_002A2608(void *self, void *ctx, int idle);
void func_0025B498(void *self, float *w, float *h);
void func_002030A0(Vec *);
void func_002030E8(Vec *, void *);
void func_00203118(Vec *, int);
int func_00286060(void *self);
void *func_002861D8(void *self, int i);

int gt4_course_no_film(const char *label, int length); /* src/host/events.cpp */

void movie_face_draw(char *self, VObj *ctx, int active) __asm__("_func_0021F6C8");
void movie_face_draw(char *self, VObj *ctx, int active)
{
    VObj *movie = *(VObj **)(self + 0x114);
    int ready = 0;
    if (movie)
        ready = CallI(movie, 0x48) != 0;
    func_002A2608(self, ctx, ready ^ 1);
    /* Arcade's page of tracks shows a film of each, and nothing else clears the screen behind it. A mod's track has none, nor has Spec II's:
       a dark ground, or the pictures before it stayed there. (self+0xF0: the film's name, its length 16 bytes before it) */
    const char *name = *(const char **)(self + 0xF0);
    if (active && !ready && name && gt4_course_no_film(name, *(const int *)(name - 0x10)))
    {
        float wh[2];
        func_0025B498(self, &wh[0], &wh[1]);
        float pos[8] = { 0, 0, wh[0], 0, 0, wh[1], wh[0], wh[1] };
        Vec c[4];
        for (int i = 0; i < 4; i++)
        {
            const float k = i < 2 ? 0.35f : 1.0f;
            c[i].v[0] = 0.12f * k, c[i].v[1] = 0.16f * k, c[i].v[2] = 0.23f * k, c[i].v[3] = 1.0f;
        }
        CallV(ctx, 0x1D8);
        CallV1(ctx, 0x1C0, (void *)(uintptr_t)*(uint32_t *)(self + 0xB4));
        VEntry *e = Ent(ctx, 0x1B0);
        ((void (*)(void *, int, void *, void *, void *))e->fn)((char *)ctx + e->delta, 4, pos, 0, c);
        CallV(ctx, 0x1C8);
        return;
    }
    if (!active || !ready)
        return;
    CallV(movie, 0x68);
    CallV(ctx, 0x1D0);
    CallV1(ctx, 0x1C0, (void *)(uintptr_t)*(uint32_t *)(self + 0xB4));
    CallV(movie, 0x78);
    float wh[2];
    func_0025B498(self, &wh[0], &wh[1]);
    float pos[8] = { 0, 0, wh[0], 0, 0, wh[1], wh[0], wh[1] };
    const float u = CallF(movie, 0x80);
    const float v = CallF(movie, 0x88);
    float uv[8] = { 0, 0, u, 0, 0, v, u, v };
    Vec c[4];
    for (int i = 0; i < 4; i++)
        func_002030A0(&c[i]);
    void *colors = 0;
    const int mode = func_00286060(self);
    if (mode == 1)
        CallV1(ctx, 0x198, func_002861D8(self, 0));
    else if (mode == 4)
    {
        func_002030E8(&c[0], func_002861D8(self, 0));
        func_002030E8(&c[1], func_002861D8(self, 1));
        func_002030E8(&c[2], func_002861D8(self, 3));
        func_002030E8(&c[3], func_002861D8(self, 2));
        colors = c;
    }
    {
        VEntry *e = Ent(ctx, 0x1B0);
        ((void (*)(void *, int, void *, void *, void *))e->fn)((char *)ctx + e->delta, 4, pos, uv, colors);
    }
    CallV(ctx, 0x1C8);
    CallV(ctx, 0x1D8);
    CallV(movie, 0x70);
    for (int i = 3; i >= 0; i--)
        func_00203118(&c[i], 2);
}
