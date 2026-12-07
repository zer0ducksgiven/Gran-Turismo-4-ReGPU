/* The PC race cameras in Spec II: Ultracam (src/hal/chase_camera.cpp, a Forza-style view after GT4's
 * chase view) and the right stick's look (src/hal/look_camera.cpp). Retail hands them each picture's
 * projection and view from its race draw override (src/game/override/race/RaceBGMPS2_RacePS2Base/
 * func_0033EAB8.cpp: chase_projection, look_view); the beta's race draw (0x001EB0F8) is translated
 * as it is, so here the two camera virtuals it calls are wrapped and act only when called from it
 * (by the return address). Spec II runs the game's own race loop: no in-between pictures, t as given.
 *
 * Beta offsets [retail]:
 *   cam (the camera manager): +0xA4C the window index [0x9BC]; windows at +0x10, 0x1B4 apart [0x19C]
 *   window: +0x14C override mode, 9 none [0x134]; +0x150 2 replay/TV [0x138]; +0x160 cams[0] [0x148]
 *   peer (cams[0]): +0x190 its RaceEntryCar [0x18C]; entry car +0x18 the Automobile [same]
 *   Automobile (getters 0x00205218..0x00205338 [0x00344798..0x003448B8]): v = a * t' + b * (1 - t'),
 *     t' = t + [+0x574]; position a/b x 0x910/0x8F4, y 0x914/0x8F8, z 0x918/0x8FC; body angles
 *     a 0x928/0x92C/0x930, b 0x68C/0x690/0x694 (the last the heading)
 * The matrix stack's top is VU0 vf28..vf31 (0x005A4058 get, 0x005A3FBC set, which also marks the
 * scratchpad byte 0x70002000). */
#include "../ee_ctx.h"

extern int gt4_envflag(const char *name);
extern void gt4_dbg(const char *fmt, ...);

/* host */
extern void gt4_chase_view(float *m, int kind, const float *pivot0, const float *pivotT, const float *ang0, const float *angT, unsigned serial, float hfrT);
extern void gt4_chase_projection(float *p);
extern void gt4_look_view(float *m, int kind, const float *pivot, unsigned serial, float t);

#define R32(a) (*(uint32_t *)E_PTR(a))
#define RF(a)  (*(float *)E_PTR(a))

#define kDrawProjectionRa 0x001EB1F4u /* f_001EB0F8's call of the projection virtual */
#define kDrawViewRa       0x001EB234u /* and of the view virtual */

/* the race step (rt/race.c's RaceBase::updateRace wrapper): the springs step once a step */
static unsigned g_serial;
void gt4s_camera_step(void) { g_serial++; }

static void GetTop(EeCtx *c, float m[16])
{
    for (int i = 0; i < 4; i++)
        __builtin_memcpy(m + i * 4, &c->vf[28 + i], 16);
}
static void SetTop(EeCtx *c, const float m[16])
{
    for (int i = 0; i < 4; i++)
        __builtin_memcpy(&c->vf[28 + i], m + i * 4, 16);
    *(uint8_t *)E_PTR(0x70002000u) = 1;
}

/* The player's own camera's car (its Automobile), or 0: the window's cams[0] with no override mode
   and no replay/TV direction, as retail's look_car */
static uint32_t LookCar(uint32_t cam)
{
    const uint32_t idx = R32(cam + 0xA4C);
    if (idx > 3)
        return 0;
    const uint32_t win = cam + 0x10 + idx * 0x1B4;
    const uint32_t peer = R32(win + 0x160);
    if (!peer || R32(win + 0x14C) != 9 || R32(win + 0x150) == 2)
        return 0;
    const uint32_t entry = R32(peer + 0x190);
    return entry ? R32(entry + 0x18) : 0;
}

static float Blend(uint32_t a, float t, uint32_t now, uint32_t old)
{
    const float tt = t + RF(a + 0x574);
    return RF(a + now) * tt + RF(a + old) * (1.0f - tt);
}

static int Trace(void)
{
    static int on = -1;
    if (on < 0)
        on = gt4_envflag("GT4_CHASELOG");
    return on;
}

/* ---- 0x002378E8 the race camera's projection [0x00373490] (a0: cam, f12: t) ---- */
void f_002378E8_t(EeCtx *c);
void f_002378E8(EeCtx *c)
{
    const uint32_t ra = G32(31), cam = G32(4);
    f_002378E8_t(c);
    if (ra != kDrawProjectionRa || !LookCar(cam))
        return;
    float p[16];
    GetTop(c, p);
    gt4_chase_projection(p);
    SetTop(c, p);
}

/* ---- 0x002379A0 the race camera's view [0x00373548] (a0: cam, f12: t) ----
 * The picture's view is final on return: Ultracam replaces it, then the look turns it. */
void f_002379A0_t(EeCtx *c);
void f_002379A0(EeCtx *c)
{
    const uint32_t ra = G32(31), cam = G32(4);
    float t;
    __builtin_memcpy(&t, &c->f[12], 4);
    f_002379A0_t(c);
    if (ra != kDrawViewRa)
        return;
    const uint32_t a = LookCar(cam);
    const int kind = a ? 1 : 0;
    float pivot[3] = { 0 }, ang[3] = { 0 };
    if (a) {
        pivot[0] = Blend(a, t, 0x910, 0x8F4);
        pivot[1] = Blend(a, t, 0x914, 0x8F8);
        pivot[2] = Blend(a, t, 0x918, 0x8FC);
        ang[0] = Blend(a, t, 0x928, 0x68C);
        ang[1] = Blend(a, t, 0x92C, 0x690);
        ang[2] = Blend(a, t, 0x930, 0x694);
    }
    if (Trace()) {
        static unsigned logged = ~0u;
        if (logged != g_serial && (g_serial % 60) == 0) {
            logged = g_serial;
            const uint32_t idx = R32(cam + 0xA4C), win = cam + 0x10 + idx * 0x1B4, peer = R32(win + 0x160);
            gt4_dbg("specii camera: cam %08X idx %u peer %08X view id %d car %08X at %.2f %.2f %.2f heading %.3f",
                    cam, idx, peer, peer ? (int)R32(peer + 0x184) : -1, a, pivot[0], pivot[1], pivot[2], ang[2]);
        }
    }
    float m[16];
    GetTop(c, m);
    gt4_chase_view(m, kind, kind ? pivot : 0, kind ? pivot : 0, ang, ang, g_serial, 0.0f);
    gt4_look_view(m, kind, kind ? pivot : 0, g_serial, 0.0f);
    SetTop(c, m);
}
