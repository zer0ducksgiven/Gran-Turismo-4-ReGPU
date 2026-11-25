/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port: the game's frame loop, with a high frame rate mode for races (gt4.ini frame_interpolation).
   The simulation steps once a frame at 60 Hz as before (the update list); the race world is drawn
   twice a step. First with the render list as usual but half a step back (t = 0.5: the game's own
   render time parameter, see race func_0033EAB8), shown at the VBLANK; then the render list alone
   at the current step (t = 0), shown half a frame later (the presenter times it, GsEndFrame's
   presentAt). Each picture is handed to the display as it is shown (gt4_hfr_shown).
   The extra pass runs only when the last frame drew the race world and the update stepped the
   simulation (a paused race has nothing between two steps); outside races the loop is the PS2's.
   A missed VBLANK in a race gets a catch-up step (the update list alone), as fixed-step loops do. */
typedef int s32;
struct VObj;
struct VEntry { short delta; short index; void (*fn)(void *); };
struct VObj {
    char pad[0x5C];
    s32 f5C;
    char pad60[4];
    char *vt;
};
extern "C" void func_00100E40(s32 arg0);
extern "C" void func_00100EA0(void *buf);
extern "C" void func_00101430(void);
extern "C" void func_001015B8(void) throw();
extern "C" void func_00107730(void);
extern "C" void func_00107768(void);
extern "C" void func_00107788(void);
extern "C" void func_001077F8(void);
extern "C" void func_00107840(void);
extern "C" s32 func_00107878(s32);
extern "C" void func_004A0690(void);
extern "C" void func_004A06F0(void);
extern "C" void func_00576788(void *);
extern "C" void func_005767C0(void *);
extern "C" void func_00578B10(s32);
extern char D_006D67B0[];
extern char D_00617CB8[];
extern char D_00617CF8[];
extern VObj *D_00617D40;
extern VObj *D_00617D44;
extern s32 D_00617D48;
extern volatile s32 D_00617D84;

/* the flip of func_00107878 without its VBLANK wait (the host paced the picture already) */
struct E { char b[0x3C]; };
struct G { E e[2]; s32 cur; };
struct T { char pad[0x28]; s32 f28; char pad2[0x3C - 0x2C]; G g1; G g2; };
extern T D_006184D0;
extern G D_0061850C;
extern s32 D_006186E0;
extern "C" void func_00105510(void *, s32);
extern "C" void func_00105608(char *);
extern "C" void func_00107368(void *);
extern "C" void func_00107AD8(int);
extern "C" void func_004A11F8(s32);
extern "C" void func_004A1C98(void);
extern "C" void func_004A20C8(void);
extern "C" void func_004AA4A0(void);
extern "C" s32 func_005ADB30(s32, s32);
extern "C" s32 func_005ADB90(void);
static void hfr_flip(s32 arg0) {
    func_004AA4A0();
    func_004A1C98();
    func_00105510(D_0061850C.e + D_0061850C.cur, D_006186E0 ^ 1);
    s32 s2 = func_005ADB90();
    s32 s3 = func_005ADB30(s2, 1);
    func_004A20C8();
    char *b = (char *)&D_006184D0;
    func_00107368(b);
    func_00107AD8(*(s32 *)(b + 0x28) > 0);
    char *v1 = b + 0x3C;
    s32 t = 1 - *(s32 *)(v1 + 0x78);
    *(s32 *)(v1 + 0x78) = t;
    b = b + 0xB8;
    func_00105608(v1 + t * 0x3C);
    *(s32 *)(b + 0x78) = 1 - *(s32 *)(b + 0x78);
    if (arg0 == 0) func_004A11F8(0);
    func_005ADB30(s2, s3);
}

extern "C" int gt4_hfr_on(void);
extern "C" unsigned gt4_hfr_vsyncs(void);
extern "C" float gt4_hfr_fixed(void);
extern "C" void gt4_hfr_shown(int tick);
extern "C" unsigned gt4_hfr_now_us(void);
extern "C" void gt4_hfr_stats(int twice, unsigned slackUs, int missed, unsigned cost, int steps);
extern "C" unsigned gt4_hfr_load_us(void);
extern "C" {
float gt4port_hfr_t = 0.0f;  /* added to the race render's t (func_0033EAB8) */
s32 gt4port_hfr_race = 0;    /* the race world was drawn (func_0033EAB8) */
int gt4port_hfr_steps = 0;   /* simulation steps (RaceBase__updateRace) */
}

/* Every race step is drawn twice. The race steps 1/60 s a frame; a VBLANK the extra pass makes
   it miss costs a visible hitch but no game time (the loop's catch-up step). Only a machine whose
   render threads can't keep up drops the extra pass: 3 misses within 120 steps stop it for 600
   steps. GT4_HFR_RATE (test runs) draws a fixed share twice instead. */
static float g_acc = 0.0f;
static int g_hold = 0, g_step = 0, g_missAt[3] = { -1000, -1000, -1000 }, g_missIx = 0;
static unsigned g_lastVs = 0;
static int hfr_learn(unsigned vs) {
    const int missed = g_lastVs != 0 && vs - g_lastVs > 1 ? (int)(vs - g_lastVs - 1) : 0;
    g_lastVs = vs;
    g_step++;
    if (missed) {
        const int oldest = g_missAt[g_missIx];
        g_missAt[g_missIx] = g_step;
        g_missIx = (g_missIx + 1) % 3;
        if (g_step - oldest <= 120) g_hold = 600;
    }
    return missed;
}
static int hfr_decide(void) {
    const float fixed = gt4_hfr_fixed();
    if (fixed >= 0.0f) {
        g_acc += fixed;
        if (g_acc < 1.0f) return 0;
        g_acc -= 1.0f;
        return 1;
    }
    if (g_hold > 0) {
        g_hold--;
        return 0;
    }
    return 1;
}

extern "C" void func_001016E8(void) {
    s32 v = 0;
    func_00107730();
    func_00107788();
    if (D_00617D84 == 0) {
        do {
            func_004A0690();
            func_001077F8();
            if (v != 0) func_00578B10(1000);
            const int hfr = gt4port_hfr_race && gt4_hfr_on();
            gt4port_hfr_race = 0;
            gt4port_hfr_steps = 0;
            func_00100E40((s32)D_00617CB8); /* func_00101400: the update list, */
            const int twice = hfr && gt4port_hfr_steps != 0 && hfr_decide();
            gt4port_hfr_t = twice ? 0.5f : 0.0f;
            func_00100EA0(D_00617CF8);      /* then the render list */
            gt4port_hfr_t = 0.0f;
            func_00107840();
            func_004A06F0();
            func_00101430();
            func_001015B8();
            func_00576788(D_006D67B0);
            if (D_00617D48 != 0) {
                VObj *a = D_00617D40;
                if (a != 0 && a->f5C == 0) {
                    VEntry *e = (VEntry *)(a->vt + 0x48);
                    e->fn((char *)a + e->delta);
                }
                VObj *b = D_00617D44;
                if (b != 0) {
                    VEntry *e = (VEntry *)(b->vt + 0x10);
                    e->fn((char *)b + e->delta);
                }
                D_00617D40 = D_00617D44;
                D_00617D44 = 0;
                D_00617D48 = 0;
            }
            func_005767C0(D_006D67B0);
            const unsigned waitFrom = gt4_hfr_now_us();
            v = func_00107878(D_00617D84);
            if (hfr) {
                const unsigned slack = gt4_hfr_now_us() - waitFrom;
                const int missed = hfr_learn(gt4_hfr_vsyncs());
                const int stepped = gt4port_hfr_steps;
                gt4_hfr_shown(1);
                if (missed && stepped && D_00617D84 == 0) {
                    /* catch-up: the race steps 1/60 s a frame, so each missed VBLANK gets a step
                       of its own (the update list again, nothing drawn; at most two) and race time
                       keeps to real time; the extra pass is left out to win the time back */
                    for (int k = 0; k < missed && k < 2; k++)
                        func_00100E40((s32)D_00617CB8);
                }
                gt4_hfr_stats(twice, slack, missed, gt4_hfr_load_us(), gt4port_hfr_steps);
                if (twice && !missed && D_00617D84 == 0) {
                    /* the current step: the render list alone, shown half a frame on */
                    func_004A0690();
                    func_001077F8();
                    func_00100EA0(D_00617CF8);
                    func_00107840();
                    func_004A06F0();
                    func_00101430();
                    hfr_flip(D_00617D84);
                    gt4_hfr_shown(0); /* the presenter shows it half a frame after the VBLANK */
                }
            }
            if (!hfr) g_lastVs = 0; /* a gap outside the race world is no miss */
        } while (D_00617D84 == 0);
    }
    func_00107768();
}
