// vu_float.h - REFERENCE MODEL of the PS2 Vector Unit floating-point core (VU0/VU1 FMAC ops).
//
// Purpose: a self-contained, header-only model used ONLY to verify the port's VU translator and
// runtime (src/hal/vu1_rt.h, tools/vu1_translate.py). It is not part of the game build and must
// not be wired into it.
//
// Source of semantics (nothing here is guessed):
//   [OPS]   ref_src/pcsx2/pcsx2/VUops.cpp     (PCSX2 VU interpreter; line numbers cited per function)
//   [FLAGS] ref_src/pcsx2/pcsx2/VUflags.cpp   (VU_MAC_UPDATE :16-48, VU_MACx_CLEAR :70-88,
//                                              VU_STAT_UPDATE :90-98)
//   [VU.H]  ref_src/pcsx2/pcsx2/VU.h          (VECTOR :36-59, VURegs :119-)
//   [CFG]   ref_src/pcsx2/pcsx2/Pcsx2Config.cpp :37-41 (VU MXCSR), :459/:463 (vuXOverflow = true),
//           ref_src/pcsx2/pcsx2/Config.h :1531 (CHECK_VU_OVERFLOW), :1516 (CHECK_VUADDSUBHACK),
//           ref_src/pcsx2/common/FPControl.h :12-19, :25-31 (MXCSR bit layout)
//   [TEK]   ref_src/ps2tek/ps2tek.html, section "Vector Units (VUs)" -> "MAC Flags", "Clip Flags",
//           "Status Flags"; section "IEEE 754 Differences".
//
// MAC flag layout ([TEK] "MAC Flags"; [FLAGS]:16-48 uses shift 3=x, 2=y, 1=z, 0=w):
//   bit 15..12 Ox Oy Oz Ow | 11..8 Ux Uy Uz Uw | 7..4 Sx Sy Sz Sw | 3..0 Zx Zy Zz Zw
// Status flag layout ([TEK] "Status Flags"): bit0 Z, 1 S, 2 U, 3 O, 4 I, 5 D, 6 ZS, 7 SS, 8 US,
//   9 OS, 10 IS, 11 DS (6..11 sticky).
// Clip flag layout ([TEK] "Clip Flags"; [OPS]:918-923): bit0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z;
//   24 bits = four CLIP results, newest in bits 5..0.
//
// WHICH PCSX2 CLAMP MODE THIS MIRRORS, AND WHY
//   * Clamp mode: vu0Overflow = vu1Overflow = true ("Normal", PCSX2's default, [CFG]:459/:463).
//     GT4 (SCUS-97328) is listed in PCSX2's GameIndex.yaml with "vuClampMode: 2"
//     (bin/resources/GameIndex.yaml:522-523, :11896). GameDatabase.cpp:517-545 maps mode 2 to
//     vuXOverflow + vuXExtraOverflow, and Pcsx2Config.cpp:563-565 (GetVUClampMode) reports
//     ExtraOverflow as its own mode 2, distinct from mode 1 (Overflow only).
//   * INTERPRETER vs RECOMPILER (scope statement). PCSX2 normally runs the VUs on the microVU
//     recompiler. This model mirrors the INTERPRETER, which only ever tests CHECK_VU_OVERFLOW
//     ([OPS]:449, [FLAGS]:38); vuXExtraOverflow is read only by x86/microVU_Misc.h:209 (clampE)
//     and the clamp code in x86/microVU_Clamp.inl, so for the interpreter modes 1 and 2 are
//     identical but FOR THE RECOMPILER THEY ARE NOT. With clampE set, mVUclamp3 clamps the
//     operands of every add/sub/mul (microVU_Clamp.inl:62-66) and mVUclamp4 their results
//     (:74-78) with the clamp1 primitive: MIN with +0x7F7FFFFF first, then MAX with 0xFF7FFFFF,
//     so NaN -> +max, +Inf -> +max, -Inf -> -max (:20-38, comment ":MIN() must be before MAX()"
//     at iFPU.cpp:349). That primitive is exposed below as vu_rec_clamp1() and tested; it is NOT
//     wired into the op kernels: which operands/results the recompiler actually clamps depends on
//     per-opcode clampType/checkVFClamp state (microVU_Upper.inl:195) that is not mirrored. So
//     the model is NOT a reference for GT4's recompiler-mode-2 numerics; it is the interpreter
//     reference, and differences of that kind must be checked against the recompiler separately.
//   * HARDWARE vs PCSX2. [TEK] "IEEE 754 Differences": the PS2 has no NaN/Inf (exponent 255 is a
//     normal value, range extends above 0x7F7FFFFF), denormals are truncated to zero and rounding
//     is toward zero. This model does NOT reproduce exponent-255 as a normal value: like PCSX2 it
//     clamps exponent-255 operands to +-0x7F7FFFFF (when the clamp is on) and, with the clamp
//     off, passes them to IEEE host arithmetic. It is therefore a model of PCSX2's behaviour, not
//     a hardware-accurate reference; the two differ for any value with exponent 255.
//   * Operands ([OPS]:440-457 vuDouble): exponent 0 (zero/denormal) -> signed zero; exponent 255
//     (IEEE Inf/NaN) -> +-0x7F7FFFFF when vu0Overflow is set. NOTE: vuDouble tests
//     CHECK_VU_OVERFLOW(0), i.e. the VU0 setting, even when executing VU1. Mirrored as written.
//   * Results ([FLAGS]:16-48): exponent 0 and non-zero -> U+Z flags, stored as signed zero;
//     exponent 255 -> O flag, stored as +-0x7F7FFFFF when the clamp of the executing VU is set.
//   * Host FP environment ([CFG]:37-41, applied by VU0microInterp.cpp:251 / VU1microInterp.cpp:261):
//     MXCSR = all exceptions masked | DAZ | FTZ | round-toward-zero  = 0xFFC0. [TEK] "IEEE 754
//     Differences" says the PS2 always rounds toward zero. Consequences THAT FOLLOW FROM THE
//     CITED CODE and are reproduced here (they are PCSX2 behaviour, not claims about the console):
//       - with round-toward-zero an overflowing add/mul yields +-0x7F7FFFFF, not Inf, so the
//         exponent-255 branch of VU_MAC_UPDATE (O flag) is not reached by arithmetic overflow;
//       - with FTZ a tiny result is flushed to +-0 by the host before VU_MAC_UPDATE sees it, so
//         the exponent-0 branch (U flag) is not reached; only Z (and S) are set;
//       - with DAZ the "f == 0" test at [FLAGS]:27 is true for a denormal f.
//     [TEK] "MAC Flags" states that U/O are set when the result exponent is 0x0/0xFF. To let a
//     verifier exercise exactly those VUflags.cpp branches, VuConfig::mxcsr can be changed
//     (kMxcsrChopOnly, kMxcsrNearestIeee); tests cover both the default and those settings.
//   * FP contraction is off: [OPS]:704-706/:743-745 compute acc +- fs*ft as two rounded float
//     operations (no fused multiply-add).
//
// Types: guest-visible values are fixed width (uint32_t bit patterns); VF registers are
// glm::vec4 (x=[0] .. w=[3]) and are only read/written through memcpy so no float load/store or
// x87 return path can alter a bit pattern (signalling NaNs, denormals).
//
// NOT modelled here (out of scope of the float core): the 4-cycle FMAC pipeline delay of flag
// visibility ([OPS]:37-72, :325-349; [TEK] "MAC flags are modified in the writeback stage").
// vu_flush_fmac_flags() below is the per-entry commit that pipeline performs.
#pragma once

#include <cstdint>
#include <cstring>

#include <xmmintrin.h>

#include <glm/vec4.hpp>

#if !defined(__SSE2__) && !defined(_M_X64) && !(defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#error "vu_float.h mirrors PCSX2's SSE/MXCSR behaviour: build with SSE2 scalar math (-msse2 -mfpmath=sse)"
#endif
#if defined(__FAST_MATH__)
#error "vu_float.h must not be built with fast-math"
#endif

namespace vumath
{
static_assert(sizeof(float) == 4, "VU lanes are 32-bit");
static_assert(sizeof(uint32_t) == 4 && sizeof(int32_t) == 4 && sizeof(int16_t) == 2, "fixed width");
static_assert(sizeof(glm::vec4) == 16, "a VF register is four packed 32-bit lanes ([VU.H]:36-59)");

// dest field of an upper instruction: _X = code>>24&1, _Y = >>23, _Z = >>22, _W = >>21, and
// _XYZW = code>>21 & 0xF ([OPS]:20-25) -> x=8, y=4, z=2, w=1.
enum : uint32_t { kDestX = 8, kDestY = 4, kDestZ = 2, kDestW = 1, kDestXYZ = 14, kDestXYZW = 15 };
enum : int { kLaneX = 0, kLaneY = 1, kLaneZ = 2, kLaneW = 3 };

// MXCSR values. Bit layout: common/FPControl.h:25-30 (exception masks 0x3F<<7, rounding control
// bits 13-14, DAZ bit 6, FTZ bit 15); ChopZero = 3 (FPControl.h:12-19).
constexpr uint32_t kMxcsrPcsx2Vu = 0x1F80u | (1u << 6) | (1u << 15) | (3u << 13); // [CFG]:37-41 = 0xFFC0
constexpr uint32_t kMxcsrChopOnly = 0x1F80u | (3u << 13);                         // no DAZ/FTZ
constexpr uint32_t kMxcsrNearestIeee = 0x1F80u;                                   // FPControl.h:43-47 default
static_assert(kMxcsrPcsx2Vu == 0xFFC0u, "PCSX2 default VU FPCR");

struct VuConfig
{
    bool is_vu1 = false;       // selects vu1Overflow in VU_MAC_UPDATE ([FLAGS]:38 "(VU == &VU1) ? 1 : 0")
    bool vu0_overflow = true;  // EmuConfig.Cpu.Recompiler.vu0Overflow, [CFG]:459
    bool vu1_overflow = true;  // EmuConfig.Cpu.Recompiler.vu1Overflow, [CFG]:463
    bool addsub_hack = false;  // EmuConfig.Gamefixes.VuAddSubHack (Config.h:1516); off by default,
                               // GT4 has no gameFixes entry (GameIndex.yaml:11892-11904)
    uint32_t mxcsr = kMxcsrPcsx2Vu;
};

// Subset of VURegs ([VU.H]:119-) the FMAC ops touch.
struct VuState
{
    glm::vec4 vf[32];          // VURegs::VF
    glm::vec4 acc;             // VURegs::ACC
    uint32_t i = 0;            // VI[REG_I].UL (REG_I = 21, [VU.H]:15)
    uint32_t q = 0;            // VI[REG_Q].UL (REG_Q = 22, [VU.H]:16)
    uint32_t macflag = 0;      // VURegs::macflag    (interpreter working copy)
    uint32_t statusflag = 0;   // VURegs::statusflag (interpreter working copy)
    uint32_t clipflag = 0;     // VURegs::clipflag   (interpreter working copy)
    uint32_t vi_status = 0;    // VI[REG_STATUS_FLAG].UL (REG 16) - what FSAND etc. read
    uint32_t vi_mac = 0;       // VI[REG_MAC_FLAG].UL    (REG 17) - what FMAND etc. read
    uint32_t vi_clip = 0;      // VI[REG_CLIP_FLAG].UL   (REG 18) - what FCAND etc. read
    VuConfig cfg;

    VuState()
    {
        for (glm::vec4& r : vf)
            r = glm::vec4(0.0f, 0.0f, 0.0f, 0.0f);
        acc = glm::vec4(0.0f, 0.0f, 0.0f, 0.0f);
        // vf00 = (0, 0, 0, 1): VUmicroMem.cpp:37-40 / :47-50; [TEK] "vf00 is hardwired to the
        // vector {0.0, 0.0, 0.0, 1.0}".
        vf[0] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    }
};

// ---- bit-exact lane access (VECTOR::i / VECTOR::UL view, [VU.H]:42-55) ----
inline uint32_t vu_lane(const glm::vec4& r, int lane)
{
    uint32_t u;
    std::memcpy(&u, &r[lane], 4);
    return u;
}
inline void vu_set_lane(glm::vec4& r, int lane, uint32_t bits)
{
    std::memcpy(&r[lane], &bits, 4);
}
inline void vu_set(glm::vec4& r, uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    vu_set_lane(r, 0, x);
    vu_set_lane(r, 1, y);
    vu_set_lane(r, 2, z);
    vu_set_lane(r, 3, w);
}

// The host FP environment PCSX2 runs the VU interpreter under (FPControlRegisterBackup in
// VU0microInterp.cpp:251 / VU1microInterp.cpp:261). Every public op below installs it for its
// own duration, so callers need no setup.
class VuFpcrScope
{
public:
    explicit VuFpcrScope(const VuConfig& c) : saved_(_mm_getcsr()) { _mm_setcsr(c.mxcsr); }
    ~VuFpcrScope() { _mm_setcsr(saved_); }
    VuFpcrScope(const VuFpcrScope&) = delete;
    VuFpcrScope& operator=(const VuFpcrScope&) = delete;

private:
    uint32_t saved_;
};

namespace detail
{
inline float as_float(uint32_t u)
{
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}
inline uint32_t as_bits(const float& f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

// [OPS]:440-457 vuDouble (non-INT_VUDOUBLEHACK build). Returns the operand's bit pattern.
inline uint32_t vu_double(const VuConfig& c, uint32_t f)
{
    switch (f & 0x7f800000u)
    {
    case 0x0u:
        f &= 0x80000000u;
        return f;
    case 0x7f800000u:
        if (c.vu0_overflow) // CHECK_VU_OVERFLOW(0): index 0 regardless of the executing VU
            return (f & 0x80000000u) | 0x7f7fffffu;
        break;
    }
    return f;
}

// The scalar kernels. All take and return bit patterns; the float arithmetic runs under the
// MXCSR the caller installed (FENV_ACCESS keeps the compiler from folding or reordering it under
// a default-rounding assumption; FP_CONTRACT OFF keeps mul and add separate roundings).

// microVU_Clamp.inl:20-38 mVUclamp1 (scalar xyzw path, :30-33): MINSS(reg, 0x7F7FFFFF) then
// MAXSS(reg, 0xFF7FFFFF), SSE semantics (a NaN operand or two zeros -> the source operand).
// Recompiler-only (needs vuXExtraOverflow for the every-op use in mVUclamp3/4); see header note.
inline uint32_t vu_rec_clamp1(uint32_t bits)
{
    const __m128 v = _mm_castsi128_ps(_mm_cvtsi32_si128(static_cast<int>(bits)));
    __m128 r = _mm_min_ss(v, _mm_castsi128_ps(_mm_cvtsi32_si128(0x7f7fffff)));
    r = _mm_max_ss(r, _mm_castsi128_ps(_mm_cvtsi32_si128(static_cast<int>(0xff7fffffu))));
    return static_cast<uint32_t>(_mm_cvtsi128_si32(_mm_castps_si128(r)));
}

// [OPS]:552-555 _vuOpADD
inline uint32_t op_add(const VuConfig& c, uint32_t fs, uint32_t ft)
{
#pragma STDC FENV_ACCESS ON
#pragma STDC FP_CONTRACT OFF
    const float r = as_float(vu_double(c, fs)) + as_float(vu_double(c, ft));
    return as_bits(r);
}
// [OPS]:465-493 vuADD_TriAceHack (used by ADDi only, and only when CHECK_VUADDSUBHACK, :567-578)
inline uint32_t op_add_triace(const VuConfig& c, uint32_t a, uint32_t b)
{
#pragma STDC FENV_ACCESS ON
#pragma STDC FP_CONTRACT OFF
    const int32_t aExp = int32_t((a >> 23) & 0xff);
    const int32_t bExp = int32_t((b >> 23) & 0xff);
    if (aExp - bExp >= 25) b &= 0x80000000u;
    if (aExp - bExp <= -25) a &= 0x80000000u;
    const float r = as_float(vu_double(c, a)) + as_float(vu_double(c, b));
    return as_bits(r);
}
// [OPS]:603-606 _vuOpSUB
inline uint32_t op_sub(const VuConfig& c, uint32_t fs, uint32_t ft)
{
#pragma STDC FENV_ACCESS ON
#pragma STDC FP_CONTRACT OFF
    const float r = as_float(vu_double(c, fs)) - as_float(vu_double(c, ft));
    return as_bits(r);
}
// [OPS]:642-645 _vuOpMUL
inline uint32_t op_mul(const VuConfig& c, uint32_t fs, uint32_t ft)
{
#pragma STDC FENV_ACCESS ON
#pragma STDC FP_CONTRACT OFF
    const float r = as_float(vu_double(c, fs)) * as_float(vu_double(c, ft));
    return as_bits(r);
}
// [OPS]:704-707 _vuOpMADD: acc + fs * ft, product rounded to float first
inline uint32_t op_madd(const VuConfig& c, uint32_t acc, uint32_t fs, uint32_t ft)
{
#pragma STDC FENV_ACCESS ON
#pragma STDC FP_CONTRACT OFF
    const float p = as_float(vu_double(c, fs)) * as_float(vu_double(c, ft));
    const float r = as_float(vu_double(c, acc)) + p;
    return as_bits(r);
}
// [OPS]:743-746 _vuOpMSUB: acc - fs * ft, product rounded to float first
inline uint32_t op_msub(const VuConfig& c, uint32_t acc, uint32_t fs, uint32_t ft)
{
#pragma STDC FENV_ACCESS ON
#pragma STDC FP_CONTRACT OFF
    const float p = as_float(vu_double(c, fs)) * as_float(vu_double(c, ft));
    const float r = as_float(vu_double(c, acc)) - p;
    return as_bits(r);
}
// "f == 0" as the host evaluates it at [FLAGS]:27 (an SSE compare: true for +-0, and for a
// denormal when MXCSR.DAZ is set)
inline bool is_zero(uint32_t v)
{
#pragma STDC FENV_ACCESS ON
    const float f = as_float(v);
    return f == 0;
}

// [OPS]:785-788 fp_max, :790-793 fp_min: float ordering done on the integer representation
inline uint32_t fp_max(uint32_t a, uint32_t b)
{
    const int32_t sa = int32_t(a), sb = int32_t(b);
    return (sa < 0 && sb < 0) ? uint32_t(sa < sb ? sa : sb) : uint32_t(sa > sb ? sa : sb);
}
inline uint32_t fp_min(uint32_t a, uint32_t b)
{
    const int32_t sa = int32_t(a), sb = int32_t(b);
    return (sa < 0 && sb < 0) ? uint32_t(sa > sb ? sa : sb) : uint32_t(sa < sb ? sa : sb);
}
// [OPS]:508-511 vuOpABS
inline uint32_t op_abs(uint32_t fs) { return fs & 0x7fffffffu; }
} // namespace detail

// [OPS]:440-457 vuDouble, public for verifiers: the operand value an FMAC op actually uses.
inline uint32_t vu_operand(const VuConfig& c, uint32_t bits) { return detail::vu_double(c, bits); }
inline uint32_t vu_rec_clamp1(uint32_t bits) { return detail::vu_rec_clamp1(bits); }

// [FLAGS]:16-48 VU_MAC_UPDATE. `shift`: 3 = x, 2 = y, 1 = z, 0 = w ([FLAGS]:50-68). `v` is the
// bit pattern of the float result; the return value is what gets stored in the destination lane.
// Must run under the VU MXCSR (the public ops do that; direct callers use VuFpcrScope).
inline uint32_t vu_mac_update(VuState& s, int shift, uint32_t v)
{
    const uint32_t exp = (v >> 23) & 0xffu;
    const uint32_t sgn = v & 0x80000000u;

    if (sgn)
        s.macflag |= 0x0010u << shift;
    else
        s.macflag &= ~(0x0010u << shift);

    if (detail::is_zero(v))
    {
        s.macflag = (s.macflag & ~(0x1100u << shift)) | (0x0001u << shift);
        return v;
    }

    switch (exp)
    {
    case 0:
        s.macflag = (s.macflag & ~(0x1000u << shift)) | (0x0101u << shift);
        return sgn;
    case 255:
        s.macflag = (s.macflag & ~(0x0101u << shift)) | (0x1000u << shift);
        if (s.cfg.is_vu1 ? s.cfg.vu1_overflow : s.cfg.vu0_overflow)
            return sgn | 0x7f7fffffu; /* max allowed */
        return v;
    default:
        s.macflag = (s.macflag & ~(0x1101u << shift));
        return v;
    }
}

// [FLAGS]:70-88 VU_MACx/y/z/w_CLEAR
inline void vu_mac_clear(VuState& s, int shift) { s.macflag &= ~(0x1111u << shift); }

// [FLAGS]:90-98 VU_STAT_UPDATE. As written in PCSX2 the working statusflag becomes the four
// fresh Z/S/U/O bits only; sticky bits are merged later, at commit (vu_flush_fmac_flags /
// vu_sync_ms_flags).
inline void vu_stat_update(VuState& s)
{
    uint32_t newflag = 0;
    if (s.macflag & 0x000Fu) newflag = 0x1;
    if (s.macflag & 0x00F0u) newflag |= 0x2;
    if (s.macflag & 0x0F00u) newflag |= 0x4;
    if (s.macflag & 0xF000u) newflag |= 0x8;
    s.statusflag = newflag;
}

// ---- flag commit ----
// Micro mode: one FMAC pipeline entry reaching writeback, [OPS]:53-63 (_vuFMACflush).
// wrote_clip / wrote_status = the entry's flagreg has REG_CLIP_FLAG / REG_STATUS_FLAG set (CLIP,
// FCSET / FSSET). Sticky bits 6..9 accumulate; D/I (0x30) and DS/IS (0xC00) are left alone.
inline void vu_flush_fmac_flags(VuState& s, bool wrote_clip = false, bool wrote_status = false)
{
    if (wrote_clip)
        s.vi_clip = s.clipflag;
    if (wrote_status)
        s.vi_status = (s.vi_status & 0x30u) | (s.statusflag & 0xFC0u) | (s.statusflag & 0xFu);
    else
        s.vi_status = (s.vi_status & 0xFF0u) | (s.statusflag & 0xFu) | ((s.statusflag & 0xFu) << 6);
    s.vi_mac = s.macflag;
}
// Macro mode (COP2): [OPS]:3889-3893 SYNCMSFLAGS, called after every VADD/VMUL/... (:3912-).
// Unlike the micro flush it masks with 0xFC0, i.e. it drops the non-sticky D/I bits.
inline void vu_sync_ms_flags(VuState& s)
{
    s.vi_status = (s.vi_status & 0xFC0u) | (s.statusflag & 0xFu) | ((s.statusflag & 0xFu) << 6);
    s.vi_mac = s.macflag;
}
// Macro mode: [OPS]:3895-3898 SYNCCLIPFLAG (after VCLIPw, :4005)
inline void vu_sync_clip_flag(VuState& s) { s.vi_clip = s.clipflag; }

// [OPS]:1383-1389 _vuFSSET (imm12 = bit 21 of the opcode << 11 | low 11 bits): sets the sticky
// half of the working status flag.
inline void vu_fsset(VuState& s, uint32_t imm12)
{
    s.statusflag = (imm12 & 0xFC0u) | (s.statusflag & 0x3Fu);
}

namespace detail
{
enum class Dst { Fd, Acc };
using BinFn = uint32_t (*)(const VuConfig&, uint32_t, uint32_t);
using TerFn = uint32_t (*)(const VuConfig&, uint32_t, uint32_t, uint32_t);
using MinMaxFn = uint32_t (*)(uint32_t, uint32_t);

// [OPS]:518-528 _getDst: ACC, or VF[fd], or the scratch RDzero when fd == 0 (vf00 is never
// written, but the MAC/status flags of the discarded result are still produced).
inline glm::vec4* get_dst(VuState& s, Dst d, uint32_t fd, glm::vec4& rdzero)
{
    if (d == Dst::Acc)
        return &s.acc;
    if ((fd & 31u) == 0)
        return &rdzero;
    return &s.vf[fd & 31u];
}

// [OPS]:530-539 applyBinaryMACOp / :541-550 applyBinaryMACOpBroadcast. `bc` < 0: per-lane ft;
// otherwise `bcv` is the broadcast operand, sampled by the caller before any lane is written
// (PCSX2 passes it by value).
inline void binary_mac(VuState& s, BinFn fn, Dst d, uint32_t dest, uint32_t fd, uint32_t fs, uint32_t ft, bool broadcast, uint32_t bcv)
{
    const VuFpcrScope fpcr(s.cfg);
    glm::vec4 rdzero(0.0f, 0.0f, 0.0f, 0.0f);
    glm::vec4* dst = get_dst(s, d, fd, rdzero);
    const glm::vec4& S = s.vf[fs & 31u];
    const glm::vec4& T = s.vf[ft & 31u];
    for (int lane = 0; lane < 4; lane++) // x, y, z, w in that order, as in PCSX2
    {
        const int shift = 3 - lane;
        if (dest & (8u >> lane))
            vu_set_lane(*dst, lane, vu_mac_update(s, shift, fn(s.cfg, vu_lane(S, lane), broadcast ? bcv : vu_lane(T, lane))));
        else
            vu_mac_clear(s, shift);
    }
    vu_stat_update(s);
}

// [OPS]:682-691 applyTernaryMACOp / :693-702 applyTernaryMACOpBroadcast
inline void ternary_mac(VuState& s, TerFn fn, Dst d, uint32_t dest, uint32_t fd, uint32_t fs, uint32_t ft, bool broadcast, uint32_t bcv)
{
    const VuFpcrScope fpcr(s.cfg);
    glm::vec4 rdzero(0.0f, 0.0f, 0.0f, 0.0f);
    glm::vec4* dst = get_dst(s, d, fd, rdzero);
    const glm::vec4& S = s.vf[fs & 31u];
    const glm::vec4& T = s.vf[ft & 31u];
    for (int lane = 0; lane < 4; lane++)
    {
        const int shift = 3 - lane;
        if (dest & (8u >> lane))
            vu_set_lane(*dst, lane, vu_mac_update(s, shift, fn(s.cfg, vu_lane(s.acc, lane), vu_lane(S, lane), broadcast ? bcv : vu_lane(T, lane))));
        else
            vu_mac_clear(s, shift);
    }
    vu_stat_update(s);
}

// [OPS]:795-805 applyMinMax / :807-817 applyMinMaxBroadcast: no flags, no clamping, fd == 0 is a no-op
inline void minmax(VuState& s, MinMaxFn fn, uint32_t dest, uint32_t fd, uint32_t fs, uint32_t ft, bool broadcast, uint32_t bcv)
{
    if ((fd & 31u) == 0)
        return;
    glm::vec4& D = s.vf[fd & 31u];
    const glm::vec4& S = s.vf[fs & 31u];
    const glm::vec4& T = s.vf[ft & 31u];
    for (int lane = 0; lane < 4; lane++)
        if (dest & (8u >> lane))
            vu_set_lane(D, lane, fn(vu_lane(S, lane), broadcast ? bcv : vu_lane(T, lane)));
}
} // namespace detail

// ---------------------------------------------------------------------------------------------
// FMAC families. For each NAME in {ADD, SUB, MUL, MADD, MSUB} this defines, with the PCSX2
// interpreter function each one mirrors:
//   vu_NAME  (s, dest, fd, fs, ft)       _vuNAME      fd.dest  = fs op ft
//   vu_NAMEi (s, dest, fd, fs)           _vuNAMEi     fd.dest  = fs op I         (VI[REG_I].UL)
//   vu_NAMEq (s, dest, fd, fs)           _vuNAMEq     fd.dest  = fs op Q         (VI[REG_Q].UL)
//   vu_NAMEbc(s, dest, fd, fs, ft, bc)   _vuNAMEx/y/z/w   fd.dest = fs op ft[bc], bc 0..3 = x..w
//   vu_NAMEA (s, dest, fs, ft)           _vuNAMEA     ACC.dest = ...
//   vu_NAMEAi / vu_NAMEAq / vu_NAMEAbc   _vuNAMEAi / _vuNAMEAq / _vuNAMEAx..w
// Line numbers in VUops.cpp:
//   ADD  :557 _vuADD   :575 ADDi  :580 ADDq  :581-584 ADDx..w  :586 ADDA  :596 ADDAi  :597 ADDAq  :598-601 ADDAx..w
//   SUB  :608 _vuSUB   :618 SUBi  :619 SUBq  :620-623 SUBx..w  :625 SUBA  :635 SUBAi  :636 SUBAq  :637-640 SUBAx..w
//   MUL  :647 _vuMUL   :657 MULi  :658 MULq  :659-662 MULx..w  :665 MULA  :675 MULAi  :676 MULAq  :677-680 MULAx..w
//   MADD :709 _vuMADD  :719 MADDi :720 MADDq :721-724 MADDx..w :726 MADDA :736 MADDAi :737 MADDAq :738-741 MADDAx..w
//   MSUB :748 _vuMSUB  :758 MSUBi :759 MSUBq :760-763 MSUBx..w :765 MSUBA :775 MSUBAi :776 MSUBAq :777-780 MSUBAx..w
// ADDi alone goes through vuADDbc_addsubhack (:567-578): vuADD_TriAceHack when
// VuConfig::addsub_hack, else the plain add.
// ---------------------------------------------------------------------------------------------
#define VUMATH_FMAC_FAMILY(NAME, HELPER, KERNEL, KERNEL_I)                                                         \
    inline void vu_##NAME(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs, uint32_t ft)                        \
    { detail::HELPER(s, KERNEL, detail::Dst::Fd, dest, fd, fs, ft, false, 0); }                                    \
    inline void vu_##NAME##i(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs)                                  \
    { detail::HELPER(s, KERNEL_I, detail::Dst::Fd, dest, fd, fs, 0, true, s.i); }                                  \
    inline void vu_##NAME##q(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs)                                  \
    { detail::HELPER(s, KERNEL, detail::Dst::Fd, dest, fd, fs, 0, true, s.q); }                                    \
    inline void vu_##NAME##bc(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs, uint32_t ft, int bc)            \
    { detail::HELPER(s, KERNEL, detail::Dst::Fd, dest, fd, fs, ft, true, vu_lane(s.vf[ft & 31u], bc & 3)); }       \
    inline void vu_##NAME##A(VuState& s, uint32_t dest, uint32_t fs, uint32_t ft)                                  \
    { detail::HELPER(s, KERNEL, detail::Dst::Acc, dest, 0, fs, ft, false, 0); }                                    \
    inline void vu_##NAME##Ai(VuState& s, uint32_t dest, uint32_t fs)                                              \
    { detail::HELPER(s, KERNEL, detail::Dst::Acc, dest, 0, fs, 0, true, s.i); }                                    \
    inline void vu_##NAME##Aq(VuState& s, uint32_t dest, uint32_t fs)                                              \
    { detail::HELPER(s, KERNEL, detail::Dst::Acc, dest, 0, fs, 0, true, s.q); }                                    \
    inline void vu_##NAME##Abc(VuState& s, uint32_t dest, uint32_t fs, uint32_t ft, int bc)                        \
    { detail::HELPER(s, KERNEL, detail::Dst::Acc, dest, 0, fs, ft, true, vu_lane(s.vf[ft & 31u], bc & 3)); }

namespace detail
{
// [OPS]:567-573 vuADDbc_addsubhack selects the kernel at run time
inline uint32_t op_add_i(const VuConfig& c, uint32_t fs, uint32_t ft)
{
    return c.addsub_hack ? op_add_triace(c, fs, ft) : op_add(c, fs, ft);
}
} // namespace detail

VUMATH_FMAC_FAMILY(ADD, binary_mac, detail::op_add, detail::op_add_i)    // [OPS]:557-601
VUMATH_FMAC_FAMILY(SUB, binary_mac, detail::op_sub, detail::op_sub)      // [OPS]:608-640
VUMATH_FMAC_FAMILY(MUL, binary_mac, detail::op_mul, detail::op_mul)      // [OPS]:647-680
VUMATH_FMAC_FAMILY(MADD, ternary_mac, detail::op_madd, detail::op_madd)  // [OPS]:709-741
VUMATH_FMAC_FAMILY(MSUB, ternary_mac, detail::op_msub, detail::op_msub)  // [OPS]:748-780
#undef VUMATH_FMAC_FAMILY

// ---- MAX / MINI: integer-compare semantics, bit patterns preserved, flags untouched ----
// [OPS]:819-822 _vuMAX
inline void vu_MAX(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs, uint32_t ft) { detail::minmax(s, detail::fp_max, dest, fd, fs, ft, false, 0); }
// [OPS]:824 _vuMAXi
inline void vu_MAXi(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs) { detail::minmax(s, detail::fp_max, dest, fd, fs, 0, true, s.i); }
// [OPS]:825-828 _vuMAXx/y/z/w
inline void vu_MAXbc(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs, uint32_t ft, int bc) { detail::minmax(s, detail::fp_max, dest, fd, fs, ft, true, vu_lane(s.vf[ft & 31u], bc & 3)); }
// [OPS]:830-833 _vuMINI
inline void vu_MINI(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs, uint32_t ft) { detail::minmax(s, detail::fp_min, dest, fd, fs, ft, false, 0); }
// [OPS]:835 _vuMINIi
inline void vu_MINIi(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs) { detail::minmax(s, detail::fp_min, dest, fd, fs, 0, true, s.i); }
// [OPS]:836-839 _vuMINIx/y/z/w
inline void vu_MINIbc(VuState& s, uint32_t dest, uint32_t fd, uint32_t fs, uint32_t ft, int bc) { detail::minmax(s, detail::fp_min, dest, fd, fs, ft, true, vu_lane(s.vf[ft & 31u], bc & 3)); }

// [OPS]:513-516 _vuABS via :495-506 applyUnaryFunction: ft.dest = fs & 0x7fffffff per lane; no
// flags, no clamping; ft == 0 is a no-op.
inline void vu_ABS(VuState& s, uint32_t dest, uint32_t ft, uint32_t fs)
{
    if ((ft & 31u) == 0)
        return;
    for (int lane = 0; lane < 4; lane++)
        if (dest & (8u >> lane))
            vu_set_lane(s.vf[ft & 31u], lane, detail::op_abs(vu_lane(s.vf[fs & 31u], lane)));
}

// [OPS]:1086-1095 _vuMOVE: raw 32-bit copy of the dest lanes; ft == 0 is a no-op.
inline void vu_MOVE(VuState& s, uint32_t dest, uint32_t ft, uint32_t fs)
{
    if ((ft & 31u) == 0)
        return;
    for (int lane = 0; lane < 4; lane++)
        if (dest & (8u >> lane))
            vu_set_lane(s.vf[ft & 31u], lane, vu_lane(s.vf[fs & 31u], lane));
}

// [OPS]:1118-1129 _vuMR32: ft.x = fs.y, ft.y = fs.z, ft.z = fs.w, ft.w = fs.x (x saved first so
// ft == fs rotates correctly); ft == 0 is a no-op.
inline void vu_MR32(VuState& s, uint32_t dest, uint32_t ft, uint32_t fs)
{
    if ((ft & 31u) == 0)
        return;
    glm::vec4& D = s.vf[ft & 31u];
    const glm::vec4& S = s.vf[fs & 31u];
    const uint32_t tx = vu_lane(S, 0);
    if (dest & kDestX) vu_set_lane(D, 0, vu_lane(S, 1));
    if (dest & kDestY) vu_set_lane(D, 1, vu_lane(S, 2));
    if (dest & kDestZ) vu_set_lane(D, 2, vu_lane(S, 3));
    if (dest & kDestW) vu_set_lane(D, 3, tx);
}

// [OPS]:841-847 _vuOPMULA: ACC.xyz = fs.yzx * ft.zxy. PCSX2 ignores the dest field, leaves ACC.w
// alone and does NOT clear the w MAC bits (no VU_MACw_CLEAR), so they keep their previous value.
inline void vu_OPMULA(VuState& s, uint32_t fs, uint32_t ft)
{
    const VuFpcrScope fpcr(s.cfg);
    const glm::vec4& S = s.vf[fs & 31u];
    const glm::vec4& T = s.vf[ft & 31u];
    vu_set_lane(s.acc, 0, vu_mac_update(s, 3, detail::op_mul(s.cfg, vu_lane(S, 1), vu_lane(T, 2))));
    vu_set_lane(s.acc, 1, vu_mac_update(s, 2, detail::op_mul(s.cfg, vu_lane(S, 2), vu_lane(T, 0))));
    vu_set_lane(s.acc, 2, vu_mac_update(s, 1, detail::op_mul(s.cfg, vu_lane(S, 0), vu_lane(T, 1))));
    vu_stat_update(s);
}

// [OPS]:849-870 _vuOPMSUB: fd.xyz = ACC.xyz - fs.yzx * ft.zxy. All six operands are read before
// any lane is written; fd == 0 discards the result but still produces flags; the w MAC bits are
// not cleared (as OPMULA).
inline void vu_OPMSUB(VuState& s, uint32_t fd, uint32_t fs, uint32_t ft)
{
    const VuFpcrScope fpcr(s.cfg);
    glm::vec4 rdzero(0.0f, 0.0f, 0.0f, 0.0f);
    glm::vec4* dst = (fd & 31u) == 0 ? &rdzero : &s.vf[fd & 31u];
    const uint32_t ftx = vu_lane(s.vf[ft & 31u], 0), fty = vu_lane(s.vf[ft & 31u], 1), ftz = vu_lane(s.vf[ft & 31u], 2);
    const uint32_t fsx = vu_lane(s.vf[fs & 31u], 0), fsy = vu_lane(s.vf[fs & 31u], 1), fsz = vu_lane(s.vf[fs & 31u], 2);
    vu_set_lane(*dst, 0, vu_mac_update(s, 3, detail::op_msub(s.cfg, vu_lane(s.acc, 0), fsy, ftz)));
    vu_set_lane(*dst, 1, vu_mac_update(s, 2, detail::op_msub(s.cfg, vu_lane(s.acc, 1), fsz, ftx)));
    vu_set_lane(*dst, 2, vu_mac_update(s, 1, detail::op_msub(s.cfg, vu_lane(s.acc, 2), fsx, fty)));
    vu_stat_update(s);
}

// [OPS]:909-925 _vuCLIP: compares fs.xyz against |ft.w| on the integer representation (a
// zero/denormal w becomes 0x007fffff, "the highest possible denormal value so only non-denormals
// compare higher"); operands are NOT clamped. Shifts the 24-bit history left by 6. Touches only
// the working clipflag; MAC/status are unchanged.
inline void vu_CLIP(VuState& s, uint32_t fs, uint32_t ft)
{
    int32_t value = int32_t(vu_lane(s.vf[ft & 31u], 3));
    value = (uint32_t(value) & 0x7f800000u) ? int32_t(uint32_t(value) & 0x7fffffffu) : int32_t(0x007fffff);
    const uint32_t pos = 0x00000000u;
    const uint32_t neg = 0x80000000u;
    const uint32_t x = vu_lane(s.vf[fs & 31u], 0), y = vu_lane(s.vf[fs & 31u], 1), z = vu_lane(s.vf[fs & 31u], 2);

    s.clipflag <<= 6;
    if (int32_t(x ^ pos) > value) s.clipflag |= 0x01;
    if (int32_t(x ^ neg) > value) s.clipflag |= 0x02;
    if (int32_t(y ^ pos) > value) s.clipflag |= 0x04;
    if (int32_t(y ^ neg) > value) s.clipflag |= 0x08;
    if (int32_t(z ^ pos) > value) s.clipflag |= 0x10;
    if (int32_t(z ^ neg) > value) s.clipflag |= 0x20;
    s.clipflag = s.clipflag & 0xFFFFFFu;
}
} // namespace vumath
