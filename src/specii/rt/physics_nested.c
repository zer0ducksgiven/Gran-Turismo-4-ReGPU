/* The nested pieces of Spec II's car physics above 60 Hz (rt/physics.c runs the conductor step in n
 * ticks a frame): retail's nested fixes (docs/PHYSICS-360HZ.md, "Nested fixes") on the beta's twins.
 * Each is the translation itself at n = 1 (and outside the tick loop, where gt4s_phys_div is 1).
 * The springs with 1/60 written in (0x002216E8, 0x002139D8, 0x00220898, 0x0020CFF0 [3F9D00, 350D40,
 * 35DC08, 40CC58]) are patched in the translation instead: src/specii/tick_dt.txt.
 * Spec II addresses [retail]. The beta's car data past +0x104 sits +0x20 on retail's, its wheels are
 * 0xF4 apart (retail 0xEC). */
#include "../ee_ctx.h"

extern int gt4s_phys_tick, gt4s_phys_last, gt4s_phys_half, gt4s_phys_force;
extern unsigned gt4s_phys_serial;
extern int gt4s_replay_div;

#define R8(a)   (*(uint8_t *)E_PTR(a))
#define R16(a)  (*(uint16_t *)E_PTR(a))
#define S16(a)  (*(int16_t *)E_PTR(a))
#define R32(a)  (*(uint32_t *)E_PTR(a))
#define FP(a)   ((uint32_t *)E_PTR(a))
static inline uint32_t fbits(float f) { union { float f; uint32_t u; } v; v.f = f; return v.u; }

/* inside a tick loop of n > 1 (gt4s_phys_force: the n > 1 code at n = 1, a test of its transcription) */
#define TICKS() (gt4s_phys_div > 1 || gt4s_phys_force)
#define SKIP_NOT_FIRST() (gt4s_phys_div > 1 && gt4s_phys_tick != 0)
#define SKIP_NOT_LAST() (gt4s_phys_div > 1 && !gt4s_phys_last)

/* ------------------------------------------------------------------ the car's step [3658A0] */
/* 0x00229D38: step spd/(60n) s and rate 60n/spd (spd at +0x568, step +0x56C, rate +0x570) */
void f_00229D38_t(EeCtx *c);
void f_00229D38(EeCtx *c)
{
    const uint32_t car = G32(4);
    const int n = gt4s_phys_div;
    f_00229D38_t(c);
    if (n > 1) {
        const uint32_t spd = R32(car + 0x568);
        *FP(car + 0x56C) = gt4s_fmul(spd, fbits(1.0f / (60.0f * (float)n)));
        *FP(car + 0x570) = gt4s_fdiv(fbits(60.0f * (float)n), spd);
    }
}

/* the springs' 1/60 s (tick_dt.txt): a tick inside a loop of n > 1 */
uint32_t gt4s_phys_tick_dt(void)
{
    static int n_;
    static uint32_t dt_;
    const int n = gt4s_phys_div;
    if (n <= 1)
        return 0x3C888888u;
    if (n != n_)
        n_ = n, dt_ = fbits(0.016666666f / (float)n);
    return dt_;
}

/* ------------------------------------------------------------------ the engine pass [357700] */
/* Its frame-counted calls run on tick 0 only: 0x0021EF58 [35C0B8], 0x0021D910 [35ACB0] and the
   beta's own 0x00222E00 (a byte countdown at +0x804); the pass itself counts the halfword at
   +0x7A4 down inline, so on later ticks it is bumped first and the decrement cancels it. */
void f_0021EF58_t(EeCtx *c);
void f_0021EF58(EeCtx *c) { if (!SKIP_NOT_FIRST()) f_0021EF58_t(c); }
void f_0021D910_t(EeCtx *c);
void f_0021D910(EeCtx *c) { if (!SKIP_NOT_FIRST()) f_0021D910_t(c); }
void f_00222E00_t(EeCtx *c);
void f_00222E00(EeCtx *c) { if (!SKIP_NOT_FIRST()) f_00222E00_t(c); }
void f_0021A2D8_t(EeCtx *c);
void f_0021A2D8(EeCtx *c)
{
    if (SKIP_NOT_FIRST()) {
        uint16_t *p = (uint16_t *)E_PTR(G32(4) + 0x7A4);
        if (*p != 0)
            *p = (uint16_t)(*p + 1);
    }
    f_0021A2D8_t(c);
}

/* ------------------------------------------------------------------ driver aids [3F79A0] */
/* 0x00223308 [35FC68]: the aid hold counter (u16 at +0x62A) counts down on tick 0; v0 = its value */
void f_00223308_t(EeCtx *c);
void f_00223308(EeCtx *c)
{
    if (SKIP_NOT_FIRST()) {
        GP(2) = R16(G32(4) + 0x62A);
        return;
    }
    f_00223308_t(c);
}

/* ------------------------------------------------------------------ drivetrain [3535B0] */
/* gear choice 0x00214AC8 / 0x00214BB0 [351DC8 / 351EB0] on the last tick (only 0x00215FF0 calls them) */
void f_00214AC8_t(EeCtx *c);
void f_00214AC8(EeCtx *c) { if (!SKIP_NOT_LAST()) f_00214AC8_t(c); }
void f_00214BB0_t(EeCtx *c);
void f_00214BB0(EeCtx *c) { if (!SKIP_NOT_LAST()) f_00214BB0_t(c); }
/* 0x00217860 [354CE8]: the 30-frame sampler on tick 0 */
void f_00217860_t(EeCtx *c);
void f_00217860(EeCtx *c) { if (!SKIP_NOT_FIRST()) f_00217860_t(c); }
/* 0x002176F0 [354B78]: the hold counter (byte +0x608) counts on tick 0; it decrements inline, so
   on later ticks it is bumped first (and put back if the call skipped the decrement) */
void f_002176F0_t(EeCtx *c);
void f_002176F0(EeCtx *c)
{
    if (SKIP_NOT_FIRST()) {
        uint8_t *cnt = (uint8_t *)E_PTR(G32(4) + 0x104 + 0x504);
        const uint8_t pre = *cnt;
        if (pre != 0 && pre != 255) {
            *cnt = (uint8_t)(pre + 1);
            f_002176F0_t(c);
            if (*cnt == (uint8_t)(pre + 1))
                *cnt = pre;
            return;
        }
    }
    f_002176F0_t(c);
}

/* ------------------------------------------------------------------ turbo levels [3554A0] */
/* 0x00218040: the levels carry the fraction the 16-bit truncation drops, and f508's halving per
   call becomes 1-0.5^(1/n) per tick. At n = 1 the translation. */
void f_002118A0(EeCtx *c);   /* [34ECF0] the engine curve: f0 */
void f_00217FB0(EeCtx *c);   /* [355410] */
static const float kHalve[16] = {0.5f, 0.292893219f, 0.206299474f, 0.159103585f, 0.129449437f,
    0.109101282f, 0.0942763357f, 0.0829959568f, 0.0741252877f, 0.0669670085f, 0.0610690893f,
    0.0561256873f, 0.0519224857f, 0.048304847f, 0.0451583961f, 0.0423967193f};
typedef struct { uint32_t car; uint32_t rest[2]; } Carry;
static Carry g_carry[16];
void gt4s_carry_reset(void)
{
    for (int i = 0; i < 16; i++)
        g_carry[i].car = 0;
}
static uint32_t *carry_for(uint32_t car)
{
    int fr = -1;
    for (int i = 0; i < 16; i++) {
        if (g_carry[i].car == car)
            return g_carry[i].rest;
        if (fr < 0 && g_carry[i].car == 0)
            fr = i;
    }
    if (fr < 0)
        fr = (int)((car >> 4) & 15);
    g_carry[fr].car = car;
    g_carry[fr].rest[0] = g_carry[fr].rest[1] = 0;
    return g_carry[fr].rest;
}
static uint32_t curve(EeCtx *c, uint32_t engd, int16_t a, int16_t b, uint32_t scratch)
{
    GP(4) = SX(engd);
    GP(5) = (uint64_t)(int64_t)a;
    GP(6) = (uint64_t)(int64_t)b;
    GP(7) = SX(scratch);
    f_002118A0(c);
    return c->f[0];
}
#define K_ZERO 0x00000000u
#define K_ONE  0x3F800000u
#define K_HALF 0x3F000000u
void f_00218040_t(EeCtx *c);
void f_00218040(EeCtx *c)
{
    if (!TICKS()) {
        f_00218040_t(c);
        return;
    }
    const uint32_t self = G32(4);
    const uint32_t input = c->f[12];
    const uint64_t sp0 = GP(29);
    const uint32_t st = self + 0x104;
    const uint32_t eng = R32(self + 0x10);
    const uint32_t engd = eng + 0x140;
    const uint32_t stepf = R32(self + 0x56C);
    uint32_t ratioOut = input, result;
    GP(29) = sp0 - 0x60; /* the translation's frame: scratch for the curve */
    const uint32_t scratch = (uint32_t)GP(29);

    if (gt4s_fcmp(R32(engd + 0xFC), K_ZERO) == 0) {
        *FP(st + 0x510) = input;
        R8(st + 0x622) = 0;
        *FP(st + 0x520) = input;
    } else {
        const int16_t s4FA = S16(st + 0x51A);
        const uint32_t ref = curve(c, engd, s4FA, s4FA, scratch);
        const uint32_t prev = R32(st + 0x510);
        *FP(st + 0x520) = prev;
        const uint32_t targetRatio = gt4s_fdiv(gt4s_fmul(prev, gt4s_cvtsw(S16(st + 0x51A))), ref);
        uint32_t *rest = gt4s_phys_div > 1 ? carry_for(self) : 0;
        uint32_t lv = self + 0x618, off = 0xE0;
        for (int count = 1; count >= 0; count--, lv += 2, off += 4) {
            if (gt4s_fcmp(R32(eng + 0x144 + off), K_ZERO) != 0) {
                uint32_t step = gt4s_fmul(gt4s_fmul(gt4s_fsub(targetRatio, gt4s_cvtsw(S16(lv))),
                                                    R32(eng + 0x14C + off)), stepf);
                if (rest) {
                    step = gt4s_fadd(step, rest[1 - count]);
                    rest[1 - count] = gt4s_fsub(step, gt4s_cvtsw(gt4s_cvtws(step)));
                }
                const uint32_t nl = (uint32_t)R16(lv) + (uint32_t)gt4s_cvtws(step);
                R16(lv) = (uint16_t)nl;
                if ((int32_t)(nl << 16) < 0)
                    R16(lv) = 0;
            }
        }
        const uint32_t cv = curve(c, engd, S16(st + 0x514), S16(st + 0x516), scratch);
        const uint32_t target = gt4s_fmul(input, cv);
        uint32_t bias = gt4s_fsub(K_HALF, gt4s_fmul(gt4s_fmul(gt4s_cvtsw(S16(st + 0x51A)), 0x39800000u), 0x3E800000u));
        if (gt4s_fcmp(bias, 0x3D800000u) < 0)
            bias = 0x3D800000u;
        const uint8_t sw = R8(st + 0x623);
        *FP(st + 0x524) = 0;
        {
            const uint32_t drive = gt4s_fadd(target, gt4s_fmul(gt4s_fsub(K_ONE, input), bias));
            const uint32_t f508 = R32(st + 0x528);
            if (gt4s_phys_div > 1) {
                const uint32_t a = fbits(kHalve[(gt4s_phys_div > 16 ? 16 : gt4s_phys_div) - 1]);
                *FP(st + 0x528) = gt4s_fadd(f508, gt4s_fmul(gt4s_fsub(drive, f508), a));
            } else {
                *FP(st + 0x528) = gt4s_fmul(gt4s_fadd(f508, drive), K_HALF);
            }
        }
        if (sw == 0) {
            if (gt4s_fcmp(input, 0x3F400000u) < 0) {
                uint32_t t = gt4s_fsub(R32(st + 0x510), 0x3F4CCCCCu);
                const uint32_t f504 = R32(st + 0x524);
                if (gt4s_fcmp(t, f504) < 0)
                    t = f504;
                R8(st + 0x623) = 1;
                *FP(st + 0x524) = gt4s_fmul(t, 0x3B800000u);
            }
        } else if (sw == 1) {
            if (gt4s_fcmp(0x3F666666u, input) < 0)
                R8(st + 0x623) = 0;
        }
        ratioOut = K_ONE;
        *FP(st + 0x510) = target;
        if (!(gt4s_fcmp(ref, target) <= 0))
            ratioOut = gt4s_fdiv(target, ref);
        {
            const uint16_t a = R16(st + 0x514);
            R16(st + 0x518) = a;
            if ((int32_t)a < (int32_t)S16(st + 0x516))
                R16(st + 0x518) = R16(st + 0x516);
        }
    }

    GP(4) = SX(self);
    c->f[12] = ratioOut;
    f_00217FB0(c);
    result = c->f[0];

    if (gt4s_fcmp(K_ZERO, R32(engd + 0xFC)) < 0) {
        const uint32_t b = gt4s_fsub(R32(st + 0x520), 0x3F400000u);
        if (gt4s_fcmp(b, K_ZERO) <= 0 || gt4s_fcmp(result, K_ZERO) <= 0) {
            R8(st + 0x622) = 1;
        } else {
            uint32_t t;
            if (gt4s_fcmp(0x4412FFFFu, result) <= 0)
                t = b;
            else
                t = gt4s_fmul(gt4s_fmul(b, result), 0x3ADEE95Du);
            int32_t lb = gt4s_cvtws(gt4s_fmul(gt4s_fmul(t, t), 0x43000000u));
            if (lb >= 0x80)
                lb = 0x7F;
            if (lb <= 0)
                lb = 1;
            R8(st + 0x622) = (uint8_t)lb;
        }
    }

    GP(4) = SX(self);
    c->f[12] = result;
    f_002176F0(c);
    c->f[0] = result;
    GP(29) = sp0;
}

/* ------------------------------------------------------------------ impact record [45BB60] */
/* 0x002E5238's last loop hands each item to 0x002E6408 [45CC60]: at n > 1 the record gets the
   frame's summed impact (+0x44C) and the frame's contacts (+0x440/+0x444) once, on the last tick.
   Items 0x4F4 apart from the object +12. 0x002E6408 has another caller (0x002E5618), hence g_inStep. */
void f_002E5238_t(EeCtx *c);
void f_002E6408_t(EeCtx *c);
static int g_inStep;
static uint32_t g_obj;
static uint32_t g_impact[16], g_contact[16][2];
void f_002E5238(EeCtx *c)
{
    const int in = g_inStep;
    const uint32_t obj = g_obj;
    g_inStep = 1;
    g_obj = G32(4);
    f_002E5238_t(c);
    g_inStep = in;
    g_obj = obj;
}
void f_002E6408(EeCtx *c)
{
    if (g_inStep && TICKS()) {
        const uint32_t item = G32(4);
        const uint32_t i = (item - (g_obj + 12)) / 0x4F4;
        if (i < 16) {
            uint32_t *imp = FP(item + 0x44C);
            uint32_t *hit = FP(item + 0x440);
            if (gt4s_phys_tick == 0) {
                g_impact[i] = 0;
                g_contact[i][0] = g_contact[i][1] = 0;
            }
            g_impact[i] = gt4s_fadd(g_impact[i], *imp);
            if (hit[0])
                g_contact[i][0] = hit[0];
            if (hit[1])
                g_contact[i][1] = hit[1];
            if (!gt4s_phys_last)
                return;
            if (gt4s_phys_div > 1)
                *imp = g_impact[i];
            if (!hit[0])
                hit[0] = g_contact[i][0];
            if (!hit[1])
                hit[1] = g_contact[i][1];
        }
    }
    f_002E6408_t(c);
}

/* ------------------------------------------------------------------ the shove [3F4C18] */
/* 0x002B3D18: each tick moves a car 1/n as far, so the shove (the camera's bump) is judged once a
   frame on the frame's summed move; the saved state is copied back every tick. */
void f_002B3D18_t(EeCtx *c);
void f_0020EBD0(EeCtx *c);
static uint32_t g_move[16][2];
void f_002B3D18(EeCtx *c)
{
    if (!TICKS()) {
        f_002B3D18_t(c);
        return;
    }
    const uint32_t self = G32(4);
    const uint32_t P = 0x661E78u; /* threshold +0x24, limit +0x28, base +0x2C, gain +0x34 */
    for (int32_t i = 0; i < (int32_t)R32(self + 0x23968); i++) {
        const uint32_t sv = self + 0x21D34 + (uint32_t)i * 0x4F4;
        const uint32_t pp = self + 0x20900 + (uint32_t)i * 0x30;
        GP(4) = SX(self);
        GP(5) = (uint64_t)(int64_t)i;
        f_0020EBD0(c);
        const uint32_t car = G32(2), body = car + 0x104;
        uint32_t *active = FP(pp + 0x24);
        if (R8(0x661E6Bu)) {
            if (*active == 0) {
                uint32_t d[3], a = 0, b = 0;
                for (int j = 0; j < 3; j++)
                    d[j] = gt4s_fsub(R32(sv + 0xC + 4 * j), R32(car + 0x668 + 4 * j));
                for (int j = 0; j < 3; j++) {
                    const uint32_t t1 = gt4s_fmul(R32(body + 0x18 + 4 * j), d[j]);
                    const uint32_t t0 = gt4s_fmul(R32(body + 0xC + 4 * j), d[j]);
                    b = gt4s_fadd(b, t1);
                    a = gt4s_fadd(a, t0);
                }
                int judge = 1;
                if (gt4s_phys_div > 1 && i < 16) {
                    if (gt4s_phys_tick == 0)
                        g_move[i][0] = g_move[i][1] = 0;
                    a = g_move[i][0] = gt4s_fadd(g_move[i][0], a);
                    b = g_move[i][1] = gt4s_fadd(g_move[i][1], b);
                    judge = gt4s_phys_last;
                }
                if (judge) {
                    uint32_t mag = gt4s_fsqrt(gt4s_fadd(gt4s_fmul(a, a), gt4s_fmul(b, b)));
                    const uint32_t thr = R32(P + 0x24);
                    if (gt4s_fcmp(thr, mag) < 0) {
                        const uint32_t lim = R32(P + 0x28);
                        uint32_t scale = K_ONE;
                        if (gt4s_fcmp(lim, mag) < 0) {
                            scale = gt4s_fdiv(lim, mag);
                            mag = lim;
                        }
                        const uint32_t k = gt4s_fdiv(gt4s_fadd(R32(P + 0x2C), gt4s_fmul(R32(P + 0x34), gt4s_fsub(mag, thr))), mag);
                        scale = gt4s_fmul(scale, k);
                        *active = 1;
                        *FP(pp + 0x20) = gt4s_fmul(b, scale);
                        *FP(pp + 0x1C) = gt4s_fmul(a, scale);
                    }
                }
            } else if (gt4s_phys_div <= 1 || gt4s_phys_last) {
                *active = 0;
            }
        } else {
            *active = 0;
        }
        for (int j = 0; j < 3; j++) {
            *FP(body + 4 * j) = R32(sv + 4 * j);
            *FP(car + 0x668 + 4 * j) = R32(sv + 0xC + 4 * j);
        }
        *FP(body + 0x590) = R32(sv + 0x20);
        *FP(body + 0x59C) = R32(sv + 0x2C);
    }
}

/* ------------------------------------------------------------------ surface grip [369888] */
/* 0x0022DBF8: the surface report (the conductor's vtable +0x1A0) and the edge counter (+0x74F, bit 0
   of +0x750) once a frame, on the last tick; the rest every tick. Off the last tick the report's
   slot points at the beta's empty 0x0020B6E8 for the call, and the counter bytes are put back. */
void f_0022DBF8_t(EeCtx *c);
void f_0022DBF8(EeCtx *c)
{
    const uint32_t p = G32(4);
    const uint32_t slot = R32(R32(p + 4) + 0x24204) + 0x1A0 + 4;
    if (!SKIP_NOT_LAST() || slot < 0x00600000u) { /* (a vtable below the mapped RAM: as is) */
        f_0022DBF8_t(c);
        return;
    }
    const uint8_t cnt = R8(p + 0x104 + 0x64B), fl = R8(p + 0x104 + 0x64C);
    const uint32_t fn = R32(slot);
    *FP(slot) = 0x0020B6E8u;
    f_0022DBF8_t(c);
    *FP(slot) = fn;
    R8(p + 0x104 + 0x64B) = cnt;
    R8(p + 0x104 + 0x64C) = fl;
}

/* ------------------------------------------------------------------ main dynamics [344530] */
/* 0x00204FA8 by gt4s_phys_half: 1 its continuous physics (every tick), 2 its per-call part (once a
   frame, after the ticks), 3 both in its order (a test of the split), 0 the translation. */
void f_0022E988(EeCtx *c);
void f_0022EC70(EeCtx *c);
void f_0022F6C0(EeCtx *c);
void f_0022FE70(EeCtx *c);
void f_002311A8(EeCtx *c);
void f_00216A88(EeCtx *c);
void f_0022B4B8(EeCtx *c);
void f_00212CD8(EeCtx *c);
void f_0022ABD8(EeCtx *c);
void f_002063D8(EeCtx *c);
void f_002068A0(EeCtx *c);
void f_00230CB8(EeCtx *c);
void f_00220230(EeCtx *c);
void f_00220AB0(EeCtx *c);
void f_00204B90(EeCtx *c);
void f_0022ADB0(EeCtx *c);
void f_0020B590(EeCtx *c);
void f_00204FA8_t(EeCtx *c);
#define CALL_A0(fn) do { GP(4) = SX(a0); fn(c); } while (0)
void f_00204FA8(EeCtx *c)
{
    const int half = gt4s_phys_half;
    if (half == 0) {
        f_00204FA8_t(c);
        return;
    }
    const uint32_t a0 = G32(4);
    const int tick = half != 2, frame = half != 1;
    if (tick) {
        CALL_A0(f_0022E988);
        CALL_A0(f_0022EC70);
        CALL_A0(f_0022F6C0);
        CALL_A0(f_0022FE70);
    }
    if (frame) {
        CALL_A0(f_002311A8);
        CALL_A0(f_00216A88);
        CALL_A0(f_0022B4B8);
        CALL_A0(f_00212CD8);
        CALL_A0(f_0022ABD8);
        CALL_A0(f_002063D8);
    }
    if (tick) {
        CALL_A0(f_002068A0);
        c->f[14] = R32(a0 + 0x104 + 0x590);
        c->f[12] = R32(a0 + 0x104 + 0x588);
        c->f[13] = R32(a0 + 0x104 + 0x58C);
        GP(5) = SX(a0 + 0x11C);
        GP(6) = SX(a0 + 0x128);
        GP(4) = SX(a0 + 0x110);
        f_00230CB8(c);
        GP(5) = 0;
        CALL_A0(f_00220230);
        CALL_A0(f_00220AB0);
    }
    if (frame) {
        CALL_A0(f_00204B90);
        CALL_A0(f_0022ADB0);
        CALL_A0(f_0020B590);
        /* (the translation's tail 0x0020B6E8 is an empty function) */
    }
}

/* ------------------------------------------------------------------ wheel ground contact [369DE8] */
/* With the physics in ticks the wheel leaves the ground on the PS2's test, over one 60 Hz step:
   where it would be a frame on from its state a frame ago, against where the road puts it now.
   Over a tick the margin (half the acceleration times the step squared) is tiny, and the course
   mesh's slope breaks lifted wheels for single ticks. */
typedef struct { uint32_t st; unsigned serial; int count, head; uint32_t pos[16], vel[16], acc[16]; } WheelHist;
static WheelHist g_wheel[64];
uint32_t gt4s_wheel_acc; /* the acceleration the contact predicts with (force over mass + g) */
void gt4s_wheel_history_reset(void)
{
    for (int i = 0; i < 64; i++) {
        g_wheel[i].st = 0;
        g_wheel[i].count = 0;
    }
}
static WheelHist *wheel_history(uint32_t st)
{
    int fr = -1;
    for (int i = 0; i < 64; i++) {
        if (g_wheel[i].st == st)
            return &g_wheel[i];
        if (fr < 0 && (g_wheel[i].st == 0 || g_wheel[i].serial + 600 < gt4s_phys_serial))
            fr = i;
    }
    if (fr < 0)
        fr = 0;
    g_wheel[fr].st = st;
    g_wheel[fr].count = 0;
    return &g_wheel[fr];
}
/* gen_patches.txt: the final air test of 0x0022E158 at n > 1 (st = s0, prm = s1, x = f23, the upper
   limit f25, dt f24); until a frame of history exists, the tick's own test (fpcond) */
int gt4s_wheel_air(EeCtx *c)
{
    const uint32_t st = G32(16), prm = G32(17);
    const int div = gt4s_phys_div;
    WheelHist *h = wheel_history(st);
    if (h->count && h->serial + 1 != gt4s_phys_serial)
        h->count = 0; /* a gap: start afresh */
    h->head = (h->head + 1) & 15;
    h->pos[h->head] = R32(st + 0x94);
    h->vel[h->head] = R32(st + 0x98);
    h->acc[h->head] = gt4s_wheel_acc;
    if (h->count < 16)
        h->count++;
    h->serial = gt4s_phys_serial;
    if (h->count < div)
        return (int)c->fpcond;
    const int j = (h->head - (div - 1)) & 15;
    const uint32_t step = gt4s_fmul(c->f[24], fbits((float)div));
    uint32_t far = gt4s_fadd(h->pos[j], gt4s_fmul(gt4s_fadd(h->vel[j], gt4s_fmul(gt4s_fmul(h->acc[j], K_HALF), step)), step));
    if (gt4s_fcmp(c->f[25], far) < 0)
        far = c->f[25];
    else if (gt4s_fcmp(far, R32(prm + 4)) < 0)
        far = R32(prm + 4);
    return gt4s_fcmp(far, c->f[23]) < 0;
}

/* ------------------------------------------------------------------ replays */
/* Replays hold one control packet a 60 Hz frame and re-run the physics: they replay true only at
   the rate they were recorded at. A tag in the header's +0xC8..+0x147 (zeroed by createReplayData
   0x0026C150 and read by nothing) holds it, written only above 60 Hz. */
typedef struct { char magic[8]; int32_t div; int32_t check; } RateTag;
static const char kRateMagic[8] = {'G', 'T', '4', 'P', 'C', 'H', 'Z', 0};
static void rate_load(uint32_t replay)
{
    const RateTag *t = (const RateTag *)E_PTR(replay + 0xC8);
    int div = 1, same = 1;
    for (int i = 0; i < 8; i++)
        same &= t->magic[i] == kRateMagic[i];
    if (same && t->check == (t->div ^ 0x5A17C0DE) && t->div >= 1 && t->div <= 16)
        div = t->div;
    gt4s_replay_div = div;
}
static void rate_save(uint32_t replay)
{
    if (gt4s_replay_div <= 1)
        return;
    RateTag *t = (RateTag *)E_PTR(replay + 0xC8);
    for (int i = 0; i < 8; i++)
        t->magic[i] = kRateMagic[i];
    t->div = gt4s_replay_div;
    t->check = gt4s_replay_div ^ 0x5A17C0DE;
}
/* the loaders and savers have the replay's header in a1 [retail twins] */
#define REPLAY_LOAD(A) void f_##A##_t(EeCtx *c); void f_##A(EeCtx *c) { rate_load(G32(5)); f_##A##_t(c); }
#define REPLAY_SAVE(A) void f_##A##_t(EeCtx *c); void f_##A(EeCtx *c) { rate_save(G32(5)); f_##A##_t(c); }
REPLAY_LOAD(002969A0) /* RaceSolitaire::loadDemoInputs [3EAD18] */
REPLAY_LOAD(002969E0) /* RaceSolitaire::loadReplayInputs [3EAD58] */
REPLAY_LOAD(002012F0) /* RaceLanBattle [338520] */
REPLAY_LOAD(0028A9F0) /* [RaceSinglePlayer::loadReplayInputs 3D5F00] */
REPLAY_LOAD(001B7BA0) /* RaceSplitBattleBase::loadReplayInputs [330368] */
REPLAY_LOAD(00281500) /* RaceFreeRun::loadReplayTheathre [3BA158] */
REPLAY_SAVE(00296A40) /* RaceSolitaire::saveReplayInputs [3EADB8] */
REPLAY_SAVE(00201318) /* RaceLanBattle [338548] */
REPLAY_SAVE(0028AA20) /* [RaceSinglePlayer::saveReplayInputs 3D5F30] */
REPLAY_SAVE(001B7C28) /* RaceSplitBattleBase::saveReplayInputs [3303F0] */

/* 0x0026ACD0 RaceBase::setRunMode [387CF0]: a race or its replay starting clears what the ticks
   carry outside the cars, so a replay re-runs from the state its race started from */
void f_0026ACD0_t(EeCtx *c);
void f_0026ACD0(EeCtx *c)
{
    gt4s_wheel_history_reset();
    gt4s_carry_reset();
    f_0026ACD0_t(c);
}

/* the conductor's race [+0] -> its RaceBase [+0x84] -> run mode [+0xD8C, retail +0xCC8]: 2 and up is playback */
int gt4s_replay_playback(EeCtx *c, uint32_t self)
{
    (void)c;
    const uint32_t race = R32(self);
    const uint32_t base = race ? R32(race + 0x84) : 0;
    return base && R32(base + 0xD8C) >= 2;
}
