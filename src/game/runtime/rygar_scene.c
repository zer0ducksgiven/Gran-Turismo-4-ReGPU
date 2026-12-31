/* Rygar Edition's picture (include/rygar.h): what the host's lighting pass (src/host/envlight.h) needs of the race's scene as it
 * is drawn (func_0033EAB8): the view it is seen with and where each car's lamps are, and marks in the display list, so that
 * the renderer has them with the very picture they belong to. */
#include "../include/rygar.h"
#include "../include/spr.h"
#include "../include/grid_ext.h"

typedef unsigned long long u64;
#define I(p, o) (*(int *)((char *)(p) + (o)))
#define P(p, o) (*(char **)((char *)(p) + (o)))

extern void func_004A53F8(void *, void *, void *, void *); /* pushes the matrix */
extern void func_004A5400(void *, void *, void *, void *);
extern void func_004A7550(float *m);                       /* reads it */
extern void RaceEntryCar__update(int stack);               /* which stack that is: 0 the view's, 1 the projection's */
extern void func_004595C8(int body, float t);              /* the car's place at t, onto it */
extern void func_00459610(int body, float t);
extern float RaceCarSound__getMasterVolume(void);
extern float RaceCarSound__external_volume_;
extern char *D_00622F4C;
extern float gt4_backfire_light(char *emitter, float t, float *warm); /* backfire.c */
static int g_unpainted; /* the shadows GT4 has painted on the course are taken away */
static float g_lamps = 1; /* the light of the lamps beside the course */
static int g_id, g_mirror; /* the numbers of the picture and of the mirror's that are being drawn, 0: none */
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

static char *light(char *race) /* the course's (own_night's scene) */
{
    char *course = P(P(P(race, 0x6C), 0x80), 4);
    return course ? P(course, 0x80) : 0;
}

/* How much of the shine on the road is left (RacePS2Base__render_reflection): the sun's goes with it. A city painted as a night
 * without a sun (Route 5) has its lamps' there. The painted shine has holes where the painted shadows are: without those the host lays
 * its own over the road (envlight.cpp) */
float gt4_rygar_scene_shine(void *race)
{
    const char *course = P(P(P(race, 0x6C), 0x80), 4), *scene = course ? P(course, 0x80) : 0;
    if (g_unpainted)
        return 0;
    const int has_sun = scene && (I(scene, 0x10) & 0x400);
    return !has_sun && own_night((char *)race) > 0 ? g_lamps : gt4_rygar_weather_sun();
}
float gt4_rygar_scene_lamps(void) { return g_lamps; }

/* The exhausts' flames of the picture, until its night is over it (func_00452AC8, which draws them, asks). Their light on what
 * is around them is a lamp's: GT4's own patch of it on the road is painted under the night */
extern void func_00452AC8(void *model, void *emitter, int ground, void *flame, float t);
extern char *func_00450FB0(void *model); /* what the model's file says of its exhausts: +0x38 how many, +0x3C place and way of each */
static struct { void *model, *emitter, *flame; float t; } g_later[GT4_GRID_MAX + 8];
static int g_laters, g_open;
int gt4_rygar_scene_later(void *model, void *emitter, void *flame, float t)
{
    if (!g_open || g_laters == (int)(sizeof g_later / sizeof *g_later))
        return 0;
    g_later[g_laters].model = model, g_later[g_laters].emitter = emitter, g_later[g_laters].flame = flame, g_later[g_laters].t = t;
    g_laters++;
    return 1;
}
float gt4_rygar_scene_day(void) { return g_id || g_mirror ? gt4_rygar_env_day() : 1; }
static void flames(void)
{
    int i;
    g_open = 0;
    for (i = 0; i < g_laters; i++)
        func_00452AC8(g_later[i].model, g_later[i].emitter, 0, g_later[i].flame, g_later[i].t);
    g_laters = 0;
}
static void flame_light(char *model, const float *m, float t)
{
    char *emitter = P(model, 0), *data = func_00450FB0(model + 0x18);
    const float *pipes = data ? (const float *)P(data, 0x3C) : 0;
    const int n = data ? I(data, 0x38) : 0;
    float light, warm = 1, at[3] = { 0, 0, 0 };
    int i, k;
    if (!pipes || n <= 0)
        return;
    light = gt4_backfire_light(emitter, t, &warm);
    if (light < 0) /* GT4's own: four sparks, how bright each is */
        for (light = 0, i = 0; i < 4; i++) {
            const char *e = P(emitter, 0) + 0xD8;
            float v[8] = { 0 };
            (*(void (**)(float *, void *, int, float))(e + 4))(v, emitter + *(const short *)e, i, t);
            if (v[0] > light)
                light = v[0];
        }
    if (light < .02f)
        return;
    for (i = 0; i < n; i++)
        for (k = 0; k < 3; k++)
            at[k] += (pipes[i * 6 + k] + pipes[i * 6 + 3 + k] * .35f) / n;
    gt4_rygar_env_flame(m, at, light, warm);
}

/* The course's light knows where its sun is: towards it at +0xAD0 (the cars' shadows, the flare), its height and way in degrees at
 * +0x9DC and +0x9E0 (its disc and its rays, func_00398438). With weather it goes across the sky; without, it is as GT4 has it.
 * How dark a car's shadow is out of the shade: +0xAB0, and in it +0xAB8 (func_003983E0). Behind a cloud it is as in the shade, and
 * right below the car */
static void sun(char *scene, int ours)
{
    static struct { char *scene; float was[6], now[6]; } g;
    static const short at[6] = { 0xAD0, 0xAD4, 0xAD8, 0x9DC, 0x9E0, 0xAB0 };
    float to[5];
    int i, same = scene == g.scene;
    if (!scene || !(I(scene, 0x10) & 0xC00))
        return;
    for (i = 0; i < 6; i++)
        same = same && F(scene, at[i]) == g.now[i];
    if (!same) /* (a course just loaded) */
        for (g.scene = scene, i = 0; i < 6; i++)
            g.was[i] = g.now[i] = F(scene, at[i]);
    if (ours && gt4_rygar_env_sun(to))
    {
        const float light = gt4_rygar_weather_sun(), *w = g.was, size = __builtin_sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
        for (i = 0; i < 3; i++)
            g.now[i] = ((i == 1 && to[1] < .05f ? .05f : to[i]) * light + (i == 1 ? 1 - light : 0)) * size;
        g.now[3] = to[3];
        g.now[4] = to[4];
        g.now[5] = F(scene, 0xAB8) + (w[5] - F(scene, 0xAB8)) * light;
    }
    else
        for (i = 0; i < 6; i++)
            g.now[i] = g.was[i];
    for (i = 0; i < 6; i++)
        F(scene, at[i]) = g.now[i];
}

/* A car's light (func_0038E7F8 has just made it, without a night course's lamps): +0x240 how far it is out of the shade, as GT4 has it painted
 * on the road; its shadow is as strong. +0x234: the same for the light on it (func_0038EFF8) */
void gt4_rygar_scene_car_sun(void *light, void *car, float t)
{
    F(light, 0x234) = F(light, 0x240);
    if (g_id || g_mirror)
    {
        const char *place = P(car, 0) + 0x28; /* (func_003D6FE0) */
        float at[4];
        (*(void *(**)(float *, void *, int, float))(place + 4))(at, (char *)car + *(const short *)place, 0, t);
        F(light, 0x240) = gt4_rygar_env_car_sun(car, at, F(light, 0x240), &F(light, 0x234));
    }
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

/* An ultrawide window's picture is begun: the renderer tells it from a menu's by this (UltrawideHud) */
int gt4_wide_id(void); /* src/hal/ultrawide.cpp */
void gt4_wide_mark(void)
{
    const int id = gt4_wide_id();
    if (id)
        mark(6, id);
}

/* A car's photo (src/hal/rygar/car_photos.h) begins, or is drawn */
void gt4_car_photo_mark(int shot, int drawn) { mark(9, shot * 2 + drawn); }

/* A car's lamps shine: what is painted on them, lit, gets as dark as all else in the night that is laid over the picture. The GS's
 * back thread (src/hal/gs.cpp, LampShape) is told which they are, by the TEX0 of their pictures, and how much of their light is missing;
 * it draws them again when the night is over the world */
extern char *D_0084AF58; /* the bound set's pictures, 40 bytes each */
static int g_lit;        /* how much */
/* Which lamps beside the track are in the picture: those whose shapes GT4 draws */
static const void *g_course;
static unsigned g_shapes[2048], g_models[2048];
static void drawn_none(void) { g_course = gt4_rygar_course_models(), __builtin_memset(g_shapes, 0, sizeof g_shapes), __builtin_memset(g_models, 0, sizeof g_models); }
int gt4_rygar_scene_model(const void *set, int index, const void *callback)
{
    float m[16] __attribute__((aligned(16)));
    int model;
    if (!g_open)
        return 0;
    if (set == g_course) {
        g_models[(index >> 5) & 2047] |= 1u << (index & 31);
        return -1;
    }
    if (!callback)
        return 0;
    model = gt4_rygar_lit_model(set, index);
    if (!model)
        return 0;
    func_004A7550(m);
    g_lit = gt4_rygar_env_lit(__builtin_sqrtf(m[12] * m[12] + m[13] * m[13] + m[14] * m[14]));
    return g_lit > 0 ? model : 0;
}
int gt4_rygar_scene_lit(int model, int shape)
{
    int numbers[8], i, n;
    if (model < 0) {
        g_shapes[(shape >> 5) & 2047] |= 1u << (shape & 31);
        return 0;
    }
    n = D_0084AF58 ? gt4_rygar_lit_pictures(model, shape, numbers, 8) : 0;
    if (!n)
        return 0;
    mark(7, g_lit);
    for (i = 0; i < n; i++) {
        const u64 tex0 = *(const u64 *)(D_0084AF58 + (numbers[i] - 1) * 40);
        mark(8, (int)(tex0 & 0x3FFF) | (int)(tex0 >> 37 & 0x3FFF) << 14);
    }
    return 1;
}
void gt4_rygar_scene_unlit(void) { mark(7, 0); }

/* Whether a car is there in the picture: GT4 draws it (RacePS2Base::isRenderCar: in the menus before and after a race the
 * cameras show none), or it is the one the camera rides in, which isn't drawn then but lights the road */
static int shown(char *race, char *cam, char *car, float t)
{
    const char *e = P(race, 0x64) + 0x490, *g = P(cam, 0) + 27 * 8; /* (the active camera: hfr_peer in func_0033EAB8) */
    char *peer;
    if (!I(race, 0xE338))
        return 0;
    if ((*(int (**)(void *, void *, void *, float))(e + 4))(race + *(const short *)e, car, cam, t))
        return 1;
    peer = (*(char *(**)(void *, int))(g + 4))(cam + *(const short *)g, I(cam, 0x9BC));
    return peer && P(peer, 0x18C) == car;
}

/* Where the cars' lamps are in the picture that is begun. The view's matrix is on top */
static void cars(char *race, float t)
{
    char *list = P(P(race, 0x6C), 0x60);
    const char *own = P(race, 0x64) + 0xD0;
    char *cam = (*(char *(**)(void *, int))(own + 4))(race + *(const short *)own, 0);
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
        if (!shown(race, cam, car, t))
            continue;
        func_004A53F8(0, 0, 0, 0);
        func_004595C8(I(model, 0), t);
        func_00459610(I(model, 0), t);
        func_004A7550(m);
        func_004A5400(0, 0, 0, 0);
        {
            const char *e = P(model, 8) + 0x50; /* the model's lamps (RaceCarModel__virtual_35) */
            gt4_rygar_env_car(i, m, (const void *)(*(int (**)(void *))(e + 4))(model + *(const short *)e), gt4_rygar_weather_dirt(i));
        }
        flame_light(model, m, t);
    }
}

static float depths(void) { return F((char *)spr_base(), 0x23C); } /* (func_004A3230's) */
void gt4_rygar_scene_begin(void *race, int screen, const float *view, float t)
{
    float projection[16] __attribute__((aligned(16)));
    RaceEntryCar__update(1);
    func_004A7550(projection);
    RaceEntryCar__update(0);
    g_id = gt4_rygar_env_begin(screen, view, projection, depths(), 0, volume(), own_night(race));
    gt4_rygar_lamps_place(light((char *)race));
    g_unpainted = gt4_rygar_course_paint(light((char *)race), g_id != 0);
    {
        float lamps = 1, night = g_id ? gt4_rygar_env_night(&lamps) : 0;
        gt4_rygar_env_painted(gt4_rygar_course_day(light((char *)race), g_id ? 1 - night : -1, lamps));
        g_lamps = lamps;
    }
    sun(light((char *)race), g_id != 0);
    if (!g_id)
        return;
    cars(race, t);
    { /* the race's smoke (RaceSmoke, a member of it): its kinds, and how bright what is thrown up now is */
        char *smoke = (char *)race + 0x31D0;
        P(smoke, 0x38) = gt4_rygar_weather_smoke(P(smoke, 0x38));
        F(smoke, 0x40) = gt4_rygar_env_day();
    }
    mark(1, g_id);
    g_laters = 0, g_open = 1, drawn_none();
}
/* The sky is drawn with what is painted on it, the course isn't: whatever is another colour later has come before it */
void gt4_rygar_scene_sky(int mirror)
{
    if (mirror ? g_mirror : g_id)
        mark(5, mirror ? g_mirror : g_id);
}
/* The course is drawn, the cones and the cars aren't: what is road is told apart now */
void gt4_rygar_scene_course(int mirror)
{
    if (mirror ? g_mirror : g_id)
        mark(4, mirror ? g_mirror : g_id);
}
/* The world is drawn: what follows shines (lamps, flares) or lies over it (the mirror, the HUD) */
void gt4_rygar_scene_end(void)
{
    if (g_id)
        gt4_rygar_env_drawn(g_id, g_shapes, g_models, 2048), mark(2, g_id), flames();
}
/* The mirror (RacePS2Base__render_back_mirror): its projection as it is drawn with, its rectangle, and its view on top */
static float g_projection[16] __attribute__((aligned(16)));
void gt4_rygar_mirror_projection(void) { func_004A7550(g_projection); }
void gt4_rygar_mirror_begin(void *race, const float *rect)
{
    float view[16] __attribute__((aligned(16)));
    func_004A7550(view);
    g_mirror = g_id ? gt4_rygar_env_begin(-1, view, g_projection, depths(), rect, 0, own_night(race)) : 0;
    if (g_mirror)
        gt4_rygar_env_painted(-1), cars(race, 0), g_laters = 0, g_open = 1, drawn_none();
}
void gt4_rygar_mirror_end(void)
{
    if (g_mirror)
        gt4_rygar_env_drawn(g_mirror, g_shapes, g_models, 2048), mark(3, g_mirror), flames();
    g_mirror = 0;
}
