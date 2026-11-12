// vu_divconv.h - REFERENCE MODEL of the PS2 vector units' division, conversion, random and
// elementary-function (EFU) instructions. Header-only, C++17, GLM types for the VF registers.
//
// This file is NOT part of the port's build. It exists so the port's VU translator/runtime
// (src/hal/vu1_rt.h, tools/vu1_translate.py, tools/gen_recomp.py) can be checked against it.
//
// SOURCE OF TRUTH: PCSX2's VU interpreter, ref_src/pcsx2/pcsx2/VUops.cpp (line numbers below are
// for the checkout in D:\GT4\ref_src\pcsx2), plus ps2tek (ref_src/ps2tek/ps2tek.html, sections
// "Status Flags", "FDIV Pipeline", "EFU Pipeline"). Nothing here is measured on hardware.
//
// FLOATING-POINT ENVIRONMENT. PCSX2 runs the VU interpreters with the host FP control register
// set to: exceptions masked, denormals-are-zero, flush-to-zero, rounding mode ChopZero
//   - pcsx2/Pcsx2Config.cpp:37-41  DEFAULT_VU_FP_CONTROL_REGISTER
//   - pcsx2/Pcsx2Config.cpp:603-604 VU0FPCR / VU1FPCR default to it
//   - pcsx2/VU0microInterp.cpp:251, pcsx2/VU1microInterp.cpp:261 install it around execution
//   - common/FPControl.h:26-31 x86 MXCSR bit positions (exception mask 0x3F<<7, RC shift 13,
//     DAZ bit 6, FTZ bit 15)
//   - ps2tek "On the PS2, the rounding mode is always forced to round-towards-zero" and
//     "Denormals ... do not exist on the PS2" (EE FPU section)
// Every public operation below therefore runs inside an FpcrScope that loads MXCSR = 0xFFC0 and
// restores the caller's value afterwards. All arithmetic is done with SSE scalar intrinsics on
// raw bit patterns so that (a) a 32-bit build can never route a value through x87, and (b) the
// compiler cannot constant-fold with round-to-nearest: clang DOES fold _mm_*_ss/_sd intrinsics on
// constant operands at -O1 and above using round-to-nearest (found by the tests: 1/3 gave 3EAAAAAB
// at -O2 and 3EAAAAAA at -O0), and #pragma STDC FENV_ACCESS is ignored by clang, so every operand
// is passed through an empty inline-asm barrier (detail::opaque) before it reaches an SSE op.
//
// CLAMPING. PCSX2's vuDouble() (VUops.cpp:440-457) flushes exponent-0 operands to signed zero
// and, when CHECK_VU_OVERFLOW is on (default: Pcsx2Config.cpp:459,463 vu0Overflow = vu1Overflow
// = true), turns exponent-255 operands into +/-FLT_MAX (0x7F7FFFFF). VuState::vuOverflow selects
// that option; the default mirrors the PCSX2 default.
//
// Guest-visible values are all fixed-width (uint32_t bit patterns, uint64_t cycle counters as in
// PCSX2's VURegs), so the model is identical on 32-bit and 64-bit hosts.
#pragma once

#include <cstdint>
#include <cstring>

#include <emmintrin.h>
#include <xmmintrin.h>

#include <glm/vec4.hpp>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunknown-pragmas"
#endif
#pragma STDC FENV_ACCESS ON
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace vumath
{
namespace divconv
{
static_assert(sizeof(float) == 4, "VU lanes are IEEE-754 binary32");
static_assert(sizeof(double) == 8, "PCSX2's EFU polynomials are evaluated in binary64");
static_assert(sizeof(uint32_t) == 4 && sizeof(int32_t) == 4 && sizeof(int16_t) == 2, "fixed-width types");
static_assert(sizeof(glm::vec4) == 16, "a VF register is four packed 32-bit lanes");

// ------------------------------------------------------------------------------------------
// Status flag bits. ps2tek "Status Flags": bit 11 DS, 10 IS, 9 OS, 8 US, 7 SS, 6 ZS, 5 D, 4 I,
// 3 O, 2 U, 1 S, 0 Z. PCSX2 uses the same positions: _vuDIV sets 0x10 for 0/0 and 0x20 for x/0
// (VUops.cpp:936-943).
// ------------------------------------------------------------------------------------------
constexpr uint32_t kStatusI = 0x010;  // invalid (0/0, sqrt/rsqrt of a negative)
constexpr uint32_t kStatusD = 0x020;  // division by zero
constexpr uint32_t kStatusIS = 0x400; // sticky I  (kStatusI << 6, VUops.cpp:3908)
constexpr uint32_t kStatusDS = 0x800; // sticky D  (kStatusD << 6, VUops.cpp:3908)

constexpr uint32_t kFltMaxPos = 0x7F7FFFFFu; // VUops.cpp:948 / 451
constexpr uint32_t kFltMaxNeg = 0xFF7FFFFFu; // VUops.cpp:947

// Destination mask as in the instruction's dest field: _XYZW = (code >> 21) & 0xF, with
// _X = bit 24, _Y = bit 23, _Z = bit 22, _W = bit 21 (VUops.cpp:20-25), i.e. x=8 y=4 z=2 w=1.
constexpr uint32_t kDestX = 8, kDestY = 4, kDestZ = 2, kDestW = 1, kDestXYZW = 15;

// FDIV latencies: VUops.cpp:2336 (DIV 7), :2349 (SQRT 7), :2362 (RSQRT 13);
// ps2tek "FDIV Pipeline": "DIV and SQRT have a latency of 7 cycles, and RSQRT ... 13 cycles".
constexpr uint32_t kLatDIV = 7, kLatSQRT = 7, kLatRSQRT = 13;
// EFU latencies: VUops.cpp:2824-2836 (VUREGS_PFS_xyzw / VUREGS_PFS_fsf); the same numbers are in
// ps2tek "EFU Pipeline".
constexpr uint32_t kLatESADD = 11, kLatERSADD = 18, kLatELENG = 18, kLatERLENG = 24;
constexpr uint32_t kLatEATANxy = 54, kLatEATANxz = 54, kLatESUM = 12, kLatERCPR = 12;
constexpr uint32_t kLatESQRT = 12, kLatERSQRT = 18, kLatESIN = 29, kLatEATAN = 54, kLatEEXP = 44;

// ------------------------------------------------------------------------------------------
// Host FP environment (see file header).
// ------------------------------------------------------------------------------------------
constexpr uint32_t kVuMxcsr = 0x1F80u /* FPControlRegister::GetDefault, common/FPControl.h:43-47 */
                              | (1u << 6) /* DAZ */ | (1u << 15) /* FTZ */ | (3u << 13) /* ChopZero */;
static_assert(kVuMxcsr == 0xFFC0u, "MXCSR value PCSX2 runs the VU interpreters with");

class FpcrScope
{
public:
    FpcrScope() : saved_(_mm_getcsr()) { _mm_setcsr(kVuMxcsr); }
    ~FpcrScope() { _mm_setcsr(saved_); }
    FpcrScope(const FpcrScope&) = delete;
    FpcrScope& operator=(const FpcrScope&) = delete;

private:
    uint32_t saved_;
};

// ------------------------------------------------------------------------------------------
// Pipelines and state. Mirrors the fields of VURegs that these instructions touch (VU.h:80-95
// fdivPipe / efuPipe; VU.h:9-16 REG_STATUS_FLAG, REG_R, REG_Q, REG_P).
// ------------------------------------------------------------------------------------------
struct FdivPipe // VU.h:80-87
{
    int32_t enable = 0;
    uint32_t reg = 0; // Q bits waiting to land
    uint64_t sCycle = 0;
    uint32_t Cycle = 0;
    uint32_t statusflag = 0;
};

struct EfuPipe // VU.h:89-95
{
    int32_t enable = 0;
    uint32_t reg = 0; // P bits waiting to land
    uint64_t sCycle = 0;
    uint32_t Cycle = 0;
};

struct VuState
{
    glm::vec4 VF[32];
    uint32_t statusflag = 0; // VURegs::statusflag, the instruction-level working copy
    uint32_t q = 0;          // VURegs::q, written by DIV/SQRT/RSQRT at issue
    uint32_t p = 0;          // VURegs::p, written by the EFU instructions at issue
    uint32_t VI_STATUS = 0;  // VI[REG_STATUS_FLAG], what FSAND etc. read
    uint32_t VI_Q = 0;       // VI[REG_Q], what ADDq/MULq/... read
    uint32_t VI_P = 0;       // VI[REG_P], what MFP reads (VUops.cpp:1637-1646)
    uint32_t VI_R = 0;       // VI[REG_R]
    uint64_t cycle = 0;      // VURegs::cycle
    FdivPipe fdiv;
    EfuPipe efu;
    bool vuOverflow = true; // CHECK_VU_OVERFLOW (Config.h:1531), default Pcsx2Config.cpp:459,463

    VuState()
    {
        for (glm::vec4& r : VF)
            r = glm::vec4(0.0f, 0.0f, 0.0f, 0.0f);
        VF[0] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f); // vf00 = (0, 0, 0, 1), ps2tek "VF registers"
    }
};

// Bit-exact lane access (never through a float temporary). Lane: 0=x 1=y 2=z 3=w, the order of
// VECTOR::UL[] that _Fsf_/_Ftf_ index (VUops.cpp:27-28).
inline uint32_t vf_bits(const glm::vec4& r, uint32_t lane)
{
    uint32_t u;
    std::memcpy(&u, &r[static_cast<glm::length_t>(lane & 3u)], 4);
    return u;
}
inline void vf_set_bits(glm::vec4& r, uint32_t lane, uint32_t u)
{
    std::memcpy(&r[static_cast<glm::length_t>(lane & 3u)], &u, 4);
}
inline glm::vec4 vf_from_bits(uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    glm::vec4 r(0.0f, 0.0f, 0.0f, 0.0f);
    vf_set_bits(r, 0, x);
    vf_set_bits(r, 1, y);
    vf_set_bits(r, 2, z);
    vf_set_bits(r, 3, w);
    return r;
}

namespace detail
{
// --- binary32 on raw bits, executed by SSE under the current MXCSR ---
// Optimisation barriers: the value is "modified" by an empty asm statement, so the compiler can
// neither fold the following SSE operation nor assume anything about its operands.
#if defined(__clang__) || defined(__GNUC__)
inline __m128 opaque(__m128 v) { __asm__ __volatile__("" : "+x"(v)); return v; }
inline __m128d opaque(__m128d v) { __asm__ __volatile__("" : "+x"(v)); return v; }
inline int32_t opaque(int32_t v) { __asm__ __volatile__("" : "+r"(v)); return v; }
#else
#error "vu_divconv.h needs an optimisation barrier that blocks constant folding (GNU asm); not available"
#endif
inline __m128 ps(uint32_t b) { return opaque(_mm_castsi128_ps(_mm_cvtsi32_si128(static_cast<int>(b)))); }
inline uint32_t bits(__m128 v) { return static_cast<uint32_t>(_mm_cvtsi128_si32(_mm_castps_si128(v))); }
inline uint32_t f_add(uint32_t a, uint32_t b) { return bits(_mm_add_ss(ps(a), ps(b))); }
inline uint32_t f_mul(uint32_t a, uint32_t b) { return bits(_mm_mul_ss(ps(a), ps(b))); }
inline uint32_t f_div(uint32_t a, uint32_t b) { return bits(_mm_div_ss(ps(a), ps(b))); }
inline uint32_t f_sqrt(uint32_t a) { return bits(_mm_sqrt_ss(ps(a))); }
inline uint32_t f_from_s32(int32_t i) { return bits(_mm_cvtsi32_ss(_mm_setzero_ps(), opaque(i))); }
inline int32_t f_to_s32_trunc(uint32_t a) { return _mm_cvttss_si32(ps(a)); }
inline uint32_t f_abs(uint32_t a) { return a & 0x7FFFFFFFu; }

// --- binary64 on raw bits ---
inline __m128d pd(uint64_t b) { return opaque(_mm_castsi128_pd(_mm_set_epi64x(0, static_cast<long long>(b)))); }
inline uint64_t bits(__m128d v)
{
    uint64_t u;
    _mm_storel_epi64(reinterpret_cast<__m128i*>(&u), _mm_castpd_si128(v));
    return u;
}
inline uint64_t d_add(uint64_t a, uint64_t b) { return bits(_mm_add_sd(pd(a), pd(b))); }
inline uint64_t d_mul(uint64_t a, uint64_t b) { return bits(_mm_mul_sd(pd(a), pd(b))); }
inline uint64_t d_div(uint64_t a, uint64_t b) { return bits(_mm_div_sd(pd(a), pd(b))); }
inline uint64_t d_from_f(uint32_t a) { return bits(_mm_cvtss_sd(_mm_setzero_pd(), ps(a))); }
inline uint32_t f_from_d(uint64_t a) { return bits(_mm_cvtsd_ss(_mm_setzero_ps(), pd(a))); }

// --- comparisons against 0 as the host does them under DAZ (denormal == 0, NaN unordered) ---
inline bool f_isnan(uint32_t a) { return (a & 0x7FFFFFFFu) > 0x7F800000u; }
inline bool f_iszero(uint32_t a) { return (a & 0x7F800000u) == 0; }            // x == 0
inline bool f_nonzero(uint32_t a) { return !f_iszero(a); }                      // x != 0 (true for NaN)
inline bool f_lt0(uint32_t a) { return (a >> 31) && !f_iszero(a) && !f_isnan(a); } // x < 0
inline bool f_ge0(uint32_t a) { return !f_isnan(a) && (!(a >> 31) || f_iszero(a)); } // x >= 0

constexpr uint32_t kOne = 0x3F800000u;
constexpr uint64_t kOneD = 0x3FF0000000000000ull;

// pow(x, n) for a binary32 x promoted to double and a small positive integer n, as the EFU
// polynomials call it (VUops.cpp:1702-1704, 1789, 1799-1800: `pow(float, int)` resolves to the
// double overload in C++11 and later).
//
// PCSX2 gets this from the host C library. To keep this reference identical on every host/CRT
// it is defined here as the EXACT product x^n truncated to 53 bits (the correctly rounded result
// under the ChopZero mode the interpreter runs in). A real libm may differ from that by one
// double ulp, which only reaches the binary32 result if the sum lies within ~2^-29 relative of a
// float truncation boundary. Out-of-range choices (documented expectation, not hardware data):
// overflow gives +/-DBL_MAX (IEEE-754 overflow under round-toward-zero), underflow below the
// normal range gives signed zero (flush-to-zero), NaN stays NaN, +/-inf stays inf.
inline uint64_t pow_int_chop(uint32_t xbits, uint32_t n)
{
    const uint64_t sign = ((xbits >> 31) && (n & 1u)) ? 0x8000000000000000ull : 0ull;
    const uint32_t exp = (xbits >> 23) & 0xFFu;
    if (exp == 0xFFu)
    {
        if (xbits & 0x007FFFFFu)
            return 0x7FF8000000000000ull | sign; // NaN
        return 0x7FF0000000000000ull | sign;      // inf
    }
    if (exp == 0)
        return sign; // zero (and DAZ denormals)

    // x = m * 2^e with m a 24-bit integer; x^n = m^n * 2^(e*n). m^n < 2^(24*n) <= 2^360 for n <= 15.
    enum { kLimbs = 16 };
    uint32_t big[kLimbs] = {1u};
    const uint32_t m = 0x00800000u | (xbits & 0x007FFFFFu);
    const int32_t e = static_cast<int32_t>(exp) - 127 - 23;
    for (uint32_t k = 0; k < n; k++)
    {
        uint64_t carry = 0;
        for (int i = 0; i < kLimbs; i++)
        {
            const uint64_t t = static_cast<uint64_t>(big[i]) * m + carry;
            big[i] = static_cast<uint32_t>(t);
            carry = t >> 32;
        }
    }
    int32_t top = kLimbs * 32 - 1;
    while (top > 0 && !((big[top >> 5] >> (top & 31)) & 1u))
        top--;
    // the 53 bits from `top` downwards (bits below the integer's bit 0 are zero)
    uint64_t mant = 0;
    for (int32_t k = 0; k < 53; k++)
    {
        const int32_t b = top - k;
        const uint64_t bit = (b >= 0) ? ((big[b >> 5] >> (b & 31)) & 1u) : 0u;
        mant = (mant << 1) | bit;
    }
    const int32_t E = e * static_cast<int32_t>(n) + top; // value = 1.xxx * 2^E
    if (E > 1023)
        return 0x7FEFFFFFFFFFFFFFull | sign;
    if (E < -1022)
        return sign;
    return sign | (static_cast<uint64_t>(E + 1023) << 52) | (mant & 0x000FFFFFFFFFFFFFull);
}
} // namespace detail

// vuDouble, VUops.cpp:440-457: the operand conditioning applied to every float read.
inline uint32_t vuDouble(uint32_t f, bool overflow = true)
{
    switch (f & 0x7F800000u)
    {
        case 0x0u:
            return f & 0x80000000u;
        case 0x7F800000u:
            if (overflow)
                return (f & 0x80000000u) | 0x7F7FFFFFu;
            break;
        default:
            break;
    }
    return f;
}

// ==========================================================================================
// DIV / SQRT / RSQRT  ->  Q and the D/I status bits
// ==========================================================================================

// _vuDIV, VUops.cpp:931-956. Q = VF[fs].fsf / VF[ft].ftf.
//   ft == 0: I (0x10) if fs == 0 too, otherwise D (0x20); Q = -FLT_MAX if the RAW sign bits of
//   the two operands differ, else +FLT_MAX - also for 0/0 (lines 945-949).
//   Otherwise Q = vuDouble(fs / ft).
inline void op_DIV(VuState& s, uint32_t fs, uint32_t fsf, uint32_t ft, uint32_t ftf)
{
    const FpcrScope fp;
    const uint32_t rawT = vf_bits(s.VF[ft & 31u], ftf);
    const uint32_t rawS = vf_bits(s.VF[fs & 31u], fsf);
    const uint32_t t = vuDouble(rawT, s.vuOverflow);
    const uint32_t f = vuDouble(rawS, s.vuOverflow);

    s.statusflag &= ~0x30u;

    if (detail::f_iszero(t))
    {
        if (detail::f_iszero(f))
            s.statusflag |= kStatusI;
        else
            s.statusflag |= kStatusD;

        if ((rawT & 0x80000000u) ^ (rawS & 0x80000000u))
            s.q = kFltMaxNeg;
        else
            s.q = kFltMaxPos;
    }
    else
    {
        s.q = vuDouble(detail::f_div(f, t), s.vuOverflow);
    }
}

// _vuSQRT, VUops.cpp:958-968. Q = sqrt(|VF[ft].ftf|); I if the operand is negative; D always
// cleared (ps2tek "Status Flags": "D ... is always cleared on SQRT").
// Note `-0.0 < 0.0` is false, so sqrt(-0) raises nothing and gives +0.
inline void op_SQRT(VuState& s, uint32_t ft, uint32_t ftf)
{
    const FpcrScope fp;
    const uint32_t t = vuDouble(vf_bits(s.VF[ft & 31u], ftf), s.vuOverflow);

    s.statusflag &= ~0x30u;

    if (detail::f_lt0(t))
        s.statusflag |= kStatusI;
    s.q = vuDouble(detail::f_sqrt(detail::f_abs(t)), s.vuOverflow);
}

// _vuRSQRT, VUops.cpp:970-1012. Q = VF[fs].fsf / sqrt(|VF[ft].ftf|).
//   ft == 0: D always; fs != 0 -> Q = +/-FLT_MAX by raw sign XOR; fs == 0 -> Q = +/-0 by raw
//   sign XOR and I is set as well (lines 978-999).
//   ft < 0: I, and the result uses |ft| (lines 1003-1010).
inline void op_RSQRT(VuState& s, uint32_t fs, uint32_t fsf, uint32_t ft, uint32_t ftf)
{
    const FpcrScope fp;
    const uint32_t rawT = vf_bits(s.VF[ft & 31u], ftf);
    const uint32_t rawS = vf_bits(s.VF[fs & 31u], fsf);
    const uint32_t t = vuDouble(rawT, s.vuOverflow);
    const uint32_t f = vuDouble(rawS, s.vuOverflow);

    s.statusflag &= ~0x30u;

    if (detail::f_iszero(t))
    {
        s.statusflag |= kStatusD;

        if (detail::f_nonzero(f))
        {
            if ((rawT & 0x80000000u) ^ (rawS & 0x80000000u))
                s.q = kFltMaxNeg;
            else
                s.q = kFltMaxPos;
        }
        else
        {
            if ((rawT & 0x80000000u) ^ (rawS & 0x80000000u))
                s.q = 0x80000000u;
            else
                s.q = 0;

            s.statusflag |= kStatusI;
        }
    }
    else
    {
        if (detail::f_lt0(t))
            s.statusflag |= kStatusI;

        const uint32_t temp = detail::f_sqrt(detail::f_abs(t));
        s.q = vuDouble(detail::f_div(f, temp), s.vuOverflow);
    }
}

// SYNCFDIV, VUops.cpp:3905-3909: what a COP2 (macro mode, VU0 from the EE) VDIV/VSQRT/VRSQRT
// does right after the operation - Q and D/I become visible at once.
// NOTE (PCSX2 behaviour, mirrored as written): the mask 0x3CF drops the old DS/IS before the
// new ones are ORed in, so in PCSX2 the "sticky" DS/IS bits simply track the latest FDIV op.
// ps2tek "Status Flags" says sticky bits are "the ORed result of all previous states"; the two
// disagree and no hardware capture is available here - UNVERIFIED which is right.
// (Both behaviours are unproven against hardware; tests tag them UNVERIFIED.)
inline void sync_fdiv_macro(VuState& s)
{
    s.VI_Q = s.q;
    s.VI_STATUS = (s.VI_STATUS & 0x3CFu) | (s.statusflag & 0x30u) | ((s.statusflag & 0x30u) << 6);
}

// ==========================================================================================
// FTOI0/4/12/15 and ITOF0/4/12/15
// ==========================================================================================

// floatToInt<Offset>, VUops.cpp:876-888. The lane is multiplied by 2^Offset as a float
// (constant 0x3f800000 + (Offset << 23)), then: exponent field >= 0x4f000000 (|x| >= 2^31, inf,
// NaN) saturates to 0x80000000 / 0x7fffffff by SIGN BIT; otherwise C truncation toward zero.
// The operand is NOT passed through vuDouble.
inline uint32_t ftoi_lane(uint32_t uvalue, uint32_t offset)
{
    if (offset)
        uvalue = detail::f_mul(uvalue, 0x3F800000u + (offset << 23));

    if ((uvalue & 0x7F800000u) >= 0x4F000000u)
        return (uvalue & 0x80000000u) ? 0x80000000u : 0x7FFFFFFFu;
    return static_cast<uint32_t>(detail::f_to_s32_trunc(uvalue));
}

// intToFloat<Offset>, VUops.cpp:895-902. (float)(s32)lane, then times 2^-Offset (constant
// 0x3f800000 - (Offset << 23)). The int->float conversion rounds per the VU FPCR, i.e. toward
// zero: 0x7FFFFFFF becomes 0x4EFFFFFF (2147483520.0), not 2^31.
inline uint32_t itof_lane(uint32_t uvalue, uint32_t offset)
{
    uint32_t f = detail::f_from_s32(static_cast<int32_t>(uvalue));
    if (offset)
        f = detail::f_mul(f, 0x3F800000u - (offset << 23));
    return f;
}

namespace detail
{
// applyUnaryFunction, VUops.cpp:495-505: no write at all when ft is vf00; only the dest lanes.
template <typename Fn>
inline void apply_unary(VuState& s, uint32_t ft, uint32_t fs, uint32_t dest, Fn fn)
{
    if ((ft & 31u) == 0)
        return;
    const glm::vec4 src = s.VF[fs & 31u];
    glm::vec4& dst = s.VF[ft & 31u];
    for (uint32_t lane = 0; lane < 4; lane++)
        if (dest & (8u >> lane))
            vf_set_bits(dst, lane, fn(vf_bits(src, lane)));
}
} // namespace detail

// _vuFTOI0/4/12/15, VUops.cpp:890-893. `offset` must be 0, 4, 12 or 15.
inline void op_FTOI(VuState& s, uint32_t offset, uint32_t ft, uint32_t fs, uint32_t dest)
{
    const FpcrScope fp;
    detail::apply_unary(s, ft, fs, dest, [offset](uint32_t u) { return ftoi_lane(u, offset); });
}
// _vuITOF0/4/12/15, VUops.cpp:904-907.
inline void op_ITOF(VuState& s, uint32_t offset, uint32_t ft, uint32_t fs, uint32_t dest)
{
    const FpcrScope fp;
    detail::apply_unary(s, ft, fs, dest, [offset](uint32_t u) { return itof_lane(u, offset); });
}

// ==========================================================================================
// R register (random number LFSR)
// ==========================================================================================

// AdvanceLFSR, VUops.cpp:1300-1308:
//   x = bit 4 of R, y = bit 22 of R; R <<= 1; R ^= x ^ y; R = (R & 0x7fffff) | 0x3f800000
inline uint32_t lfsr_advance(uint32_t r)
{
    const uint32_t x = (r >> 4) & 1u;
    const uint32_t y = (r >> 22) & 1u;
    r <<= 1;
    r ^= x ^ y;
    return (r & 0x007FFFFFu) | 0x3F800000u;
}

// _vuRINIT, VUops.cpp:1311-1314.
inline void op_RINIT(VuState& s, uint32_t fs, uint32_t fsf)
{
    s.VI_R = 0x3F800000u | (vf_bits(s.VF[fs & 31u], fsf) & 0x007FFFFFu);
}

// _vuRGET, VUops.cpp:1316-1325.
inline void op_RGET(VuState& s, uint32_t ft, uint32_t dest)
{
    if ((ft & 31u) == 0)
        return;
    for (uint32_t lane = 0; lane < 4; lane++)
        if (dest & (8u >> lane))
            vf_set_bits(s.VF[ft & 31u], lane, s.VI_R);
}

// _vuRNEXT, VUops.cpp:1327-1337. As written in PCSX2, ft == vf00 returns BEFORE AdvanceLFSR, so
// R does not step in that case.
inline void op_RNEXT(VuState& s, uint32_t ft, uint32_t dest)
{
    if ((ft & 31u) == 0)
        return;
    s.VI_R = lfsr_advance(s.VI_R);
    for (uint32_t lane = 0; lane < 4; lane++)
        if (dest & (8u >> lane))
            vf_set_bits(s.VF[ft & 31u], lane, s.VI_R);
}

// _vuRXOR, VUops.cpp:1339-1342.
inline void op_RXOR(VuState& s, uint32_t fs, uint32_t fsf)
{
    s.VI_R = 0x3F800000u | ((s.VI_R ^ vf_bits(s.VF[fs & 31u], fsf)) & 0x007FFFFFu);
}

// ==========================================================================================
// EFU (VU1 only) -> P
// None of ESADD/ERSADD/ELENG/ERLENG/ESUM/ERCPR/ESQRT/ERSQRT clamp their RESULT in PCSX2 (only
// the operands go through vuDouble); ESIN/EATAN* clamp the polynomial; EEXP clamps before the
// final reciprocal. Mirrored exactly.
// ==========================================================================================
namespace detail
{
inline uint32_t sum_sq_xyz(const VuState& s, uint32_t fs)
{
    // x*x + y*y + z*z in float, left to right (VUops.cpp:1654, 1661, 1671, 1682)
    const uint32_t x = vuDouble(vf_bits(s.VF[fs & 31u], 0), s.vuOverflow);
    const uint32_t y = vuDouble(vf_bits(s.VF[fs & 31u], 1), s.vuOverflow);
    const uint32_t z = vuDouble(vf_bits(s.VF[fs & 31u], 2), s.vuOverflow);
    return f_add(f_add(f_mul(x, x), f_mul(y, y)), f_mul(z, z));
}

// EATAN coefficients, VUops.cpp:1697-1699 (eatanconst[9]); as IEEE-754 binary32 bit patterns
// of exactly those decimal literals.
constexpr float kEatanConst[9] = {0.999999344348907f, -0.333298563957214f, 0.199465364217758f,
                                  -0.139085337519646f, 0.096420042216778f, -0.055909886956215f,
                                  0.021861229091883f, -0.004054057877511f, 0.785398185253143f};
// ESIN coefficients, VUops.cpp:1786 (sinconsts[5]).
constexpr float kSinConst[5] = {1.0f, -0.166666567325592f, 0.008333025500178f, -0.000198074136279f,
                                0.000002601886990f};
// EEXP coefficients, VUops.cpp:1795-1796 (consts[6]).
constexpr float kExpConst[6] = {0.249998688697815f, 0.031257584691048f, 0.002591371303424f,
                                0.000171562001924f, 0.000005430199963f, 0.000000690600018f};

inline uint32_t cbits(float c)
{
    uint32_t u;
    std::memcpy(&u, &c, 4);
    return u;
}

// _vuCalculateEATAN, VUops.cpp:1696-1710:
//   result(float) = c0*x  [float]  + c1*pow(x,3) + c2*pow(x,5) + ... + c7*pow(x,15)  [double]
//   result += c8 [float];  result = vuDouble(result)
// (the result clamp always uses VU0's overflow setting there: `vuDouble` is CHECK_VU_OVERFLOW(0))
inline uint32_t calc_eatan(uint32_t x, bool overflow)
{
    uint64_t acc = d_from_f(f_mul(cbits(kEatanConst[0]), x));
    for (uint32_t k = 1; k < 8; k++)
        acc = d_add(acc, d_mul(d_from_f(cbits(kEatanConst[k])), pow_int_chop(x, 2 * k + 1)));
    uint32_t r = f_from_d(acc);
    r = f_add(r, cbits(kEatanConst[8]));
    return vuDouble(r, overflow);
}
} // namespace detail

// _vuESADD, VUops.cpp:1652-1657. P = x^2 + y^2 + z^2.
inline void op_ESADD(VuState& s, uint32_t fs)
{
    const FpcrScope fp;
    s.p = detail::sum_sq_xyz(s, fs);
}

// _vuERSADD, VUops.cpp:1659-1667. P = 1 / (x^2 + y^2 + z^2); a zero sum is left as 0.
inline void op_ERSADD(VuState& s, uint32_t fs)
{
    const FpcrScope fp;
    uint32_t p = detail::sum_sq_xyz(s, fs);
    if (detail::f_nonzero(p))
        p = detail::f_div(detail::kOne, p);
    s.p = p;
}

// _vuELENG, VUops.cpp:1669-1678. P = sqrt(x^2 + y^2 + z^2).
inline void op_ELENG(VuState& s, uint32_t fs)
{
    const FpcrScope fp;
    uint32_t p = detail::sum_sq_xyz(s, fs);
    if (detail::f_ge0(p))
        p = detail::f_sqrt(p);
    s.p = p;
}

// _vuERLENG, VUops.cpp:1680-1693. P = 1 / sqrt(x^2 + y^2 + z^2); a zero length is left as 0
// (NOT +FLT_MAX).
inline void op_ERLENG(VuState& s, uint32_t fs)
{
    const FpcrScope fp;
    uint32_t p = detail::sum_sq_xyz(s, fs);
    if (detail::f_ge0(p))
    {
        p = detail::f_sqrt(p);
        if (detail::f_nonzero(p))
            p = detail::f_div(detail::kOne, p);
    }
    s.p = p;
}

// _vuEATAN, VUops.cpp:1712-1716. P = atan polynomial of VF[fs].fsf.
inline void op_EATAN(VuState& s, uint32_t fs, uint32_t fsf)
{
    const FpcrScope fp;
    s.p = detail::calc_eatan(vuDouble(vf_bits(s.VF[fs & 31u], fsf), s.vuOverflow), s.vuOverflow);
}

// _vuEATANxy, VUops.cpp:1718-1726. P = atan polynomial of (y / x); 0 when x == 0.
inline void op_EATANxy(VuState& s, uint32_t fs)
{
    const FpcrScope fp;
    uint32_t p = 0;
    const uint32_t x = vuDouble(vf_bits(s.VF[fs & 31u], 0), s.vuOverflow);
    if (detail::f_nonzero(x))
        p = detail::calc_eatan(detail::f_div(vuDouble(vf_bits(s.VF[fs & 31u], 1), s.vuOverflow), x), s.vuOverflow);
    s.p = p;
}

// _vuEATANxz, VUops.cpp:1728-1736. P = atan polynomial of (z / x); 0 when x == 0.
inline void op_EATANxz(VuState& s, uint32_t fs)
{
    const FpcrScope fp;
    uint32_t p = 0;
    const uint32_t x = vuDouble(vf_bits(s.VF[fs & 31u], 0), s.vuOverflow);
    if (detail::f_nonzero(x))
        p = detail::calc_eatan(detail::f_div(vuDouble(vf_bits(s.VF[fs & 31u], 2), s.vuOverflow), x), s.vuOverflow);
    s.p = p;
}

// _vuESUM, VUops.cpp:1738-1742. P = x + y + z + w, float, left to right.
inline void op_ESUM(VuState& s, uint32_t fs)
{
    const FpcrScope fp;
    const glm::vec4& r = s.VF[fs & 31u];
    uint32_t p = detail::f_add(vuDouble(vf_bits(r, 0), s.vuOverflow), vuDouble(vf_bits(r, 1), s.vuOverflow));
    p = detail::f_add(p, vuDouble(vf_bits(r, 2), s.vuOverflow));
    p = detail::f_add(p, vuDouble(vf_bits(r, 3), s.vuOverflow));
    s.p = p;
}

// _vuERCPR, VUops.cpp:1744-1754. P = 1 / VF[fs].fsf (`1.0 / p`: a double division narrowed to
// float); 0 stays 0.
inline void op_ERCPR(VuState& s, uint32_t fs, uint32_t fsf)
{
    const FpcrScope fp;
    uint32_t p = vuDouble(vf_bits(s.VF[fs & 31u], fsf), s.vuOverflow);
    if (detail::f_nonzero(p))
        p = detail::f_from_d(detail::d_div(detail::kOneD, detail::d_from_f(p)));
    s.p = p;
}

// _vuESQRT, VUops.cpp:1756-1766. P = sqrt(VF[fs].fsf); a negative operand is passed through
// unchanged (no abs, no flag).
inline void op_ESQRT(VuState& s, uint32_t fs, uint32_t fsf)
{
    const FpcrScope fp;
    uint32_t p = vuDouble(vf_bits(s.VF[fs & 31u], fsf), s.vuOverflow);
    if (detail::f_ge0(p))
        p = detail::f_sqrt(p);
    s.p = p;
}

// _vuERSQRT, VUops.cpp:1768-1782. P = 1 / sqrt(VF[fs].fsf); negative passes through, 0 stays 0.
inline void op_ERSQRT(VuState& s, uint32_t fs, uint32_t fsf)
{
    const FpcrScope fp;
    uint32_t p = vuDouble(vf_bits(s.VF[fs & 31u], fsf), s.vuOverflow);
    if (detail::f_ge0(p))
    {
        p = detail::f_sqrt(p);
        if (detail::f_nonzero(p))
            p = detail::f_div(detail::kOne, p);
    }
    s.p = p;
}

// _vuESIN, VUops.cpp:1784-1791.
//   p(float) = s0*p [float] + s1*pow(p,3) + s2*pow(p,5) + s3*pow(p,7) + s4*pow(p,9) [double]
//   P = vuDouble(p)
inline void op_ESIN(VuState& s, uint32_t fs, uint32_t fsf)
{
    const FpcrScope fp;
    const uint32_t x = vuDouble(vf_bits(s.VF[fs & 31u], fsf), s.vuOverflow);
    uint64_t acc = detail::d_from_f(detail::f_mul(detail::cbits(detail::kSinConst[0]), x));
    for (uint32_t k = 1; k < 5; k++)
        acc = detail::d_add(acc, detail::d_mul(detail::d_from_f(detail::cbits(detail::kSinConst[k])),
                                               detail::pow_int_chop(x, 2 * k + 1)));
    s.p = vuDouble(detail::f_from_d(acc), s.vuOverflow);
}

// _vuEEXP, VUops.cpp:1793-1806.
//   p(float) = (1.0f + c0*p) [float] + c1*pow(p,2) + ... + c5*pow(p,6) [double]
//   p = (float)pow(p, 4);  p = vuDouble(p);  P = 1 / p   (float division, result not clamped)
inline void op_EEXP(VuState& s, uint32_t fs, uint32_t fsf)
{
    const FpcrScope fp;
    const uint32_t x = vuDouble(vf_bits(s.VF[fs & 31u], fsf), s.vuOverflow);
    uint64_t acc = detail::d_from_f(detail::f_add(detail::kOne, detail::f_mul(detail::cbits(detail::kExpConst[0]), x)));
    for (uint32_t k = 1; k < 6; k++)
        acc = detail::d_add(acc, detail::d_mul(detail::d_from_f(detail::cbits(detail::kExpConst[k])),
                                               detail::pow_int_chop(x, k + 1)));
    uint32_t p = detail::f_from_d(acc);
    p = detail::f_from_d(detail::pow_int_chop(p, 4));
    p = vuDouble(p, s.vuOverflow);
    s.p = detail::f_div(detail::kOne, p);
}

// ==========================================================================================
// Q / P pipeline latency (micro mode)
// ==========================================================================================

// _vuFDIVAdd, VUops.cpp:352-361: latch the freshly computed Q and the working status flags.
inline void fdiv_add(VuState& s, uint32_t cycles)
{
    s.fdiv.enable = 1;
    s.fdiv.sCycle = s.cycle;
    s.fdiv.Cycle = cycles;
    s.fdiv.reg = s.q;
    s.fdiv.statusflag = s.statusflag;
}

// _vuEFUAdd, VUops.cpp:363-371.
inline void efu_add(VuState& s, uint32_t cycles)
{
    s.efu.enable = 1;
    s.efu.sCycle = s.cycle;
    s.efu.Cycle = cycles;
    s.efu.reg = s.p;
}

// _vuFDIVflush, VUops.cpp:92-109: once `Cycle` cycles have passed, Q and D/I become visible.
// (As in PCSX2 the D/I bits 0x30 are replaced; 0xC30 of the latched working flags is copied, and
// since DIV/SQRT/RSQRT only ever set 0x30 there, the visible DS/IS come from FSSET alone -
// VUops.cpp:1388. See the note on sync_fdiv_macro about sticky bits.)
inline bool fdiv_flush(VuState& s)
{
    if (s.fdiv.enable == 0)
        return false;
    if ((s.cycle - s.fdiv.sCycle) >= s.fdiv.Cycle)
    {
        s.fdiv.enable = 0;
        s.VI_Q = s.fdiv.reg;
        s.VI_STATUS = (s.VI_STATUS & 0xFCFu) | (s.fdiv.statusflag & 0xC30u);
        return true;
    }
    return false;
}

// _vuEFUflush, VUops.cpp:111-127.
inline bool efu_flush(VuState& s)
{
    if (s.efu.enable == 0)
        return false;
    if ((s.cycle - s.efu.sCycle) >= s.efu.Cycle)
    {
        s.efu.enable = 0;
        s.VI_P = s.efu.reg;
        return true;
    }
    return false;
}

// The FDIV/EFU part of _vuTestPipes, VUops.cpp:188-200.
inline void test_pipes(VuState& s)
{
    bool flushed;
    do
    {
        flushed = false;
        flushed |= fdiv_flush(s);
        flushed |= efu_flush(s);
    } while (flushed);
}

// _vuTestFDIVStalls, VUops.cpp:245-256: an FDIV-pipe instruction (DIV, SQRT, RSQRT, WAITQ)
// issued while a result is pending stalls the VU until that result lands.
inline void fdiv_test_stall(VuState& s)
{
    if (s.fdiv.enable != 0)
    {
        const uint64_t newCycle = static_cast<uint64_t>(s.fdiv.Cycle) + s.fdiv.sCycle;
        if (newCycle > s.cycle)
            s.cycle = newCycle;
    }
}

// _vuTestEFUStalls, VUops.cpp:258-276: an EFU-pipe instruction (E*, WAITP) issued while a
// result is pending. The stall is released ONE cycle early and the pending latency itself is
// shortened by one (`VU->efu.Cycle -= 1`), which makes P land at the release. ps2tek "EFU
// Pipeline": "a stall lasts for one cycle less than usual".
inline void efu_test_stall(VuState& s)
{
    if (s.efu.enable == 0)
        return;
    s.efu.Cycle -= 1;
    const uint64_t newCycle = s.efu.sCycle + s.efu.Cycle;
    if (newCycle > s.cycle)
        s.cycle = newCycle;
}

// The FDIV/EFU part of _vuFlushAll, VUops.cpp:130-151 (end of a micro program): pending Q/P
// land and the cycle counter is moved past them.
inline void flush_all(VuState& s)
{
    if (s.fdiv.enable)
    {
        s.fdiv.enable = 0;
        s.VI_Q = s.fdiv.reg;
        s.VI_STATUS = (s.VI_STATUS & 0xFCFu) | (s.fdiv.statusflag & 0xC30u);
        if ((s.cycle - s.fdiv.sCycle) < s.fdiv.Cycle)
            s.cycle = s.fdiv.sCycle + s.fdiv.Cycle;
    }
    if (s.efu.enable)
    {
        s.efu.enable = 0;
        s.VI_P = s.efu.reg;
        if ((s.cycle - s.efu.sCycle) < s.efu.Cycle)
            s.cycle = s.efu.sCycle + s.efu.Cycle;
    }
}

// One micro-mode instruction pair as far as Q/P timing goes. Order from _vu1Exec / vu1Exec
// (pcsx2/VU1microInterp.cpp): cycle++ (:214) -> _vuTestLowerStalls (:102) -> _vuTestPipes (:103)
// -> execute -> _vuAddLowerStalls (:170). `latency` is the instruction's VUregsn->cycles; a
// result is queued only by instructions that write Q / P (VUops.cpp:390-400), so WAITQ / WAITP
// use the *_wait forms.
enum class Pipe : uint32_t
{
    None = 0, // any instruction that is not on the FDIV or EFU pipe (reads VI_Q / VI_P as they are)
    Fdiv = 1, // VUPIPE_FDIV
    Efu = 2   // VUPIPE_EFU
};

template <typename Exec>
inline void micro_step(VuState& s, Pipe pipe, uint32_t latency, bool queuesResult, Exec exec)
{
    s.cycle++;
    if (pipe == Pipe::Fdiv)
        fdiv_test_stall(s);
    else if (pipe == Pipe::Efu)
        efu_test_stall(s);
    test_pipes(s);
    exec(s);
    if (queuesResult)
    {
        if (pipe == Pipe::Fdiv)
            fdiv_add(s, latency);
        else if (pipe == Pipe::Efu)
            efu_add(s, latency);
    }
}

inline void micro_nop(VuState& s)
{
    micro_step(s, Pipe::None, 0, false, [](VuState&) {});
}
// _vuRegsWAITQ, VUops.cpp:2572-2580 (FDIV pipe, writes nothing).
inline void micro_WAITQ(VuState& s)
{
    micro_step(s, Pipe::Fdiv, 0, false, [](VuState&) {});
}
// _vuRegsWAITP, VUops.cpp:2813-2822 (EFU pipe, writes nothing).
inline void micro_WAITP(VuState& s)
{
    micro_step(s, Pipe::Efu, 0, false, [](VuState&) {});
}
inline void micro_DIV(VuState& s, uint32_t fs, uint32_t fsf, uint32_t ft, uint32_t ftf)
{
    micro_step(s, Pipe::Fdiv, kLatDIV, true, [=](VuState& v) { op_DIV(v, fs, fsf, ft, ftf); });
}
inline void micro_SQRT(VuState& s, uint32_t ft, uint32_t ftf)
{
    micro_step(s, Pipe::Fdiv, kLatSQRT, true, [=](VuState& v) { op_SQRT(v, ft, ftf); });
}
inline void micro_RSQRT(VuState& s, uint32_t fs, uint32_t fsf, uint32_t ft, uint32_t ftf)
{
    micro_step(s, Pipe::Fdiv, kLatRSQRT, true, [=](VuState& v) { op_RSQRT(v, fs, fsf, ft, ftf); });
}
// Any EFU instruction: pass its op_* as `exec` and its kLat* as `latency`.
template <typename Exec>
inline void micro_EFU(VuState& s, uint32_t latency, Exec exec)
{
    micro_step(s, Pipe::Efu, latency, true, exec);
}
} // namespace divconv
} // namespace vumath
