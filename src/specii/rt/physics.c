/* Car physics above 60 Hz in Spec II (GT4_PHYS_DIV=n, the launcher's physics rate): retail's 360 Hz
 * schedule (src/game/override/race/DynamicsConductor_DynamicsConductorBattle2P/func_0034DB30.cpp,
 * docs/PHYSICS-360HZ.md) on the beta's conductor step 0x002106E0 [retail func_0034DB30].
 *
 * The step's passes are of two kinds: continuous physics runs every tick (each car stepping
 * spd/(60n) s, rt/physics_nested.c's 0x00229D38); logic counted in 60 Hz frames runs once a frame at
 * its place in the order, the passes before the physics on the first tick and those after it once
 * the last tick is done (with the frame's step, spd/60). At n = 1, and wherever retail keeps n = 1
 * (network races, the solitary step, the network wait gate), the beta's own translation runs as is.
 *
 * The beta's step against retail's: the same passes in the same order, except
 *  - the per-car loop 20E2F0 / 214410 / 20DD30 / 215FF0 [3F7EA8, 351778, 3F79A0, 3535B0] runs the four
 *    for one car before the next, skipping cars whose state +0x58A is 4;
 *  - a vtable +0x30 test and +0x20A2D cut the cars stepped (two to one, or the first only);
 *  - after 21D2E8 [35A678] a per-car part list (25D468 count, 25CDC8 each, 0x1D80 apart from +0xA10);
 *  - the rubber band's switch has five cases (3 and 4: 0x00229498); no 35F658 or 3F71C8.
 * Beta offsets: count +0x23968, order +0x2396C, mode +0x20A24 (byte), countdowns +0x20A4C, vtable
 * +0x24204, the race at +0; per car: info at +0x104 (enabled +0x565, player +0x564, active +0x5E0,
 * timer +0x751 and its flag byte +0x750, rank +0x6D7, state +0x58A), rubber band result +0x5C8. */
#include "../ee_ctx.h"

extern int gt4_phys_div_env(void);    /* hal/phys_trace.cpp: GT4_PHYS_DIV, or the launcher's rate */
extern int gt4_envflag(const char *name);
extern void gt4_phys_replay_log(int div);

int gt4s_phys_div = 1;      /* ticks this frame (0x00229D38 reads it) */
int gt4s_phys_tick = 0;     /* the tick being run, 0..n-1 */
int gt4s_phys_last = 1;     /* it is the frame's last */
int gt4s_phys_half = 0;     /* 0x00204FA8: 0 all, 1 its physics, 2 its frame part */
unsigned gt4s_phys_serial = 0; /* counts ticks (the wheel contact keys its history on it) */
/* Replays hold one control packet a 60 Hz frame and re-run the physics, so they only replay true at
   the tick rate they were recorded at: live races note theirs here, the replay loaders set it from
   the replay's tag (none: 60 Hz). */
int gt4s_replay_div = 1;
/* GT4_PHYS_FORCE=1 (a test): the tick code at 60 Hz, which must race exactly as the translation does */
int gt4s_phys_force = 0;

void f_002106E0_t(EeCtx *c);
void f_002873E0(EeCtx *c);  /* is a network race [3C0E78] */
void f_0021ED00(EeCtx *c);  /* the request latch [35BE60] */
void f_0020EBD0(EeCtx *c);  /* entrant i [34C190] */
void f_00229D38(EeCtx *c);  /* the car's step [3658A0] */
void f_00204A18(EeCtx *c);  /* the state snapshot [343ED0] */
void f_002189D8(EeCtx *c);  /* [355E10] */
void f_0021F930(EeCtx *c);  /* [35CA60] */
void f_0020EC48(EeCtx *c);  /* [34C210] */
void f_00221C60(EeCtx *c);  /* [35DF80] */
void f_0021A2D8(EeCtx *c);  /* engine [357700] */
void f_0020AE30(EeCtx *c);  /* control [349FD0] */
void f_002200B0(EeCtx *c);  /* [35D1D0] */
void f_0020E2F0(EeCtx *c);  /* [3F7EA8] */
void f_00214410(EeCtx *c);  /* [351778] */
void f_0020DD30(EeCtx *c);  /* driver aids [3F79A0] */
void f_00215FF0(EeCtx *c);  /* drivetrain [3535B0] */
void f_002B2968(EeCtx *c);  /* [3F38D8] */
void f_00212F60(EeCtx *c);  /* impact latch [350308] */
void f_0029ABA8(EeCtx *c);  /* [3F12B0] */
void f_0029AC70(EeCtx *c);  /* [3F1368] */
void f_002B36D8(EeCtx *c);  /* car-vs-car awareness [3F4638] */
void f_002B1AE0(EeCtx *c);  /* [3F28B8] */
void f_00204E98(EeCtx *c);  /* [344420] */
void f_00204ED0(EeCtx *c);  /* [344458] */
void f_0022DBF8(EeCtx *c);  /* surface grip [369888] */
void f_00204FA8(EeCtx *c);  /* main dynamics [344530] */
void f_00215B18(EeCtx *c);  /* [352EA0] */
void f_0021D970(EeCtx *c);  /* [353218] */
void f_0021D2E8(EeCtx *c);  /* [35A678] */
void f_0025D468(EeCtx *c);
void f_0025CDC8(EeCtx *c);
void f_0022AA28(EeCtx *c);  /* [366588] */
void f_00229D70(EeCtx *c);  /* GetStandings [3658D8] */
void f_0021C048(EeCtx *c);  /* [359008] */
void f_0022A3C0(EeCtx *c);  /* [365E80] */
void f_00229498(EeCtx *c);
void f_00217618(EeCtx *c);  /* [354A78] */
void f_002B2590(EeCtx *c);  /* [3F3368] */
void f_00218430(EeCtx *c);  /* [355868] */
void f_0020EB20(EeCtx *c);  /* [34C0E0] */
void f_00335C80(EeCtx *c);  /* [4146E8] */

#define R8S(a)  (*(int8_t *)E_PTR(a))
#define R8(a)   (*(uint8_t *)E_PTR(a))
#define R16S(a) (*(int16_t *)E_PTR(a))
#define R32(a)  (*(uint32_t *)E_PTR(a))
#define W8(a, v)  (*(uint8_t *)E_PTR(a) = (uint8_t)(v))
#define W32(a, v) (*(uint32_t *)E_PTR(a) = (uint32_t)(v))

#define kCount     0x23968u
#define kOrder     0x2396Cu
#define kMode      0x20A24u
#define kCountdown 0x20A4Cu
#define kVtbl      0x24204u
#define kCut       0x20A2Du
#define kGrid      0x20BD8u

static void call1(EeCtx *c, void (*fn)(EeCtx *), uint32_t a0)
{
    c->gpr[4].d[0] = SX(a0);
    fn(c);
}
static void call2(EeCtx *c, void (*fn)(EeCtx *), uint32_t a0, uint32_t a1)
{
    c->gpr[5].d[0] = SX(a1);
    call1(c, fn, a0);
}
static uint32_t ent(EeCtx *c, uint32_t self, int i)
{
    call2(c, f_0020EBD0, self, (uint32_t)i);
    return G32(2);
}
#define EACH(fn) do { for (int i_ = 0; i_ < n; i_++) call1(c, fn, ent(c, self, i_)); } while (0)

/* a virtual call through the conductor's table: entry {s16 delta, s16 index, fn} */
static void vcall(EeCtx *c, uint32_t self, uint32_t off)
{
    const uint32_t e = R32(self + kVtbl) + off;
    c->gpr[4].d[0] = SX(self + (int32_t)R16S(e));
    gt4s_call(c, R32(e + 4));
}
/* the rubber band between two cars' infos: f = pair(a, b, f) */
static uint32_t pair(EeCtx *c, uint32_t self, uint32_t a, uint32_t b, uint32_t f)
{
    const uint32_t e = R32(self + kVtbl) + 0x20;
    c->gpr[5].d[0] = SX(a + 0x104);
    c->gpr[6].d[0] = SX(b + 0x104);
    c->f[12] = f;
    c->gpr[4].d[0] = SX(self + (int32_t)R16S(e));
    gt4s_call(c, R32(e + 4));
    return c->f[0];
}

/* every car's step for n ticks a frame (n = 1: the PS2's spd/60) */
static void set_dt(EeCtx *c, uint32_t self, int n, int ticks)
{
    const int keep = gt4s_phys_div;
    gt4s_phys_div = ticks;
    for (int i = 0; i < n; i++)
        call1(c, f_00229D38, ent(c, self, i));
    gt4s_phys_div = keep;
}

/* the aids scale these in place from values the control stage sets once a frame: the throttle
   (+0x5B8), the brake (+0x5B0, clamped down) and each wheel's factor (+0x164 + w*0xF4 + 0x64) */
#define kWheels 4
typedef struct { uint32_t throttle, brake, wheel[kWheels]; } Seeds;
static void seeds(uint32_t car, Seeds *s, int put)
{
    uint32_t *p[2 + kWheels] = { (uint32_t *)E_PTR(car + 0x5B8), (uint32_t *)E_PTR(car + 0x5B0) };
    for (int w = 0; w < kWheels; w++)
        p[2 + w] = (uint32_t *)E_PTR(car + 0x164 + w * 0xF4 + 0x64);
    uint32_t *v = &s->throttle;
    for (int k = 0; k < 2 + kWheels; k++) {
        if (put)
            *p[k] = v[k];
        else
            v[k] = *p[k];
    }
}

/* the conductor's run mode [retail race->course+0xCC8]: 2 and up is playback */
extern int gt4s_replay_playback(EeCtx *c, uint32_t self);

static void ticked(EeCtx *c, uint32_t self, int div);

void f_002106E0(EeCtx *c)
{
    const uint32_t self = G32(4);
    const int solitary = (int32_t)G32(5);
    int div = gt4_phys_div_env();
    if (div < 1)
        div = 1;
    call1(c, f_002873E0, R32(self));
    const int net = (int32_t)G32(2) != 0;
    if (net)
        div = 1;
    if (gt4s_replay_playback(c, self)) {
        div = gt4s_replay_div;
        gt4_phys_replay_log(div);
    } else {
        gt4s_replay_div = div;
    }
    static int force = -1;
    if (force < 0)
        force = gt4s_phys_force = gt4_envflag("GT4_PHYS_FORCE");
    /* the PS2's step: 60 Hz, a network race, the solitary step, the network wait gate */
    if ((div <= 1 && !force) || solitary || net || R8(self + kMode)) {
        c->gpr[4].d[0] = SX(self);
        c->gpr[5].d[0] = SX((uint32_t)solitary);
        f_002106E0_t(c);
        return;
    }
    ticked(c, self, div);
}

static void ticked(EeCtx *c, uint32_t self, int div)
{
    /* a guest frame for the callees, as the translation's */
    const uint64_t sp = c->gpr[29].d[0];
    c->gpr[29].d[0] = sp - 0x80;
    Seeds seed[8];

    /* the requests latch [35BE60] (mode 0: the enabled cars) */
    {
        const int count = (int32_t)R32(self + kCount);
        for (int i = 0; i < count; i++) {
            const uint32_t e = ent(c, self, i);
            if (R8(e + 0x565))
                call1(c, f_0021ED00, ent(c, self, i));
        }
    }

    int n = (int32_t)R32(self + kCount);
    vcall(c, self, 0x30);
    if (G32(2) && R32(R32(self) + 0xDC) && n == 2)
        n = 1;
    if (R8S(self + kCut))
        n = 1;

    const int saved_div = gt4s_phys_div, saved_tick = gt4s_phys_tick, saved_last = gt4s_phys_last;
    gt4s_phys_div = div;
    gt4s_phys_tick = 0;
    gt4s_phys_last = div == 1;
    if (div > 1)
        set_dt(c, self, n, 1);

    /* --- once a frame, before the physics --- */
    EACH(f_00204A18);
    EACH(f_002189D8);
    EACH(f_0021F930);
    call1(c, f_0020EC48, self);
    {
        const int counting = G32(2) != 0;
        for (int i = 0; i < n; i++) {
            const uint32_t info = ent(c, self, i) + 0x104;
            const uint32_t cd = self + kCountdown + 4u * (uint32_t)i;
            if (counting) {
                W8(info + 0x4DC, 1);
            } else if (R32(cd) != 0) {
                const uint32_t v = R32(cd) - 1;
                W32(cd, v);
                if (v == 0) {
                    c->gpr[5].d[0] = 4;
                    c->gpr[6].d[0] = R8(info + 0x460);
                    c->gpr[7].d[0] = 0;
                    call1(c, f_00221C60, R32(self));
                } else {
                    W8(info + 0x4DC, 1);
                }
            } else {
                W8(info + 0x4DC, 0);
            }
        }
    }

    /* --- the physics ticks --- */
    for (int k = 0; k < div; k++) {
        gt4s_phys_tick = k;
        gt4s_phys_last = k == div - 1;
        gt4s_phys_serial++;
        EACH(f_0021A2D8); /* (its frame-counted part on tick 0 only) */
        if (k == 0) {
            if (div > 1)
                set_dt(c, self, n, 1);
            EACH(f_0020AE30);
            EACH(f_002200B0);
            if (div > 1)
                set_dt(c, self, n, div);
        }
        for (int i = 0; i < n; i++) {
            const uint32_t e = ent(c, self, i);
            if (R8S(e + 0x58A) == 4)
                continue;
            call1(c, f_0020E2F0, e);
            call1(c, f_00214410, e);
            /* the aids scale the throttle, brake and wheel factors in place: each tick starts them
               from the first tick's */
            if (i < 8 && div > 1)
                seeds(e, &seed[i], k != 0);
            call1(c, f_0020DD30, e);
            call1(c, f_00215FF0, e);
        }
        EACH(f_002B2968);
        if (k == 0) {
            EACH(f_00212F60);
            /* (network races keep the PS2's step: no 29ABA8 / 29AC70 here) */
            for (int i = 0; i < n; i++) {
                const uint32_t info = ent(c, self, i) + 0x104;
                const uint32_t t = R8(info + 0x64D);
                if (t) {
                    W8(info + 0x64D, t - 1);
                    if (((t - 1) & 0xFF) == 0)
                        W8(info + 0x64C, R8(info + 0x64C) ^ 2);
                }
            }
        }
        vcall(c, self, 0x68); /* collisions */
        if (k == div - 1)
            call1(c, f_002B36D8, self);
        EACH(f_002B1AE0);
        EACH(f_00204E98);
        EACH(f_00204ED0);
        EACH(f_0022DBF8);
        gt4s_phys_half = div > 1 ? 1 : 3; /* (3: both halves in order, a test of the split) */
        EACH(f_00204FA8);
        gt4s_phys_half = 0;
        EACH(f_00215B18);
    }

    /* --- once a frame, after the physics (with the frame's step) --- */
    if (div > 1) {
        set_dt(c, self, n, 1);
        gt4s_phys_half = 2;
        EACH(f_00204FA8);
        gt4s_phys_half = 0;
    }
    EACH(f_0021D970);
    EACH(f_0021D2E8);
    for (int i = 0; i < n; i++) {
        const uint32_t parts = ent(c, self, i) + 0xA10;
        call2(c, f_0025D468, parts, ent(c, self, i));
        const int m = (int32_t)G32(2);
        for (int j = 0; j < m; j++)
            call2(c, f_0025CDC8, ent(c, self, i) + 0xA10 + 0x1D80u * (uint32_t)j, ent(c, self, i));
    }
    call1(c, f_0022AA28, self);
    vcall(c, self, 0x70);
    for (int i = 0; i < n; i++) {
        const uint32_t e = ent(c, self, i);
        const uint32_t v = R32(self + kVtbl) + 0x110;
        c->gpr[5].d[0] = SX(e);
        c->gpr[4].d[0] = SX(self + (int32_t)R16S(v));
        gt4s_call(c, R32(v + 4));
        const uint32_t r = c->f[0];
        W32(ent(c, self, i) + 0x5C8, r);
    }
    for (int i = 0; i < n; i++) {
        call2(c, f_00229D70, self, (uint32_t)i);
        call2(c, f_0021C048, self, G32(2));
    }
    vcall(c, self, 0x8);
    vcall(c, self, 0x78); /* line crossings and the lap clock */
    call1(c, f_0022A3C0, self);
    vcall(c, self, 0x18);
    {
        const uint32_t e = R32(self + kVtbl) + 0xC0;
        c->gpr[5].d[0] = 0;
        c->gpr[6].d[0] = SX((uint32_t)n);
        c->gpr[4].d[0] = SX(self + (int32_t)R16S(e));
        gt4s_call(c, R32(e + 4));
    }
    /* the rubber band: the leader and the last car still racing */
    {
        const int count = (int32_t)R32(self + kCount);
        int last = -1, leader = -1;
        for (int i = 0; i < count; i++) {
            const int idx = (int32_t)R32(self + kOrder + 4u * (uint32_t)i);
            if (R8S(ent(c, self, idx) + 0x58A) != 2) {
                last = idx;
                if (leader == -1)
                    leader = idx;
            }
        }
        if (last == -1)
            leader = 0;
#define ORD(i) ((int)(int32_t)R32(self + kOrder + 4u * (uint32_t)(i)))
#define CNT() ((int)(int32_t)R32(self + kCount))
        const uint32_t one = 0x3F800000u;
        const uint32_t sw = R32(self + kVtbl) + 0x148;
        c->gpr[4].d[0] = SX(self + (int32_t)R16S(sw));
        gt4s_call(c, R32(sw + 4));
        switch (G32(2)) {
        case 1:
            for (int i = 0; i < CNT(); i++)
                if (i != leader)
                    pair(c, self, ent(c, self, leader), ent(c, self, i), one);
            break;
        case 2: {
            const int rank = R8S(ent(c, self, leader) + 0x5D3);
            for (int i = 0; i < rank - 1; i++)
                pair(c, self, ent(c, self, ORD(i + 1)), ent(c, self, ORD(i)), one);
            for (int i = rank; i < CNT(); i++)
                pair(c, self, ent(c, self, ORD(i - 1)), ent(c, self, ORD(i)), one);
            break;
        }
        case 0: {
            const int base = R8S(ent(c, self, leader) + 0x5D3) - 1;
            uint32_t f = one;
            for (int i = base; i > 0; i--)
                f = pair(c, self, ent(c, self, ORD(i)), ent(c, self, ORD(i - 1)), f);
            f = one;
            for (int i = base; i < CNT() - 1; i++)
                f = pair(c, self, ent(c, self, ORD(i)), ent(c, self, ORD(i + 1)), f);
            break;
        }
        case 3:
        case 4:
            call1(c, f_00229498, self);
            break;
        default:
            break;
        }
#undef ORD
#undef CNT
    }
    EACH(f_00217618);
    EACH(f_002B2590);
    for (int i = 0; i < n; i++) {
        const uint32_t e = ent(c, self, i);
        if (R8(R32(e + 0x10) + 0x32) == 3)
            call1(c, f_00218430, e);
    }
    gt4s_phys_div = saved_div;
    gt4s_phys_tick = saved_tick;
    gt4s_phys_last = saved_last;

    call1(c, f_0020EB20, self);
    call1(c, f_00335C80, self + kGrid);
    c->gpr[29].d[0] = sp;
}
