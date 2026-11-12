// Unit tests for src/vumath/vu_divconv.h (reference model of VU DIV/SQRT/RSQRT, FTOI/ITOF, the R
// register and the VU1 EFU ops). Standalone executable; not part of the port's build.
//
// EVERY expected value is derived from a cited semantic, never taken from the code under test:
//   [OPS]  ref_src/pcsx2/pcsx2/VUops.cpp   (function names given per test group)
//   [CFG]  ref_src/pcsx2/pcsx2/Pcsx2Config.cpp:37-41 (MXCSR: masked | DAZ | FTZ | round-to-zero)
//   [TEK]  ref_src/ps2tek/ps2tek.html "Status Flags", "FDIV Pipeline", "EFU Pipeline"
//   [PY]   rows in kTable below: produced by an INDEPENDENT exact-rational Python model of the C
//          expressions in [OPS] (round-toward-zero, flush-to-zero; shares no code with the header).
//          Real PCSX2 calls libm pow(); the model evaluates x^n exactly then truncates (see the
//          note on pow_int_chop in the header), so those rows are DOCUMENTED EXPECTATIONS, not
//          hardware captures. They are now ALSO cross-checked in-repo against the host libm pow()
//          exactly as PCSX2 calls it (test_efu_libm_crosscheck); the Python script itself is not in
//          the repo, so the table is reproducible only through that libm cross-check. Overflow
//          caveat: libm pow() returns +/-inf where the model returns +/-DBL_MAX; no table row hits it.
// Cases tagged "HOST:" depend on x86 SSE behaviour PCSX2 inherits (FTZ/DAZ and round-toward-zero
// semantics, Intel SDM vol.1 10.2.3) - documented expectations of PCSX2-on-x86, not console facts.
// Cases tagged "UNVERIFIED" document PCSX2 behaviour that ps2tek does not confirm (no hardware
// capture exists in this repo): sticky DS/IS = latest FDIV only (VUops.cpp:3908, mask 0x3CF; ps2tek
// "Status Flags" says ORed history) and RNEXT with ft=vf00 not advancing the LFSR (VUops.cpp:1327-1337).
// NOT covered: no test executes the port's own generated DIV/ITOF/FTOI/R/EFU code (vu1_translate.py /
// gen_recomp.py output); this file tests only the reference model.
//
// Floats are always compared as uint32_t bit patterns. Hand-derived rounding notes use "chop" for
// round toward zero.
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <initializer_list>

#include <emmintrin.h>

#include "../../src/vumath/vu_divconv.h"

using namespace vumath::divconv;

static_assert(sizeof(float) == 4, "binary32");

static int g_total = 0, g_fail = 0;
// FNV-1a over every observed value. It ONLY proves the 4 builds (i686/x86_64 x O0/O2) agree with
// each other; it says nothing about correctness. Correctness is the per-row expected values in check().
static uint32_t g_hash = 2166136261u;

static void check(const char* id, uint32_t got, uint32_t exp)
{
    g_total++;
    for (int k = 0; k < 4; k++)
    {
        g_hash ^= (got >> (k * 8)) & 0xFFu;
        g_hash *= 16777619u;
    }
    const bool ok = got == exp;
    if (!ok)
        g_fail++;
    std::printf("%s %-44s got=%08X exp=%08X\n", ok ? "ok  " : "FAIL", id, got, exp);
}
static void check_true(const char* id, bool cond) { check(id, cond ? 1u : 0u, 1u); }

enum : uint32_t
{
    P0 = 0x00000000u, N0 = 0x80000000u, F1 = 0x3F800000u, FM1 = 0xBF800000u, F2 = 0x40000000u, FM2 = 0xC0000000u,
    F3 = 0x40400000u, F4 = 0x40800000u, FM4 = 0xC0800000u, F5 = 0x40A00000u, F6 = 0x40C00000u, F9 = 0x41100000u,
    F10 = 0x41200000u, F14 = 0x41600000u, F16 = 0x41800000u, FHALF = 0x3F000000u, FMHALF = 0xBF000000u,
    FQ = 0x3E800000u, FMAX = 0x7F7FFFFFu, FMMAX = 0xFF7FFFFFu, PINF = 0x7F800000u, NINF = 0xFF800000u,
    QNAN = 0x7FC00000u, NQNAN = 0xFFC00000u, DEN1 = 0x00000001u, DENMAX = 0x007FFFFFu, NDEN = 0x80000001u,
    MINNORM = 0x00800000u
};

// --- fixture helpers ---------------------------------------------------------------------
static void setvf(VuState& s, uint32_t r, uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    s.VF[r] = vf_from_bits(x, y, z, w);
}
static void check4(const char* id, const VuState& s, uint32_t r, uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    char b[96];
    const uint32_t e[4] = {x, y, z, w};
    for (uint32_t k = 0; k < 4; k++)
    {
        std::snprintf(b, sizeof b, "%s.%c", id, "xyzw"[k]);
        check(b, vf_bits(s.VF[r], k), e[k]);
    }
}

struct QR
{
    uint32_t q, st;
};
// VF1.x = fs, VF2.x = ft, statusflag starts with `st0`.
static QR run_div(uint32_t fs, uint32_t ft, uint32_t st0 = 0, bool ovf = true)
{
    VuState s;
    s.vuOverflow = ovf;
    s.statusflag = st0;
    setvf(s, 1, fs, 0, 0, 0);
    setvf(s, 2, ft, 0, 0, 0);
    op_DIV(s, 1, 0, 2, 0);
    return {s.q, s.statusflag};
}
static QR run_sqrt(uint32_t ft, uint32_t st0 = 0, bool ovf = true)
{
    VuState s;
    s.vuOverflow = ovf;
    s.statusflag = st0;
    setvf(s, 2, ft, 0, 0, 0);
    op_SQRT(s, 2, 0);
    return {s.q, s.statusflag};
}
static QR run_rsqrt(uint32_t fs, uint32_t ft, uint32_t st0 = 0, bool ovf = true)
{
    VuState s;
    s.vuOverflow = ovf;
    s.statusflag = st0;
    setvf(s, 1, fs, 0, 0, 0);
    setvf(s, 2, ft, 0, 0, 0);
    op_RSQRT(s, 1, 0, 2, 0);
    return {s.q, s.statusflag};
}
static void chk_q(const char* id, QR r, uint32_t q, uint32_t st)
{
    char b[96];
    std::snprintf(b, sizeof b, "%s.Q", id);
    check(b, r.q, q);
    std::snprintf(b, sizeof b, "%s.st", id);
    check(b, r.st, st);
}

// Single-lane convenience for the one-register EFU/ftoi ops: result in P.
static uint32_t efu_fsf(void (*op)(VuState&, uint32_t, uint32_t), uint32_t x, bool ovf = true)
{
    VuState s;
    s.vuOverflow = ovf;
    setvf(s, 3, x, 0, 0, 0);
    op(s, 3, 0);
    return s.p;
}
static uint32_t efu_xyzw(void (*op)(VuState&, uint32_t), uint32_t x, uint32_t y, uint32_t z, uint32_t w = 0,
                         bool ovf = true)
{
    VuState s;
    s.vuOverflow = ovf;
    setvf(s, 3, x, y, z, w);
    op(s, 3);
    return s.p;
}

// Single-lane FTOI/ITOF: result of lane x with all lanes written.
static uint32_t run_ftoi(uint32_t off, uint32_t v)
{
    VuState s;
    setvf(s, 1, v, 0, 0, 0);
    op_FTOI(s, off, 2, 1, kDestXYZW);
    return vf_bits(s.VF[2], 0);
}
static uint32_t run_itof(uint32_t off, uint32_t v)
{
    VuState s;
    setvf(s, 1, v, 0, 0, 0);
    op_ITOF(s, off, 2, 1, kDestXYZW);
    return vf_bits(s.VF[2], 0);
}

// ---- [PY] generated table ------------------------------------------------------------------
struct Row
{
    const char* op;
    uint32_t a, b, exp;
};
static const Row kTable[] = {
    {"EATAN", 0x00000000U, 0x0U, 0x3F490FDBU}, // EATAN(0.0)
    {"EATAN", 0x3F800000U, 0x0U, 0x3FC90FDAU}, // EATAN(1.0)
    {"EATAN", 0xBF800000U, 0x0U, 0x33800000U}, // EATAN(-1.0)
    {"EATAN", 0x3F000000U, 0x0U, 0x3F9FE0BBU}, // EATAN(0.5)
    {"EATAN", 0xBF000000U, 0x0U, 0x3EA4BC7EU}, // EATAN(-0.5)
    {"EATAN", 0x40000000U, 0x0U, 0xC1F18C78U}, // EATAN(2.0)
    {"EATAN", 0x3E800000U, 0x0U, 0x3F83E363U}, // EATAN(0.25)
    {"EATAN", 0x3DCCCCCDU, 0x0U, 0x3F6293BCU}, // EATAN(0.1)
    {"EATAN", 0xBDCCCCCDU, 0x0U, 0x3F2F8BF9U}, // EATAN(-0.1)
    {"EATAN", 0x3F333333U, 0x0U, 0x3FB2B431U}, // EATAN(0.7)
    {"EATAN", 0x3FC00000U, 0x0U, 0x3FD30C71U}, // EATAN(1.5)
    {"EATAN", 0xC0200000U, 0x0U, 0x44C204ABU}, // EATAN(-2.5)
    {"EATAN", 0x40400000U, 0x0U, 0xC6F6C196U}, // EATAN(3.0)
    {"EATAN", 0x41200000U, 0x0U, 0xD45F927CU}, // EATAN(10.0)
    {"EATAN", 0x3A83126FU, 0x0U, 0x3F495164U}, // EATAN(0.001)
    {"ESIN", 0x00000000U, 0x0U, 0x00000000U}, // ESIN(0.0)
    {"ESIN", 0x3F800000U, 0x0U, 0x3F576AA4U}, // ESIN(1.0)
    {"ESIN", 0xBF800000U, 0x0U, 0xBF576AA4U}, // ESIN(-1.0)
    {"ESIN", 0x3F000000U, 0x0U, 0x3EF57743U}, // ESIN(0.5)
    {"ESIN", 0x3FC90FDAU, 0x0U, 0x3F800000U}, // ESIN(1.5707963)
    {"ESIN", 0x40490FDBU, 0x0U, 0x3B56583AU}, // ESIN(3.14159265)
    {"ESIN", 0x3DCCCCCDU, 0x0U, 0x3DCC7576U}, // ESIN(0.1)
    {"ESIN", 0xC0000000U, 0x0U, 0xBF68C814U}, // ESIN(-2.0)
    {"ESIN", 0x3A83126FU, 0x0U, 0x3A83126DU}, // ESIN(0.001)
    {"EEXP", 0x00000000U, 0x0U, 0x3F800000U}, // EEXP(0.0)
    {"EEXP", 0x3F800000U, 0x0U, 0x3EBC5AB6U}, // EEXP(1.0)
    {"EEXP", 0xBF800000U, 0x0U, 0x402DF0A7U}, // EEXP(-1.0)
    {"EEXP", 0x3F000000U, 0x0U, 0x3F1B4598U}, // EEXP(0.5)
    {"EEXP", 0xBF000000U, 0x0U, 0x3FD30822U}, // EEXP(-0.5)
    {"EEXP", 0x40000000U, 0x0U, 0x3E0A954EU}, // EEXP(2.0)
    {"EEXP", 0xC0000000U, 0x0U, 0x40EBD904U}, // EEXP(-2.0)
    {"EEXP", 0x40A00000U, 0x0U, 0x3BDCCA28U}, // EEXP(5.0)
    {"EEXP", 0xC0A00000U, 0x0U, 0x42DC993AU}, // EEXP(-5.0)
    {"EEXP", 0x3DCCCCCDU, 0x0U, 0x3F67A379U}, // EEXP(0.1)
    {"RATIO", 0x3F800000U, 0x3F800000U, 0x3FC90FDAU}, // atan poly of 1.0/1.0
    {"RATIO", 0x3F800000U, 0x40000000U, 0x3F9FE0BBU}, // atan poly of 1.0/2.0
    {"RATIO", 0xC0400000U, 0x40000000U, 0xBD9FC968U}, // atan poly of -3.0/2.0
    {"RATIO", 0x3F000000U, 0xC0800000U, 0x3F293A21U}, // atan poly of 0.5/-4.0
    {"RATIO", 0x40000000U, 0x40400000U, 0x3FAFCB98U}, // atan poly of 2.0/3.0
    {"ERCPR", 0x40400000U, 0x0U, 0x3EAAAAAAU}, // ERCPR(3.0)
    {"ERCPR", 0x40E00000U, 0x0U, 0x3E124924U}, // ERCPR(7.0)
    {"ERCPR", 0x3DCCCCCDU, 0x0U, 0x411FFFFFU}, // ERCPR(0.1)
    {"ERCPR", 0xC0400000U, 0x0U, 0xBEAAAAAAU}, // ERCPR(-3.0)
    {"ERCPR", 0x1E3CE508U, 0x0U, 0x60AD78ECU}, // ERCPR(1e-20)
    {"ERCPR", 0x47F12000U, 0x0U, 0x3707E575U}, // ERCPR(123456.0)
    {"ESQRT", 0x40000000U, 0x0U, 0x3FB504F3U}, // ESQRT(2.0)
    {"ESQRT", 0x40400000U, 0x0U, 0x3FDDB3D7U}, // ESQRT(3.0)
    {"ESQRT", 0x40A00000U, 0x0U, 0x400F1BBCU}, // ESQRT(5.0)
    {"ESQRT", 0x3DCCCCCDU, 0x0U, 0x3EA1E89BU}, // ESQRT(0.1)
    {"ESQRT", 0x501502F9U, 0x0U, 0x47C35000U}, // ESQRT(10000000000.0)
    {"ESQRT", 0x47F12000U, 0x0U, 0x43AFAE78U}, // ESQRT(123456.0)
    {"ERSQRT", 0x40000000U, 0x0U, 0x3F3504F3U}, // ERSQRT(2.0)
    {"ERSQRT", 0x40400000U, 0x0U, 0x3F13CD3AU}, // ERSQRT(3.0)
    {"ERSQRT", 0x40A00000U, 0x0U, 0x3EE4F92FU}, // ERSQRT(5.0)
    {"ERSQRT", 0x3DCCCCCDU, 0x0U, 0x404A62C1U}, // ERSQRT(0.1)
    {"ERSQRT", 0x40E00000U, 0x0U, 0x3EC1848FU}, // ERSQRT(7.0)
    {"DIV", 0x3F800000U, 0x40400000U, 0x3EAAAAAAU}, // 1.0/3.0
    {"DIV", 0x40000000U, 0x40400000U, 0x3F2AAAAAU}, // 2.0/3.0
    {"DIV", 0xBF800000U, 0x40400000U, 0xBEAAAAAAU}, // -1.0/3.0
    {"DIV", 0x3F800000U, 0x40E00000U, 0x3E124924U}, // 1.0/7.0
    {"DIV", 0x41200000U, 0x40400000U, 0x40555555U}, // 10.0/3.0
    {"DIV", 0x3F800000U, 0x3DCCCCCDU, 0x411FFFFFU}, // 1.0/0.1
};

// =============================================================================================
static void test_div()
{
    // [OPS] _vuDIV VUops.cpp:931-956. Exact-quotient cases (IEEE, nothing to round).
    chk_q("DIV 1/1", run_div(F1, F1), F1, 0);
    chk_q("DIV 6/3", run_div(F6, F3), F2, 0);
    chk_q("DIV -6/3", run_div(0xC0C00000u, F3), FM2, 0);
    chk_q("DIV 6/-3", run_div(F6, 0xC0400000u), FM2, 0);
    chk_q("DIV -6/-3", run_div(0xC0C00000u, 0xC0400000u), F2, 0);
    chk_q("DIV 1/2", run_div(F1, F2), FHALF, 0);
    chk_q("DIV 1/4", run_div(F1, F4), FQ, 0);
    chk_q("DIV 0/5", run_div(P0, F5), P0, 0);
    chk_q("DIV -0/5", run_div(N0, F5), N0, 0);
    chk_q("DIV 0/-5", run_div(P0, 0xC0A00000u), N0, 0);
    // round toward zero ([CFG], HOST:): 1/3 = 0.3333333432674408 (nearest float 3EAAAAAB) chops to AAAA.
    chk_q("DIV 1/3 chop", run_div(F1, F3), 0x3EAAAAAAu, 0);
    chk_q("DIV -1/3 chop", run_div(FM1, F3), 0xBEAAAAAAu, 0);
    chk_q("DIV 2/3 chop", run_div(F2, F3), 0x3F2AAAAAu, 0);
    // [OPS] ft == 0 -> x/0: D (0x20), Q = +/-FLT_MAX by RAW sign xor (lines 940-949).
    chk_q("DIV 1/0", run_div(F1, P0), FMAX, kStatusD);
    chk_q("DIV -1/0", run_div(FM1, P0), FMMAX, kStatusD);
    chk_q("DIV 1/-0", run_div(F1, N0), FMMAX, kStatusD);
    chk_q("DIV -1/-0", run_div(FM1, N0), FMAX, kStatusD);
    // 0/0 -> I (0x10), same sign rule (lines 936-937, 945-949).
    chk_q("DIV 0/0", run_div(P0, P0), FMAX, kStatusI);
    chk_q("DIV 0/-0", run_div(P0, N0), FMMAX, kStatusI);
    chk_q("DIV -0/0", run_div(N0, P0), FMMAX, kStatusI);
    chk_q("DIV -0/-0", run_div(N0, N0), FMAX, kStatusI);
    // vuDouble (440-457): exponent 0 operands are zero.
    chk_q("DIV 1/den", run_div(F1, DEN1), FMAX, kStatusD);
    chk_q("DIV 1/-den", run_div(F1, NDEN), FMMAX, kStatusD);
    chk_q("DIV den/den", run_div(DENMAX, DEN1), FMAX, kStatusI);
    chk_q("DIV den/5", run_div(DEN1, F5), P0, 0);
    chk_q("DIV -den/5", run_div(NDEN, F5), N0, 0);
    // vuDouble on exponent 255 (overflow option on): inf and NaN become +/-FLT_MAX.
    chk_q("DIV inf/1", run_div(PINF, F1), FMAX, 0);
    chk_q("DIV -inf/1", run_div(NINF, F1), FMMAX, 0);
    chk_q("DIV nan/1", run_div(QNAN, F1), FMAX, 0);
    chk_q("DIV -nan/1", run_div(NQNAN, F1), FMMAX, 0);
    chk_q("DIV inf/inf", run_div(PINF, PINF), F1, 0);
    chk_q("DIV inf/-inf", run_div(PINF, NINF), FM1, 0);
    chk_q("DIV 1/inf", run_div(F1, PINF), P0, 0); // 1/FMAX = 2.9e-39 < min normal: FTZ -> +0 (HOST:)
    chk_q("DIV -1/inf", run_div(FM1, PINF), N0, 0);
    chk_q("DIV max/0.5", run_div(FMAX, FHALF), FMAX, 0); // 2*max overflows; round-to-zero gives max (HOST:)
    chk_q("DIV -max/0.5", run_div(FMMAX, FHALF), FMMAX, 0);
    chk_q("DIV inf/0", run_div(PINF, P0), FMAX, kStatusD);
    chk_q("DIV nan/0", run_div(QNAN, P0), FMAX, kStatusD);
    chk_q("DIV min/2 ftz", run_div(MINNORM, F2), P0, 0); // 2^-127 is denormal -> flushed (HOST:)
    chk_q("DIV min/min", run_div(MINNORM, MINNORM), F1, 0);
    // overflow option off (Pcsx2Config.cpp:459,463 default is on; off is the user setting).
    chk_q("DIV inf/1 noovf", run_div(PINF, F1, 0, false), PINF, 0);
    chk_q("DIV 1/inf noovf", run_div(F1, PINF, 0, false), P0, 0);
    chk_q("DIV 1/0 noovf", run_div(F1, P0, 0, false), FMAX, kStatusD);
    // status handling: only 0x30 is replaced (line 934), all other bits preserved.
    chk_q("DIV keep bits", run_div(F6, F3, 0xFCF, true), F2, 0xFCF);
    chk_q("DIV clears I/D", run_div(F6, F3, 0xFFF, true), F2, 0xFCF);
    chk_q("DIV D keeps rest", run_div(F1, P0, 0xFCF, true), FMAX, 0xFEF);
    chk_q("DIV I replaces D", run_div(P0, P0, 0xFEF, true), FMAX, 0xFDF);
    // Field selection: VF1 = (x,y,z,w) = (1,2,3,4) -> fs.y / ft.w uses _Fsf_/_Ftf_ (27-28).
    {
        VuState s;
        setvf(s, 1, F1, F2, F3, F4);
        setvf(s, 2, F5, F6, F10, F4);
        op_DIV(s, 1, 1, 2, 3); // 2 / 4
        check("DIV fsf=y ftf=w", s.q, FHALF);
        op_DIV(s, 1, 3, 2, 2); // 4 / 10 = 0.4  (chop: 0x3ECCCCCC)
        check("DIV fsf=w ftf=z", s.q, 0x3ECCCCCCu);
        op_DIV(s, 0, 3, 1, 0); // vf00.w / vf01.x = 1/1
        check("DIV vf00.w/vf1.x", s.q, F1);
        op_DIV(s, 0, 0, 0, 0); // vf00.x / vf00.x = 0/0
        check("DIV vf00.x/vf00.x", s.q, FMAX);
        check("DIV vf00.x/vf00.x st", s.statusflag, kStatusI);
    }
    // ps2tek-independent generic quotients from the independent model.
    for (const Row& r : kTable)
        if (!std::strcmp(r.op, "DIV"))
        {
            char b[64];
            std::snprintf(b, sizeof b, "DIV[PY] %08X/%08X", r.a, r.b);
            check(b, run_div(r.a, r.b).q, r.exp);
        }
}

static void test_sqrt()
{
    // [OPS] _vuSQRT VUops.cpp:958-968.
    chk_q("SQRT 4", run_sqrt(F4), F2, 0);
    chk_q("SQRT 16", run_sqrt(F16), F4, 0);
    chk_q("SQRT 1", run_sqrt(F1), F1, 0);
    chk_q("SQRT 0", run_sqrt(P0), P0, 0);
    chk_q("SQRT 0.25", run_sqrt(FQ), FHALF, 0);
    chk_q("SQRT -4", run_sqrt(FM4), F2, kStatusI);   // sqrt(fabs), I set
    chk_q("SQRT -1", run_sqrt(FM1), F1, kStatusI);
    chk_q("SQRT -0", run_sqrt(N0), P0, 0);           // -0.0 < 0.0 is false: no I; fabs gives +0
    chk_q("SQRT den", run_sqrt(DEN1), P0, 0);        // vuDouble flushes to +0
    chk_q("SQRT -den", run_sqrt(NDEN), P0, 0);       // -den -> -0 -> not < 0
    chk_q("SQRT 2", run_sqrt(F2), 0x3FB504F3u, 0);   // [PY] chop(1.41421356237) = 3FB504F3
    chk_q("SQRT 3", run_sqrt(F3), 0x3FDDB3D7u, 0);   // [PY]
    chk_q("SQRT 5", run_sqrt(F5), 0x400F1BBCu, 0);   // [PY]
    chk_q("SQRT -2", run_sqrt(FM2), 0x3FB504F3u, kStatusI);
    chk_q("SQRT inf", run_sqrt(PINF), 0x5F7FFFFFu, 0);  // inf -> FMAX -> sqrt(FMAX) [PY]
    chk_q("SQRT -inf", run_sqrt(NINF), 0x5F7FFFFFu, kStatusI);
    chk_q("SQRT nan", run_sqrt(QNAN), 0x5F7FFFFFu, 0);
    chk_q("SQRT max", run_sqrt(FMAX), 0x5F7FFFFFu, 0);
    chk_q("SQRT inf noovf", run_sqrt(PINF, 0, false), PINF, 0);
    chk_q("SQRT -inf noovf", run_sqrt(NINF, 0, false), PINF, kStatusI);
    chk_q("SQRT keep bits", run_sqrt(F4, 0xFCF), F2, 0xFCF);
    chk_q("SQRT clears D", run_sqrt(F4, 0xFEF), F2, 0xFCF);  // D "always cleared on SQRT" [TEK]
    chk_q("SQRT clears I set D", run_sqrt(F4, 0xFFF), F2, 0xFCF);
    chk_q("SQRT neg keeps D clear", run_sqrt(FM4, 0x020), F2, kStatusI);
    {
        VuState s;
        setvf(s, 2, F1, F4, F9, F16);
        op_SQRT(s, 2, 2);
        check("SQRT ftf=z", s.q, F3);
        op_SQRT(s, 2, 3);
        check("SQRT ftf=w", s.q, F4);
        op_SQRT(s, 2, 1);
        check("SQRT ftf=y", s.q, F2);
    }
    for (const Row& r : kTable)
        if (!std::strcmp(r.op, "ESQRT")) // same arithmetic as _vuSQRT for positive operands
        {
            char b[64];
            std::snprintf(b, sizeof b, "SQRT[PY] %08X", r.a);
            check(b, run_sqrt(r.a).q, r.exp);
        }
}

static void test_rsqrt()
{
    // [OPS] _vuRSQRT VUops.cpp:970-1012.
    chk_q("RSQRT 1/sqrt4", run_rsqrt(F1, F4), FHALF, 0);
    chk_q("RSQRT 2/sqrt4", run_rsqrt(F2, F4), F1, 0);
    chk_q("RSQRT 3/sqrt9", run_rsqrt(F3, F9), F1, 0);
    chk_q("RSQRT 0/sqrt4", run_rsqrt(P0, F4), P0, 0);
    chk_q("RSQRT -1/sqrt4", run_rsqrt(FM1, F4), FMHALF, 0);
    chk_q("RSQRT 1/sqrt-4", run_rsqrt(F1, FM4), FHALF, kStatusI);      // |ft| used, I set
    chk_q("RSQRT -1/sqrt-4", run_rsqrt(FM1, FM4), FMHALF, kStatusI);
    chk_q("RSQRT 1/sqrt2", run_rsqrt(F1, F2), 0x3F3504F3u, 0);         // [PY] 1/chop(sqrt2) chopped
    chk_q("RSQRT 1/0", run_rsqrt(F1, P0), FMAX, kStatusD);             // lines 978-989
    chk_q("RSQRT -1/0", run_rsqrt(FM1, P0), FMMAX, kStatusD);
    chk_q("RSQRT 1/-0", run_rsqrt(F1, N0), FMMAX, kStatusD);
    chk_q("RSQRT -1/-0", run_rsqrt(FM1, N0), FMAX, kStatusD);
    chk_q("RSQRT 0/0", run_rsqrt(P0, P0), P0, kStatusD | kStatusI);     // lines 990-997: Q = +/-0, D and I
    chk_q("RSQRT 0/-0", run_rsqrt(P0, N0), N0, kStatusD | kStatusI);
    chk_q("RSQRT -0/0", run_rsqrt(N0, P0), N0, kStatusD | kStatusI);
    chk_q("RSQRT -0/-0", run_rsqrt(N0, N0), P0, kStatusD | kStatusI);
    chk_q("RSQRT den/0", run_rsqrt(DEN1, P0), P0, kStatusD | kStatusI);  // fs flushed to 0
    chk_q("RSQRT 1/den", run_rsqrt(F1, DEN1), FMAX, kStatusD);
    chk_q("RSQRT den/4", run_rsqrt(DEN1, F4), P0, 0);
    chk_q("RSQRT inf/4", run_rsqrt(PINF, F4), 0x7EFFFFFFu, 0);         // FMAX / sqrt(4) = FMAX/2 = 2^126*(2-2^-23), exact
    chk_q("RSQRT nan/0", run_rsqrt(QNAN, P0), FMAX, kStatusD);
    chk_q("RSQRT 1/inf", run_rsqrt(F1, PINF), 0x1F800000u, 0);         // 1/chop(sqrt(FMAX)) [PY]
    chk_q("RSQRT keep bits", run_rsqrt(F1, F4, 0xFCF), FHALF, 0xFCF);
    chk_q("RSQRT clears", run_rsqrt(F1, F4, 0xFFF), FHALF, 0xFCF);
    chk_q("RSQRT D keeps rest", run_rsqrt(F1, P0, 0xFCF), FMAX, 0xFEF);
    {
        VuState s;
        setvf(s, 1, F1, F2, F3, F4);
        setvf(s, 2, F16, F4, F9, F1);
        op_RSQRT(s, 1, 3, 2, 0); // 4 / sqrt(16) = 1
        check("RSQRT fsf=w ftf=x", s.q, F1);
        op_RSQRT(s, 1, 1, 2, 1); // 2 / sqrt(4) = 1
        check("RSQRT fsf=y ftf=y", s.q, F1);
        op_RSQRT(s, 0, 3, 2, 2); // vf00.w / sqrt(9) = 1/3 [PY chop]
        check("RSQRT vf00.w/sqrt9", s.q, 0x3EAAAAAAu);
    }
    for (const Row& r : kTable)
        if (!std::strcmp(r.op, "ERSQRT")) // 1/sqrt(x) == RSQRT with fs = 1
        {
            char b[64];
            std::snprintf(b, sizeof b, "RSQRT[PY] 1/sqrt(%08X)", r.a);
            check(b, run_rsqrt(F1, r.a).q, r.exp);
        }
}

static void test_macro_sync()
{
    // SYNCFDIV VUops.cpp:3905-3909 (VU0 macro mode): Q visible at once; D/I and sticky from the op.
    VuState s;
    s.VI_STATUS = 0xFFF;
    setvf(s, 1, F1, 0, 0, 0);
    setvf(s, 2, P0, 0, 0, 0);
    op_DIV(s, 1, 0, 2, 0);
    sync_fdiv_macro(s);
    check("SYNCFDIV Q", s.VI_Q, FMAX);
    check("SYNCFDIV D", s.VI_STATUS, (0xFFFu & 0x3CFu) | 0x020u | 0x800u); // 0x3CF | 0x820 -> 0xBEF
    s.VI_STATUS = 0xFFF;
    op_DIV(s, 1, 0, 1, 0); // 1/1: clears D/I
    sync_fdiv_macro(s);
    check("SYNCFDIV clear", s.VI_STATUS, 0x3CFu);
    s.VI_STATUS = 0;
    setvf(s, 2, P0, 0, 0, 0);
    op_DIV(s, 2, 0, 2, 0);
    sync_fdiv_macro(s);
    check("SYNCFDIV I", s.VI_STATUS, 0x010u | 0x400u);
}

static void test_ftoi()
{
    // [OPS] floatToInt VUops.cpp:876-888: multiply by 2^off, saturate if exponent field >= 0x4F000000
    // (|v| >= 2^31 / inf / NaN) by sign bit, otherwise C truncation toward zero.
    const uint32_t off[4] = {0, 4, 12, 15};
    // exact scaled values: input bits and the expected for each offset (0,4,12,15) - all hand-derived.
    struct V
    {
        uint32_t in;
        uint32_t e[4];
        const char* n;
    };
    const V v[] = {
        {P0, {0, 0, 0, 0}, "0"},
        {N0, {0, 0, 0, 0}, "-0"},
        {F1, {1, 16, 4096, 32768}, "1.0"},
        {FM1, {0xFFFFFFFFu, 0xFFFFFFF0u, 0xFFFFF000u, 0xFFFF8000u}, "-1.0"},
        {FHALF, {0, 8, 2048, 16384}, "0.5"},
        {FMHALF, {0, 0xFFFFFFF8u, 0xFFFFF800u, 0xFFFFC000u}, "-0.5"},
        {0x3FC00000u, {1, 24, 6144, 49152}, "1.5"},          // 1.5*2^off
        {0xBFC00000u, {0xFFFFFFFFu, 0xFFFFFFE8u, 0xFFFFE800u, 0xFFFF4000u}, "-1.5"},
        {F2, {2, 32, 8192, 65536}, "2.0"},
        {0x42C80000u, {100, 1600, 409600, 3276800}, "100.0"},
        {0x3F7FFFFFu, {0, 15, 4095, 32767}, "0.99999994"},    // (1-2^-24)*2^off: truncated
        {0xBF7FFFFFu, {0, 0xFFFFFFF1u, 0xFFFFF001u, 0xFFFF8001u}, "-0.99999994"},
        {0x3F800001u, {1, 16, 4096, 32768}, "1.0000001"},     // (1+2^-23)*2^off: 16.00000191 -> 16 ...
        {0x40490FDBu, {3, 50, 12867, 102943}, "pi"},          // 3.14159274 * 2^off truncated
        {0x4EFFFFFFu, {0x7FFFFF80u, 0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu}, "2147483520"},
        {0x4F000000u, {0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu}, "2^31"},
        {0xCF000000u, {0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u}, "-2^31"},
        {0xCEFFFFFFu, {0x80000080u, 0x80000000u, 0x80000000u, 0x80000000u}, "-2147483520"},
        {0x4D000000u, {0x08000000u, 0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu}, "2^27"},   // *16 = 2^31 sat
        {0x4CFFFFFFu, {0x07FFFFF8u, 0x7FFFFF80u, 0x7FFFFFFFu, 0x7FFFFFFFu}, "2^27-8"}, // *16 = 2^31-128
        {0xCD000000u, {0xF8000000u, 0x80000000u, 0x80000000u, 0x80000000u}, "-2^27"},
        {0x49000000u, {0x00080000u, 0x00800000u, 0x7FFFFFFFu, 0x7FFFFFFFu}, "2^19"},   // *4096 = 2^31 sat
        {0x48FFFFFFu, {0x0007FFFFu, 0x007FFFFFu, 0x7FFFFF80u, 0x7FFFFFFFu}, "2^19-2^-5"}, // *4096 = 2^31-128
        {0x47800000u, {0x00010000u, 0x00100000u, 0x10000000u, 0x7FFFFFFFu}, "65536"},   // 2^16*2^15 = 2^31 sat
        {0x477FFFFFu, {0x0000FFFFu, 0x000FFFFFu, 0x0FFFFFF0u, 0x7FFFFF80u}, "2^16-2^-8"},
        {0x46000000u, {0x2000u, 0x20000u, 0x2000000u, 0x10000000u}, "8192"},
        {PINF, {0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu}, "+inf"},
        {NINF, {0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u}, "-inf"},
        {QNAN, {0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu}, "+nan"},
        {NQNAN, {0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u}, "-nan"},
        {FMAX, {0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu}, "max"},
        {FMMAX, {0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u}, "-max"},
        {DEN1, {0, 0, 0, 0}, "denormal"},          // HOST: DAZ on the multiply / truncation of a tiny value is 0
        {NDEN, {0, 0, 0, 0}, "-denormal"},
        {MINNORM, {0, 0, 0, 0}, "min normal"},
        {0x3A000000u, {0, 0, 2, 16}, "2^-11"},      // 2^-11 * 2^12 = 2, * 2^15 = 16
    };
    for (const V& x : v)
        for (int k = 0; k < 4; k++)
        {
            char b[64];
            std::snprintf(b, sizeof b, "FTOI%u %s", off[k], x.n);
            check(b, run_ftoi(off[k], x.in), x.e[k]);
        }
}

static void test_itof()
{
    // [OPS] intToFloat VUops.cpp:895-902: (float)(s32)lane (round toward zero, [CFG]) times 2^-off.
    const uint32_t off[4] = {0, 4, 12, 15};
    struct V
    {
        uint32_t in;
        uint32_t e[4];
        const char* n;
    };
    const V v[] = {
        {0, {P0, P0, P0, P0}, "0"},
        {1, {F1, 0x3D800000u, 0x39800000u, 0x38000000u}, "1"},              // 1, 2^-4, 2^-12, 2^-15
        {0xFFFFFFFFu, {FM1, 0xBD800000u, 0xB9800000u, 0xB8000000u}, "-1"},
        {16, {0x41800000u, F1, 0x3B800000u, 0x3A000000u}, "16"},            // 2^-8, 2^-11
        {4096, {0x45800000u, 0x43800000u, F1, 0x3E000000u}, "4096"},
        {32768, {0x47000000u, 0x45000000u, 0x41000000u, F1}, "32768"},
        {0xFFFF8000u, {0xC7000000u, 0xC5000000u, 0xC1000000u, FM1}, "-32768"},
        {0x00010000u, {0x47800000u, 0x45800000u, 0x41800000u, F2}, "65536"},
        {3, {F3, 0x3E400000u, 0x3A400000u, 0x38C00000u}, "3"},
        {0x7FFFFFFFu, {0x4EFFFFFFu, 0x4CFFFFFFu, 0x48FFFFFFu, 0x477FFFFFu}, "int max"},  // chop: 2^31-128
        {0x80000000u, {0xCF000000u, 0xCD000000u, 0xC9000000u, 0xC7800000u}, "int min"},
        {0x80000001u, {0xCEFFFFFFu, 0xCCFFFFFFu, 0xC8FFFFFFu, 0xC77FFFFFu}, "int min+1"},  // chop(-2147483647) = -2^31+128
        {0x01000001u, {0x4B800000u, 0x49800000u, 0x45800000u, 0x44000000u}, "2^24+1"},     // 16777217 -> 16777216
        {0x01000003u, {0x4B800001u, 0x49800001u, 0x45800001u, 0x44000001u}, "2^24+3"},     // 16777219 chops to ...218
        {0xFEFFFFFDu, {0xCB800001u, 0xC9800001u, 0xC5800001u, 0xC4000001u}, "-(2^24+3)"},
        {0x00FFFFFFu, {0x4B7FFFFFu, 0x497FFFFFu, 0x457FFFFFu, 0x43FFFFFFu}, "2^24-1"},
        {0x3F800000u, {0x4E7E0000u, 0x4C7E0000u, 0x487E0000u, 0x46FE0000u}, "bits of 1.0f"}, // 1065353216
    };
    for (const V& x : v)
        for (int k = 0; k < 4; k++)
        {
            char b[64];
            std::snprintf(b, sizeof b, "ITOF%u %s", off[k], x.n);
            check(b, run_itof(off[k], x.in), x.e[k]);
        }
    // round trip: itof then ftoi at the same offset is exact for representable values.
    for (int k = 0; k < 4; k++)
        for (uint32_t i : {0u, 1u, 7u, 100u, 12345u, 0xFFFF0000u})
        {
            char b[64];
            std::snprintf(b, sizeof b, "ITOF/FTOI%u rt %08X", off[k], i);
            check(b, run_ftoi(off[k], run_itof(off[k], i)), i);
        }
}

static void test_unary_dest()
{
    // applyUnaryFunction VUops.cpp:495-505: dest lanes only; no write when ft == vf00.
    {
        VuState s;
        setvf(s, 1, F1, F2, F3, F4);
        setvf(s, 2, 0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu, 0xDDDDDDDDu);
        op_FTOI(s, 0, 2, 1, kDestX | kDestZ);
        check4("FTOI dest XZ", s, 2, 1, 0xBBBBBBBBu, 3, 0xDDDDDDDDu);
        op_FTOI(s, 4, 2, 1, kDestY | kDestW);
        check4("FTOI dest YW", s, 2, 1, 32, 3, 64);
        op_FTOI(s, 12, 2, 1, 0);
        check4("FTOI dest none", s, 2, 1, 32, 3, 64);
        op_FTOI(s, 15, 0, 1, kDestXYZW);
        check4("FTOI ft=vf00", s, 0, P0, P0, P0, F1);
        op_FTOI(s, 0, 1, 1, kDestXYZW);
        check4("FTOI in place", s, 1, 1, 2, 3, 4);
    }
    {
        VuState s;
        setvf(s, 1, 1, 2, 3, 0x80000000u);
        setvf(s, 2, 0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu, 0xDDDDDDDDu);
        op_ITOF(s, 0, 2, 1, kDestW);
        check4("ITOF dest W", s, 2, 0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu, 0xCF000000u);
        op_ITOF(s, 0, 2, 1, kDestXYZW);
        check4("ITOF dest XYZW", s, 2, F1, F2, F3, 0xCF000000u);
        op_ITOF(s, 15, 0, 1, kDestXYZW);
        check4("ITOF ft=vf00", s, 0, P0, P0, P0, F1);
        op_ITOF(s, 4, 3, 1, kDestY);
        check4("ITOF4 dest Y", s, 3, P0, 0x3E000000u, P0, P0);
    }
}

static void test_r()
{
    // [OPS] AdvanceLFSR VUops.cpp:1301-1308; _vuRINIT 1311-1314; _vuRGET 1316-1325; _vuRNEXT 1327-1337;
    // _vuRXOR 1339-1342. R = 0x3F800000 | 23-bit mantissa, always. Step: x = R bit 4, y = R bit 22,
    // R <<= 1, R ^= x ^ y, keep 23 bits.
    {
        VuState s;
        setvf(s, 1, 0xFFFFFFFFu, 0x12345678u, 0x00000001u, 0x007FFFFFu);
        op_RINIT(s, 1, 0);
        check("RINIT all-ones", s.VI_R, 0x3FFFFFFFu);
        op_RINIT(s, 1, 1);
        check("RINIT 0x12345678", s.VI_R, 0x3FB45678u);
        op_RINIT(s, 1, 2);
        check("RINIT 1", s.VI_R, 0x3F800001u);
        op_RINIT(s, 1, 3);
        check("RINIT 7FFFFF", s.VI_R, 0x3FFFFFFFu);
        op_RINIT(s, 0, 0);
        check("RINIT vf00.x", s.VI_R, 0x3F800000u);
        op_RINIT(s, 0, 3);
        check("RINIT vf00.w=1.0f", s.VI_R, 0x3F800000u);
    }
    // seed 1: the sequence of mantissas is 1,2,4,8,0x10,0x21,0x42,0x84,0x108,0x210,0x421 (hand-stepped:
    // bit4 is first set at 0x10 -> x=1, <<1 = 0x20, ^1 = 0x21; at 0x210 bit4 is set again -> 0x421).
    {
        VuState s;
        setvf(s, 1, 1, 0, 0, 0);
        op_RINIT(s, 1, 0);
        const uint32_t seq[] = {0x2, 0x4, 0x8, 0x10, 0x21, 0x42, 0x84, 0x108, 0x210, 0x421};
        for (uint32_t i = 0; i < 10; i++)
        {
            char b[64];
            std::snprintf(b, sizeof b, "RNEXT seed1 step %u", i + 1);
            op_RNEXT(s, 4, kDestXYZW);
            check(b, s.VI_R, 0x3F800000u | seq[i]);
            check4("RNEXT writes", s, 4, 0x3F800000u | seq[i], 0x3F800000u | seq[i], 0x3F800000u | seq[i],
                   0x3F800000u | seq[i]);
        }
    }
    {
        VuState s;
        s.VI_R = 0x3F800000u; // zero mantissa is a fixed point
        op_RNEXT(s, 4, kDestXYZW);
        check("RNEXT zero fixed", s.VI_R, 0x3F800000u);
        s.VI_R = 0x3FC00000u; // y=1 (bit22), x=0: <<1 -> 0x7F800000, ^1 -> mantissa 1
        op_RNEXT(s, 4, kDestX);
        check("RNEXT bit22", s.VI_R, 0x3F800001u);
        s.VI_R = 0x3FC00010u; // x=1,y=1: xor cancels; <<1 = mantissa 0x20 (carry out of bit 22 dropped)
        op_RNEXT(s, 4, kDestX);
        check("RNEXT bit4+bit22", s.VI_R, 0x3F800020u);
        s.VI_R = 0x3F800010u; // x=1,y=0 -> 0x21
        op_RNEXT(s, 4, kDestX);
        check("RNEXT bit4", s.VI_R, 0x3F800021u);
        s.VI_R = 0x3FFFFFFFu; // x=1,y=1 -> (0xFFFFFFE) wrapped to 23 bits = 0x7FFFFE -> 0x3FFFFFFE
        op_RNEXT(s, 4, kDestX);
        check("RNEXT all-ones", s.VI_R, 0x3FFFFFFEu);
    }
    // dest masks / vf00 (RNEXT with ft=vf00 does NOT advance in PCSX2: line 1329 returns first).
    {
        VuState s;
        s.VI_R = 0x3F800010u;
        setvf(s, 4, 0xA1A1A1A1u, 0xB2B2B2B2u, 0xC3C3C3C3u, 0xD4D4D4D4u);
        op_RNEXT(s, 4, kDestY | kDestW);
        check4("RNEXT dest YW", s, 4, 0xA1A1A1A1u, 0x3F800021u, 0xC3C3C3C3u, 0x3F800021u);
        op_RNEXT(s, 0, kDestXYZW);
        check("RNEXT ft=vf00 no advance", s.VI_R, 0x3F800021u);
        check4("RNEXT ft=vf00 no write", s, 0, P0, P0, P0, F1);
        op_RGET(s, 4, kDestX | kDestZ);
        check4("RGET dest XZ", s, 4, 0x3F800021u, 0x3F800021u, 0x3F800021u, 0x3F800021u);
        op_RGET(s, 5, kDestZ);
        check4("RGET dest Z", s, 5, P0, P0, 0x3F800021u, P0);
        op_RGET(s, 5, 0);
        check4("RGET dest none", s, 5, P0, P0, 0x3F800021u, P0);
        op_RGET(s, 0, kDestXYZW);
        check4("RGET ft=vf00", s, 0, P0, P0, P0, F1);
        check("RGET no advance", s.VI_R, 0x3F800021u);
    }
    // RXOR: R = 1.0f-exponent | ((R ^ fs) & 0x7FFFFF).
    {
        VuState s;
        s.VI_R = 0x3F812345u;
        setvf(s, 1, 0x00FFFFFFu, P0, 0xFFFFFFFFu, 0x40000000u);
        op_RXOR(s, 1, 0);
        check("RXOR 00FFFFFF", s.VI_R, 0x3FFEDCBAu);
        s.VI_R = 0x3F812345u;
        op_RXOR(s, 1, 1);
        check("RXOR 0", s.VI_R, 0x3F812345u);
        op_RXOR(s, 1, 2);
        check("RXOR FFFFFFFF", s.VI_R, 0x3FFEDCBAu);
        op_RXOR(s, 1, 3);
        check("RXOR 2.0f (mantissa 0)", s.VI_R, 0x3FFEDCBAu);
        s.VI_R = 0x3F800000u;
        op_RXOR(s, 0, 3); // vf00.w = 1.0f = 0x3F800000: mantissa 0
        check("RXOR vf00.w", s.VI_R, 0x3F800000u);
        setvf(s, 2, 0x007FFFFFu, 0, 0, 0);
        s.VI_R = 0x3F800000u;
        op_RXOR(s, 2, 0);
        check("RXOR 7FFFFF", s.VI_R, 0x3FFFFFFFu);
    }
    // property: from any non-zero seed R always keeps the 0x3F800000 exponent; zero never appears
    // for a non-zero mantissa within 100000 steps (the LFSR does not collapse).
    {
        VuState s;
        s.VI_R = 0x3F800001u;
        bool ok = true, nz = true;
        for (int i = 0; i < 100000; i++)
        {
            s.VI_R = lfsr_advance(s.VI_R);
            ok = ok && (s.VI_R & 0xFF800000u) == 0x3F800000u;
            nz = nz && (s.VI_R & 0x7FFFFFu) != 0;
        }
        check_true("LFSR exponent constant", ok);
        check_true("LFSR never collapses to zero", nz);
    }
}

static void test_efu_basic()
{
    // [OPS] ESADD 1652, ERSADD 1659, ELENG 1669, ERLENG 1680 (all use x,y,z only; w ignored).
    check("ESADD 1,2,3", efu_xyzw(op_ESADD, F1, F2, F3, 0x42C80000u), F14);
    check("ESADD 0", efu_xyzw(op_ESADD, P0, P0, P0), P0);
    check("ESADD -0", efu_xyzw(op_ESADD, N0, N0, N0), P0);
    check("ESADD signs", efu_xyzw(op_ESADD, FM2, F2, FM2), 0x41400000u); // 4+4+4 = 12
    check("ESADD w ignored", efu_xyzw(op_ESADD, F1, P0, P0, FMAX), F1);
    check("ESADD x only", efu_xyzw(op_ESADD, F3, P0, P0), F9);
    check("ESADD den", efu_xyzw(op_ESADD, DEN1, DEN1, DEN1), P0);
    check("ESADD inf", efu_xyzw(op_ESADD, PINF, P0, P0), FMAX);        // FMAX^2 overflows -> max (HOST: RTZ)
    check("ESADD nan", efu_xyzw(op_ESADD, QNAN, P0, P0), FMAX);
    check("ESADD inf noovf", efu_xyzw(op_ESADD, PINF, P0, P0, 0, false), PINF);
    check("ESADD 0.1^2 chop", efu_xyzw(op_ESADD, 0x3DCCCCCDu, P0, P0), 0x3C23D70Au); // [PY] chop(0.1f*0.1f)
    // ordering (float, left to right, line 1654): x^2 = 2^24, then (2^24 + 1) chops to 2^24, again for z.
    // The reverse order (1+1)+2^24 would give 2^24+2 = 0x4B800001.
    check("ESADD order", efu_xyzw(op_ESADD, 0x45800000u, F1, F1), 0x4B800000u);
    check("ERSADD 1,2,3", efu_xyzw(op_ERSADD, F1, F2, F3), 0x3D924924u);   // [PY] chop(1/14)
    check("ERSADD 0", efu_xyzw(op_ERSADD, P0, P0, P0), P0);               // zero stays zero (line 1663)
    check("ERSADD 2", efu_xyzw(op_ERSADD, F2, P0, P0), FQ);
    check("ERSADD 1", efu_xyzw(op_ERSADD, F1, P0, P0), F1);
    check("ERSADD den", efu_xyzw(op_ERSADD, DEN1, P0, P0), P0);
    check("ERSADD inf", efu_xyzw(op_ERSADD, PINF, P0, P0), 0x00000000u); // 1/FMAX is denormal: FTZ -> 0 (HOST:)
    check("ELENG 3,4,0", efu_xyzw(op_ELENG, F3, F4, P0), F5);
    check("ELENG 0", efu_xyzw(op_ELENG, P0, P0, P0), P0);
    check("ELENG 2", efu_xyzw(op_ELENG, F2, P0, P0), F2);
    check("ELENG 1,1,1", efu_xyzw(op_ELENG, F1, F1, F1), 0x3FDDB3D7u);    // [PY] chop(sqrt 3)
    check("ELENG 2,2,1", efu_xyzw(op_ELENG, F2, F2, F1), F3);             // sqrt(9)
    check("ELENG -3,-4", efu_xyzw(op_ELENG, 0xC0400000u, FM4, P0), F5);
    check("ELENG inf", efu_xyzw(op_ELENG, PINF, P0, P0), 0x5F7FFFFFu);
    check("ELENG inf noovf", efu_xyzw(op_ELENG, PINF, P0, P0, 0, false), 0x7F800000u);
    check("ERLENG 3,4,0", efu_xyzw(op_ERLENG, F3, F4, P0), 0x3E4CCCCCu);  // chop(1/5) (0.2f nearest is ...CD)
    check("ERLENG 0", efu_xyzw(op_ERLENG, P0, P0, P0), P0);               // NOT +FLT_MAX (line 1687 guard)
    check("ERLENG 2", efu_xyzw(op_ERLENG, F2, P0, P0), FHALF);
    check("ERLENG 1,1,1", efu_xyzw(op_ERLENG, F1, F1, F1), 0x3F13CD3Au);   // [PY]
    check("ERLENG 0,0,4", efu_xyzw(op_ERLENG, P0, P0, F4), FQ);
    check("ERLENG inf", efu_xyzw(op_ERLENG, PINF, P0, P0), 0x1F800000u);   // [PY] 1/chop(sqrt FMAX)
    // [OPS] ESUM 1738: x+y+z+w, float, left to right.
    check("ESUM 1,2,3,4", efu_xyzw(op_ESUM, F1, F2, F3, F4), F10);
    check("ESUM 0", efu_xyzw(op_ESUM, P0, P0, P0, P0), P0);
    check("ESUM -0", efu_xyzw(op_ESUM, N0, N0, N0, N0), N0);  // -0 + -0 = -0 in round-toward-zero (HOST:)
    check("ESUM cancel", efu_xyzw(op_ESUM, F1, FM1, F1, FM1), P0);
    check("ESUM w used", efu_xyzw(op_ESUM, P0, P0, P0, F5), F5);
    check("ESUM chop 2^24+3", efu_xyzw(op_ESUM, 0x4B800000u, F3, P0, P0), 0x4B800001u); // 16777219 -> ...218
    check("ESUM order", efu_xyzw(op_ESUM, 0x4B800000u, F1, F1, F1), 0x4B800000u);       // each +1 chops away
    check("ESUM inf", efu_xyzw(op_ESUM, PINF, PINF, P0, P0), FMAX);                      // FMAX+FMAX -> max
    check("ESUM inf noovf", efu_xyzw(op_ESUM, PINF, P0, P0, P0, false), PINF);
    // [OPS] ERCPR 1744 (1.0 / p in double, narrowed), ESQRT 1756, ERSQRT 1768.
    check("ERCPR 4", efu_fsf(op_ERCPR, F4), FQ);
    check("ERCPR 1", efu_fsf(op_ERCPR, F1), F1);
    check("ERCPR -2", efu_fsf(op_ERCPR, FM2), FMHALF);
    check("ERCPR 0", efu_fsf(op_ERCPR, P0), P0);
    check("ERCPR -0", efu_fsf(op_ERCPR, N0), N0);
    check("ERCPR den", efu_fsf(op_ERCPR, DEN1), P0);
    check("ERCPR 3 chop", efu_fsf(op_ERCPR, F3), 0x3EAAAAAAu);
    check("ERCPR inf", efu_fsf(op_ERCPR, PINF), P0);                    // 1/FMAX -> FTZ (HOST:)
    check("ERCPR -inf", efu_fsf(op_ERCPR, NINF), N0);
    check("ERCPR min", efu_fsf(op_ERCPR, MINNORM), 0x7E800000u);        // 2^126, exact
    check("ERCPR 2^-127?", efu_fsf(op_ERCPR, 0x00800001u), 0x7E7FFFFEu); // [PY-style]: 1/(2^-126(1+2^-23)) chop
    check("ESQRT 4", efu_fsf(op_ESQRT, F4), F2);
    check("ESQRT 0", efu_fsf(op_ESQRT, P0), P0);
    check("ESQRT -0", efu_fsf(op_ESQRT, N0), N0);                       // -0 >= 0: sqrt(-0) = -0
    check("ESQRT -4", efu_fsf(op_ESQRT, FM4), FM4);                      // negative passes through unchanged
    check("ESQRT 1", efu_fsf(op_ESQRT, F1), F1);
    check("ESQRT den", efu_fsf(op_ESQRT, DEN1), P0);
    check("ESQRT inf", efu_fsf(op_ESQRT, PINF), 0x5F7FFFFFu);
    check("ESQRT -inf", efu_fsf(op_ESQRT, NINF), FMMAX);
    check("ERSQRT 4", efu_fsf(op_ERSQRT, F4), FHALF);
    check("ERSQRT 16", efu_fsf(op_ERSQRT, F16), FQ);
    check("ERSQRT 1", efu_fsf(op_ERSQRT, F1), F1);
    check("ERSQRT 0", efu_fsf(op_ERSQRT, P0), P0);                      // sqrt = 0 -> guard keeps 0
    check("ERSQRT -4", efu_fsf(op_ERSQRT, FM4), FM4);                    // negative passes through
    check("ERSQRT -0", efu_fsf(op_ERSQRT, N0), N0);
    check("ERSQRT den", efu_fsf(op_ERSQRT, DEN1), P0);
    check("ERSQRT inf", efu_fsf(op_ERSQRT, PINF), 0x1F800000u);   // [PY]
    // field selection (fsf)
    {
        VuState s;
        setvf(s, 3, F1, F4, F9, F16);
        op_ESQRT(s, 3, 3);
        check("ESQRT fsf=w", s.p, F4);
        op_ESQRT(s, 3, 2);
        check("ESQRT fsf=z", s.p, F3);
        op_ERCPR(s, 3, 1);
        check("ERCPR fsf=y", s.p, FQ);
        op_ERSQRT(s, 3, 3);
        check("ERSQRT fsf=w", s.p, FQ);
        op_ESADD(s, 3);
        check("ESADD vf3", s.p, 0x42C40000u);          // 1+16+81 = 98 = 1.53125*2^6
        op_ESADD(s, 0);
        check("ESADD vf00", s.p, P0);
        op_ESUM(s, 0);
        check("ESUM vf00", s.p, F1);
    }
    for (const Row& r : kTable)
    {
        char b[64];
        if (!std::strcmp(r.op, "ERCPR"))
        {
            std::snprintf(b, sizeof b, "ERCPR[PY] %08X", r.a);
            check(b, efu_fsf(op_ERCPR, r.a), r.exp);
        }
        else if (!std::strcmp(r.op, "ESQRT"))
        {
            std::snprintf(b, sizeof b, "ESQRT[PY] %08X", r.a);
            check(b, efu_fsf(op_ESQRT, r.a), r.exp);
        }
        else if (!std::strcmp(r.op, "ERSQRT"))
        {
            std::snprintf(b, sizeof b, "ERSQRT[PY] %08X", r.a);
            check(b, efu_fsf(op_ERSQRT, r.a), r.exp);
        }
    }
}

static void test_efu_poly()
{
    // [OPS] _vuCalculateEATAN 1696-1710, _vuEATAN 1712, _vuEATANxy 1718, _vuEATANxz 1728,
    // _vuESIN 1784, _vuEEXP 1793. Expected values: [PY] exact-rational model (see header comment).
    for (const Row& r : kTable)
    {
        char b[64];
        if (!std::strcmp(r.op, "EATAN"))
        {
            std::snprintf(b, sizeof b, "EATAN[PY] %08X", r.a);
            check(b, efu_fsf(op_EATAN, r.a), r.exp);
        }
        else if (!std::strcmp(r.op, "ESIN"))
        {
            std::snprintf(b, sizeof b, "ESIN[PY] %08X", r.a);
            check(b, efu_fsf(op_ESIN, r.a), r.exp);
        }
        else if (!std::strcmp(r.op, "EEXP"))
        {
            std::snprintf(b, sizeof b, "EEXP[PY] %08X", r.a);
            check(b, efu_fsf(op_EEXP, r.a), r.exp);
        }
        else if (!std::strcmp(r.op, "RATIO")) // a = numerator, b = denominator
        {
            std::snprintf(b, sizeof b, "EATANxy[PY] %08X/%08X", r.a, r.b);
            check(b, efu_xyzw(op_EATANxy, r.b, r.a, 0xDEADBEEFu), r.exp);
            std::snprintf(b, sizeof b, "EATANxz[PY] %08X/%08X", r.a, r.b);
            check(b, efu_xyzw(op_EATANxz, r.b, 0xDEADBEEFu, r.a), r.exp);
        }
    }
    // hand-derived anchor points that need no polynomial arithmetic:
    check("EATAN 0 = c8", efu_fsf(op_EATAN, P0), 0x3F490FDBu);          // c8 = 0.785398185253143f
    check("EATAN -0 = c8", efu_fsf(op_EATAN, N0), 0x3F490FDBu);
    check("EATAN den = c8", efu_fsf(op_EATAN, DEN1), 0x3F490FDBu);
    check("ESIN 0", efu_fsf(op_ESIN, P0), P0);
    check("ESIN -0", efu_fsf(op_ESIN, N0), P0);                          // -0 + (c1*-0 = +0) = +0 under round-toward-zero; later terms keep +0
    check("EEXP 0 = 1", efu_fsf(op_EEXP, P0), F1);                       // (1+0)^4 = 1; 1/1
    check("EEXP den = 1", efu_fsf(op_EEXP, DEN1), F1);
    check("EATANxy x=0", efu_xyzw(op_EATANxy, P0, F1, F1), P0);          // line 1721: x == 0 -> P = 0
    check("EATANxz x=0", efu_xyzw(op_EATANxz, P0, F1, F1), P0);
    check("EATANxy x=-0", efu_xyzw(op_EATANxy, N0, F1, F1), P0);
    check("EATANxy x=den", efu_xyzw(op_EATANxy, DEN1, F1, F1), P0);
    check("EATANxz x=den", efu_xyzw(op_EATANxz, DENMAX, F1, F1), P0);
    // xy uses y, xz uses z: with y != z the results differ and each equals EATAN(that lane / x).
    {
        const uint32_t a = efu_xyzw(op_EATANxy, F2, F1, 0xC0400000u);
        const uint32_t b = efu_xyzw(op_EATANxz, F2, F1, 0xC0400000u);
        check("EATANxy == EATAN(y/x)", a, efu_fsf(op_EATAN, FHALF));
        check("EATANxz == EATAN(z/x)", b, efu_fsf(op_EATAN, 0xBFC00000u));
        check_true("EATANxy != EATANxz", a != b);
    }
    // clamp: vuDouble of a result with exponent 255 -> FMAX when overflow on; no such result arises from finite
    // input here, so check the unclamped huge value path stays finite: EATAN(1e20) overflows to -/+max in double->float.
    {
        VuState s;
        setvf(s, 3, 0x60AD78ECu, 0, 0, 0); // 1e20
        op_EATAN(s, 3, 0);
        check_true("EATAN huge finite or max", (s.p & 0x7F800000u) != 0x7F800000u);
        op_ESIN(s, 3, 0);
        check_true("ESIN huge finite or max", (s.p & 0x7F800000u) != 0x7F800000u);
    }
    // inf input is clamped by vuDouble before the polynomial: EATAN(inf) == EATAN(FLT_MAX)
    check("EATAN inf == EATAN max", efu_fsf(op_EATAN, PINF), efu_fsf(op_EATAN, FMAX));
    check("ESIN inf == ESIN max", efu_fsf(op_ESIN, PINF), efu_fsf(op_ESIN, FMAX));
    check("EEXP nan == EEXP max", efu_fsf(op_EEXP, QNAN), efu_fsf(op_EEXP, FMAX));
}

// Cross-check of the [PY] rows against the host libm pow(), the way PCSX2 really computes them
// (VUops.cpp:1701-1703, 1789, 1799-1800: float coefficient * pow(double,int) accumulated in
// double, narrowed to float). Runs under PCSX2's MXCSR (kVuMxcsr: chop, FTZ, DAZ, [CFG]).
// This makes the polynomial rows reproducible from the repo alone. libm pow() may differ from
// the exact model by one double ulp, which can move the float result by 1 ulp; so the pass
// criterion is |ulp diff| <= 1 (documented tolerance, not a hardware fact). The exact-match
// count is printed (not hashed) since it depends on the CRT's pow().
static uint32_t fbits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
static float bitsf(uint32_t u) { float f; std::memcpy(&f, &u, 4); return f; }
static int32_t ulp_diff(uint32_t a, uint32_t b)
{
    auto key = [](uint32_t v) { return (v >> 31) ? -static_cast<int64_t>(v & 0x7FFFFFFFu) : static_cast<int64_t>(v); };
    const int64_t d = key(a) - key(b);
    return static_cast<int32_t>(d < 0 ? -d : d);
}
static uint32_t libm_eatan(uint32_t xb)
{
    volatile float x = bitsf(xb);
    static const float c[9] = {0.999999344348907f, -0.333298563957214f, 0.199465364217758f, -0.139085337519646f,
                               0.096420042216778f, -0.055909886956215f, 0.021861229091883f, -0.004054057877511f,
                               0.785398185253143f};
    volatile float r = (c[0] * x) + (c[1] * std::pow(x, 3)) + (c[2] * std::pow(x, 5)) + (c[3] * std::pow(x, 7)) +
                       (c[4] * std::pow(x, 9)) + (c[5] * std::pow(x, 11)) + (c[6] * std::pow(x, 13)) +
                       (c[7] * std::pow(x, 15));
    r = r + c[8]; // VUops.cpp:1705 result += eatanconst[8]
    return fbits(r);
}
static uint32_t libm_esin(uint32_t xb)
{
    volatile float p = bitsf(xb);
    static const float s[5] = {1.0f, -0.166666567325592f, 0.008333025500178f, -0.000198074136279f, 0.000002601886990f};
    volatile float r = (s[0] * p) + (s[1] * std::pow(p, 3)) + (s[2] * std::pow(p, 5)) + (s[3] * std::pow(p, 7)) +
                       (s[4] * std::pow(p, 9));
    return fbits(r);
}
static uint32_t libm_eexp(uint32_t xb)
{
    volatile float p = bitsf(xb);
    static const float c[6] = {0.249998688697815f, 0.031257584691048f, 0.002591371303424f,
                               0.000171562001924f, 0.000005430199963f, 0.000000690600018f};
    volatile float q = 1.0f + (c[0] * p) + (c[1] * std::pow(p, 2)) + (c[2] * std::pow(p, 3)) + (c[3] * std::pow(p, 4)) +
                       (c[4] * std::pow(p, 5)) + (c[5] * std::pow(p, 6));
    q = static_cast<float>(std::pow(q, 4));
    volatile float r = 1.0f / q;
    return fbits(r);
}

static void test_efu_libm_crosscheck()
{
    const uint32_t saved = _mm_getcsr();
    int n = 0, exact = 0, within1 = 0, worst = 0;
    for (const Row& r : kTable)
    {
        uint32_t got;
        _mm_setcsr(kVuMxcsr);
        if (!std::strcmp(r.op, "EATAN")) got = libm_eatan(r.a);
        else if (!std::strcmp(r.op, "ESIN")) got = libm_esin(r.a);
        else if (!std::strcmp(r.op, "EEXP")) got = libm_eexp(r.a);
        else continue;
        _mm_setcsr(saved);
        const int32_t d = ulp_diff(got, r.exp);
        n++;
        exact += d == 0;
        within1 += d <= 1;
        if (d > worst) worst = d;
        if (d > 1)
            std::printf("INFO libm differs %s %08X: libm=%08X table=%08X (%d ulp)\n", r.op, r.a, got, r.exp, d);
    }
    _mm_setcsr(saved);
    std::printf("INFO EFU libm cross-check: %d rows, %d exact, %d within 1 ulp, worst %d ulp\n", n, exact, within1, worst);
    check_true("EFU libm pow rows all within 1 ulp of table", n > 0 && within1 == n);
}

static void test_pow()
{
    // detail::pow_int_chop: exact x^n truncated to binary64 - hand-derived anchors.
    using namespace vumath::divconv::detail;
    check("pow 2^3 lo", static_cast<uint32_t>(pow_int_chop(F2, 3)), 0u);
    check("pow 2^3 hi", static_cast<uint32_t>(pow_int_chop(F2, 3) >> 32), 0x40200000u);          // 8.0
    check("pow -2^3 hi", static_cast<uint32_t>(pow_int_chop(0xC0000000u, 3) >> 32), 0xC0200000u);  // -8.0
    check("pow -2^2 hi", static_cast<uint32_t>(pow_int_chop(0xC0000000u, 2) >> 32), 0x40100000u);  // 4.0
    check("pow 1^15 hi", static_cast<uint32_t>(pow_int_chop(F1, 15) >> 32), 0x3FF00000u);
    check("pow 0.5^4 hi", static_cast<uint32_t>(pow_int_chop(FHALF, 4) >> 32), 0x3FB00000u);      // 2^-4
    check("pow 3^2 hi", static_cast<uint32_t>(pow_int_chop(F3, 2) >> 32), 0x40220000u);           // 9.0
    check("pow 0 hi", static_cast<uint32_t>(pow_int_chop(P0, 3) >> 32), 0u);
    check("pow 3^15", static_cast<uint32_t>(pow_int_chop(F3, 15) >> 32), 0x416B5E4Du);          // 14348907 = 1.7106..*2^23, mantissa top 20 bits 0xB5E4D
}

// ---- Q/P pipeline latency -------------------------------------------------------------------
static void test_latency_constants()
{
    // [OPS] _vuRegsDIV 2326-2337 (7), _vuRegsSQRT 2339-2350 (7), _vuRegsRSQRT 2352-2363 (13);
    // VUREGS_PFS_* 2824-2836; [TEK] "FDIV Pipeline" / "EFU Pipeline".
    check("lat DIV", kLatDIV, 7);
    check("lat SQRT", kLatSQRT, 7);
    check("lat RSQRT", kLatRSQRT, 13);
    check("lat ESADD", kLatESADD, 11);
    check("lat ERSADD", kLatERSADD, 18);
    check("lat ELENG", kLatELENG, 18);
    check("lat ERLENG", kLatERLENG, 24);
    check("lat EATANxy", kLatEATANxy, 54);
    check("lat EATANxz", kLatEATANxz, 54);
    check("lat ESUM", kLatESUM, 12);
    check("lat ERCPR", kLatERCPR, 12);
    check("lat ESQRT", kLatESQRT, 12);
    check("lat ERSQRT", kLatERSQRT, 18);
    check("lat ESIN", kLatESIN, 29);
    check("lat EATAN", kLatEATAN, 54);
    check("lat EEXP", kLatEEXP, 44);
}

static void test_fdiv_pipe()
{
    // _vuFDIVAdd 352 / _vuFDIVflush 92-109 / _vuTestPipes 188: issue at cycle c (cycle++ first), the
    // result lands at the first cycle where (cycle - c) >= latency, tested before that cycle's op.
    {
        VuState s;
        s.VI_Q = 0x11111111u;
        setvf(s, 1, F6, 0, 0, 0);
        setvf(s, 2, F3, 0, 0, 0);
        micro_DIV(s, 1, 0, 2, 0); // issue at cycle 1
        check("DIV issue cycle", static_cast<uint32_t>(s.cycle), 1);
        check("DIV Q internal", s.q, F2);
        check("DIV VI_Q not yet", s.VI_Q, 0x11111111u);
        for (int i = 0; i < 6; i++) // cycles 2..7: still pending (7 - 1 = 6 < 7)
            micro_nop(s);
        check("DIV cycle 7", static_cast<uint32_t>(s.cycle), 7);
        check("DIV Q pending @7", s.VI_Q, 0x11111111u);
        micro_nop(s); // cycle 8: 8 - 1 = 7 >= 7
        check("DIV Q lands @8", s.VI_Q, F2);
        check("DIV pipe empty", static_cast<uint32_t>(s.fdiv.enable), 0);
    }
    {
        VuState s; // SQRT: 7
        s.VI_Q = 0x22222222u;
        setvf(s, 2, F9, 0, 0, 0);
        micro_SQRT(s, 2, 0);
        for (int i = 0; i < 6; i++)
            micro_nop(s);
        check("SQRT Q pending @7", s.VI_Q, 0x22222222u);
        micro_nop(s);
        check("SQRT Q lands @8", s.VI_Q, F3);
    }
    {
        VuState s; // RSQRT: 13
        s.VI_Q = 0x33333333u;
        setvf(s, 1, F2, 0, 0, 0);
        setvf(s, 2, F4, 0, 0, 0);
        micro_RSQRT(s, 1, 0, 2, 0);
        for (int i = 0; i < 12; i++) // cycles 2..13
            micro_nop(s);
        check("RSQRT cycle 13", static_cast<uint32_t>(s.cycle), 13);
        check("RSQRT Q pending @13", s.VI_Q, 0x33333333u);
        micro_nop(s); // cycle 14
        check("RSQRT Q lands @14", s.VI_Q, F1);
    }
    {
        VuState s; // status D/I land with Q (0xFCF kept, 0x30 replaced): VUops.cpp:99-100
        s.VI_STATUS = 0x0CF;
        setvf(s, 1, F1, 0, 0, 0);
        micro_DIV(s, 1, 0, 0, 0); // 1 / vf00.x (0) -> D
        check("DIV/0 Q internal", s.q, FMAX);
        check("DIV/0 status pending", s.VI_STATUS, 0x0CFu);
        for (int i = 0; i < 7; i++)
            micro_nop(s);
        check("DIV/0 Q landed", s.VI_Q, FMAX);
        check("DIV/0 status landed", s.VI_STATUS, 0x0EFu);
    }
    {
        VuState s; // back-to-back DIV: second stalls until the first lands (VUops.cpp:245-256)
        setvf(s, 1, F6, 0, 0, 0);
        setvf(s, 2, F3, 0, 0, 0);
        micro_DIV(s, 1, 0, 2, 0); // cycle 1
        micro_DIV(s, 2, 0, 1, 0); // cycle 2 -> stalled to 1 + 7 = 8
        check("DIV stall cycle", static_cast<uint32_t>(s.cycle), 8);
        check("DIV stall: first Q landed", s.VI_Q, F2);
        check("DIV stall: second Q internal", s.q, FHALF);
        check("DIV stall: new sCycle", static_cast<uint32_t>(s.fdiv.sCycle), 8);
    }
    {
        VuState s; // WAITQ stalls until Q lands (and leaves the pipe empty)
        setvf(s, 1, F6, 0, 0, 0);
        setvf(s, 2, F3, 0, 0, 0);
        micro_DIV(s, 1, 0, 2, 0);
        micro_WAITQ(s);
        check("WAITQ cycle", static_cast<uint32_t>(s.cycle), 8);
        check("WAITQ Q landed", s.VI_Q, F2);
    }
    {
        VuState s; // a non-FDIV op does not stall: cycle just advances
        micro_DIV(s, 1, 0, 2, 0);
        micro_nop(s);
        check("nop no stall", static_cast<uint32_t>(s.cycle), 2);
        check("pipe still busy", static_cast<uint32_t>(s.fdiv.enable), 1);
    }
    {
        VuState s; // _vuFlushAll VUops.cpp:130-151: end of program drains and advances the cycle counter
        setvf(s, 1, F6, 0, 0, 0);
        setvf(s, 2, F3, 0, 0, 0);
        micro_DIV(s, 1, 0, 2, 0);
        flush_all(s);
        check("flush_all cycle", static_cast<uint32_t>(s.cycle), 8);
        check("flush_all Q", s.VI_Q, F2);
    }
}

static void test_efu_pipe()
{
    // _vuEFUAdd 363 / _vuEFUflush 111-127 / _vuTestEFUStalls 258-276.
    {
        VuState s;
        s.VI_P = 0x44444444u;
        setvf(s, 3, F1, F2, F3, F4);
        micro_EFU(s, kLatESADD, [](VuState& v) { op_ESADD(v, 3); }); // cycle 1, latency 11
        check("ESADD P internal", s.p, F14);
        check("ESADD VI_P not yet", s.VI_P, 0x44444444u);
        for (int i = 0; i < 10; i++) // cycles 2..11
            micro_nop(s);
        check("ESADD cycle 11", static_cast<uint32_t>(s.cycle), 11);
        check("ESADD P pending @11", s.VI_P, 0x44444444u);
        micro_nop(s); // cycle 12: 12 - 1 = 11
        check("ESADD P lands @12", s.VI_P, F14);
    }
    {
        VuState s; // longest: EATAN 54
        s.VI_P = 0x55555555u;
        setvf(s, 3, P0, 0, 0, 0);
        micro_EFU(s, kLatEATAN, [](VuState& v) { op_EATAN(v, 3, 0); });
        for (int i = 0; i < 52; i++) // cycles 2..53
            micro_nop(s);
        check("EATAN P pending @53", s.VI_P, 0x55555555u);
        micro_nop(s); // 54 - 1 = 53 < 54
        check("EATAN P pending @54", s.VI_P, 0x55555555u);
        micro_nop(s); // 55 - 1 = 54
        check("EATAN P lands @55", s.VI_P, 0x3F490FDBu);
    }
    {
        VuState s; // back-to-back EFU: stall released one cycle early (Cycle -= 1), P lands at release
        setvf(s, 3, F1, F2, F3, F4);
        micro_EFU(s, kLatESADD, [](VuState& v) { op_ESADD(v, 3); }); // cycle 1
        micro_EFU(s, kLatESUM, [](VuState& v) { op_ESUM(v, 3); });   // cycle 2 -> stall to 1 + (11-1) = 11
        check("EFU stall cycle", static_cast<uint32_t>(s.cycle), 11);
        check("EFU stall: first P landed", s.VI_P, F14);
        check("EFU stall: second P internal", s.p, F10);
        check("EFU stall: new sCycle", static_cast<uint32_t>(s.efu.sCycle), 11);
    }
    {
        VuState s; // WAITP: same shortened stall, P visible afterwards
        setvf(s, 3, F1, F2, F3, F4);
        micro_EFU(s, kLatERCPR, [](VuState& v) { op_ERCPR(v, 3, 3); }); // 1/4, latency 12
        micro_WAITP(s);
        check("WAITP cycle", static_cast<uint32_t>(s.cycle), 12);
        check("WAITP P", s.VI_P, FQ);
    }
    {
        VuState s; // FDIV and EFU pipes are independent
        setvf(s, 1, F6, F9, F16, F4);
        setvf(s, 2, F3, 0, 0, 0);
        micro_DIV(s, 1, 0, 2, 0);                                      // cycle 1
        micro_EFU(s, kLatESQRT, [](VuState& v) { op_ESQRT(v, 1, 1); }); // cycle 2, no FDIV stall for an EFU op
        check("independent pipes cycle", static_cast<uint32_t>(s.cycle), 2);
        for (int i = 0; i < 6; i++)
            micro_nop(s); // cycle 8
        check("independent Q landed", s.VI_Q, F2);
        for (int i = 0; i < 6; i++)
            micro_nop(s); // cycle 14: 14 - 2 = 12
        check("independent P landed", s.VI_P, F3);
    }
    {
        VuState s;
        setvf(s, 3, F1, F2, F3, F4);
        micro_EFU(s, kLatERLENG, [](VuState& v) { op_ESADD(v, 3); });
        flush_all(s);
        check("flush_all EFU cycle", static_cast<uint32_t>(s.cycle), 25);
        check("flush_all EFU P", s.VI_P, F14);
    }
}

static void test_fp_env()
{
    // The model must not depend on, nor disturb, the caller's MXCSR ([CFG] chop is forced inside).
    const uint32_t saved = _mm_getcsr();
    _mm_setcsr(0x1F80u); // round-to-nearest, no FTZ/DAZ (the host default)
    chk_q("env nearest: 1/3 still chops", run_div(F1, F3), 0x3EAAAAAAu, 0);
    check("env MXCSR restored", _mm_getcsr() & ~0x3Fu, 0x1F80u); // ignore sticky exception flags
    _mm_setcsr(0x7F80u); // round-toward-zero already
    check("env chop caller", run_div(F2, F3).q, 0x3F2AAAAAu);
    check("env MXCSR restored 2", _mm_getcsr() & ~0x3Fu, 0x7F80u);
    _mm_setcsr(0x1F80u | (2u << 13)); // round-up
    check("env round-up caller itof", run_itof(0, 0x01000003u), 0x4B800001u);
    check("env MXCSR restored 3", _mm_getcsr() & ~0x3Fu, 0x1F80u | (2u << 13));
    _mm_setcsr(saved);
    check("kVuMxcsr", kVuMxcsr, 0xFFC0u);
}

static void test_vudouble()
{
    // [OPS] vuDouble VUops.cpp:440-457.
    check("vuDouble 0", vuDouble(P0), P0);
    check("vuDouble -0", vuDouble(N0), N0);
    check("vuDouble den", vuDouble(DEN1), P0);
    check("vuDouble -den", vuDouble(NDEN), N0);
    check("vuDouble denmax", vuDouble(DENMAX), P0);
    check("vuDouble min norm", vuDouble(MINNORM), MINNORM);
    check("vuDouble 1", vuDouble(F1), F1);
    check("vuDouble max", vuDouble(FMAX), FMAX);
    check("vuDouble inf", vuDouble(PINF), FMAX);
    check("vuDouble -inf", vuDouble(NINF), FMMAX);
    check("vuDouble nan", vuDouble(0x7FC12345u), FMAX);
    check("vuDouble -nan", vuDouble(0xFFFFFFFFu), FMMAX);
    check("vuDouble inf noovf", vuDouble(PINF, false), PINF);
    check("vuDouble nan noovf", vuDouble(QNAN, false), QNAN);
    check("vuDouble den noovf", vuDouble(DEN1, false), P0);
}

int main()
{
    test_vudouble();
    test_div();
    test_sqrt();
    test_rsqrt();
    test_macro_sync();
    test_ftoi();
    test_itof();
    test_unary_dest();
    test_r();
    test_efu_basic();
    test_efu_poly();
    test_efu_libm_crosscheck();
    test_pow();
    test_latency_constants();
    test_fdiv_pipe();
    test_efu_pipe();
    test_fp_env();
    std::printf("TOTAL %d FAIL %d\n", g_total, g_fail);
    std::printf("HASH %08X\n", g_hash);
    return g_fail ? 1 : 0;
}
