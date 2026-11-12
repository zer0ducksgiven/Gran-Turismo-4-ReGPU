// Unit tests for src/vumath/vu_float.h (reference model of the VU FMAC float core).
//
// EVERY expected value below is hand-derived from the cited PCSX2 source, never produced by the
// code under test:
//   [OPS]   ref_src/pcsx2/pcsx2/VUops.cpp      [FLAGS] ref_src/pcsx2/pcsx2/VUflags.cpp
//   [CFG]   ref_src/pcsx2/pcsx2/Pcsx2Config.cpp:37-41 (MXCSR = masked | DAZ | FTZ | chop)
//   [TEK]   ref_src/ps2tek/ps2tek.html "MAC Flags" / "Status Flags" / "Clip Flags"
// Arithmetic expectations are IEEE-754 single results under the stated MXCSR rounding mode
// (worked out in the comments). Cases tagged "HOST:" depend on documented x86 SSE behaviour that
// PCSX2 inherits (default QNaN = 0xFFC00000, FTZ/DAZ semantics: Intel SDM vol.1 sections 4.8.3.1,
// 10.2.3.3 and 10.2.3.4); they are documented expectations of PCSX2-on-x86, not PS2 console facts.
//
// MAC bits used below ([TEK] "MAC Flags"): Zx=0008 Zy=0004 Zz=0002 Zw=0001, Sx=0080 .. Sw=0010,
// Ux=0800 .. Uw=0100, Ox=8000 .. Ow=1000. Status ([TEK] "Status Flags"): Z=1 S=2 U=4 O=8,
// sticky = same << 6.
#include <cstdint>
#include <cstdio>
#include <cstring>

#include <initializer_list>
#include "../../src/vumath/vu_float.h"
#include "../../src/hal/vu1_rt.h" // READ-ONLY: the port runtime, used only by test_differential

using namespace vumath;

static int g_total = 0, g_fail = 0;
static uint32_t g_hash = 2166136261u; // FNV-1a over every (got, exp) pair: build-to-build identity (determinism only; correctness is got==exp)

static void check(const char* id, uint32_t got, uint32_t exp)
{
    g_total++;
    for (int k = 0; k < 4; k++)
    {
        g_hash ^= (got >> (k * 8)) & 0xFFu;
        g_hash *= 16777619u;
        g_hash ^= (exp >> (k * 8)) & 0xFFu; // expectation too: the hash also pins the literal expected table
        g_hash *= 16777619u;
    }
    const bool ok = got == exp;
    if (!ok)
        g_fail++;
    std::printf("%s %-44s got=%08X exp=%08X\n", ok ? "ok  " : "FAIL", id, got, exp);
}
static void check4(const char* id, const glm::vec4& r, uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    char b[96];
    const uint32_t e[4] = {x, y, z, w};
    for (int k = 0; k < 4; k++)
    {
        std::snprintf(b, sizeof b, "%s.%c", id, "xyzw"[k]);
        check(b, vu_lane(r, k), e[k]);
    }
}

// float constants as bit patterns (IEEE-754 single)
enum : uint32_t
{
    P0 = 0x00000000u, N0 = 0x80000000u,
    F1 = 0x3F800000u, FM1 = 0xBF800000u, F2 = 0x40000000u, FM2 = 0xC0000000u, F3 = 0x40400000u, FM3 = 0xC0400000u,
    F4 = 0x40800000u, FM4 = 0xC0800000u, F5 = 0x40A00000u, FM5 = 0xC0A00000u, F6 = 0x40C00000u, FM6 = 0xC0C00000u,
    F7 = 0x40E00000u, F8 = 0x41000000u, F10 = 0x41200000u, F11 = 0x41300000u, F12 = 0x41400000u,
    F20 = 0x41A00000u, F22 = 0x41B00000u, F30 = 0x41F00000u, F33 = 0x42040000u, F50 = 0x42480000u,
    F100 = 0x42C80000u, FM100 = 0xC2C80000u, FHALF = 0x3F000000u, FMHALF = 0xBF000000u, F1_5 = 0x3FC00000u, FM1_5 = 0xBFC00000u,
    FMAX = 0x7F7FFFFFu, FMMAX = 0xFF7FFFFFu, PINF = 0x7F800000u, NINF = 0xFF800000u,
    QNAN = 0x7FC00000u, NQNAN = 0xFFC00000u, SNAN = 0x7F800001u,
    MINN = 0x00800000u,  // smallest normal, 2^-126
    DEN1 = 0x00000001u,  // smallest denormal, 2^-149
    DENMAX = 0x007FFFFFu // largest denormal
};

// configurations
enum Cfg
{
    D,  // PCSX2 default: MXCSR 0xFFC0 (chop, DAZ, FTZ), overflow clamp on, VU0
    C,  // chop only (no DAZ/FTZ): reaches the exponent-0 branch of VU_MAC_UPDATE
    CZ, // chop + DAZ, no FTZ
    N,  // IEEE nearest, no DAZ/FTZ: reaches the exponent-255 branch of VU_MAC_UPDATE
    NO, // as N, vu0Overflow off, executing VU0  (no clamping anywhere)
    N1, // as N, vu0Overflow off, vu1Overflow on, executing VU1 (results clamped, operands not)
    NV0, // as N, vu0Overflow on, vu1Overflow off, executing VU1 (operands clamped, results not)
    DH  // D + VuAddSubHack
};
static VuConfig make_cfg(Cfg k)
{
    VuConfig c;
    switch (k)
    {
    case D: break;
    case C: c.mxcsr = kMxcsrChopOnly; break;
    case CZ: c.mxcsr = kMxcsrChopOnly | (1u << 6); break;
    case N: c.mxcsr = kMxcsrNearestIeee; break;
    case NO: c.mxcsr = kMxcsrNearestIeee; c.vu0_overflow = false; break;
    case N1: c.mxcsr = kMxcsrNearestIeee; c.vu0_overflow = false; c.vu1_overflow = true; c.is_vu1 = true; break;
    case NV0: c.mxcsr = kMxcsrNearestIeee; c.vu0_overflow = true; c.vu1_overflow = false; c.is_vu1 = true; break;
    case DH: c.addsub_hack = true; break;
    }
    return c;
}
static const char* cfg_name(Cfg k)
{
    static const char* n[] = {"D", "C", "CZ", "N", "NO", "N1", "NV0", "DH"};
    return n[k];
}

// ------------------------------------------------------------------------------------------
// 1. operand conditioning, [OPS]:440-457 vuDouble
// ------------------------------------------------------------------------------------------
static void test_operand()
{
    struct V { Cfg c; uint32_t in, exp; };
    static const V v[] = {
        {D, P0, P0}, {D, N0, N0},                   // case 0x0: f &= 0x80000000
        {D, DEN1, P0}, {D, DENMAX, P0}, {D, 0x807FFFFFu, N0}, // denormals -> signed zero
        {D, MINN, MINN}, {D, F1, F1}, {D, FMAX, FMAX}, {D, FMMAX, FMMAX}, // normals pass
        {D, PINF, FMAX}, {D, NINF, FMMAX},          // case 0x7f800000 with CHECK_VU_OVERFLOW(0)
        {D, QNAN, FMAX}, {D, 0xFFFFFFFFu, FMMAX}, {D, SNAN, FMAX},
        {NO, PINF, PINF}, {NO, NQNAN, NQNAN}, {NO, DEN1, P0}, // overflow clamp off: exp 255 passes, denormal still zeroed
        {N1, PINF, PINF},                           // vuDouble uses index 0 even on VU1 ([OPS]:449)
        {NV0, PINF, FMAX},
    };
    for (unsigned k = 0; k < sizeof v / sizeof v[0]; k++)
    {
        char id[64];
        std::snprintf(id, sizeof id, "operand[%u] %s %08X", k, cfg_name(v[k].c), v[k].in);
        check(id, vu_operand(make_cfg(v[k].c), v[k].in), v[k].exp);
    }
}

// ------------------------------------------------------------------------------------------
// 2. VU_MAC_UPDATE, [FLAGS]:16-48, called directly on result bit patterns
// ------------------------------------------------------------------------------------------
static void test_mac_update()
{
    struct V { Cfg c; int shift; uint32_t pre, v, exp_ret, exp_mac; };
    static const V v[] = {
        // default: clears O,U,Z of the lane (0x1101<<shift), sign per bit 31
        {D, 3, 0x0000, F1, F1, 0x0000},
        {D, 3, 0xFFFF, F1, F1, 0x7777},            // 0xFFFF & ~0x0080 & ~0x8808
        {D, 0, 0x0000, FM1, FM1, 0x0010},
        {D, 0, 0x0000, FMAX, FMAX, 0x0000},
        {D, 1, 0x0000, MINN, MINN, 0x0000},
        // f == 0: Z set, O and U cleared (0x1100<<shift); sign bit still reported
        {D, 2, 0x0000, P0, P0, 0x0004},
        {D, 2, 0xFFFF, P0, P0, 0xBBBF},            // 0xFFFF & ~0x0040 & ~0x4400
        {D, 1, 0x0000, N0, N0, 0x0022},
        // exponent 0, non-zero: (mac & ~(0x1000<<s)) | (0x0101<<s), returns the sign only
        {C, 3, 0x0000, DEN1, P0, 0x0808},
        {C, 0, 0x0000, 0x80400000u, N0, 0x0111},
        {C, 0, 0xFFFF, DENMAX, P0, 0xEFEF},        // 0xFFFF & ~0x0010 & ~0x1000
        // HOST: with MXCSR.DAZ the compare "f == 0" ([FLAGS]:27) is true for a denormal, so
        // PCSX2's default takes the zero branch and returns the denormal bits unchanged
        {D, 3, 0x0000, DEN1, DEN1, 0x0008},
        {D, 0, 0x0000, 0x80400000u, 0x80400000u, 0x0011},
        {CZ, 2, 0x0000, DENMAX, DENMAX, 0x0004},
        // exponent 255: (mac & ~(0x0101<<s)) | (0x1000<<s), clamp to +-0x7f7fffff if enabled
        {D, 3, 0x0000, PINF, FMAX, 0x8000},
        {D, 2, 0x0000, NINF, FMMAX, 0x4040},
        {D, 1, 0xFFFF, PINF, FMAX, 0xFDDD},        // 0xFFFF & ~0x0020 & ~0x0202
        {D, 0, 0x0000, SNAN, FMAX, 0x1000},        // NaN compares unequal to 0 -> exponent switch
        {D, 0, 0x0000, NQNAN, FMMAX, 0x1010}, // s | 0x7f7fffff = 0x80000000|0x7f7fffff ([FLAGS]:41)
        {NO, 0, 0x0000, QNAN, QNAN, 0x1000},       // VU0, vu0Overflow off: returned as is
        {N1, 3, 0x0000, PINF, FMAX, 0x8000},       // VU1 uses vu1Overflow ([FLAGS]:38)
        {NV0, 3, 0x0000, PINF, PINF, 0x8000},       // VU1 with vu1Overflow off: not clamped
    };
    for (unsigned k = 0; k < sizeof v / sizeof v[0]; k++)
    {
        VuState s;
        s.cfg = make_cfg(v[k].c);
        s.macflag = v[k].pre;
        uint32_t ret;
        {
            const VuFpcrScope fpcr(s.cfg);
            ret = vu_mac_update(s, v[k].shift, v[k].v);
        }
        char id[64];
        std::snprintf(id, sizeof id, "mac_update[%u] %s ret", k, cfg_name(v[k].c));
        check(id, ret, v[k].exp_ret);
        std::snprintf(id, sizeof id, "mac_update[%u] %s mac", k, cfg_name(v[k].c));
        check(id, s.macflag, v[k].exp_mac);
    }
    // VU_MACx_CLEAR [FLAGS]:70-88 and VU_STAT_UPDATE :90-98
    VuState s;
    s.macflag = 0xFFFF; vu_mac_clear(s, 3); check("mac_clear x", s.macflag, 0x7777);
    s.macflag = 0xFFFF; vu_mac_clear(s, 2); check("mac_clear y", s.macflag, 0xBBBB);
    s.macflag = 0xFFFF; vu_mac_clear(s, 1); check("mac_clear z", s.macflag, 0xDDDD);
    s.macflag = 0xFFFF; vu_mac_clear(s, 0); check("mac_clear w", s.macflag, 0xEEEE);
    s.statusflag = 0xFFF;
    s.macflag = 0x0000; vu_stat_update(s); check("stat_update none", s.statusflag, 0x0);
    s.macflag = 0x0001; vu_stat_update(s); check("stat_update Z", s.statusflag, 0x1);
    s.macflag = 0x0080; vu_stat_update(s); check("stat_update S", s.statusflag, 0x2);
    s.macflag = 0x0200; vu_stat_update(s); check("stat_update U", s.statusflag, 0x4);
    s.macflag = 0x4000; vu_stat_update(s); check("stat_update O", s.statusflag, 0x8);
    s.macflag = 0x1248; vu_stat_update(s); check("stat_update ZSUO", s.statusflag, 0xF);
}

// ------------------------------------------------------------------------------------------
// 3. scalar arithmetic through the real ops, x lane only (dest = X): result bits + MAC
// ------------------------------------------------------------------------------------------
enum Op { ADD, SUB, MUL, MADD, MSUB };
static void test_scalar()
{
    const uint32_t Z = 0x0008, S = 0x0080, U = 0x0800, O = 0x8000;
    struct V { Op op; Cfg c; uint32_t acc, a, b, exp, mac; };
    static const V v[] = {
        // ---- ADD, PCSX2 default (round toward zero) ----
        {ADD, D, 0, F1, F1, F2, 0},
        {ADD, D, 0, F1, 0x33C00000u, F1, 0},           // 1 + 1.5*2^-24: chop -> 1.0 (nearest would give 3F800001)
        {ADD, D, 0, FM1, 0xB3C00000u, FM1, S},         // mirror image, negative
        {ADD, D, 0, F1, 0xB3000000u, 0x3F7FFFFFu, 0},  // 1 - 2^-25: chop -> 1 - 2^-24
        {ADD, D, 0, 0x4B800001u, F1, 0x4B800001u, 0},  // 16777218 + 1 = 16777219: chop -> 16777218
        {ADD, D, 0, FMAX, FMAX, FMAX, 0},              // overflow under chop = largest finite; exp 254 -> no O flag
        {ADD, D, 0, FMMAX, FMMAX, FMMAX, S},
        {ADD, D, 0, PINF, F1, FMAX, 0},                // operand Inf -> max; max + 1 chops to max
        {ADD, D, 0, PINF, NINF, P0, Z},                // max + -max = +0
        {ADD, D, 0, QNAN, NQNAN, P0, Z},               // NaNs are just +-max operands
        {ADD, D, 0, N0, N0, N0, S | Z},                // -0 + -0 = -0: sign and zero both set
        {ADD, D, 0, P0, N0, P0, Z},                    // +0 + -0 = +0 (not round-down)
        {ADD, D, 0, F1, FM1, P0, Z},
        {ADD, D, 0, DENMAX, DENMAX, P0, Z},            // denormal operands are zero
        {ADD, D, 0, 0x80000001u, P0, P0, Z},           // -denormal -> -0; -0 + +0 = +0
        {ADD, D, 0, 0x80000001u, N0, N0, S | Z},
        {ADD, D, 0, F1, DEN1, F1, 0},
        // ---- ADD, IEEE nearest (exercises the overflow branch) ----
        {ADD, N, 0, F1, 0x33C00000u, 0x3F800001u, 0},
        {ADD, N, 0, 0x4B800001u, F1, 0x4B800002u, 0},  // tie -> even mantissa
        {ADD, N, 0, FMAX, FMAX, FMAX, O},              // Inf -> O flag, stored clamped
        {ADD, N, 0, FMMAX, FMMAX, FMMAX, S | O},
        {ADD, NO, 0, FMAX, FMAX, PINF, O},             // clamp off: Inf stored
        {ADD, NO, 0, PINF, F1, PINF, O},
        {ADD, NO, 0, PINF, NINF, NQNAN, S | O},        // HOST: Inf-Inf = x86 default QNaN FFC00000
        {ADD, N1, 0, PINF, NINF, FMMAX, S | O},  // HOST: same NaN FFC00000, then s | 0x7f7fffff = FF7FFFFF ([FLAGS]:41)
        {ADD, N1, 0, PINF, F1, FMAX, O},               // operands not clamped (vu0 off), result clamped (vu1 on)
        {ADD, NV0, 0, PINF, PINF, PINF, O},             // operands clamped to max, max+max = Inf kept (vu1 off)
        // ---- SUB ----
        {SUB, D, 0, F3, F1, F2, 0},
        {SUB, D, 0, F1, F2, FM1, S},
        {SUB, D, 0, F1, F1, P0, Z},
        {SUB, D, 0, P0, P0, P0, Z},
        {SUB, D, 0, N0, P0, N0, S | Z},                // -0 - +0 = -0
        {SUB, D, 0, F1, 0x33000000u, 0x3F7FFFFFu, 0},  // 1 - 2^-25: chop
        {SUB, N, 0, F1, 0x33000000u, F1, 0},           // tie -> even = 1.0
        {SUB, D, 0, PINF, PINF, P0, Z},
        {SUB, D, 0, FMMAX, FMAX, FMMAX, S},
        {SUB, D, 0, MINN, 0x00800001u, N0, S | Z},     // HOST: exact result -2^-149 is flushed to -0 by FTZ: Z+S, no U
        {SUB, C, 0, MINN, 0x00800001u, N0, S | U | Z}, // no FTZ: denormal reaches [FLAGS]:33-35 -> U+Z, sign kept
        {SUB, C, 0, 0x00800001u, MINN, P0, U | Z},
        // ---- MUL ----
        {MUL, D, 0, F2, F3, F6, 0},
        {MUL, D, 0, F1_5, 0x3F800001u, 0x3FC00001u, 0}, // 1.5*(1+2^-23) = 1.5 + 1.5ulp: chop -> +1ulp
        {MUL, N, 0, F1_5, 0x3F800001u, 0x3FC00002u, 0}, // tie -> even
        {MUL, D, 0, FM2, F3, FM6, S},
        {MUL, D, 0, N0, F5, N0, S | Z},
        {MUL, D, 0, P0, FM5, N0, S | Z},
        {MUL, D, 0, N0, FM5, P0, Z},
        {MUL, D, 0, FMAX, F2, FMAX, 0},                // chop overflow
        {MUL, D, 0, FMAX, FM2, FMMAX, S},
        {MUL, N, 0, FMAX, F2, FMAX, O},
        {MUL, D, 0, MINN, FHALF, P0, Z},               // HOST: 2^-127 flushed by FTZ
        {MUL, D, 0, MINN, FMHALF, N0, S | Z},          // HOST: FTZ keeps the sign
        {MUL, D, 0, 0x0D800000u, 0x0D800000u, P0, Z},  // 2^-100 squared
        {MUL, C, 0, MINN, FHALF, P0, U | Z},           // denormal 00400000 -> U+Z, stored +0
        {MUL, C, 0, MINN, FMHALF, N0, S | U | Z},
        {MUL, C, 0, 0x0D800000u, 0x0D800000u, P0, Z},  // 2^-200 chops to exact +0: f == 0 -> Z only
        {MUL, N, 0, MINN, FHALF, P0, U | Z},
        {MUL, CZ, 0, MINN, FHALF, 0x00400000u, Z},     // HOST: DAZ without FTZ: denormal result "== 0" -> Z, bits kept
        {MUL, D, 0, DENMAX, FMAX, P0, Z},              // denormal operand is zero
        {MUL, D, 0, QNAN, F2, FMAX, 0},
        {MUL, D, 0, PINF, P0, P0, Z},                  // max * 0, no NaN
        {MUL, NO, 0, PINF, P0, NQNAN, S | O},          // HOST: Inf*0 = default QNaN when nothing clamps
        // ---- MADD: acc + fs*ft, product rounded separately ([OPS]:704-707) ----
        {MADD, D, F1, F2, F3, F7, 0},
        {MADD, D, FM6, F2, F3, P0, Z},
        {MADD, D, FM1_5, F1_5, 0x3F800001u, 0x34000000u, 0}, // product chops to 3FC00001; sum = 2^-23 (an FMA would give 1.5*2^-23)
        {MADD, N, FM1_5, F1_5, 0x3F800001u, 0x34800000u, 0}, // product rounds to 3FC00002; sum = 2^-22
        {MADD, D, PINF, F1, F1, FMAX, 0},
        {MADD, D, 0x00000005u, P0, P0, P0, Z},         // denormal ACC is zero
        {MADD, D, N0, N0, F1, N0, S | Z},
        {MADD, D, FMAX, FMAX, FMAX, FMAX, 0},
        {MADD, N, P0, FMAX, FMAX, FMAX, O},
        {MADD, N, FMMAX, FMAX, FMAX, FMAX, O},         // the Inf product is NOT clamped before the add: Inf + -max = Inf
        // ---- MSUB: acc - fs*ft ([OPS]:743-746) ----
        {MSUB, D, F7, F2, F3, F1, 0},
        {MSUB, D, F1, F2, F3, FM5, S},
        {MSUB, D, F6, F2, F3, P0, Z},
        {MSUB, D, 0x3FC00001u, F1_5, 0x3F800001u, P0, Z}, // chopped product equals ACC exactly
        {MSUB, D, N0, P0, F1, N0, S | Z},              // -0 - (+0) = -0
        {MSUB, D, FMMAX, FMAX, FMAX, FMMAX, S},
        {MSUB, N, FMAX, FMAX, FMAX, FMMAX, S | O},     // max - Inf = -Inf -> clamped
    };
    for (unsigned k = 0; k < sizeof v / sizeof v[0]; k++)
    {
        VuState s;
        s.cfg = make_cfg(v[k].c);
        s.macflag = 0xFFFF; // y/z/w must be cleared by the op (dest = X only)
        vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
        vu_set(s.vf[2], v[k].a, F1, F1, F1);
        vu_set(s.vf[3], v[k].b, F1, F1, F1);
        vu_set(s.acc, v[k].acc, F1, F1, F1);
        static const char* on[] = {"ADD", "SUB", "MUL", "MADD", "MSUB"};
        switch (v[k].op)
        {
        case ADD: vu_ADD(s, kDestX, 1, 2, 3); break;
        case SUB: vu_SUB(s, kDestX, 1, 2, 3); break;
        case MUL: vu_MUL(s, kDestX, 1, 2, 3); break;
        case MADD: vu_MADD(s, kDestX, 1, 2, 3); break;
        case MSUB: vu_MSUB(s, kDestX, 1, 2, 3); break;
        }
        char id[80];
        std::snprintf(id, sizeof id, "scalar[%u] %s %s %08X,%08X val", k, on[v[k].op], cfg_name(v[k].c), v[k].a, v[k].b);
        check(id, vu_lane(s.vf[1], 0), v[k].exp);
        std::snprintf(id, sizeof id, "scalar[%u] %s %s mac", k, on[v[k].op], cfg_name(v[k].c));
        check(id, s.macflag, v[k].mac);
    }
}

// ------------------------------------------------------------------------------------------
// 4. MAX / MINI, [OPS]:785-839 (integer compare, bits preserved, no flags)
// ------------------------------------------------------------------------------------------
static void test_minmax()
{
    struct V { uint32_t a, b, exp_max, exp_min; };
    static const V v[] = {
        {F1, F2, F2, F1},
        {FM1, FM2, FM1, FM2},             // both negative: order reversed on the integer view
        {FM1, F1, F1, FM1},
        {P0, N0, P0, N0},                 // max<s32>(0, INT_MIN) = +0; min = -0
        {N0, P0, P0, N0},
        {F5, F5, F5, F5},
        {QNAN, F1, QNAN, F1},             // +NaN is just a huge positive
        {NQNAN, F1, F1, NQNAN},           // -NaN is a huge negative
        {NQNAN, FM1, FM1, NQNAN},
        {PINF, FMAX, PINF, FMAX},         // no clamping in MAX/MINI
        {NINF, FMMAX, FMMAX, NINF},
        {DEN1, P0, DEN1, P0},             // denormals are ordered and preserved
        {0x80000001u, N0, N0, 0x80000001u},
        {DEN1, 0x80000001u, DEN1, 0x80000001u},
        {SNAN, QNAN, QNAN, SNAN},         // signalling NaN survives bit-exactly
    };
    for (unsigned k = 0; k < sizeof v / sizeof v[0]; k++)
    {
        VuState s;
        s.macflag = 0x1234; s.statusflag = 0xABC;
        vu_set(s.vf[2], v[k].a, P0, P0, P0);
        vu_set(s.vf[3], v[k].b, P0, P0, P0);
        vu_MAX(s, kDestX, 1, 2, 3);
        vu_MINI(s, kDestX, 4, 2, 3);
        char id[80];
        std::snprintf(id, sizeof id, "max[%u] %08X,%08X", k, v[k].a, v[k].b);
        check(id, vu_lane(s.vf[1], 0), v[k].exp_max);
        std::snprintf(id, sizeof id, "mini[%u] %08X,%08X", k, v[k].a, v[k].b);
        check(id, vu_lane(s.vf[4], 0), v[k].exp_min);
        if (k == 0)
        {
            check("max/mini leave macflag", s.macflag, 0x1234);
            check("max/mini leave statusflag", s.statusflag, 0xABC);
        }
    }
    VuState s;
    vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
    vu_set(s.vf[2], F1, FM2, F3, FM4);
    vu_set(s.vf[3], F2, FM1, FM3, F4);
    vu_MAX(s, kDestXYZW, 1, 2, 3);
    check4("MAX xyzw", s.vf[1], F2, FM1, F3, F4);
    vu_MINI(s, kDestXYZW, 1, 2, 3);
    check4("MINI xyzw", s.vf[1], F1, FM2, FM3, FM4);
    vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
    vu_MAX(s, kDestY | kDestW, 1, 2, 3);                     // dest mask
    check4("MAX yw", s.vf[1], 0x11111111u, FM1, 0x33333333u, F4);
    vu_MAXbc(s, kDestXYZW, 1, 2, 3, kLaneZ);                 // _vuMAXz: against vf3.z = -3
    check4("MAXbc z", s.vf[1], F1, FM2, F3, FM3);
    vu_MINIbc(s, kDestXYZW, 1, 2, 3, kLaneX);                // _vuMINIx: against vf3.x = 2
    check4("MINIbc x", s.vf[1], F1, FM2, F2, FM4);
    s.i = FHALF;
    vu_MAXi(s, kDestXYZW, 1, 2);                             // _vuMAXi: against I = 0.5
    check4("MAXi", s.vf[1], F1, FHALF, F3, FHALF);
    vu_MINIi(s, kDestXYZ, 1, 2);                             // _vuMINIi, w untouched
    check4("MINIi xyz", s.vf[1], FHALF, FM2, FHALF, FHALF);
    vu_MAX(s, kDestXYZW, 0, 2, 3);                           // fd == 0: no-op ([OPS]:798)
    check4("MAX fd=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
    vu_MINIbc(s, kDestXYZW, 0, 2, 3, 0);
    check4("MINIbc fd=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
}

// ------------------------------------------------------------------------------------------
// 5. CLIP, [OPS]:909-925
// ------------------------------------------------------------------------------------------
static void test_clip()
{
    struct V { uint32_t x, y, z, w, exp; };
    static const V v[] = {
        {F2, FM2, FHALF, F1, 0x09},            // +x, -y
        {F1, F1, F1, F1, 0x00},                // strictly greater only
        {FM1, FM1, FM1, F1, 0x00},
        {F2, F2, F2, FM1, 0x15},               // |w| is used
        {FM2, FM2, FM2, F1, 0x2A},
        {F100, P0, FM100, F50, 0x21},          // +x, -z
        {F1, FM1, P0, P0, 0x09},               // w = 0 -> 0x007fffff: every normal is outside, zero is not
        {F1, FM1, P0, N0, 0x09},
        {DEN1, 0x80000001u, MINN, P0, 0x10},   // denormal x/y are not outside a zero w; the smallest normal z is
        {DENMAX, 0x807FFFFFu, 0x80800000u, DEN1, 0x20}, // denormal w behaves as zero
        {N0, P0, N0, F1, 0x00},
        {0x3F800001u, 0xBF800001u, 0x3F7FFFFFu, F1, 0x09}, // one ulp either side of 1.0
        {QNAN, NQNAN, PINF, FMAX, 0x19},       // exponent-255 operands are ordered by their bits, not clamped
        {PINF, NINF, SNAN, PINF, 0x10},        // 7F800001 > 7F800000
        {PINF, 0x7FFFFFFFu, 0xFFFFFFFFu, QNAN, 0x24},
        {0x7FC00001u, P0, P0, NQNAN, 0x01},    // sign of w is dropped
    };
    for (unsigned k = 0; k < sizeof v / sizeof v[0]; k++)
    {
        VuState s;
        s.macflag = 0x4321; s.statusflag = 0x5A5;
        vu_set(s.vf[2], v[k].x, v[k].y, v[k].z, F100);
        vu_set(s.vf[3], F100, F100, F100, v[k].w);
        vu_CLIP(s, 2, 3);
        char id[64];
        std::snprintf(id, sizeof id, "clip[%u] w=%08X", k, v[k].w);
        check(id, s.clipflag, v[k].exp);
        if (k == 0)
        {
            check("clip leaves macflag", s.macflag, 0x4321);
            check("clip leaves statusflag", s.statusflag, 0x5A5);
            check("clip not visible before commit", s.vi_clip, 0);
        }
    }
    // 24-bit history: newest result in bits 5..0, four results kept ([OPS]:917, :924; [TEK] "Clip Flags")
    VuState s;
    vu_set(s.vf[3], P0, P0, P0, F1);
    vu_set(s.vf[2], F2, FM2, FHALF, P0);  vu_CLIP(s, 2, 3); check("clip hist 1", s.clipflag, 0x000009);
    vu_set(s.vf[2], F2, F2, F2, P0);      vu_CLIP(s, 2, 3); check("clip hist 2", s.clipflag, 0x000255);
    vu_set(s.vf[2], FM2, FM2, FM2, P0);   vu_CLIP(s, 2, 3); check("clip hist 3", s.clipflag, 0x00956A);
    vu_set(s.vf[2], F100, P0, FM100, P0); vu_CLIP(s, 2, 3); check("clip hist 4", s.clipflag, 0x255AA1);
    vu_set(s.vf[2], P0, P0, P0, P0);      vu_CLIP(s, 2, 3); check("clip hist 5 (oldest dropped)", s.clipflag, 0x56A840);
    s.clipflag = 0xFFFFFFFFu;             vu_CLIP(s, 2, 3); check("clip masks to 24 bits", s.clipflag, 0xFFFFC0);
    check("vi_clip before commit", s.vi_clip, 0);
    vu_flush_fmac_flags(s, false, false); check("flush without clip flagreg", s.vi_clip, 0);
    vu_flush_fmac_flags(s, true, false);  check("flush with clip flagreg ([OPS]:54-55)", s.vi_clip, 0xFFFFC0);
    s.clipflag = 0x123456; vu_sync_clip_flag(s); check("SYNCCLIPFLAG ([OPS]:3895)", s.vi_clip, 0x123456);
    // CLIP against vf00.w = 1.0 (the common "clipw.xyz vfN, vf00" idiom)
    VuState t;
    vu_set(t.vf[2], F2, FM1, FM2, P0);
    vu_CLIP(t, 2, 0);
    check("clip vs vf00.w", t.clipflag, 0x21);
}

// ------------------------------------------------------------------------------------------
// 6. whole-register behaviour: dest masks, vf00, broadcast, ACC chains, outer product, moves
// ------------------------------------------------------------------------------------------
static void test_registers()
{
    {
        VuState s;
        check4("reset vf00 = (0,0,0,1)", s.vf[0], P0, P0, P0, F1);
        check("reset macflag", s.macflag, 0);
        check("reset statusflag", s.statusflag, 0);
        check("reset clipflag", s.clipflag, 0);
    }
    {   // ADD, all lanes: (1,-2,0,3) + (1,1,-0,-4) = (2,-1,+0,-1) -> Sy | Zz | Sw
        VuState s;
        vu_set(s.vf[2], F1, FM2, P0, F3);
        vu_set(s.vf[3], F1, F1, N0, FM4);
        vu_ADD(s, kDestXYZW, 1, 2, 3);
        check4("ADD xyzw", s.vf[1], F2, FM1, P0, FM1);
        check("ADD xyzw mac", s.macflag, 0x0052);
        check("ADD xyzw status (Z|S)", s.statusflag, 0x3);
        // lane -> MAC bit mapping, one lane at a time, result -1 in each
        vu_set(s.vf[3], FM2, F1, FM1, FM4);
        vu_ADD(s, kDestX, 1, 2, 3); check("mac Sx", s.macflag, 0x0080);
        vu_ADD(s, kDestY, 1, 2, 3); check("mac Sy", s.macflag, 0x0040);
        vu_ADD(s, kDestZ, 1, 2, 3); check("mac Sz", s.macflag, 0x0020);
        vu_ADD(s, kDestW, 1, 2, 3); check("mac Sw", s.macflag, 0x0010);
    }
    {   // dest mask xz: y/w lanes of fd untouched, their MAC bits cleared ([OPS]:535-538 else branches)
        VuState s;
        vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
        vu_set(s.vf[2], F1, FM2, P0, F3);
        vu_set(s.vf[3], F1, F1, N0, FM4);
        s.macflag = 0xFFFF;
        vu_ADD(s, kDestX | kDestZ, 1, 2, 3);
        check4("ADD xz", s.vf[1], F2, 0x22222222u, P0, 0x44444444u);
        check("ADD xz mac", s.macflag, 0x0002);
        check("ADD xz status", s.statusflag, 0x1);
        s.macflag = 0xFFFF;
        vu_ADD(s, 0, 1, 2, 3);
        check4("ADD dest=0 writes nothing", s.vf[1], F2, 0x22222222u, P0, 0x44444444u);
        check("ADD dest=0 mac", s.macflag, 0x0000);
        check("ADD dest=0 status", s.statusflag, 0x0);
    }
    {   // vf00 write protection: result discarded into RDzero, flags still produced ([OPS]:518-528)
        VuState s;
        vu_set(s.vf[2], F1, FM2, P0, F3);
        vu_set(s.vf[3], F1, F1, N0, FM4);
        vu_ADD(s, kDestXYZW, 0, 2, 3);
        check4("ADD fd=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
        check("ADD fd=0 still sets mac", s.macflag, 0x0052);
        vu_MULbc(s, kDestXYZW, 0, 2, 3, kLaneW);
        check4("MULbc fd=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
        vu_MADD(s, kDestXYZW, 0, 2, 3);
        check4("MADD fd=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
        vu_MSUBi(s, kDestXYZW, 0, 2);
        check4("MSUBi fd=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
        // vf00 as a source: vf1 = vf2 + vf00.w -> (2,-1,1,4)
        vu_ADDbc(s, kDestXYZW, 1, 2, 0, kLaneW);
        check4("ADDbc vf00.w", s.vf[1], F2, FM1, F1, F4);
        check("ADDbc vf00.w mac", s.macflag, 0x0040);
        // vf1 = vf00 * vf00.x -> (0,0,0,0), all Z  (the "vmulx vf, vf00, vf00x" zeroing idiom)
        vu_MULbc(s, kDestXYZW, 1, 0, 0, kLaneX);
        check4("MULbc vf00*vf00.x", s.vf[1], P0, P0, P0, P0);
        check("MULbc vf00*vf00.x mac", s.macflag, 0x000F);
        // vf1 = vf00 + vf00.w -> (1,1,1,2)  (the "vaddw vf, vf00, vf00w" idiom)
        vu_ADDbc(s, kDestXYZW, 1, 0, 0, kLaneW);
        check4("ADDbc vf00+vf00.w", s.vf[1], F1, F1, F1, F2);
    }
    {   // broadcast operand is sampled before fd is written: vf1 = vf1 * vf1.y, vf1 = (1,2,3,4)
        VuState s;
        vu_set(s.vf[1], F1, F2, F3, F4);
        vu_MULbc(s, kDestXYZW, 1, 1, 1, kLaneY);
        check4("MULbc aliasing", s.vf[1], F2, F4, F6, F8);
        vu_set(s.vf[1], F1, F2, F3, F4);
        vu_SUBbc(s, kDestXYZW, 1, 1, 1, kLaneX);    // (1,2,3,4) - 1 = (0,1,2,3)
        check4("SUBbc aliasing", s.vf[1], P0, F1, F2, F3);
        check("SUBbc aliasing mac", s.macflag, 0x0008);
    }
    {   // I and Q operands
        VuState s;
        vu_set(s.vf[2], F1, FM2, P0, F3);
        s.i = F2; s.q = F1;
        vu_ADDi(s, kDestXYZW, 1, 2);                 // (3,0,2,5)
        check4("ADDi", s.vf[1], F3, P0, F2, F5);
        check("ADDi mac", s.macflag, 0x0004);
        vu_SUBq(s, kDestXYZW, 1, 2);                 // (0,-3,-1,2)
        check4("SUBq", s.vf[1], P0, FM3, FM1, F2);
        check("SUBq mac", s.macflag, 0x0068);
        vu_MULi(s, kDestXYZW, 1, 2);                 // (2,-4,0,6)
        check4("MULi", s.vf[1], F2, FM4, P0, F6);
        vu_MULq(s, kDestXYZW, 1, 2);                 // (1,-2,0,3)
        check4("MULq", s.vf[1], F1, FM2, P0, F3);
        vu_SUBi(s, kDestXYZW, 1, 2);                 // (-1,-4,-2,1)
        check4("SUBi", s.vf[1], FM1, FM4, FM2, F1);
        vu_ADDq(s, kDestXYZW, 1, 2);                 // (2,-1,1,4)
        check4("ADDq", s.vf[1], F2, FM1, F1, F4);
        s.i = PINF;                                  // I = Inf is conditioned like any operand
        vu_MULi(s, kDestX, 1, 2);
        check("MULi Inf operand", vu_lane(s.vf[1], 0), FMAX);
    }
    {   // ADDi and the Tri-Ace add hack ([OPS]:465-493, :567-578), values from the comment at :468
        // a = B3E2A619 (-1.0556e-7, exp 103), b = 42546666 (53.1, exp 132): exponent gap -29
        VuState s;
        vu_set(s.vf[2], 0xB3E2A619u, P0, P0, P0);
        s.i = 0x42546666u; s.q = 0x42546666u;
        vu_ADDi(s, kDestX, 1, 2);
        check("ADDi hack off: b - tiny chops to pred(b)", vu_lane(s.vf[1], 0), 0x42546665u);
        s.cfg = make_cfg(DH);
        vu_ADDi(s, kDestX, 1, 2);
        check("ADDi hack on: tiny operand zeroed ([OPS]:468)", vu_lane(s.vf[1], 0), 0x42546666u);
        vu_ADDq(s, kDestX, 1, 2);
        check("ADDq never uses the hack ([OPS]:580)", vu_lane(s.vf[1], 0), 0x42546665u);
        vu_ADDAi(s, kDestX, 2);
        check("ADDAi never uses the hack ([OPS]:596)", vu_lane(s.acc, 0), 0x42546665u);
        // gap >= 25 the other way: b zeroed
        vu_set(s.vf[2], 0x42546666u, P0, P0, P0);
        s.i = 0xB3E2A619u;
        vu_ADDi(s, kDestX, 1, 2);
        check("ADDi hack on: tiny I zeroed", vu_lane(s.vf[1], 0), 0x42546666u);
    }
    {   // matrix * vector through ACC: MULAx, MADDAy, MADDAz, MADDw
        VuState s;
        vu_set(s.vf[10], F1, P0, P0, P0);
        vu_set(s.vf[11], P0, F2, P0, P0);
        vu_set(s.vf[12], P0, P0, F3, P0);
        vu_set(s.vf[13], F10, F20, F30, F1);
        vu_set(s.vf[20], F1, F1, F1, F1);
        vu_MULAbc(s, kDestXYZW, 10, 20, kLaneX);
        check4("MULAbc x", s.acc, F1, P0, P0, P0);
        check("MULAbc x mac", s.macflag, 0x0007);
        vu_flush_fmac_flags(s);
        check("flush 1 status", s.vi_status, 0x041);
        check("flush 1 mac", s.vi_mac, 0x0007);
        vu_MADDAbc(s, kDestXYZW, 11, 20, kLaneY);
        check4("MADDAbc y", s.acc, F1, F2, P0, P0);
        check("MADDAbc y mac", s.macflag, 0x0003);
        vu_MADDAbc(s, kDestXYZW, 12, 20, kLaneZ);
        check4("MADDAbc z", s.acc, F1, F2, F3, P0);
        check("MADDAbc z mac", s.macflag, 0x0001);
        vu_MADDbc(s, kDestXYZW, 5, 13, 20, kLaneW);
        check4("MADDbc w", s.vf[5], F11, F22, F33, F1);
        check("MADDbc w mac", s.macflag, 0x0000);
        check4("ACC kept by MADD", s.acc, F1, F2, F3, P0);
        vu_flush_fmac_flags(s);
        check("flush 2 status (Z cleared, ZS sticky)", s.vi_status, 0x040);
        check("flush 2 mac", s.vi_mac, 0x0000);
    }
    {   // the remaining ACC forms
        VuState s;
        vu_set(s.vf[2], F1, FM2, P0, F3);
        vu_set(s.vf[3], F1, F1, N0, FM4);
        s.i = F2; s.q = F3;
        vu_set(s.acc, 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
        vu_ADDA(s, kDestY, 2, 3);                    // only ACC.y = -2 + 1 = -1
        check4("ADDA y", s.acc, 0x11111111u, FM1, 0x33333333u, 0x44444444u);
        check("ADDA y mac", s.macflag, 0x0040);
        vu_ADDA(s, kDestXYZW, 2, 3);                 // (2,-1,+0,-1)
        check4("ADDA", s.acc, F2, FM1, P0, FM1);
        vu_SUBA(s, kDestXYZW, 2, 3);                 // (0,-3,+0,7): 0 - (-0) = +0
        check4("SUBA", s.acc, P0, FM3, P0, F7);
        check("SUBA mac", s.macflag, 0x004A);
        vu_MULA(s, kDestXYZW, 2, 3);                 // (1,-2,-0,-12)
        check4("MULA", s.acc, F1, FM2, N0, 0xC1400000u);
        check("MULA mac", s.macflag, 0x0072);
        vu_MADDA(s, kDestXYZW, 2, 3);                // (2,-4,-0,-24): -0 + -0 = -0
        check4("MADDA", s.acc, F2, FM4, N0, 0xC1C00000u);
        vu_MSUBA(s, kDestXYZW, 2, 3);                // back to (1,-2,+0,-12): -0 - (-0) = +0
        check4("MSUBA", s.acc, F1, FM2, P0, 0xC1400000u);
        vu_ADDAi(s, kDestXYZW, 2);                   // vf2 + 2 = (3,0,2,5)
        check4("ADDAi", s.acc, F3, P0, F2, F5);
        vu_ADDAq(s, kDestXYZW, 2);                   // vf2 + 3 = (4,1,3,6)
        check4("ADDAq", s.acc, F4, F1, F3, F6);
        vu_SUBAi(s, kDestXYZW, 2);                   // vf2 - 2 = (-1,-4,-2,1)
        check4("SUBAi", s.acc, FM1, FM4, FM2, F1);
        vu_SUBAq(s, kDestXYZW, 2);                   // vf2 - 3 = (-2,-5,-3,0)
        check4("SUBAq", s.acc, FM2, FM5, FM3, P0);
        vu_SUBAbc(s, kDestXYZW, 2, 3, kLaneW);       // vf2 - (-4) = (5,2,4,7)
        check4("SUBAbc w", s.acc, F5, F2, F4, F7);
        vu_ADDAbc(s, kDestXYZW, 2, 3, kLaneX);       // vf2 + 1 = (2,-1,1,4)
        check4("ADDAbc x", s.acc, F2, FM1, F1, F4);
        vu_MULAi(s, kDestXYZW, 2);                   // vf2 * 2 = (2,-4,0,6)
        check4("MULAi", s.acc, F2, FM4, P0, F6);
        vu_MULAq(s, kDestXYZW, 2);                   // vf2 * 3 = (3,-6,0,9)
        check4("MULAq", s.acc, F3, FM6, P0, 0x41100000u);
        vu_MADDAi(s, kDestXYZW, 2);                  // + vf2*2 = (5,-10,0,15)
        check4("MADDAi", s.acc, F5, 0xC1200000u, P0, 0x41700000u);
        vu_MSUBAq(s, kDestXYZW, 2);                  // - vf2*3 = (2,-4,0,6)
        check4("MSUBAq", s.acc, F2, FM4, P0, F6);
        vu_MADDAq(s, kDestXYZW, 2);                  // + vf2*3 = (5,-10,0,15)
        check4("MADDAq", s.acc, F5, 0xC1200000u, P0, 0x41700000u);
        vu_MSUBAi(s, kDestXYZW, 2);                  // - vf2*2 = (3,-6,0,9)
        check4("MSUBAi", s.acc, F3, FM6, P0, 0x41100000u);
        vu_MSUBAbc(s, kDestXYZW, 2, 3, kLaneX);      // - vf2*1 = (2,-4,0,6)
        check4("MSUBAbc x", s.acc, F2, FM4, P0, F6);
        vu_MADDi(s, kDestXYZW, 1, 2);                // ACC + vf2*2 = (4,-8,0,12)
        check4("MADDi", s.vf[1], F4, 0xC1000000u, P0, F12);
        vu_MADDq(s, kDestXYZW, 1, 2);                // ACC + vf2*3 = (5,-10,0,15)
        check4("MADDq", s.vf[1], F5, 0xC1200000u, P0, 0x41700000u);
        vu_MSUBi(s, kDestXYZW, 1, 2);                // ACC - vf2*2 = (0,0,0,0)
        check4("MSUBi", s.vf[1], P0, P0, P0, P0);
        check("MSUBi mac", s.macflag, 0x000F);
        vu_MSUBq(s, kDestXYZW, 1, 2);                // ACC - vf2*3 = (-1,2,0,-3)
        check4("MSUBq", s.vf[1], FM1, F2, P0, FM3);
        check("MSUBq mac", s.macflag, 0x0092);
        vu_MSUBbc(s, kDestXYZW, 1, 2, 3, kLaneW);    // ACC - vf2*(-4) = (6,-12,0,18)
        check4("MSUBbc w", s.vf[1], F6, 0xC1400000u, P0, 0x41900000u);
        vu_MSUB(s, kDestXYZW, 1, 2, 3);              // ACC - vf2*vf3 = (1,-2,+0,18): 0 - (0*-0 = -0) = +0
        check4("MSUB", s.vf[1], F1, FM2, P0, 0x41900000u);
        vu_MADD(s, kDestXYZW, 1, 2, 3);              // ACC + vf2*vf3 = (3,-6,+0,-6): 0 + -0 = +0
        check4("MADD", s.vf[1], F3, FM6, P0, FM6);
        vu_SUB(s, kDestXYZW, 1, 2, 3);               // (0,-3,+0,7)
        check4("SUB", s.vf[1], P0, FM3, P0, F7);
        vu_MUL(s, kDestXYZW, 1, 2, 3);               // (1,-2,-0,-12)
        check4("MUL", s.vf[1], F1, FM2, N0, 0xC1400000u);
        check4("ACC untouched by Fd forms", s.acc, F2, FM4, P0, F6);
    }
    {   // outer product: OPMULA ACC,a,b ; OPMSUB fd,b,a  ==  a x b.  a=(1,2,3) b=(4,5,6) -> (-3,6,-3)
        VuState s;
        vu_set(s.vf[2], F1, F2, F3, 0x55555555u);
        vu_set(s.vf[3], F4, F5, F6, 0x66666666u);
        vu_set(s.acc, 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
        vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x77777777u);
        s.macflag = 0x1111;                          // w bits must survive: no VU_MACw_CLEAR in [OPS]:841-847
        vu_OPMULA(s, 2, 3);                          // (2*6, 3*4, 1*5) = (12,12,5)
        check4("OPMULA", s.acc, F12, F12, F5, 0x44444444u);
        check("OPMULA mac (stale w bits kept)", s.macflag, 0x1111);
        check("OPMULA status", s.statusflag, 0xF);
        vu_OPMSUB(s, 1, 3, 2);                       // (12-5*3, 12-6*1, 5-4*2) = (-3,6,-3)
        check4("OPMSUB", s.vf[1], FM3, F6, FM3, 0x77777777u);
        check("OPMSUB mac", s.macflag, 0x11B1);
        s.macflag = 0;
        vu_OPMSUB(s, 0, 3, 2);                       // fd = 0: discarded, flags still produced ([OPS]:854-857)
        check4("OPMSUB fd=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
        check("OPMSUB fd=0 mac", s.macflag, 0x00A0);
        check("OPMSUB fd=0 status", s.statusflag, 0x2);
        // a x a = 0 with fd aliasing fs/ft: operands are read before any write ([OPS]:859-864)
        vu_OPMULA(s, 2, 2);                          // (2*3, 3*1, 1*2) = (6,3,2)
        vu_OPMSUB(s, 2, 2, 2);
        check4("OPMSUB a x a, fd = fs = ft", s.vf[2], P0, P0, P0, 0x55555555u);
        check("OPMSUB a x a mac", s.macflag, 0x000E);
        // operands are conditioned: Inf in fs -> max; max * 2 chops to max
        vu_set(s.vf[2], F1, PINF, F1, P0);
        vu_set(s.vf[3], F1, F1, F2, P0);
        vu_OPMULA(s, 2, 3);                          // (max*2, 1*1, 1*1)
        check4("OPMULA Inf operand", s.acc, FMAX, F1, F1, 0x44444444u);
    }
    {   // MOVE / MR32 / ABS: raw bits, dest masks, ft = 0, no flags
        VuState s;
        s.macflag = 0x2468; s.statusflag = 0x135;
        vu_set(s.vf[2], SNAN, DEN1, NINF, N0);
        vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
        vu_MOVE(s, kDestXYZW, 1, 2);
        check4("MOVE xyzw (bit exact)", s.vf[1], SNAN, DEN1, NINF, N0);
        vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
        vu_MOVE(s, kDestY | kDestZ, 1, 2);
        check4("MOVE yz", s.vf[1], 0x11111111u, DEN1, NINF, 0x44444444u);
        vu_MOVE(s, kDestXYZW, 0, 2);
        check4("MOVE ft=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
        vu_MOVE(s, kDestXYZW, 1, 0);
        check4("MOVE from vf00", s.vf[1], P0, P0, P0, F1);

        vu_set(s.vf[2], F1, F2, F3, F4);
        vu_MR32(s, kDestXYZW, 1, 2);
        check4("MR32 xyzw", s.vf[1], F2, F3, F4, F1);
        vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
        vu_MR32(s, kDestX | kDestW, 1, 2);
        check4("MR32 xw", s.vf[1], F2, 0x22222222u, 0x33333333u, F1);
        vu_MR32(s, kDestXYZW, 2, 2);                 // ft == fs: x saved first ([OPS]:1124)
        check4("MR32 in place", s.vf[2], F2, F3, F4, F1);
        vu_MR32(s, kDestXYZW, 0, 2);
        check4("MR32 ft=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
        vu_MR32(s, kDestXYZW, 1, 0);                 // (0,0,0,1) -> (0,0,1,0)
        check4("MR32 from vf00", s.vf[1], P0, P0, F1, P0);
        vu_set(s.vf[2], SNAN, DEN1, NINF, N0);
        vu_MR32(s, kDestXYZW, 1, 2);
        check4("MR32 bit exact", s.vf[1], DEN1, NINF, N0, SNAN);

        vu_set(s.vf[2], FM1, N0, NQNAN, 0x80000001u);
        vu_ABS(s, kDestXYZW, 1, 2);
        check4("ABS xyzw (sign bit only, no clamp)", s.vf[1], F1, P0, QNAN, DEN1);
        vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
        vu_ABS(s, kDestX | kDestZ, 1, 2);
        check4("ABS xz", s.vf[1], F1, 0x22222222u, QNAN, 0x44444444u);
        vu_set(s.vf[2], NINF, FMMAX, FM2, 0xFFFFFFFFu);
        vu_ABS(s, kDestXYZW, 2, 2);
        check4("ABS in place", s.vf[2], PINF, FMAX, F2, 0x7FFFFFFFu);
        vu_ABS(s, kDestXYZW, 0, 2);
        check4("ABS ft=0 keeps vf00", s.vf[0], P0, P0, P0, F1);
        check("MOVE/MR32/ABS leave macflag", s.macflag, 0x2468);
        check("MOVE/MR32/ABS leave statusflag", s.statusflag, 0x135);
    }
}

// ------------------------------------------------------------------------------------------
// 7. status flag: fresh bits, sticky bits, micro vs macro commit, FSSET
// ------------------------------------------------------------------------------------------
static void test_status()
{
    {   // micro mode, [OPS]:57-63: VI = (VI & 0xFF0) | new | new << 6
        VuState s;
        vu_set(s.vf[2], F1, F1, F1, F1);
        vu_set(s.vf[3], FM1, FM2, F1, F1);
        vu_ADD(s, kDestX, 1, 2, 3);                  // 0 -> Z
        check("status Z", s.statusflag, 0x1);
        check("vi_status before flush", s.vi_status, 0);
        check("vi_mac before flush", s.vi_mac, 0);
        vu_flush_fmac_flags(s);
        check("flush Z -> Z|ZS", s.vi_status, 0x041);
        check("flush mac", s.vi_mac, 0x0008);
        vu_ADD(s, kDestY, 1, 2, 3);                  // -1 -> S
        vu_flush_fmac_flags(s);
        check("flush S -> S|ZS|SS", s.vi_status, 0x0C2);
        vu_ADD(s, kDestZ, 1, 2, 3);                  // 2 -> none
        vu_flush_fmac_flags(s);
        check("flush none -> sticky only", s.vi_status, 0x0C0);
        check("flush mac none", s.vi_mac, 0x0000);
        vu_ADD(s, kDestX | kDestY, 1, 2, 3);         // Z and S together
        vu_flush_fmac_flags(s);
        check("flush Z|S", s.vi_status, 0x0C3);
        check("flush mac Zx|Sy", s.vi_mac, 0x0048);
    }
    {   // D/I (0x30) and DS/IS (0xC00) belong to FDIV: the micro flush keeps them ([OPS]:57 comment)
        VuState s;
        vu_set(s.vf[2], F1, F1, F1, F1);
        vu_set(s.vf[3], FM1, FM2, F1, F1);
        s.vi_status = 0xC30;
        vu_ADD(s, kDestX, 1, 2, 3);
        vu_flush_fmac_flags(s);
        check("micro flush keeps D/I", s.vi_status, 0xC71);
        // macro mode SYNCMSFLAGS masks with 0xFC0 ([OPS]:3891): non-sticky D/I are dropped
        s.vi_status = 0xC30;
        vu_sync_ms_flags(s);
        check("SYNCMSFLAGS drops D/I", s.vi_status, 0xC41);
        check("SYNCMSFLAGS mac", s.vi_mac, 0x0008);
        vu_ADD(s, kDestY, 1, 2, 3);
        vu_sync_ms_flags(s);
        check("SYNCMSFLAGS S accumulates", s.vi_status, 0xCC2);
    }
    {   // U and O reach the status flag and their sticky bits
        VuState s;
        s.cfg = make_cfg(C);
        vu_set(s.vf[2], MINN, P0, P0, P0);
        vu_set(s.vf[3], FHALF, P0, P0, P0);
        vu_MUL(s, kDestX, 1, 2, 3);                  // denormal -> Ux|Zx
        check("underflow mac", s.macflag, 0x0808);
        check("underflow status U|Z", s.statusflag, 0x5);
        vu_flush_fmac_flags(s);
        check("underflow vi_status", s.vi_status, 0x145);
        s.cfg = make_cfg(N);
        vu_set(s.vf[2], P0, P0, P0, FMMAX);
        vu_set(s.vf[3], P0, P0, P0, F2);
        vu_MUL(s, kDestW, 1, 2, 3);                  // -Inf -> Ow|Sw, clamped
        check("overflow value", vu_lane(s.vf[1], 3), FMMAX);
        check("overflow mac", s.macflag, 0x1010);
        check("overflow status O|S", s.statusflag, 0xA);
        vu_flush_fmac_flags(s);
        check("overflow vi_status (US, ZS kept)", s.vi_status, 0x3CA);
        // PCSX2 default MXCSR: neither branch is reachable from arithmetic (see vu_float.h header)
        s = VuState();
        vu_set(s.vf[2], MINN, FMAX, P0, P0);
        vu_set(s.vf[3], FHALF, F2, P0, P0);
        vu_MUL(s, kDestX | kDestY, 1, 2, 3);
        check4("default MXCSR tiny/huge", s.vf[1], P0, FMAX, P0, P0);
        check("default MXCSR: no U, no O", s.macflag, 0x0008);
        check("default MXCSR status", s.statusflag, 0x1);
    }
    {   // FSSET, [OPS]:1383-1389, then the flush with REG_STATUS_FLAG in flagreg ([OPS]:59-60)
        VuState s;
        vu_set(s.vf[2], F1, F1, P0, P0);
        vu_set(s.vf[3], FM1, FM2, P0, P0);
        vu_ADD(s, kDestX | kDestY, 1, 2, 3);         // Z|S
        vu_fsset(s, 0xFC0);
        check("FSSET working flag", s.statusflag, 0xFC3);
        s.vi_status = 0x030;
        vu_flush_fmac_flags(s, false, true);
        check("FSSET flush: (VI & 0x30) | sticky | ZSUO", s.vi_status, 0xFF3);
        vu_fsset(s, 0x03F);                          // low six bits of the immediate are ignored
        check("FSSET ignores imm bits 0-5", s.statusflag, 0x003);
        vu_flush_fmac_flags(s, false, true);
        check("FSSET 0 clears sticky", s.vi_status, 0x033);
        vu_fsset(s, 0xFFF);
        vu_ADD(s, kDestX, 1, 2, 3);                  // VU_STAT_UPDATE replaces the working flag ([FLAGS]:97)
        check("VU_STAT_UPDATE overwrites FSSET bits", s.statusflag, 0x001);
    }
}

// ------------------------------------------------------------------------------------------
// 8. host FP environment handling
// ------------------------------------------------------------------------------------------
static void test_fpenv()
{
    const uint32_t before = _mm_getcsr() & 0xFFC0u;
    VuState s;
    vu_set(s.vf[2], F1, F1, F1, F1);
    vu_set(s.vf[3], F1, F1, F1, F1);
    vu_ADD(s, kDestXYZW, 1, 2, 3);
    vu_MADD(s, kDestXYZW, 1, 2, 3);
    vu_OPMULA(s, 2, 3);
    vu_OPMSUB(s, 1, 2, 3);
    check("MXCSR control bits restored after ops", _mm_getcsr() & 0xFFC0u, before);
    check("test process runs with default MXCSR control bits", before, 0x1F80);
    check("kMxcsrPcsx2Vu", kMxcsrPcsx2Vu, 0xFFC0);
    {
        const VuFpcrScope fpcr(s.cfg);
        check("VuFpcrScope installs cfg.mxcsr", _mm_getcsr() & 0xFFC0u, 0xFFC0);
    }
    check("VuFpcrScope restores", _mm_getcsr() & 0xFFC0u, before);
}

static void test_rec_clamp()
{
    // microVU_Clamp.inl:20-38 mVUclamp1: MIN(+0x7F7FFFFF) then MAX(0xFF7FFFFF). Recompiler-only primitive
    // (clampE / vuXExtraOverflow, GT4 clamp mode 2); see the vu_float.h scope note.
    check("rec_clamp1 +Inf -> +max", vu_rec_clamp1(PINF), 0x7F7FFFFFu);
    check("rec_clamp1 -Inf -> -max", vu_rec_clamp1(NINF), 0xFF7FFFFFu);
    check("rec_clamp1 qNaN -> +max (MIN first)", vu_rec_clamp1(0x7FC00000u), 0x7F7FFFFFu);
    check("rec_clamp1 -qNaN -> +max (sign dropped)", vu_rec_clamp1(0xFFC00000u), 0x7F7FFFFFu);
    check("rec_clamp1 sNaN -> +max", vu_rec_clamp1(SNAN), 0x7F7FFFFFu);
    check("rec_clamp1 exp255 max-mantissa -> +max", vu_rec_clamp1(0x7FFFFFFFu), 0x7F7FFFFFu);
    check("rec_clamp1 -0 unchanged", vu_rec_clamp1(N0), N0);
    check("rec_clamp1 1.0 unchanged", vu_rec_clamp1(F1), F1);
    check("rec_clamp1 max unchanged", vu_rec_clamp1(0x7F7FFFFFu), 0x7F7FFFFFu);
    check("rec_clamp1 denormal bits unchanged", vu_rec_clamp1(DEN1), DEN1);
}

// ------------------------------------------------------------------------------------------
// 8. DIFFERENTIAL: the port's own runtime (src/hal/vu1_rt.h VuF/VuIn/VuWrite/VuClip, with the
//    per-lane expressions tools/vu1_translate.py:40-56,96-110 emits) run against this model on the
//    same inputs. The port runs under the host's default MXCSR (nothing in src/ installs the VU
//    FPCR), so the model is run under its default PCSX2 config (MXCSR 0xFFC0).
//    "agree" checks must be 0 mismatches (the port is right there); "DIVERGENCE" checks pin the
//    exact values each side produces, so the divergence is DEMONSTRATED, not just read from code.
// ------------------------------------------------------------------------------------------
namespace
{
struct OpRes { uint32_t lane[4]; uint32_t mac, stat; };

hal::Vf pvf(uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    hal::Vf r;
    r.u[0] = x; r.u[1] = y; r.u[2] = z; r.u[3] = w;
    return r;
}

enum POp { PADD, PSUB, PMUL, PMADD, PMSUB, PMAX, PMINI, POPMSUB };

// What the translator emits: ut[j] from VuIn'd operands, then VuWrite(dest) (vu1_translate.py:40-56, :65-70).
OpRes port_op(POp op, int dest, const hal::Vf& S, const hal::Vf& T, const hal::Vf& ACC, uint32_t oldstat)
{
    hal::Vu1 v;
    v.cyc = 0;
    v.stat.Push(0, oldstat);
    hal::Vf d = pvf(0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
    float ut[4] = {};
    if (op == POPMSUB)
    {
        ut[0] = hal::VuIn(ACC.f[0]) - hal::VuIn(S.f[1]) * hal::VuIn(T.f[2]);
        ut[1] = hal::VuIn(ACC.f[1]) - hal::VuIn(S.f[2]) * hal::VuIn(T.f[0]);
        ut[2] = hal::VuIn(ACC.f[2]) - hal::VuIn(S.f[0]) * hal::VuIn(T.f[1]);
    }
    else
        for (int j = 0; j < 4; j++)
        {
            const float a = hal::VuIn(S.f[j]), b = hal::VuIn(T.f[j]);
            switch (op)
            {
            case PADD: ut[j] = a + b; break;
            case PSUB: ut[j] = a - b; break;
            case PMUL: ut[j] = a * b; break;
            case PMADD: ut[j] = hal::VuIn(ACC.f[j]) + a * b; break;
            case PMSUB: ut[j] = hal::VuIn(ACC.f[j]) - a * b; break;
            case PMAX: case PMINI: break; // raw-bit path below
            default: break;
            }
        }
    if (op == PMAX || op == PMINI)
    {   // what the translator now emits for MAX/MINI (vu1_translate.py arith): raw bits, VuWriteRaw, no flags
        uint32_t rb[4] = {};
        for (int j = 0; j < 4; j++)
            if (dest & (8 >> j))
                rb[j] = op == PMAX ? hal::VuFpMax(S.u[j], T.u[j]) : hal::VuFpMin(S.u[j], T.u[j]);
        hal::VuWriteRaw(v, &d, 1, dest, rb);
    }
    else if (op == POPMSUB)
        hal::VuWriteOpm(v, &d, 1, ut);
    else
        hal::VuWrite(v, &d, 1, dest, ut);
    OpRes r;
    for (int j = 0; j < 4; j++)
        r.lane[j] = d.u[j];
    r.mac = v.mac.Latest();
    r.stat = v.stat.Latest();
    return r;
}

OpRes model_op(POp op, uint32_t dest, const hal::Vf& S, const hal::Vf& T, const hal::Vf& ACC, uint32_t oldstat)
{
    VuState s;
    for (int j = 0; j < 4; j++)
    {
        vu_set_lane(s.vf[2], j, S.u[j]);
        vu_set_lane(s.vf[3], j, T.u[j]);
        vu_set_lane(s.acc, j, ACC.u[j]);
    }
    vu_set(s.vf[1], 0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
    s.vi_status = oldstat;
    switch (op)
    {
    case PADD: vu_ADD(s, dest, 1, 2, 3); break;
    case PSUB: vu_SUB(s, dest, 1, 2, 3); break;
    case PMUL: vu_MUL(s, dest, 1, 2, 3); break;
    case PMADD: vu_MADD(s, dest, 1, 2, 3); break;
    case PMSUB: vu_MSUB(s, dest, 1, 2, 3); break;
    case PMAX: vu_MAX(s, dest, 1, 2, 3); break;
    case PMINI: vu_MINI(s, dest, 1, 2, 3); break;
    case POPMSUB: vu_OPMSUB(s, 1, 2, 3); break;
    }
    const bool flags = op != PMAX && op != PMINI;
    if (flags)
        vu_flush_fmac_flags(s);
    OpRes r;
    for (int j = 0; j < 4; j++)
        r.lane[j] = vu_lane(s.vf[1], j);
    r.mac = flags ? s.vi_mac : 0;
    r.stat = flags ? s.vi_status : oldstat;
    return r;
}
} // namespace

static void test_differential()
{
    const hal::Vf ACC = pvf(F2, FM1, F3, F1);
    // exactly representable operands: no rounding, no under/overflow
    const uint32_t exact[] = {P0, N0, F1, FM1, F2, FM2, F3, FM4, F5, FM5, 0x3F000000u};
    int bad_val = 0, bad_zs = 0, n = 0;
    for (POp op : {PADD, PSUB, PMUL, PMADD, PMSUB})
        for (uint32_t a : exact)
            for (uint32_t b : exact)
            {
                const hal::Vf S = pvf(a, b, a, b), T = pvf(b, a, a, b);
                const OpRes p = port_op(op, 15, S, T, ACC, 0);
                const OpRes m = model_op(op, 15, S, T, ACC, 0);
                n++;
                for (int j = 0; j < 4; j++)
                    if (p.lane[j] != m.lane[j])
                    {
                        bad_val++;
                        break;
                    }
                bad_zs += ((p.mac ^ m.mac) & 0xFFu) ? 1 : 0; // Z (bits 3..0) and S (7..4)
            }
    check("differential: exact-operand lane mismatches", uint32_t(bad_val), 0);
    check("differential: exact-operand MAC Z/S mismatches", uint32_t(bad_zs), 0);
    check("differential: exact-operand case count", uint32_t(n), 5 * 11 * 11);

    {   // rounding: 1.0 + 1.5*2^-24; exact = 1 + 0.75 ulp. Chop (PCSX2, ps2tek) -> 0x3F800000, nearest -> 0x3F800001.
        const hal::Vf S = pvf(F1, 0, 0, 0), T = pvf(0x33C00000u, 0, 0, 0);
        check("DIVERGENCE rounding: model (chop)", model_op(PADD, 8, S, T, ACC, 0).lane[0], 0x3F800000u);
        check("DIVERGENCE rounding: port (host nearest)", port_op(PADD, 8, S, T, ACC, 0).lane[0], 0x3F800001u);
    }
    {   // MAX/MINI: model = fp_max/fp_min on raw bits, no operand clamp ([OPS]:785-817); port = VuIn clamp, float fmax/fmin, VuWrite
        const hal::Vf S = pvf(FM1, FM1, PINF, DEN1), T = pvf(FM2, F1, F1, FM2);
        const OpRes p = port_op(PMAX, 15, S, T, ACC, 0), m = model_op(PMAX, 15, S, T, ACC, 0);
        check("agree MAX(-1,-2) = -1 (fp_max: both negative -> min of s32)", m.lane[0], FM1);
        check("agree MAX(-1,-2) port", p.lane[0], FM1);
        check("agree MAX(-1,1)", m.lane[1] == p.lane[1] ? 1u : 0u, 1);
        check("agree MAX(+Inf,1): model passes Inf through (no clamp)", m.lane[2], PINF);
        check("agree MAX(+Inf,1): port passes Inf through (raw bits)", p.lane[2], PINF);
        check("DIVERGENCE MAX(denormal,-2): model keeps raw denormal bits", m.lane[3], DEN1);
        check("agree MAX(denormal,-2): port keeps raw denormal bits", p.lane[3], DEN1);
        check("agree MAX: port leaves MAC alone", p.mac, 0);
        check("agree MAX: model leaves MAC alone", m.mac, 0);
        check("agree MAX: port leaves status alone", port_op(PMAX, 15, S, T, ACC, 0x30u).stat, 0x30u);
        for (int j = 0; j < 4; j++)
            check("agree MAX all lanes port==model", p.lane[j], m.lane[j]);
        const OpRes pm = port_op(PMINI, 15, S, T, ACC, 0), mm = model_op(PMINI, 15, S, T, ACC, 0);
        check("agree MINI(-1,-2) = -2", mm.lane[0], FM2);
        check("agree MINI(-1,-2) port", pm.lane[0], FM2);
        for (int j = 0; j < 4; j++)
            check("agree MINI all lanes port==model", pm.lane[j], mm.lane[j]);
        check("agree MINI: port leaves MAC alone", pm.mac, 0);
        {   // +-0 and exponent 255 ordering by raw bits
            const hal::Vf S2 = pvf(P0, N0, NINF, PINF), T2 = pvf(N0, P0, F1, FM1);
            const OpRes a = port_op(PMAX, 15, S2, T2, ACC, 0), b = model_op(PMAX, 15, S2, T2, ACC, 0);
            const OpRes c = port_op(PMINI, 15, S2, T2, ACC, 0), d = model_op(PMINI, 15, S2, T2, ACC, 0);
            for (int j = 0; j < 4; j++)
            {
                check("agree MAX raw edge lanes", a.lane[j], b.lane[j]);
                check("agree MINI raw edge lanes", c.lane[j], d.lane[j]);
            }
        }
    }
    {   // status D/I: model keeps old&0xFF0 on a non-FSSET entry ([OPS]:62); port keeps old&0xFC0
        const hal::Vf O = pvf(F1, F1, F1, F1);
        check("DIVERGENCE status keeps D/I: model", model_op(PADD, 15, O, O, ACC, 0x30u).stat, 0x30u);
        check("DIVERGENCE status keeps D/I: port (dropped)", port_op(PADD, 15, O, O, ACC, 0x30u).stat, 0x00u);
    }
    {   // OPMSUB: model fd.xyz only ([OPS]:849-870); port also writes ut[3]=0 into w because dest has w
        const hal::Vf S = pvf(F1, F2, F3, F5), T = pvf(F2, F3, F1, F5);
        const OpRes p = port_op(POPMSUB, 15, S, T, ACC, 0), m = model_op(POPMSUB, 15, S, T, ACC, 0);
        check("OPMSUB xyz agree (exact operands)", (p.lane[0] == m.lane[0] && p.lane[1] == m.lane[1] && p.lane[2] == m.lane[2]) ? 1u : 0u, 1);
        check("agree OPMSUB w: model leaves fd.w", m.lane[3], 0x44444444u);
        check("agree OPMSUB w: port leaves fd.w (VuWriteOpm, xyz only)", p.lane[3], 0x44444444u);
    }
    {   // vf00 write protection: port VuWrite(reg 0) must not write
        hal::Vu1 v;
        hal::Vf d = pvf(P0, P0, P0, F1);
        const float ut[4] = {1.f, 2.f, 3.f, 4.f};
        hal::VuWrite(v, &d, 0, 15, ut);
        check("port VuWrite reg 0 keeps vf00.x", d.u[0], P0);
        check("port VuWrite reg 0 keeps vf00.w", d.u[3], F1);
    }
    {   // CLIP: port VuClip (float compare of VuIn'd values) vs model integer compare, 13^3 edge cases
        const uint32_t ev[] = {P0, N0, DEN1, F1, FM1, F2, FM2, FMAX, FMMAX, 0x00800000u, 0x80800000u, PINF, NINF};
        int mism = 0, cases = 0;
        for (uint32_t x : ev)
            for (uint32_t y : ev)
                for (uint32_t w : ev)
                {
                    hal::Vu1 v;
                    v.clip.Push(0, 0x123456u);
                    hal::VuClip(v, pvf(x, y, F1, 0), w);
                    VuState s;
                    s.clipflag = 0x123456u;
                    vu_set(s.vf[2], x, y, F1, 0);
                    vu_set(s.vf[3], 0, 0, 0, w);
                    vu_CLIP(s, 2, 3);
                    cases++;
                    mism += (v.clip.Latest() != s.clipflag) ? 1 : 0;
                }
        check("agree CLIP: port integer compare == model (13^3 edge cases)", uint32_t(mism), 0);
        check("differential CLIP sweep ran", uint32_t(cases), 13u * 13u * 13u);
    }
}

int main()
{
    test_operand();
    test_mac_update();
    test_scalar();
    test_minmax();
    test_clip();
    test_registers();
    test_status();
    test_fpenv();
    test_rec_clamp();
    test_differential();
    std::printf("SUMMARY ptr=%u-bit checks=%d failed=%d hash=%08X\n", unsigned(sizeof(void*) * 8), g_total, g_fail, g_hash);
    return g_fail ? 1 : 0;
}
