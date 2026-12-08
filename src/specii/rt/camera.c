/* The PC race cameras in Spec II: Ultracam (src/hal/chase_camera.cpp, a Forza-style view after GT4's
 * chase view) and the right stick's look (src/hal/look_camera.cpp). Retail hands them each picture's
 * projection and view from its race draw override (src/game/override/race/RaceBGMPS2_RacePS2Base/
 * func_0033EAB8.cpp: chase_projection, look_view); the beta's race draw (0x001EB0F8) is translated
 * as it is, so here the two camera virtuals it calls are wrapped and act only when called from it
 * (by the return address). The race loop's pictures between two steps (rt/hfr.c) come here with t
 * past the step's: the view and projection then go by retail's hfr_view / hfr_projection (the
 * camera's own rig at t only when it holds, else a blend of this step's and the last's views).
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

/* ---- in-between pictures (rt/hfr.c): retail's func_0033EAB8 hfr_track / hfr_projection / hfr_view ----
 * The camera manager hands t to the active camera: at 0 it takes the matrix its update left, otherwise
 * it rebuilds the view from the camera's rig, which some cameras (the rolling start's) leave stale and
 * whose field of view is not always the one drawn with. So the view at t is the camera's own only when
 * its rig at t ~ 0 gives the t = 0 matrix and its rig at 1 the last step's; otherwise this step's and
 * the last step's t = 0 views are blended (old * t + new * (1 - t)), unless the camera cut between
 * them. */
extern float gt4s_hfr_t;
extern unsigned gt4s_hfr_serial;
void f_002378E8_t(EeCtx *c);
void f_002379A0_t(EeCtx *c);

typedef struct {
    uint32_t peer;
    unsigned serial, gap;
    int havePrev, rigBad, cut, haveGap, fresh, haveVel, havePP;
    float now[16], prev[16], pos[3], vel[3];
    unsigned pserial;
    float pnow[16], pprev[16];
} HfrCam;
static HfrCam g_h;

static float Abs(float x) { return x < 0.0f ? -x : x; }
static int SameView(const float *a, const float *b)
{
    float s = 1.0f;
    for (int i = 12; i < 15; i++)
        if (Abs(b[i]) > s) s = Abs(b[i]);
    for (int i = 0; i < 16; i++)
        if (Abs(a[i] - b[i]) > (i >= 12 ? 1e-3f * s : 1e-3f)) return 0;
    return 1;
}
static int Cut(const float *a, const float *b)
{
    for (int r = 0; r < 3; r++) {
        float d = 0.0f, la = 0.0f, lb = 0.0f;
        for (int k = 0; k < 3; k++) d += a[r * 4 + k] * b[r * 4 + k], la += a[r * 4 + k] * a[r * 4 + k], lb += b[r * 4 + k] * b[r * 4 + k];
        if (d < 0.0f || d * d < 0.88f * la * lb) return 1;
    }
    float d = 0.0f;
    for (int r = 0; r < 3; r++) {
        float pa = 0.0f, pb = 0.0f, la = 0.0f, lb = 0.0f;
        for (int k = 0; k < 3; k++) {
            pa -= a[12 + k] * a[r * 4 + k], la += a[r * 4 + k] * a[r * 4 + k];
            pb -= b[12 + k] * b[r * 4 + k], lb += b[r * 4 + k] * b[r * 4 + k];
        }
        if (la <= 0.0f || lb <= 0.0f) return 1;
        d += (pa / la - pb / lb) * (pa / la - pb / lb);
    }
    return d > 100.0f;
}
static int Pos(const float *a, float *p)
{
    for (int r = 0; r < 3; r++) {
        float pa = 0.0f, la = 0.0f;
        for (int k = 0; k < 3; k++) pa -= a[12 + k] * a[r * 4 + k], la += a[r * 4 + k] * a[r * 4 + k];
        if (la <= 0.0f) return 0;
        p[r] = pa / la;
    }
    return 1;
}
/* the camera the manager has active, as its getter (vtable +224, 0x00237B58) gives it: the window's
   +0x144. The camera directors (TV, replay, the course intro) switch it while cams[0] stays; retail's
   hfr_peer asks the getter too, so a switch never blends two cameras' views */
static uint32_t Peer(uint32_t cam)
{
    const uint32_t idx = R32(cam + 0xA4C);
    return idx > 3 ? 0 : R32(cam + idx * 0x1B4 + 0x154);
}
static void Track(uint32_t cam, const float *now)
{
    HfrCam *h = &g_h;
    const uint32_t peer = Peer(cam);
    if (peer != h->peer)
        h->peer = peer, h->havePrev = 0, h->haveVel = 0, h->serial = gt4s_hfr_serial - 2u, h->rigBad = 0, h->fresh = 1;
    if (h->serial != gt4s_hfr_serial) {
        h->gap = gt4s_hfr_serial - h->serial;
        h->havePrev = h->gap == 1u;
        h->haveGap = !h->fresh && h->gap >= 2u && h->gap <= 3u;
        h->fresh = 0;
        for (int i = 0; i < 16; i++) h->prev[i] = h->now[i];
        h->serial = gt4s_hfr_serial;
        h->cut = -1;
    }
    for (int i = 0; i < 16; i++) h->now[i] = now[i];
    if (h->cut < 0) {
        float p[3];
        const int ok = Pos(now, p);
        int jump = 0;
        if (ok && h->haveVel && h->gap <= 3u) {
            const float g = (float)h->gap;
            float d = 0.0f;
            for (int k = 0; k < 3; k++) d += (p[k] - h->pos[k] - h->vel[k] * g) * (p[k] - h->pos[k] - h->vel[k] * g);
            jump = d > 0.15f * 0.15f * g * g;
        }
        h->cut = jump || ((h->havePrev || h->haveGap) && Cut(h->prev, now));
        if (ok && h->gap <= 3u && !h->cut)
            for (int k = 0; k < 3; k++) h->vel[k] = (p[k] - h->pos[k]) / (float)h->gap;
        h->haveVel = ok && h->gap <= 3u && !h->cut && (h->havePrev || h->haveVel);
        if (ok)
            for (int k = 0; k < 3; k++) h->pos[k] = p[k];
    }
}
/* one call of the camera's own projection or view at t (the matrix stack's top is the result) */
static void At(EeCtx *c, void (*fn)(EeCtx *), uint32_t cam, uint32_t ra, float t)
{
    GP(4) = cam;
    GP(31) = ra;
    __builtin_memcpy(&c->f[12], &t, 4);
    fn(c);
}
static void Projection(EeCtx *c, uint32_t cam, uint32_t ra, float t, float own)
{
    if (own != 0.0f || t == 0.0f) {
        At(c, f_002378E8_t, cam, ra, t);
        return;
    }
    HfrCam *h = &g_h;
    float top[16], now[16], rig[16];
    GetTop(c, top);
    At(c, f_002379A0_t, cam, kDrawViewRa, 0.0f); /* a cut changes the field of view too */
    GetTop(c, now);
    SetTop(c, top);
    Track(cam, now);
    At(c, f_002378E8_t, cam, ra, 0.0f);
    GetTop(c, now);
    SetTop(c, top);
    if (h->pserial != gt4s_hfr_serial) {
        h->havePP = h->pserial + 1u == gt4s_hfr_serial;
        for (int i = 0; i < 16; i++) h->pprev[i] = h->pnow[i];
        h->pserial = gt4s_hfr_serial;
    }
    for (int i = 0; i < 16; i++) h->pnow[i] = now[i];
    if (h->cut) {
        At(c, f_002378E8_t, cam, ra, 0.0f);
        return;
    }
    At(c, f_002378E8_t, cam, ra, 1.0f / 65536.0f);
    GetTop(c, rig);
    int same = 1;
    for (int i = 0; i < 16; i++) {
        const float m = Abs(now[i]);
        if (Abs(rig[i] - now[i]) > 1e-3f * (m > 1.0f ? m : 1.0f)) same = 0;
    }
    SetTop(c, top);
    if (same && h->havePP) {
        At(c, f_002378E8_t, cam, ra, 1.0f);
        GetTop(c, rig);
        SetTop(c, top);
        for (int i = 0; i < 16; i++) {
            const float m = Abs(h->pprev[i]);
            if (Abs(rig[i] - h->pprev[i]) > 1e-3f * (m > 1.0f ? m : 1.0f)) same = 0;
        }
    }
    At(c, f_002378E8_t, cam, ra, same ? t : 0.0f);
}
static void View(EeCtx *c, uint32_t cam, uint32_t ra, float t, float own)
{
    HfrCam *h = &g_h;
    float top[16], now[16], rig[16];
    GetTop(c, top);
    At(c, f_002379A0_t, cam, ra, own);
    if (own != 0.0f) {
        if (t != own) {
            SetTop(c, top);
            At(c, f_002379A0_t, cam, ra, t);
        }
        return;
    }
    GetTop(c, now);
    Track(cam, now);
    if (t == 0.0f)
        return;
    SetTop(c, top);
    At(c, f_002379A0_t, cam, ra, 1.0f / 65536.0f);
    GetTop(c, rig);
    h->rigBad = !SameView(rig, now);
    if (!h->rigBad && h->havePrev) {
        SetTop(c, top);
        At(c, f_002379A0_t, cam, ra, 1.0f);
        GetTop(c, rig);
        h->rigBad = !SameView(rig, h->prev);
    }
    SetTop(c, top);
    if (h->cut) {
        SetTop(c, now);
        return;
    }
    if (!h->rigBad) {
        At(c, f_002379A0_t, cam, ra, t);
        return;
    }
    if (!h->havePrev && !h->haveGap) {
        SetTop(c, now);
        return;
    }
    const float w = h->havePrev ? t : t / (float)h->gap;
    float m[16];
    for (int i = 0; i < 16; i++) m[i] = h->prev[i] * w + now[i] * (1.0f - w);
    SetTop(c, m);
}

/* ---- 0x002378E8 the race camera's projection [0x00373490] (a0: cam, f12: t) ---- */
void f_002378E8(EeCtx *c)
{
    const uint32_t ra = G32(31), cam = G32(4);
    if (ra != kDrawProjectionRa) {
        f_002378E8_t(c);
        return;
    }
    float t;
    __builtin_memcpy(&t, &c->f[12], 4);
    Projection(c, cam, ra, t, t - gt4s_hfr_t);
    if (!LookCar(cam))
        return;
    float p[16];
    GetTop(c, p);
    gt4_chase_projection(p);
    SetTop(c, p);
}

/* ---- 0x002379A0 the race camera's view [0x00373548] (a0: cam, f12: t) ----
 * The picture's view is final on return: Ultracam replaces it, then the look turns it. */
void f_002379A0(EeCtx *c)
{
    const uint32_t ra = G32(31), cam = G32(4);
    if (ra != kDrawViewRa) {
        f_002379A0_t(c);
        return;
    }
    float t;
    __builtin_memcpy(&t, &c->f[12], 4);
    const float hfrT = gt4s_hfr_t, t0 = t - hfrT;
    View(c, cam, ra, t, t0);
    const uint32_t a = LookCar(cam);
    const int kind = a ? 1 : 0;
    float pivot[3] = { 0 }, pivot0[3] = { 0 }, ang[3] = { 0 }, ang0[3] = { 0 };
    if (a) {
        pivot[0] = Blend(a, t, 0x910, 0x8F4), pivot0[0] = Blend(a, t0, 0x910, 0x8F4);
        pivot[1] = Blend(a, t, 0x914, 0x8F8), pivot0[1] = Blend(a, t0, 0x914, 0x8F8);
        pivot[2] = Blend(a, t, 0x918, 0x8FC), pivot0[2] = Blend(a, t0, 0x918, 0x8FC);
        ang[0] = Blend(a, t, 0x928, 0x68C), ang0[0] = Blend(a, t0, 0x928, 0x68C);
        ang[1] = Blend(a, t, 0x92C, 0x690), ang0[1] = Blend(a, t0, 0x92C, 0x690);
        ang[2] = Blend(a, t, 0x930, 0x694), ang0[2] = Blend(a, t0, 0x930, 0x694);
    }
    if (Trace()) {
        static unsigned logged = ~0u;
        if (logged != g_serial && (g_serial % 60) == 0) {
            logged = g_serial;
            const uint32_t idx = R32(cam + 0xA4C), win = cam + 0x10 + idx * 0x1B4, peer = R32(win + 0x160);
            gt4_dbg("specii camera: cam %08X idx %u peer %08X view id %d car %08X at %.2f %.2f %.2f heading %.3f t %.3f",
                    cam, idx, peer, peer ? (int)R32(peer + 0x184) : -1, a, pivot[0], pivot[1], pivot[2], ang[2], t);
        }
    }
    float m[16];
    GetTop(c, m);
    gt4_chase_view(m, kind, kind ? pivot0 : 0, kind ? pivot : 0, ang0, ang, g_serial, hfrT);
    gt4_look_view(m, kind, kind ? pivot : 0, g_serial, hfrT);
    SetTop(c, m);
}
