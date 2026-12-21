/* Rygar Edition's picture (include/rygar.h): what the host's lighting pass (src/host/envlight.h) needs of the race's scene as it
 * is drawn (func_0033EAB8): the view it is seen with and where each car's lamps are, and marks in the display list, so that
 * the renderer has them with the very picture they belong to. */
#include "../include/rygar.h"
#include "../include/spr.h"

typedef unsigned long long u64;
#define I(p, o) (*(int *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))

extern void func_004A53F8(void *, void *, void *, void *); /* pushes the matrix */
extern void func_004A5400(void *, void *, void *, void *);
extern void func_004A7550(float *m);                       /* reads it */
extern void func_004595C8(int body, float t);              /* the car's place at t, onto it */
extern void func_00459610(int body, float t);
extern float RaceCarSound__getMasterVolume(void);
extern float RaceCarSound__external_volume_;
extern char *D_00622F4C;
#define F(p, o) (*(float *)((char *)(p) + (o)))

/* How loud the race's effects are: GT4's fades, and the player's setting (func_00393548) */
static float volume(void) { return D_00622F4C ? RaceCarSound__getMasterVolume() * RaceCarSound__external_volume_ * I(D_00622F4C, 0x38D18) * .0078125f : 0; }
/* How far a course is painted as a night of its own: 1 (Route 5), an evening .6 (Hong Kong), else 0. By the light its cars get
 * and the flag of the city courses */
static float own_night(char *race)
{
    const char *course = P(P(P(race, 0x6C), 0x80), 4), *scene = course ? P(course, 0x80) : 0;
    if (!scene)
        return 0;
    return F(scene, 0xE0) < .13f ? 1 : F(scene, 0xE0) < .26f && (I(scene, 0x10) & 0x200000) ? .6f : 0;
}

/* A mark: the GS register LABEL (0x62), which GT4 never writes, behind what is drawn so far */
static void mark(int what, int id)
{
    char *s = (char *)spr_base();
    unsigned *p = *(unsigned **)(s + 0x1F8);
    p[0] = 0x10000002; /* cnt, 2 qwords */
    p[1] = 0;
    p[2] = 0x11000000; /* FLUSH */
    p[3] = 0x50000002; /* DIRECT */
    *(u64 *)(p + 4) = 0x1000000000008001ull; /* a GIFtag, one register: A+D */
    *(u64 *)(p + 6) = 0xE;
    p[8] = id;
    p[9] = 0x52590000u | what;
    *(u64 *)(p + 10) = 0x62;
    *(unsigned **)(s + 0x1F8) = p + 12;
}

/* Where the cars' lamps are in the picture that is begun. The view's matrix is on top */
static void cars(char *race, float t)
{
    char *list = P(P(race, 0x6C), 0x60);
    const int lamps = gt4_rygar_weather_lamps();
    int i;
    for (i = 0; list && i < I(list, 0); i++)
    {
        char *car = P(P(list, 8), i * 4), *model = car ? P(car, 0x2880) : 0;
        float m[16] __attribute__((aligned(16)));
        if (!model || !P(model, 0) || !P(model, 4))
            continue;
        if (lamps >= 0)
            I(model, 0x1680) = lamps; /* (GT4 lights them by the course's hour, once: here the clock runs) */
        func_004A53F8(0, 0, 0, 0);
        func_004595C8(I(model, 0), t);
        func_00459610(I(model, 0), t);
        func_004A7550(m);
        func_004A5400(0, 0, 0, 0);
        {
            const char *e = P(model, 8) + 0x50; /* the model's lamps (RaceCarModel__virtual_35) */
            gt4_rygar_env_car(i, m, (const void *)(*(int (**)(void *))(e + 4))(model + *(const short *)e));
        }
    }
}

static int g_id;
void gt4_rygar_scene_begin(void *race, int screen, const float *view, float t)
{
    g_id = gt4_rygar_env_begin(screen, view, 0, 0, volume(), own_night(race));
    if (!g_id)
        return;
    cars(race, t);
    mark(1, g_id);
}
/* The world is drawn: what follows shines (lamps, flares) or lies over it (the mirror, the HUD) */
void gt4_rygar_scene_end(void)
{
    if (g_id)
        mark(2, g_id);
}
/* The mirror (RacePS2Base__render_back_mirror): its projection as it is drawn with, its rectangle, and its view on top */
static int g_mirror;
static float g_projection[16] __attribute__((aligned(16)));
void gt4_rygar_mirror_projection(void) { func_004A7550(g_projection); }
void gt4_rygar_mirror_begin(void *race, const float *rect)
{
    float view[16] __attribute__((aligned(16)));
    func_004A7550(view);
    g_mirror = g_id ? gt4_rygar_env_begin(-1, view, g_projection, rect, 0, own_night(race)) : 0;
    if (g_mirror)
        cars(race, 0);
}
void gt4_rygar_mirror_end(void)
{
    if (g_mirror)
        mark(3, g_mirror);
    g_mirror = 0;
}
