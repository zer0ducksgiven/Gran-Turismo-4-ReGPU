/* Uncapped races in Spec II: retail's high frame rate race loop (src/game/override/startup/
 * unit_00101400/func_001016E8.cpp) on the beta's frame loop. The race steps 1/60 s a VBLANK as before
 * (the update list); its world is drawn more than once a step, each picture at the game's own render
 * time t (0 the step, 1 the one before: the cars' getters blend old * t + new * (1 - t)):
 *  - frame_interpolation: n pictures a step, picture k (n-1-k)/n back and shown k/n of a frame on;
 *  - physics above 60 Hz (gt4_race_free, the launcher's default): pictures one after another until
 *    the next VBLANK, each as far through the step as the screen will be when it shows.
 * The cars step n physics ticks a VBLANK above 60 Hz (rt/physics.c); the pictures in between come
 * from the game's own blend of the last two steps, as retail's do.
 *
 * Beta addresses [retail]:
 *   0x00100F18 the frame loop [0x001016E8]; its stop flag 0x0065FDE4 [D_00617D84]
 *   0x00100738 run a list [0x00100E40]: the update list 0x0065FD28 [D_00617CB8];
 *   0x00100798 the same for the render list 0x0065FD68 [0x00100EA0, D_00617CF8]
 *   0x00353A80 / 0x00353AD8 / 0x00353AB8 loop start / end [0x00107730 / 0x00107788 / 0x00107768]
 *   0x0059CEB0, 0x00353B48 before a frame [0x004A0690, 0x001077F8]; 0x00525460 [0x00578B10]
 *   0x00353B90, 0x0059CF10, 0x00100CD8, 0x00100DE8 after it [0x00107840, 0x004A06F0, 0x00101430,
 *     0x001015B8]
 *   0x00353BC8 the flip, after its VBLANK wait 0x0059EAF0 [0x00107878, 0x004A22C0]
 *   0x001EB0F8 the race draw (a0 self, ..., f12 t) [0x0033EAB8]
 * The beta's loop has no retail-style object swap after 0x00100DE8 (D_00617D40/44). */
#include "../ee_ctx.h"

/* host (src/hal/gs.cpp) */
extern int gt4_hfr_on(void);
extern int gt4_hfr_fixed(void);
extern int gt4_hfr_test_miss(void);
extern int gt4_hfr_test_flat(void);
extern unsigned gt4_hfr_display_cap(void);
extern unsigned gt4_hfr_vsyncs(void);
extern void gt4_hfr_shown(int k, int n);
extern unsigned gt4_hfr_now_us(void);
extern void gt4_hfr_stats(int pictures, unsigned slackUs, int missed, unsigned loadUs, int steps);
extern unsigned gt4_hfr_load_us(void);
extern void gt4_hfr_note(int from, int to, int missed, unsigned load, float render, float ee);
extern int gt4_hfr_limit(int which);
extern int gt4_hfr_render_behind(void);
extern int gt4_race_free(void);
extern float gt4_race_free_t(void);
extern int gt4_race_free_wait(unsigned vs);
extern void gt4_race_free_shown(int first);
extern int gt4_race_step_wait(int steps);
extern void gt4_race_step_drawn(void);

void f_0059CEB0(EeCtx *c);
void f_00353B48(EeCtx *c);
void f_00525460(EeCtx *c);
void f_00100738(EeCtx *c);
void f_00100798(EeCtx *c);
void f_00353B90(EeCtx *c);
void f_0059CF10(EeCtx *c);
void f_00100CD8(EeCtx *c);
void f_00100DE8(EeCtx *c);
void f_00353BC8(EeCtx *c);
void f_00353A80(EeCtx *c);
void f_00353AD8(EeCtx *c);
void f_00353AB8(EeCtx *c);

#define kStop       0x0065FDE4u
#define kUpdateList 0x0065FD28u
#define kRenderList 0x0065FD68u
#define STOP() (*(volatile int32_t *)E_PTR(kStop))

float gt4s_hfr_t;           /* added to the race draw's t (and the camera's: rt/camera.c) */
int gt4s_hfr_race;          /* the race world was drawn this frame */
int gt4s_hfr_steps;         /* race steps this frame (rt/race.c) */
unsigned gt4s_hfr_serial;   /* every race step's number */
static int g_noVsync;       /* the flip of a later picture: no VBLANK wait */

/* ---- the picture count a step (frame_interpolation), as retail's ---- */
#define HFR_MAX 16
static int g_n = 1, g_fit = 0, g_shown = 1;
static unsigned g_freeVs = 0, g_lastVs = 0, g_load = 0;
static float g_render[HFR_MAX + 1], g_ee[HFR_MAX + 1];
static unsigned g_step = 0, g_at[HFR_MAX + 1];
static unsigned g_tryAt = 0, g_tryWait = 300;
static int hfr_stale(int n) { return n == 1 || g_step - g_at[n - 1] > 600u; }
static void hfr_smooth(float *v, float x) { *v = *v > 0.0f ? *v + (x - *v) * 0.1f : x; }
static void hfr_seed(float *v, int n, float guess) { if (v[n] <= 0.0f || v[n] > guess) v[n] = guess; }
static float hfr_next(const float *v, int n)
{
    const float more = n > 1 && v[n - 1] > 0.0f && v[n] > v[n - 1] ? v[n] - v[n - 1] : v[n] / n;
    return v[n] + more;
}
static int hfr_learn(unsigned vs, unsigned slackUs)
{
    const int missed = g_lastVs != 0 && vs - g_lastVs > 1 ? (int)(vs - g_lastVs - 1) : 0;
    g_lastVs = vs;
    g_load = gt4_hfr_load_us();
    const int n = g_shown;
    g_step++;
    if (n == g_n)
        g_at[n] = g_step;
    hfr_smooth(&g_render[n], (float)(g_load < 25000u ? g_load : 25000u));
    hfr_smooth(&g_ee[n], (float)(slackUs < 16683u ? 16683u - slackUs : 0u));
    if (missed || (g_n > 1 && (g_render[g_n] > (float)gt4_hfr_limit(0) || g_ee[g_n] > (float)gt4_hfr_limit(3)))) {
        if (g_n > 1) {
            gt4_hfr_note(g_n, g_n - 1, missed, g_load, g_render[g_n], g_ee[g_n]);
            hfr_seed(g_render, g_n - 1, g_render[g_n] * (float)(g_n - 1) / (float)g_n);
            hfr_seed(g_ee, g_n - 1, g_ee[g_n] * (float)(g_n - 1) / (float)g_n);
            g_n--;
        }
        if (g_tryAt != 0 && g_step - g_tryAt <= 300u)
            g_tryWait = g_tryWait < 3600u ? g_tryWait * 2u : 3600u;
        else if (g_tryAt != 0)
            g_tryWait = 300u;
        g_tryAt = 0;
        g_fit = -(int)(g_tryWait > 300u ? g_tryWait : 300u);
    } else if (g_n < HFR_MAX && n == g_n && hfr_stale(g_n) && g_render[g_n] < (float)gt4_hfr_limit(2) && g_ee[g_n] < (float)gt4_hfr_limit(5)) {
        if (++g_fit >= 60) {
            gt4_hfr_note(g_n, g_n + 1, 0, g_load, g_render[g_n], g_ee[g_n]);
            g_render[g_n + 1] = g_render[g_n];
            g_ee[g_n + 1] = g_ee[g_n];
            g_at[g_n + 1] = g_step;
            g_n++, g_fit = 0, g_tryAt = g_step;
        }
    } else if (g_n < HFR_MAX && n == g_n && !hfr_stale(g_n) && hfr_next(g_render, g_n) < (float)gt4_hfr_limit(1) && hfr_next(g_ee, g_n) < (float)gt4_hfr_limit(4)) {
        if (++g_fit >= 60) {
            gt4_hfr_note(g_n, g_n + 1, 0, g_load, g_render[g_n], g_ee[g_n]);
            g_render[g_n + 1] = hfr_next(g_render, g_n);
            g_ee[g_n + 1] = hfr_next(g_ee, g_n);
            g_at[g_n + 1] = g_step;
            g_n++, g_fit = 0, g_tryAt = 0;
        }
    } else if (g_fit > 0) {
        g_fit = 0;
    } else if (g_fit < 0) {
        g_fit++;
    }
    return missed;
}
static int hfr_pictures(void)
{
    const int fixed = gt4_hfr_fixed();
    int n = fixed > 0 ? fixed : g_n;
    const unsigned cap = gt4_hfr_display_cap();
    if (cap && n > (int)cap)
        n = (int)cap;
    return n < 1 ? 1 : n > HFR_MAX ? HFR_MAX : n;
}

/* the beta's calls, each with the return address its own call site gives (wrappers look at it) */
static void Call(EeCtx *c, void (*fn)(EeCtx *), uint32_t ra) { GP(31) = ra; fn(c); }
static void RunList(EeCtx *c, uint32_t list, void (*fn)(EeCtx *), uint32_t ra) { GP(4) = list; Call(c, fn, ra); }
static void BeforeFrame(EeCtx *c)
{
    Call(c, f_0059CEB0, 0x100F58);
    Call(c, f_00353B48, 0x100F60);
}
static void AfterRender(EeCtx *c)
{
    Call(c, f_00353B90, 0x100F80);
    Call(c, f_0059CF10, 0x100F88);
    Call(c, f_00100CD8, 0x100F90);
}
static int Flip(EeCtx *c, int wait)
{
    g_noVsync = !wait;
    GP(4) = SX(STOP());
    Call(c, f_00353BC8, 0x100FA0);
    g_noVsync = 0;
    return (int)G32(2);
}
/* a later picture of the step: the render list alone, at t, then a flip without the VBLANK wait */
static void LaterPicture(EeCtx *c, float t)
{
    gt4s_hfr_t = gt4_hfr_test_flat() ? 0.0f : t;
    BeforeFrame(c);
    RunList(c, kRenderList, f_00100798, 0x100CC8);
    gt4s_hfr_t = 0.0f;
    AfterRender(c);
    /* the flip counts frames since a late one (0x6657BC, late flag 0x6657B8) from its VBLANK wait, and
       race drawing reads it (0x00353E78: under 4 = recently late). A later picture's flip waits for
       nothing, so it would count as on time and switch that mode inside a step; retail's later flips
       leave the game's state alone, so these do too */
    const uint32_t late = *(uint32_t *)E_PTR(0x006657B8u), since = *(uint32_t *)E_PTR(0x006657BCu);
    Flip(c, 0);
    *(uint32_t *)E_PTR(0x006657B8u) = late;
    *(uint32_t *)E_PTR(0x006657BCu) = since;
}

/* catch-up steps: race time keeps to real time. At most two, or five where the loop waited for the GPU
   (gt4_race_step_wait), as retail's catch_up */
static void CatchUp(EeCtx *c, int missed, int waited)
{
    for (int k = 0; k < missed && k < (waited ? 5 : 2); k++)
        RunList(c, kUpdateList, f_00100738, 0x100CBC);
}
static unsigned g_plainVs = 0; /* the last VBLANK with one picture a step and neither loop (0: not in a race) */

/* ---- 0x00100F18 the frame loop [0x001016E8] ---- */
void f_00100F18_t(EeCtx *c);
void f_00100F18(EeCtx *c)
{
    const uint64_t s0 = GP(16), s1 = GP(17), ra = GP(31);
    int v = 0;
    Call(c, f_00353A80, 0x100F30);
    Call(c, f_00353AD8, 0x100F38);
    while (STOP() == 0) {
        const int waited = gt4s_hfr_race ? gt4_race_step_wait(gt4s_hfr_steps) : 0;
        BeforeFrame(c);
        if (v) {
            GP(4) = 1000;
            Call(c, f_00525460, 0x100F70);
        }
        const int hfr = gt4s_hfr_race && gt4_hfr_on();
        const int fr = gt4s_hfr_race && !hfr && gt4_race_free() && gt4_hfr_display_cap() != 1u;
        gt4s_hfr_race = 0;
        gt4s_hfr_steps = 0;
        RunList(c, kUpdateList, f_00100738, 0x100CBC); /* 0x00100CA8: the update list, */
        const int n = hfr && gt4s_hfr_steps != 0 ? hfr_pictures() : 1;
        gt4s_hfr_t = gt4_hfr_test_flat() ? 0.0f : fr && gt4s_hfr_steps != 0 ? gt4_race_free_t() : (float)(n - 1) / (float)n;
        RunList(c, kRenderList, f_00100798, 0x100CC8); /* then the render list */
        gt4s_hfr_t = 0.0f;
        const int plain = !hfr && !fr && gt4s_hfr_race;
        if (plain)
            gt4_race_step_drawn(); /* (the VBLANK waited for below closes its frame) */
        AfterRender(c);
        Call(c, f_00100DE8, 0x100F98);
        const unsigned waitFrom = gt4_hfr_now_us();
        v = Flip(c, 1);
        if (hfr) {
            const unsigned slack = gt4_hfr_now_us() - waitFrom;
            const unsigned vs = gt4_hfr_vsyncs();
            const int missed = hfr_learn(vs, slack) + (gt4s_hfr_steps != 0 && gt4_hfr_test_miss());
            const int stepped = gt4s_hfr_steps;
            gt4_hfr_shown(0, n);
            if (missed && stepped && STOP() == 0)
                CatchUp(c, missed, waited);
            int shown = 1;
            for (int k = 1; k < n && !missed && STOP() == 0 && gt4_hfr_vsyncs() == vs && !gt4_hfr_render_behind(); k++) {
                LaterPicture(c, (float)(n - 1 - k) / (float)n);
                gt4_hfr_shown(k, n);
                shown++;
            }
            g_shown = shown;
            gt4_hfr_stats(shown, slack, missed, g_load, gt4s_hfr_steps);
        }
        if (fr) {
            const unsigned slack = gt4_hfr_now_us() - waitFrom;
            const unsigned vs = gt4_hfr_vsyncs();
            const int missed = (g_freeVs != 0 && vs - g_freeVs > 1u ? (int)(vs - g_freeVs - 1u) : 0) + (gt4s_hfr_steps != 0 && gt4_hfr_test_miss());
            g_freeVs = vs;
            const int stepped = gt4s_hfr_steps;
            gt4_race_free_shown(1);
            if (missed && stepped && STOP() == 0)
                CatchUp(c, missed, waited);
            int shown = 1;
            while (stepped && !missed && STOP() == 0 && gt4_race_free_wait(vs)) {
                LaterPicture(c, gt4_race_free_t());
                gt4_race_free_shown(0);
                shown++;
            }
            gt4_hfr_stats(shown, slack, missed, gt4_hfr_load_us(), gt4s_hfr_steps);
        }
        if (!hfr)
            g_lastVs = 0, g_shown = 1;
        if (!fr)
            g_freeVs = 0;
        if (plain) { /* (only what the wait for the GPU cost, as retail's) */
            const unsigned vs = gt4_hfr_vsyncs();
            if (waited && g_plainVs != 0 && vs - g_plainVs > 1u && gt4s_hfr_steps != 0 && STOP() == 0)
                CatchUp(c, (int)(vs - g_plainVs - 1u), 1);
            g_plainVs = vs;
        } else {
            g_plainVs = 0;
        }
        if (STOP() == 0)
            gt4s_spin(c);
    }
    Call(c, f_00353AB8, 0x100FB8);
    GP(16) = s0, GP(17) = s1, GP(31) = ra;
}

/* ---- 0x0059EAF0 the VBLANK wait [0x004A22C0]: none for a later picture's flip ---- */
void f_0059EAF0_t(EeCtx *c);
void f_0059EAF0(EeCtx *c)
{
    if (g_noVsync) {
        GP(2) = 0;
        return;
    }
    f_0059EAF0_t(c);
}

/* ---- 0x001EB0F8 the race draw [0x0033EAB8] (f12: t) ---- */
void f_001EB0F8_t(EeCtx *c);
void f_001EB0F8(EeCtx *c)
{
    gt4s_hfr_race = 1;
    if (gt4s_hfr_t != 0.0f) {
        float t;
        __builtin_memcpy(&t, &c->f[12], 4);
        t += gt4s_hfr_t;
        __builtin_memcpy(&c->f[12], &t, 4);
    }
    f_001EB0F8_t(c);
}
