// vu_intctrl.h - REFERENCE MODEL of the PS2 Vector Unit integer / memory / flag / control-flow
// instructions, with a tiny step interpreter over (lower, upper) instruction-word pairs.
//
// This header is self-contained and header-only. It is NOT part of the port's build and must not
// be included from src/hal or src/game: it exists so the port's VU translator/runtime
// (tools/vu1_translate.py, src/hal/vu1_rt.h) can be verified against it.
//
// SOURCES (the only sources of semantics; paths relative to D:/GT4/ref_src):
//   [OPS]   pcsx2/pcsx2/VUops.cpp            - the VU interpreter's opcode bodies, pipelines, tables
//   [INT1]  pcsx2/pcsx2/VU1microInterp.cpp   - _vu1Exec / vu1Exec / InterpVU1::Execute
//   [INT0]  pcsx2/pcsx2/VU0microInterp.cpp   - same loop for VU0 (differences noted at vu_step)
//   [FLG]   pcsx2/pcsx2/VUflags.cpp          - VU_MAC_UPDATE / VU_STAT_UPDATE
//   [VUH]   pcsx2/pcsx2/VU.h, VUmicro.h, VUops.h - register file layout, sizes, _VURegsNum
//   [MVU]   pcsx2/pcsx2/x86/microVU_Analyze.inl:494-570 (analyzeBranchVI, readFlags at :538),
//           microVU_Compile.inl:266-272, microVU_IR.h:137-140
//   [TEK]   ps2tek/ps2tek.html, section "Vector Unit (VU)" (lines 2725-2932 of the html)
//
// ENCODING TABLE (which bits select which instruction) is PCSX2's dispatch tables,
// [OPS]:3607-3766 (_vuTablesMess):
//   lower word, bits 31..25 (PREFIX##_LOWER_OPCODE[128], [OPS]:3670-3703):
//     00 LQ   01 SQ   04 ILW  05 ISW  08 IADDIU 09 ISUBIU
//     10 FCEQ 11 FCSET 12 FCAND 13 FCOR 14 FSEQ 15 FSSET 16 FSAND 17 FSOR
//     18 FMEQ 1A FMAND 1B FMOR 1C FCGET
//     20 B    21 BAL  24 JR   25 JALR 28 IBEQ 29 IBNE 2C IBLTZ 2D IBGTZ 2E IBLEZ 2F IBGEZ
//     40 "LowerOP": bits 5..0 select (LowerOP_OPCODE[64], [OPS]:3651-3668):
//        30 IADD 31 ISUB 32 IADDI 34 IAND 35 IOR, 3C..3F select table T3_00..T3_11 indexed by
//        bits 10..6 ([OPS]:3607-3649):
//          T3_00: 0C MOVE 0D LQI 0F MTIR 19 MFP 1A XTOP 1B XGKICK
//          T3_01: 0D SQI  0F MFIR 1A XITOP
//          T3_10: 0D LQD  0F ILWR
//          T3_11: 0D SQD  0F ISWR
//   upper word, bits 5..0 (PREFIX##_UPPER_OPCODE[64], [OPS]:3749-3766): 28 ADD, 2C SUB,
//     3C..3F select UPPER_FD_00..11 indexed by bits 10..6: FD_11[07] CLIP, FD_11[0B] NOP.
//   upper word control bits ([INT1]:41-63, [TEK] "Upper Instructions"):
//     bit 31 I (lower word is loaded into the I register), bit 30 E (end, with a delay slot),
//     bit 29 M, bit 28 D, bit 27 T.
//   field positions ([OPS]:13-31): _Ft_/_It_ bits 20..16, _Fs_/_Is_ bits 15..11,
//     _Fd_/_Id_ bits 10..6, dest X/Y/Z/W = bits 24/23/22/21, _Fsf_ bits 22..21, _Ftf_ bits 24..23.
//
// SCOPE. Lower ops modelled: IADD ISUB IADDI IADDIU ISUBIU IAND IOR, MFIR MTIR, ILW ISW ILWR ISWR,
// LQ SQ LQI SQI LQD SQD, MFP, FSAND FSEQ FSOR FSSET, FMAND FMEQ FMOR, FCAND FCEQ FCOR FCSET FCGET,
// IBEQ IBNE IBLTZ IBGTZ IBLEZ IBGEZ B BAL JR JALR, XITOP XTOP XGKICK (address latch only), and
// MOVE (needed as the conventional lower no-op 0x8000033C = "move vf0, vf0").
// Upper ops modelled only so the flag pipelines can be driven: NOP, ADD, SUB, CLIP.
// Anything else increments Vu::unknown_ops and executes as a no-op with no pipeline entry
// (PCSX2 asserts: VU1unknown, [OPS]:3588-3598).
//
// NOT MODELLED (stated so nobody assumes otherwise): the FDIV and EFU pipelines (Q/P timing; MFP
// simply reads the visible P register VI[REG_P] as _vuMFP does), the XGKICK GIF transfer itself
// (needs GIF tag parsing; only the address latch and the 16 KB wrap of the read pointer are
// modelled), the D/T debug bits and the VU0 M bit (they need FBRST / EE interlock state), and
// VPU_STAT.
//
// TYPES. Everything guest-visible is fixed width. VF registers are glm::vec4 (16 bytes); they are
// only ever accessed bit-exactly through memcpy so no float value ever travels through an x87
// register (which would quieten signalling NaNs on a 32-bit host).
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include <glm/vec4.hpp>

namespace vumath
{
namespace intctrl
{
static_assert(sizeof(float) == 4, "VU fields are 32-bit floats");
static_assert(sizeof(glm::vec4) == 16, "a VF register is 128 bits");

// ---- register numbering: [VUH] VU.h:7-22 (enum VURegFlags) ---------------------------------
enum : uint32_t
{
    REG_STATUS_FLAG = 16,
    REG_MAC_FLAG = 17,
    REG_CLIP_FLAG = 18,
    REG_R = 20,
    REG_I = 21,
    REG_Q = 22,
    REG_P = 23,
    REG_TPC = 26,
};

// ---- sizes: [VUH] VUmicro.h:10-18; [TEK] "VU Architecture": 4/16 KB micro and data memory ----
constexpr uint32_t kVu0MemSize = 0x1000, kVu0ProgSize = 0x1000;
constexpr uint32_t kVu1MemSize = 0x4000, kVu1ProgSize = 0x4000;

// ---- upper-word control bits: [INT1]:41 (E), :45 (D), :54 (T), :74 (I); [INT0]:40 (M) --------
constexpr uint32_t kUpperI = 0x80000000u, kUpperE = 0x40000000u, kUpperM = 0x20000000u;
constexpr uint32_t kUpperD = 0x10000000u, kUpperT = 0x08000000u;

// ---- an FMAC result's flags reach the visible flag registers this many cycles after issue:
// _vuAddFMACStalls sets fmac[i].Cycle = 4 ([OPS]:331); [TEK] "MAC Flags": "every modification to
// the MAC flags has a delay of four cycles (not necessarily four instructions)". ---------------
constexpr uint32_t kFmacLatency = 4;
// ILW/ILWR results: _vuRegsILW / _vuRegsILWR set cycles = 4 ([OPS]:2494, :2515).
constexpr uint32_t kIlwLatency = 4;

// ---- pipe kinds: [VUH] VU.h:193-202 (enum VUPipeState) ---------------------------------------
enum : uint8_t
{
    VUPIPE_NONE = 0,
    VUPIPE_FMAC,
    VUPIPE_FDIV,
    VUPIPE_EFU,
    VUPIPE_IALU,
    VUPIPE_BRANCH,
    VUPIPE_XGKICK
};

// [VUH] VUops.h:8-19 (struct _VURegsNum)
struct RegsNum
{
    uint8_t pipe = 0;
    uint8_t VFwrite = 0;
    uint8_t VFwxyzw = 0;
    uint8_t VFr0xyzw = 0;
    uint8_t VFr1xyzw = 0;
    uint8_t VFread0 = 0;
    uint8_t VFread1 = 0;
    uint32_t VIwrite = 0;
    uint32_t VIread = 0;
    int32_t cycles = 0;
};

// [VUH] VU.h:98-110 (struct fmacPipe)
struct FmacPipe
{
    uint32_t regupper;
    uint32_t reglower;
    int32_t flagreg;
    uint32_t xyzwupper;
    uint32_t xyzwlower;
    uint64_t sCycle;
    uint32_t Cycle;
    uint32_t macflag;
    uint32_t statusflag;
    uint32_t clipflag;
};

// [VUH] VU.h:112-117 (struct ialuPipe)
struct IaluPipe
{
    int32_t reg;
    uint64_t sCycle;
    uint32_t Cycle;
};

// The register file exactly as PCSX2 lays it out, because VU0 data addresses with bit 0x4000 set
// alias VU1's registers through it ([OPS]:1135-1143 GET_VU_MEM; [VUH] VU.h:60-74: each VI is 128
// bits wide, value in the first word, 3 padding words; VU.h:121-122: VF[32] then VI[32]).
struct RegFile
{
    glm::vec4 VF[32];   // 0x000..0x1FF
    uint32_t VI[32][4]; // 0x200..0x3FF : [n][0] = value (16 valid bits for n < 16), [n][1..3] padding
};
static_assert(offsetof(RegFile, VI) == 0x200, "VI must follow VF with no gap");
static_assert(sizeof(RegFile) == 0x400, "register window is 0x400 bytes");

// [VUH] VU.h:119-190 (struct VURegs), reduced to the members this model uses. TPC is kept in
// bytes while running, as InterpVU1::Execute does ([INT1]:263 "<<= 3").
struct Vu
{
    RegFile r;
    uint32_t idx; // 0 = VU0, 1 = VU1
    uint64_t cycle;
    uint32_t code;
    uint32_t branch;
    uint32_t branchpc;
    uint32_t delaybranchpc;
    bool takedelaybranch;
    uint32_t ebit;
    // "working" flags: what the instruction just executed produced ([VUH] VU.h:150-155). They
    // enter the 4-deep FMAC pipe and only then become VI[REG_*_FLAG], which is what flag-read
    // instructions see.
    uint32_t macflag;
    uint32_t statusflag;
    uint32_t clipflag;
    // XGKICK latch ([VUH] VU.h:162-168)
    uint32_t xgkickaddr;
    uint32_t xgkickdiff;
    uint32_t xgkicksizeremaining;
    uint64_t xgkicklastcycle;
    uint32_t xgkickcyclecount;
    uint32_t xgkickenable;
    uint32_t xgkickendpacket;
    // branch VI backup ([VUH] VU.h:170-172)
    uint8_t VIBackupCycles;
    uint32_t VIOldValue;
    uint32_t VIRegNumber;
    FmacPipe fmac[4];
    uint32_t fmacreadpos, fmacwritepos, fmaccount;
    IaluPipe ialu[4];
    uint32_t ialureadpos, ialuwritepos, ialucount;

    // ---- model-only members (not PCSX2 state) ----
    uint32_t vif_top;      // VIF TOP register  (PCSX2: GetVifRegs().top,  [OPS]:1937)
    uint32_t vif_itop;     // VIF ITOP register (PCSX2: GetVifRegs().itop, [OPS]:1815)
    bool running;          // stands in for the VPU_STAT busy bit cleared at E-bit end ([INT1]:194)
    bool microvu_xtop_backup; // false = PCSX2 interpreter ([OPS]:1807-1816,1930-1939: no VI backup, no mask);
                           // true = microVU ([MVU] microVU_Lower.inl:1649-1691: backupVI set, XITOP masked
                           // 0x3ff on VU1 / 0xff on VU0). Default false (the interpreter is this model's reference).
    bool vu_overflow;      // CHECK_VU_OVERFLOW; PCSX2 default true (Pcsx2Config.cpp:459,463)
    Vu* vu1;               // VU0 only: the VU1 whose registers appear at data address 0x4000+
    uint32_t unknown_ops;  // instructions outside this model's scope that were executed as no-ops
    uint32_t xgkick_flushes; // times a pending XGKICK was force-flushed ([OPS]:1911-1912, [INT1]:197)
    uint32_t steps;        // instruction pairs executed
    uint8_t window_fallback[0x400]; // VU0 0x4000+ target when no VU1 is linked
    uint8_t Mem[kVu1MemSize];   // data memory (VU0 uses the first 4 KB)
    uint8_t Micro[kVu1ProgSize]; // micro memory (VU0 uses the first 4 KB)
};

// ---- bit-exact field access ------------------------------------------------------------------
inline uint32_t vf_bits(const Vu& vu, uint32_t reg, uint32_t field)
{
    uint32_t u;
    memcpy(&u, reinterpret_cast<const unsigned char*>(&vu.r.VF[reg]) + field * 4, 4);
    return u;
}
inline void set_vf_bits(Vu& vu, uint32_t reg, uint32_t field, uint32_t u)
{
    memcpy(reinterpret_cast<unsigned char*>(&vu.r.VF[reg]) + field * 4, &u, 4);
}
inline void set_vf_bits4(Vu& vu, uint32_t reg, uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    set_vf_bits(vu, reg, 0, x);
    set_vf_bits(vu, reg, 1, y);
    set_vf_bits(vu, reg, 2, z);
    set_vf_bits(vu, reg, 3, w);
}
// VI[n].US[0] / .SS[0] ([VUH] VU.h:62-71; little-endian: the low 16 bits of .UL)
inline uint16_t vi_us(const Vu& vu, uint32_t reg) { return uint16_t(vu.r.VI[reg][0] & 0xFFFFu); }
inline int16_t vi_ss(const Vu& vu, uint32_t reg) { return int16_t(vi_us(vu, reg)); }
inline void set_vi_us(Vu& vu, uint32_t reg, uint16_t v)
{
    vu.r.VI[reg][0] = (vu.r.VI[reg][0] & 0xFFFF0000u) | v;
}

inline uint32_t rd32(const uint8_t* p)
{
    uint32_t u;
    memcpy(&u, p, 4);
    return u;
}
inline void wr32(uint8_t* p, uint32_t u) { memcpy(p, &u, 4); }
inline uint16_t rd16(const uint8_t* p)
{
    uint16_t u;
    memcpy(&u, p, 2);
    return u;
}
inline void wr16(uint8_t* p, uint16_t u) { memcpy(p, &u, 2); }

// Power-on-ish state for the model. vf0 = (0,0,0,1): [TEK] "VU Registers" ("vf00 is hardwired to
// the vector {0.0, 0.0, 0.0, 1.0}"); pipeline positions as InterpVU1::Reset ([INT1]:241-250).
inline void vu_reset(Vu& vu, uint32_t idx)
{
    memset(static_cast<void*>(&vu), 0, sizeof(vu));
    vu.idx = idx;
    vu.vu_overflow = true;
    vu.running = true;
    set_vf_bits(vu, 0, 3, 0x3F800000u);
}

// ---- instruction fields: [OPS]:13-31 ---------------------------------------------------------
inline uint32_t f_Ft(uint32_t c) { return (c >> 16) & 0x1F; }
inline uint32_t f_Fs(uint32_t c) { return (c >> 11) & 0x1F; }
inline uint32_t f_Fd(uint32_t c) { return (c >> 6) & 0x1F; }
inline uint32_t f_It(uint32_t c) { return f_Ft(c) & 0xF; }
inline uint32_t f_Is(uint32_t c) { return f_Fs(c) & 0xF; }
inline uint32_t f_Id(uint32_t c) { return f_Fd(c) & 0xF; }
inline uint32_t f_X(uint32_t c) { return (c >> 24) & 1; }
inline uint32_t f_Y(uint32_t c) { return (c >> 23) & 1; }
inline uint32_t f_Z(uint32_t c) { return (c >> 22) & 1; }
inline uint32_t f_W(uint32_t c) { return (c >> 21) & 1; }
inline uint32_t f_XYZW(uint32_t c) { return (c >> 21) & 0xF; }
inline uint32_t f_Fsf(uint32_t c) { return (c >> 21) & 3; }
inline uint32_t f_Ftf(uint32_t c) { return (c >> 23) & 3; }
// _Imm11_ ([OPS]:30): sign-extended 11-bit immediate
inline int32_t f_Imm11(uint32_t c)
{
    return int32_t((c & 0x400) ? (0xFFFFFC00u | (c & 0x3FF)) : (c & 0x3FF));
}
// the 15-bit immediate of IADDIU/ISUBIU ([OPS]:1033, :1083)
inline uint32_t f_Imm15(uint32_t c) { return ((c >> 10) & 0x7800) | (c & 0x7FF); }
// the 12-bit immediate of FSAND/FSEQ/FSOR/FSSET ([OPS]:1352)
inline uint16_t f_Imm12(uint32_t c) { return uint16_t((((c >> 21) & 1) << 11) | (c & 0x7FF)); }

// ---- pure helpers (the address arithmetic, usable on their own) -------------------------------
// LQ/SQ/ILW/ISW: "s16 imm = ...; u16 addr = ((imm + VU->VI[_Is_].SS[0]) * 16);" ([OPS]:1150-1151)
inline uint16_t vu_addr_imm(uint16_t vi, uint32_t code)
{
    const int16_t imm = int16_t((code & 0x400) ? ((code & 0x3FF) | 0xFC00) : (code & 0x3FF));
    return uint16_t((int32_t(imm) + int32_t(int16_t(vi))) * 16);
}
// LQI/LQD/SQI/SQD/ILWR/ISWR: "u32 addr = (VU->VI[_Is_].US[0] * 16);" ([OPS]:1168)
inline uint32_t vu_addr_reg(uint16_t vi) { return uint32_t(vi) * 16u; }
// XGKICK: "u32 addr = (VU->VI[_Is_].US[0] & 0x3ff) * 16;" ([OPS]:1914)
inline uint32_t vu_xgkick_addr(uint16_t vi) { return (uint32_t(vi) & 0x3FFu) * 16u; }
// XGKICK read pointer advance: "(VU1.xgkickaddr + (transfersize * 0x10)) & 0x3FFF" ([OPS]:1882)
inline uint32_t vu_xgkick_advance(uint32_t addr, uint32_t qwords) { return (addr + qwords * 0x10u) & 0x3FFFu; }

// GET_VU_MEM ([OPS]:1135-1143): VU1 wraps at 16 KB; VU0 wraps at 4 KB, except that addresses with
// bit 0x4000 set are VU1's VF/VI registers ("mapped to 0x4xx0 in VU0 mem").
inline uint8_t* vu_get_mem(Vu& vu, uint32_t addr)
{
    if (vu.idx == 1)
        return vu.Mem + (addr & 0x3FFF);
    if (addr & 0x4000)
    {
        uint8_t* base = vu.vu1 ? reinterpret_cast<uint8_t*>(&vu.vu1->r) : vu.window_fallback;
        return base + (addr & 0x3FF);
    }
    return vu.Mem + (addr & 0xFFF);
}

// ---- pipelines -------------------------------------------------------------------------------
// _vuFMACflush ([OPS]:37-72): move every FMAC entry that is >= Cycle old into the visible flags.
inline bool vu_fmac_flush(Vu& vu)
{
    bool didflush = false;
    for (uint32_t i = vu.fmacreadpos; vu.fmaccount > 0; i = (i + 1) & 3)
    {
        if ((vu.cycle - vu.fmac[i].sCycle) < vu.fmac[i].Cycle)
            return didflush;
        // clip flags only when the instruction wrote them (CLIP, FCSET)
        if (vu.fmac[i].flagreg & (1 << REG_CLIP_FLAG))
            vu.r.VI[REG_CLIP_FLAG][0] = vu.fmac[i].clipflag;
        // FSSET replaces the sticky half; everything else ORs its Z/S/U/O into the sticky half.
        // D/I (0x30) and their sticky bits belong to FDIV and are preserved.
        if (vu.fmac[i].flagreg & (1 << REG_STATUS_FLAG))
            vu.r.VI[REG_STATUS_FLAG][0] = (vu.r.VI[REG_STATUS_FLAG][0] & 0x30) | (vu.fmac[i].statusflag & 0xFC0) | (vu.fmac[i].statusflag & 0xF);
        else
            vu.r.VI[REG_STATUS_FLAG][0] = (vu.r.VI[REG_STATUS_FLAG][0] & 0xFF0) | (vu.fmac[i].statusflag & 0xF) | ((vu.fmac[i].statusflag & 0xF) << 6);
        vu.r.VI[REG_MAC_FLAG][0] = vu.fmac[i].macflag;
        vu.fmacreadpos = (vu.fmacreadpos + 1) & 3;
        vu.fmaccount--;
        didflush = true;
    }
    return didflush;
}

// _vuIALUflush ([OPS]:74-90)
inline bool vu_ialu_flush(Vu& vu)
{
    bool didflush = false;
    for (uint32_t i = vu.ialureadpos; vu.ialucount > 0; i = (i + 1) & 3)
    {
        if ((vu.cycle - vu.ialu[i].sCycle) < vu.ialu[i].Cycle)
            return didflush;
        vu.ialureadpos = (vu.ialureadpos + 1) & 3;
        vu.ialucount--;
        didflush = true;
    }
    return didflush;
}

// _vuTestPipes ([OPS]:188-208), without the FDIV/EFU pipes and the XGKICK transfer (not modelled)
inline void vu_test_pipes(Vu& vu)
{
    bool flushed;
    do
    {
        flushed = false;
        flushed |= vu_fmac_flush(vu);
        flushed |= vu_ialu_flush(vu);
    } while (flushed);
}

// _vuFlushAll ([OPS]:130-186), "called at end of program": everything in flight lands and the
// cycle counter is advanced to when it would have landed. FDIV/EFU parts not modelled.
inline void vu_flush_all(Vu& vu)
{
    for (uint32_t i = vu.fmacreadpos; vu.fmaccount > 0; i = (i + 1) & 3)
    {
        if (vu.fmac[i].flagreg & (1 << REG_CLIP_FLAG))
            vu.r.VI[REG_CLIP_FLAG][0] = vu.fmac[i].clipflag;
        if (vu.fmac[i].flagreg & (1 << REG_STATUS_FLAG))
            vu.r.VI[REG_STATUS_FLAG][0] = (vu.r.VI[REG_STATUS_FLAG][0] & 0x30) | (vu.fmac[i].statusflag & 0xFC0) | (vu.fmac[i].statusflag & 0xF);
        else
            vu.r.VI[REG_STATUS_FLAG][0] = (vu.r.VI[REG_STATUS_FLAG][0] & 0xFF0) | (vu.fmac[i].statusflag & 0xF) | ((vu.fmac[i].statusflag & 0xF) << 6);
        vu.r.VI[REG_MAC_FLAG][0] = vu.fmac[i].macflag;
        vu.fmacreadpos = (vu.fmacreadpos + 1) & 3;
        if ((vu.cycle - vu.fmac[i].sCycle) < vu.fmac[i].Cycle)
            vu.cycle = vu.fmac[i].sCycle + vu.fmac[i].Cycle;
        vu.fmaccount--;
    }
    for (uint32_t i = vu.ialureadpos; vu.ialucount > 0; i = (i + 1) & 3)
    {
        vu.ialureadpos = (vu.ialureadpos + 1) & 3;
        if ((vu.cycle - vu.ialu[i].sCycle) < vu.ialu[i].Cycle)
            vu.cycle = vu.ialu[i].sCycle + vu.ialu[i].Cycle;
        vu.ialucount--;
    }
}

// _vuFMACTestStall ([OPS]:210-232): reading a VF field an in-flight FMAC op is writing stalls
// until that op completes.
inline void vu_fmac_test_stall(Vu& vu, uint32_t reg, uint32_t xyzw)
{
    uint32_t i = 0;
    for (uint32_t cp = vu.fmacreadpos; i < vu.fmaccount; cp = (cp + 1) & 3, i++)
    {
        if ((vu.cycle - vu.fmac[cp].sCycle) >= vu.fmac[cp].Cycle)
            continue;
        if ((vu.fmac[cp].regupper == reg && (vu.fmac[cp].xyzwupper & xyzw)) ||
            (vu.fmac[cp].reglower == reg && (vu.fmac[cp].xyzwlower & xyzw)))
        {
            const uint64_t newCycle = vu.fmac[cp].Cycle + vu.fmac[cp].sCycle;
            if (newCycle > vu.cycle)
                vu.cycle = newCycle;
        }
    }
}
// _vuTestFMACStalls ([OPS]:234-244)
inline void vu_test_fmac_stalls(Vu& vu, const RegsNum& n)
{
    if (n.VFread0)
        vu_fmac_test_stall(vu, n.VFread0, n.VFr0xyzw);
    if (n.VFread1)
        vu_fmac_test_stall(vu, n.VFread1, n.VFr1xyzw);
}
// _vuTestALUStalls ([OPS]:278-297): a branch reading a VI that an in-flight ILW/ILWR is loading
// stalls until the load completes.
inline void vu_test_alu_stalls(Vu& vu, const RegsNum& n)
{
    uint32_t i = 0;
    for (uint32_t cp = vu.ialureadpos; i < vu.ialucount; cp = (cp + 1) & 3, i++)
    {
        if ((vu.cycle - vu.ialu[cp].sCycle) >= vu.ialu[cp].Cycle)
            continue;
        if (uint32_t(vu.ialu[cp].reg) & n.VIread)
        {
            const uint64_t newCycle = vu.ialu[cp].Cycle + vu.ialu[cp].sCycle;
            if (newCycle > vu.cycle)
                vu.cycle = newCycle;
        }
    }
}
// _vuTestUpperStalls / _vuTestLowerStalls ([OPS]:299-316); FDIV/EFU cases not modelled
inline void vu_test_upper_stalls(Vu& vu, const RegsNum& n)
{
    if (n.pipe == VUPIPE_FMAC)
        vu_test_fmac_stalls(vu, n);
}
inline void vu_test_lower_stalls(Vu& vu, const RegsNum& n)
{
    if (n.pipe == VUPIPE_FMAC)
        vu_test_fmac_stalls(vu, n);
    else if (n.pipe == VUPIPE_BRANCH)
        vu_test_alu_stalls(vu, n);
}
// _vuClearFMAC ([OPS]:317-323)
inline void vu_clear_fmac(Vu& vu)
{
    memset(&vu.fmac[vu.fmacwritepos], 0, sizeof(FmacPipe));
    vu.fmaccount++;
}
// _vuAddFMACStalls ([OPS]:325-349): snapshot the working flags into the pipe slot of this pair.
inline void vu_add_fmac_stalls(Vu& vu, const RegsNum& n, bool isUpper)
{
    FmacPipe& f = vu.fmac[vu.fmacwritepos];
    f.sCycle = vu.cycle;
    f.Cycle = kFmacLatency;
    if (isUpper)
    {
        f.regupper = n.VFwrite;
        f.xyzwupper = n.VFwxyzw;
        f.flagreg = int32_t(n.VIwrite);
    }
    else
    {
        f.reglower = n.VFwrite;
        f.xyzwlower = n.VFwxyzw;
        f.flagreg |= int32_t(n.VIwrite);
    }
    f.macflag = vu.macflag;
    f.statusflag = vu.statusflag;
    f.clipflag = vu.clipflag;
}
// _vuAddIALUStalls ([OPS]:373-388)
inline void vu_add_ialu_stalls(Vu& vu, const RegsNum& n)
{
    if (n.cycles == 0)
        return;
    IaluPipe& a = vu.ialu[vu.ialuwritepos];
    a.sCycle = vu.cycle;
    a.Cycle = uint32_t(n.cycles);
    a.reg = int32_t(n.VIwrite);
    vu.ialuwritepos = (vu.ialuwritepos + 1) & 3;
    vu.ialucount++;
}
// _vuAddUpperStalls / _vuAddLowerStalls ([OPS]:402-418); FDIV/EFU cases not modelled
inline void vu_add_upper_stalls(Vu& vu, const RegsNum& n)
{
    if (n.pipe == VUPIPE_FMAC)
        vu_add_fmac_stalls(vu, n, true);
}
inline void vu_add_lower_stalls(Vu& vu, const RegsNum& n)
{
    if (n.pipe == VUPIPE_FMAC)
        vu_add_fmac_stalls(vu, n, false);
    else if (n.pipe == VUPIPE_IALU)
        vu_add_ialu_stalls(vu, n);
}

// _vuBackupVI ([OPS]:420-434): remember a VI's value from before a write so a branch in the next
// instruction can read it; on a chain of writes to the same register the value from before the
// chain is kept.
inline void vu_backup_vi(Vu& vu, uint32_t reg)
{
    if (vu.VIBackupCycles && reg == vu.VIRegNumber)
    {
        vu.VIBackupCycles = 2;
        return;
    }
    vu.VIBackupCycles = 2;
    vu.VIRegNumber = reg;
    vu.VIOldValue = vi_us(vu, reg);
}

// ---- lower instruction decode ([OPS]:3607-3703, see the table at the top of this file) --------
enum LowerOp : uint32_t
{
    L_UNKNOWN = 0,
    L_LQ, L_SQ, L_ILW, L_ISW, L_IADDIU, L_ISUBIU,
    L_FCEQ, L_FCSET, L_FCAND, L_FCOR, L_FSEQ, L_FSSET, L_FSAND, L_FSOR,
    L_FMEQ, L_FMAND, L_FMOR, L_FCGET,
    L_B, L_BAL, L_JR, L_JALR, L_IBEQ, L_IBNE, L_IBLTZ, L_IBGTZ, L_IBLEZ, L_IBGEZ,
    L_IADD, L_ISUB, L_IADDI, L_IAND, L_IOR,
    L_MOVE, L_LQI, L_MTIR, L_MFP, L_XTOP, L_XGKICK,
    L_SQI, L_MFIR, L_XITOP,
    L_LQD, L_ILWR,
    L_SQD, L_ISWR,
};

inline LowerOp vu_decode_lower(uint32_t c)
{
    switch (c >> 25)
    {
    case 0x00: return L_LQ;
    case 0x01: return L_SQ;
    case 0x04: return L_ILW;
    case 0x05: return L_ISW;
    case 0x08: return L_IADDIU;
    case 0x09: return L_ISUBIU;
    case 0x10: return L_FCEQ;
    case 0x11: return L_FCSET;
    case 0x12: return L_FCAND;
    case 0x13: return L_FCOR;
    case 0x14: return L_FSEQ;
    case 0x15: return L_FSSET;
    case 0x16: return L_FSAND;
    case 0x17: return L_FSOR;
    case 0x18: return L_FMEQ;
    case 0x1A: return L_FMAND;
    case 0x1B: return L_FMOR;
    case 0x1C: return L_FCGET;
    case 0x20: return L_B;
    case 0x21: return L_BAL;
    case 0x24: return L_JR;
    case 0x25: return L_JALR;
    case 0x28: return L_IBEQ;
    case 0x29: return L_IBNE;
    case 0x2C: return L_IBLTZ;
    case 0x2D: return L_IBGTZ;
    case 0x2E: return L_IBLEZ;
    case 0x2F: return L_IBGEZ;
    case 0x40:
        switch (c & 0x3F)
        {
        case 0x30: return L_IADD;
        case 0x31: return L_ISUB;
        case 0x32: return L_IADDI;
        case 0x34: return L_IAND;
        case 0x35: return L_IOR;
        case 0x3C:
            switch ((c >> 6) & 0x1F)
            {
            case 0x0C: return L_MOVE;
            case 0x0D: return L_LQI;
            case 0x0F: return L_MTIR;
            case 0x19: return L_MFP;
            case 0x1A: return L_XTOP;
            case 0x1B: return L_XGKICK;
            default: return L_UNKNOWN;
            }
        case 0x3D:
            switch ((c >> 6) & 0x1F)
            {
            case 0x0D: return L_SQI;
            case 0x0F: return L_MFIR;
            case 0x1A: return L_XITOP;
            default: return L_UNKNOWN;
            }
        case 0x3E:
            switch ((c >> 6) & 0x1F)
            {
            case 0x0D: return L_LQD;
            case 0x0F: return L_ILWR;
            default: return L_UNKNOWN;
            }
        case 0x3F:
            switch ((c >> 6) & 0x1F)
            {
            case 0x0D: return L_SQD;
            case 0x0F: return L_ISWR;
            default: return L_UNKNOWN;
            }
        default: return L_UNKNOWN;
        }
    default: return L_UNKNOWN;
    }
}

// ---- lower instruction register usage: the _vuRegs* functions --------------------------------
inline RegsNum vu_regs_lower(uint32_t c)
{
    RegsNum n;
    const uint32_t Ft = f_Ft(c), Fs = f_Fs(c), It = f_It(c), Is = f_Is(c), Id = f_Id(c);
    const uint8_t xyzw = uint8_t(f_XYZW(c));
    switch (vu_decode_lower(c))
    {
    // VUREGS_ITIS ([OPS]:2078-2087) for IADDI/IADDIU/ISUBIU ([OPS]:2364-2370)
    case L_IADDI: case L_IADDIU: case L_ISUBIU:
        n.pipe = VUPIPE_IALU; n.VIwrite = 1u << It; n.VIread = 1u << Is; n.cycles = 0;
        break;
    // VUREGS_IDISIT ([OPS]:2067-2076) for IADD/IAND/IOR/ISUB
    case L_IADD: case L_ISUB: case L_IAND: case L_IOR:
        n.pipe = VUPIPE_IALU; n.VIwrite = 1u << Id; n.VIread = (1u << Is) | (1u << It); n.cycles = 0;
        break;
    // _vuRegsMOVE ([OPS]:2373-2384)
    case L_MOVE:
        n.pipe = Ft == 0 ? VUPIPE_NONE : VUPIPE_FMAC;
        n.VFwrite = uint8_t(Ft); n.VFwxyzw = xyzw; n.VFread0 = uint8_t(Fs); n.VFr0xyzw = xyzw;
        break;
    // _vuRegsMFIR ([OPS]:2385-2394)
    case L_MFIR:
        n.pipe = VUPIPE_FMAC; n.VFwrite = uint8_t(Ft); n.VFwxyzw = xyzw; n.VIread = 1u << Is;
        break;
    // _vuRegsMTIR ([OPS]:2396-2405)
    case L_MTIR:
        n.pipe = VUPIPE_FMAC; n.VFread0 = uint8_t(Fs); n.VFr0xyzw = uint8_t(1u << (3 - f_Fsf(c)));
        n.VIwrite = 1u << It;
        break;
    // _vuRegsLQ ([OPS]:2420-2429)
    case L_LQ:
        n.pipe = VUPIPE_FMAC; n.VFwrite = uint8_t(Ft); n.VFwxyzw = xyzw; n.VIread = 1u << Is;
        break;
    // _vuRegsLQD / _vuRegsLQI ([OPS]:2431-2451)
    case L_LQD: case L_LQI:
        n.pipe = VUPIPE_FMAC; n.VFwrite = uint8_t(Ft); n.VFwxyzw = xyzw;
        n.VIwrite = 1u << Is; n.VIread = 1u << Is;
        break;
    // _vuRegsSQ ([OPS]:2453-2462)
    case L_SQ:
        n.pipe = VUPIPE_FMAC; n.VFread0 = uint8_t(Fs); n.VFr0xyzw = xyzw; n.VIread = 1u << It;
        break;
    // _vuRegsSQD / _vuRegsSQI ([OPS]:2464-2484)
    case L_SQD: case L_SQI:
        n.pipe = VUPIPE_FMAC; n.VFread0 = uint8_t(Fs); n.VFr0xyzw = xyzw;
        n.VIwrite = 1u << It; n.VIread = 1u << It;
        break;
    // _vuRegsILW / _vuRegsILWR ([OPS]:2486-2495, 2507-2516): 4-cycle IALU entry
    case L_ILW: case L_ILWR:
        n.pipe = VUPIPE_IALU; n.VIwrite = 1u << It; n.VIread = 1u << Is; n.cycles = int32_t(kIlwLatency);
        break;
    // _vuRegsISW / _vuRegsISWR ([OPS]:2497-2505, 2518-2526)
    case L_ISW: case L_ISWR:
        n.pipe = VUPIPE_IALU; n.VIread = (1u << Is) | (1u << It);
        break;
    // _vuRegsFSAND / FSEQ / FSOR ([OPS]:2582-2610)
    case L_FSAND: case L_FSEQ: case L_FSOR:
        n.pipe = VUPIPE_FMAC; n.VIwrite = 1u << It; n.VIread = 1u << REG_STATUS_FLAG;
        break;
    // _vuRegsFSSET ([OPS]:2612-2620)
    case L_FSSET:
        n.pipe = VUPIPE_FMAC; n.VIwrite = 1u << REG_STATUS_FLAG;
        break;
    // _vuRegsFMAND / FMEQ / FMOR ([OPS]:2622-2650)
    case L_FMAND: case L_FMEQ: case L_FMOR:
        n.pipe = VUPIPE_FMAC; n.VIwrite = 1u << It; n.VIread = (1u << REG_MAC_FLAG) | (1u << Is);
        break;
    // _vuRegsFCAND / FCEQ / FCOR ([OPS]:2652-2680): result goes to vi01
    case L_FCAND: case L_FCEQ: case L_FCOR:
        n.pipe = VUPIPE_FMAC; n.VIwrite = 1u << 1; n.VIread = 1u << REG_CLIP_FLAG;
        break;
    // _vuRegsFCSET ([OPS]:2682-2690)
    case L_FCSET:
        n.pipe = VUPIPE_FMAC; n.VIwrite = 1u << REG_CLIP_FLAG;
        break;
    // _vuRegsFCGET ([OPS]:2692-2700)
    case L_FCGET:
        n.pipe = VUPIPE_FMAC; n.VIwrite = 1u << It; n.VIread = 1u << REG_CLIP_FLAG;
        break;
    // _vuRegsIBEQ / IBNE ([OPS]:2702-2710, 2752-2760)
    case L_IBEQ: case L_IBNE:
        n.pipe = VUPIPE_BRANCH; n.VIread = (1u << Is) | (1u << It);
        break;
    // _vuRegsIBGEZ / IBGTZ / IBLEZ / IBLTZ ([OPS]:2712-2750)
    case L_IBGEZ: case L_IBGTZ: case L_IBLEZ: case L_IBLTZ:
        n.pipe = VUPIPE_BRANCH; n.VIread = 1u << Is;
        break;
    // _vuRegsB ([OPS]:2762-2770)
    case L_B:
        n.pipe = VUPIPE_BRANCH;
        break;
    // _vuRegsBAL ([OPS]:2772-2780)
    case L_BAL:
        n.pipe = VUPIPE_BRANCH; n.VIwrite = 1u << It;
        break;
    // _vuRegsJR ([OPS]:2782-2790)
    case L_JR:
        n.pipe = VUPIPE_BRANCH; n.VIread = 1u << Is;
        break;
    // _vuRegsJALR ([OPS]:2792-2800)
    case L_JALR:
        n.pipe = VUPIPE_BRANCH; n.VIwrite = 1u << It; n.VIread = 1u << Is;
        break;
    // _vuRegsMFP ([OPS]:2802-2811)
    case L_MFP:
        n.pipe = VUPIPE_FMAC; n.VFwrite = uint8_t(Ft); n.VFwxyzw = xyzw; n.VIread = 1u << REG_P;
        break;
    // _vuRegsXITOP / _vuRegsXTOP ([OPS]:2838-2847, 2859-2868)
    case L_XITOP: case L_XTOP:
        n.pipe = VUPIPE_IALU; n.VIwrite = 1u << It; n.cycles = 0;
        break;
    // _vuRegsXGKICK ([OPS]:2849-2857)
    case L_XGKICK:
        n.pipe = VUPIPE_XGKICK; n.VIread = 1u << Is;
        break;
    case L_UNKNOWN:
        break; // VU1regsunknown ([OPS]:3594): no pipe
    }
    return n;
}

// ---- lower instruction bodies ---------------------------------------------------------------
// _branchAddr ([OPS]:1456-1461): relative to the already-advanced TPC, wrapped to micro memory
inline int32_t vu_branch_addr(const Vu& vu)
{
    int32_t bpc = int32_t(vu.r.VI[REG_TPC][0]) + f_Imm11(vu.code) * 8;
    bpc &= (vu.idx == 1) ? 0x3FFF : 0x0FFF;
    return bpc;
}
// _setBranch ([OPS]:1463-1476): a branch in a branch delay slot is queued behind the first one
inline void vu_set_branch(Vu& vu, uint32_t bpc)
{
    if (vu.branch == 1)
    {
        vu.delaybranchpc = bpc;
        vu.takedelaybranch = true;
    }
    else
    {
        vu.branch = 2;
        vu.branchpc = bpc;
    }
}
// The VI value a conditional branch reads: "if (VU->VIBackupCycles > 0) { if (VU->VIRegNumber ==
// reg) value = VU->VIOldValue; }" ([OPS]:1482-1490 and the same block in every IBxx).
// This is the interpreter's form of the rule in [MVU] analyzeBranchVI (microVU_Analyze.inl:
// 490-570): a branch reads a VI written by the instruction just before it as the OLD value -
// unless that writer is a flag-read op (readFlags, :538 "break"), which in the interpreter falls
// out of the FS*/FM*/FC* bodies not calling _vuBackupVI. ILW/ILWR do not back up either
// (microVU_IR.h:137 "unless opcode is ILW or ILWR"); nor do XTOP/XITOP/BAL/JALR in [OPS].
inline int16_t vu_branch_vi(const Vu& vu, uint32_t reg)
{
    int16_t v = int16_t(vi_us(vu, reg));
    if (vu.VIBackupCycles > 0 && vu.VIRegNumber == reg)
        v = int16_t(uint16_t(vu.VIOldValue));
    return v;
}

inline void vu_load_quad(Vu& vu, uint32_t ft, uint32_t c, const uint8_t* ptr)
{
    if (f_X(c)) set_vf_bits(vu, ft, 0, rd32(ptr + 0));
    if (f_Y(c)) set_vf_bits(vu, ft, 1, rd32(ptr + 4));
    if (f_Z(c)) set_vf_bits(vu, ft, 2, rd32(ptr + 8));
    if (f_W(c)) set_vf_bits(vu, ft, 3, rd32(ptr + 12));
}
inline void vu_store_quad(const Vu& vu, uint32_t fs, uint32_t c, uint8_t* ptr)
{
    if (f_X(c)) wr32(ptr + 0, vf_bits(vu, fs, 0));
    if (f_Y(c)) wr32(ptr + 4, vf_bits(vu, fs, 1));
    if (f_Z(c)) wr32(ptr + 8, vf_bits(vu, fs, 2));
    if (f_W(c)) wr32(ptr + 12, vf_bits(vu, fs, 3));
}
// ILW/ILWR field select: later fields overwrite earlier ones ([OPS]:1237-1240)
inline void vu_load_int(Vu& vu, uint32_t it, uint32_t c, const uint8_t* ptr)
{
    if (f_X(c)) set_vi_us(vu, it, rd16(ptr + 0));
    if (f_Y(c)) set_vi_us(vu, it, rd16(ptr + 4));
    if (f_Z(c)) set_vi_us(vu, it, rd16(ptr + 8));
    if (f_W(c)) set_vi_us(vu, it, rd16(ptr + 12));
}
// ISW/ISWR: the 16-bit value in the low half of each selected word, upper half zeroed
// ([OPS]:1248-1251)
inline void vu_store_int(const Vu& vu, uint32_t it, uint32_t c, uint8_t* ptr)
{
    const uint16_t v = vi_us(vu, it);
    if (f_X(c)) { wr16(ptr + 0, v); wr16(ptr + 2, 0); }
    if (f_Y(c)) { wr16(ptr + 4, v); wr16(ptr + 6, 0); }
    if (f_Z(c)) { wr16(ptr + 8, v); wr16(ptr + 10, 0); }
    if (f_W(c)) { wr16(ptr + 12, v); wr16(ptr + 14, 0); }
}

inline void vu_exec_lower(Vu& vu)
{
    const uint32_t c = vu.code;
    const uint32_t Ft = f_Ft(c), Fs = f_Fs(c), It = f_It(c), Is = f_Is(c), Id = f_Id(c);
    switch (vu_decode_lower(c))
    {
    case L_IADDI: // _vuIADDI ([OPS]:1014-1024): 5-bit signed immediate in bits 10..6
    {
        int16_t imm = int16_t((c >> 6) & 0x1F);
        imm = int16_t(((imm & 0x10) ? 0xFFF0 : 0) | (imm & 0xF));
        if (It == 0) return;
        vu_backup_vi(vu, It);
        set_vi_us(vu, It, uint16_t(vi_ss(vu, Is) + imm));
        return;
    }
    case L_IADDIU: // _vuIADDIU ([OPS]:1026-1034): 15-bit unsigned immediate
        if (It == 0) return;
        vu_backup_vi(vu, It);
        set_vi_us(vu, It, uint16_t(uint32_t(int32_t(vi_ss(vu, Is))) + f_Imm15(c)));
        return;
    case L_IADD: // _vuIADD ([OPS]:1036-1044)
        if (Id == 0) return;
        vu_backup_vi(vu, Id);
        set_vi_us(vu, Id, uint16_t(vi_ss(vu, Is) + vi_ss(vu, It)));
        return;
    case L_IAND: // _vuIAND ([OPS]:1046-1054)
        if (Id == 0) return;
        vu_backup_vi(vu, Id);
        set_vi_us(vu, Id, uint16_t(vi_us(vu, Is) & vi_us(vu, It)));
        return;
    case L_IOR: // _vuIOR ([OPS]:1056-1064)
        if (Id == 0) return;
        vu_backup_vi(vu, Id);
        set_vi_us(vu, Id, uint16_t(vi_us(vu, Is) | vi_us(vu, It)));
        return;
    case L_ISUB: // _vuISUB ([OPS]:1066-1074)
        if (Id == 0) return;
        vu_backup_vi(vu, Id);
        set_vi_us(vu, Id, uint16_t(vi_ss(vu, Is) - vi_ss(vu, It)));
        return;
    case L_ISUBIU: // _vuISUBIU ([OPS]:1076-1084)
        if (It == 0) return;
        vu_backup_vi(vu, It);
        set_vi_us(vu, It, uint16_t(uint32_t(int32_t(vi_ss(vu, Is))) - f_Imm15(c)));
        return;
    case L_MOVE: // _vuMOVE ([OPS]:1086-1095)
        if (Ft == 0) return;
        if (f_X(c)) set_vf_bits(vu, Ft, 0, vf_bits(vu, Fs, 0));
        if (f_Y(c)) set_vf_bits(vu, Ft, 1, vf_bits(vu, Fs, 1));
        if (f_Z(c)) set_vf_bits(vu, Ft, 2, vf_bits(vu, Fs, 2));
        if (f_W(c)) set_vf_bits(vu, Ft, 3, vf_bits(vu, Fs, 3));
        return;
    case L_MFIR: // _vuMFIR ([OPS]:1097-1106): sign-extended to 32 bits, not converted to float
    {
        if (Ft == 0) return;
        const uint32_t v = uint32_t(int32_t(vi_ss(vu, Is)));
        if (f_X(c)) set_vf_bits(vu, Ft, 0, v);
        if (f_Y(c)) set_vf_bits(vu, Ft, 1, v);
        if (f_Z(c)) set_vf_bits(vu, Ft, 2, v);
        if (f_W(c)) set_vf_bits(vu, Ft, 3, v);
        return;
    }
    case L_MTIR: // _vuMTIR ([OPS]:1108-1116): low 16 bits of field fsf
        if (It == 0) return;
        vu_backup_vi(vu, It);
        set_vi_us(vu, It, uint16_t(vf_bits(vu, Fs, f_Fsf(c)) & 0xFFFF));
        return;
    case L_LQ: // _vuLQ ([OPS]:1145-1158)
    {
        if (Ft == 0) return;
        const uint16_t addr = vu_addr_imm(vi_us(vu, Is), c);
        vu_load_quad(vu, Ft, c, vu_get_mem(vu, addr));
        return;
    }
    case L_LQD: // _vuLQD ([OPS]:1160-1174): pre-decrement, then load
    {
        vu_backup_vi(vu, Is);
        if (Is != 0)
            set_vi_us(vu, Is, uint16_t(vi_us(vu, Is) - 1));
        if (Ft == 0) return;
        vu_load_quad(vu, Ft, c, vu_get_mem(vu, vu_addr_reg(vi_us(vu, Is))));
        return;
    }
    case L_LQI: // _vuLQI ([OPS]:1176-1190): load, then post-increment (tests _Fs_, 5 bits)
    {
        vu_backup_vi(vu, Is);
        if (Ft)
            vu_load_quad(vu, Ft, c, vu_get_mem(vu, vu_addr_reg(vi_us(vu, Is))));
        if (Fs != 0)
            set_vi_us(vu, Is, uint16_t(vi_us(vu, Is) + 1));
        return;
    }
    case L_SQ: // _vuSQ ([OPS]:1192-1201): base register is It, source Fs
    {
        const uint16_t addr = vu_addr_imm(vi_us(vu, It), c);
        vu_store_quad(vu, Fs, c, vu_get_mem(vu, addr));
        return;
    }
    case L_SQD: // _vuSQD ([OPS]:1203-1214) (tests _Ft_, 5 bits)
    {
        vu_backup_vi(vu, It);
        if (Ft != 0)
            set_vi_us(vu, It, uint16_t(vi_us(vu, It) - 1));
        vu_store_quad(vu, Fs, c, vu_get_mem(vu, vu_addr_reg(vi_us(vu, It))));
        return;
    }
    case L_SQI: // _vuSQI ([OPS]:1216-1226)
    {
        vu_backup_vi(vu, It);
        vu_store_quad(vu, Fs, c, vu_get_mem(vu, vu_addr_reg(vi_us(vu, It))));
        if (Ft != 0)
            set_vi_us(vu, It, uint16_t(vi_us(vu, It) + 1));
        return;
    }
    case L_ILW: // _vuILW ([OPS]:1228-1241): no _vuBackupVI
    {
        if (It == 0) return;
        const uint16_t addr = vu_addr_imm(vi_us(vu, Is), c);
        vu_load_int(vu, It, c, vu_get_mem(vu, addr));
        return;
    }
    case L_ISW: // _vuISW ([OPS]:1243-1252): base register is Is, value It
    {
        const uint16_t addr = vu_addr_imm(vi_us(vu, Is), c);
        vu_store_int(vu, It, c, vu_get_mem(vu, addr));
        return;
    }
    case L_ILWR: // _vuILWR ([OPS]:1254-1266)
        if (It == 0) return;
        vu_load_int(vu, It, c, vu_get_mem(vu, vu_addr_reg(vi_us(vu, Is))));
        return;
    case L_ISWR: // _vuISWR ([OPS]:1268-1276)
        vu_store_int(vu, It, c, vu_get_mem(vu, vu_addr_reg(vi_us(vu, Is))));
        return;
    case L_FSAND: // _vuFSAND ([OPS]:1348-1357)
        if (It == 0) return;
        set_vi_us(vu, It, uint16_t((vu.r.VI[REG_STATUS_FLAG][0] & 0xFFF) & f_Imm12(c)));
        return;
    case L_FSEQ: // _vuFSEQ ([OPS]:1359-1371)
        if (It == 0) return;
        set_vi_us(vu, It, ((vu.r.VI[REG_STATUS_FLAG][0] & 0xFFF) == f_Imm12(c)) ? 1 : 0);
        return;
    case L_FSOR: // _vuFSOR ([OPS]:1373-1381)
        if (It == 0) return;
        set_vi_us(vu, It, uint16_t((vu.r.VI[REG_STATUS_FLAG][0] & 0xFFF) | f_Imm12(c)));
        return;
    case L_FSSET: // _vuFSSET ([OPS]:1383-1389): sticky half of the WORKING status flags
        vu.statusflag = (uint32_t(f_Imm12(c)) & 0xFC0) | (vu.statusflag & 0x3F);
        return;
    case L_FMAND: // _vuFMAND ([OPS]:1391-1397)
        if (It == 0) return;
        set_vi_us(vu, It, uint16_t(vi_us(vu, Is) & (vu.r.VI[REG_MAC_FLAG][0] & 0xFFFF)));
        return;
    case L_FMEQ: // _vuFMEQ ([OPS]:1399-1408)
        if (It == 0) return;
        set_vi_us(vu, It, ((vu.r.VI[REG_MAC_FLAG][0] & 0xFFFF) == vi_us(vu, Is)) ? 1 : 0);
        return;
    case L_FMOR: // _vuFMOR ([OPS]:1410-1416)
        if (It == 0) return;
        set_vi_us(vu, It, uint16_t((vu.r.VI[REG_MAC_FLAG][0] & 0xFFFF) | vi_us(vu, Is)));
        return;
    case L_FCAND: // _vuFCAND ([OPS]:1418-1424): result in vi01
        set_vi_us(vu, 1, ((vu.r.VI[REG_CLIP_FLAG][0] & 0xFFFFFF) & (c & 0xFFFFFF)) ? 1 : 0);
        return;
    case L_FCEQ: // _vuFCEQ ([OPS]:1426-1432)
        set_vi_us(vu, 1, ((vu.r.VI[REG_CLIP_FLAG][0] & 0xFFFFFF) == (c & 0xFFFFFF)) ? 1 : 0);
        return;
    case L_FCOR: // _vuFCOR ([OPS]:1434-1441): 1 only when the OR is all 24 bits set
        set_vi_us(vu, 1, (((vu.r.VI[REG_CLIP_FLAG][0] & 0xFFFFFF) | (c & 0xFFFFFF)) == 0xFFFFFF) ? 1 : 0);
        return;
    case L_FCSET: // _vuFCSET ([OPS]:1443-1446): the WORKING clip flags
        vu.clipflag = c & 0xFFFFFF;
        return;
    case L_FCGET: // _vuFCGET ([OPS]:1448-1454): low 12 bits
        if (It == 0) return;
        set_vi_us(vu, It, uint16_t(vu.r.VI[REG_CLIP_FLAG][0] & 0x0FFF));
        return;
    case L_IBEQ: // _vuIBEQ ([OPS]:1478-1497)
        if (vu_branch_vi(vu, It) == vu_branch_vi(vu, Is))
            vu_set_branch(vu, uint32_t(vu_branch_addr(vu)));
        return;
    case L_IBNE: // _vuIBNE ([OPS]:1568-1587)
        if (vu_branch_vi(vu, It) != vu_branch_vi(vu, Is))
            vu_set_branch(vu, uint32_t(vu_branch_addr(vu)));
        return;
    case L_IBGEZ: // _vuIBGEZ ([OPS]:1499-1514)
        if (vu_branch_vi(vu, Is) >= 0)
            vu_set_branch(vu, uint32_t(vu_branch_addr(vu)));
        return;
    case L_IBGTZ: // _vuIBGTZ ([OPS]:1516-1532)
        if (vu_branch_vi(vu, Is) > 0)
            vu_set_branch(vu, uint32_t(vu_branch_addr(vu)));
        return;
    case L_IBLEZ: // _vuIBLEZ ([OPS]:1534-1549)
        if (vu_branch_vi(vu, Is) <= 0)
            vu_set_branch(vu, uint32_t(vu_branch_addr(vu)));
        return;
    case L_IBLTZ: // _vuIBLTZ ([OPS]:1551-1566)
        if (vu_branch_vi(vu, Is) < 0)
            vu_set_branch(vu, uint32_t(vu_branch_addr(vu)));
        return;
    case L_B: // _vuB ([OPS]:1589-1593)
        vu_set_branch(vu, uint32_t(vu_branch_addr(vu)));
        return;
    case L_BAL: // _vuBAL ([OPS]:1595-1611): link = the pair after the delay slot, in pair units
    {
        const int32_t bpc = vu_branch_addr(vu);
        if (It)
        {
            if (vu.branch == 1)
                set_vi_us(vu, It, uint16_t((vu.branchpc + 8) / 8));
            else
                set_vi_us(vu, It, uint16_t((vu.r.VI[REG_TPC][0] + 8) / 8));
        }
        vu_set_branch(vu, uint32_t(bpc));
        return;
    }
    case L_JR: // _vuJR ([OPS]:1613-1617): reads the CURRENT vi (no backup), target = vi * 8
        vu_set_branch(vu, uint32_t(vi_us(vu, Is)) * 8u);
        return;
    case L_JALR: // _vuJALR ([OPS]:1620-1635): target taken before the link is written
    {
        const uint32_t bpc = uint32_t(vi_us(vu, Is)) * 8u;
        if (It)
        {
            if (vu.branch == 1)
                set_vi_us(vu, It, uint16_t((vu.branchpc + 8) / 8));
            else
                set_vi_us(vu, It, uint16_t((vu.r.VI[REG_TPC][0] + 8) / 8));
        }
        vu_set_branch(vu, bpc);
        return;
    }
    case L_MFP: // _vuMFP ([OPS]:1637-1646): the visible P register, bit-exact
    {
        if (Ft == 0) return;
        const uint32_t p = vu.r.VI[REG_P][0];
        if (f_X(c)) set_vf_bits(vu, Ft, 0, p);
        if (f_Y(c)) set_vf_bits(vu, Ft, 1, p);
        if (f_Z(c)) set_vf_bits(vu, Ft, 2, p);
        if (f_W(c)) set_vf_bits(vu, Ft, 3, p);
        return;
    }
    case L_XITOP: // _vuXITOP ([OPS]:1807-1816): 16-bit truncation of VIF ITOP, both VUs
        if (It == 0) return;
        if (vu.microvu_xtop_backup) vu_backup_vi(vu, It);
        set_vi_us(vu, It, uint16_t(vu.microvu_xtop_backup ? (vu.vif_itop & (vu.idx ? 0x3FFu : 0xFFu)) : vu.vif_itop));
        return;
    case L_XTOP: // _vuXTOP ([OPS]:1930-1939); on VU0 the handler is empty (VU0MI_XTOP, [OPS]:3046)
        if (vu.idx == 0) return;
        if (It == 0) return;
        if (vu.microvu_xtop_backup) vu_backup_vi(vu, It);
        set_vi_us(vu, It, uint16_t(vu.vif_top));
        return;
    case L_XGKICK: // _vuXGKICK ([OPS]:1909-1928); empty on VU0 (VU0MI_XGKICK, [OPS]:3045)
    {
        if (vu.idx == 0) return;
        if (vu.xgkickenable)
        {
            // "_vuXGKICKTransfer(0, true)": the pending packet is sent in full first. The
            // transfer is not modelled; only that it happened.
            vu.xgkick_flushes++;
        }
        const uint32_t addr = vu_xgkick_addr(vi_us(vu, Is));
        vu.xgkickenable = 1;
        vu.xgkickaddr = addr;
        vu.xgkickdiff = 0x4000 - addr;
        vu.xgkicksizeremaining = 0;
        vu.xgkickendpacket = 0;
        vu.xgkicklastcycle = vu.cycle;
        vu.xgkickcyclecount = 1;
        return;
    }
    case L_UNKNOWN:
        vu.unknown_ops++;
        return;
    }
}

// ---- the minimal upper set (only to drive the flag pipelines) ---------------------------------
enum UpperOp : uint32_t { U_UNKNOWN = 0, U_NOP, U_ADD, U_SUB, U_CLIP };

inline UpperOp vu_decode_upper(uint32_t c)
{
    switch (c & 0x3F)
    {
    case 0x28: return U_ADD;
    case 0x2C: return U_SUB;
    case 0x3F: // UPPER_FD_11 ([OPS]:3738-3747)
        switch ((c >> 6) & 0x1F)
        {
        case 0x07: return U_CLIP;
        case 0x0B: return U_NOP;
        default: return U_UNKNOWN;
        }
    default: return U_UNKNOWN;
    }
}

inline RegsNum vu_regs_upper(uint32_t c)
{
    RegsNum n;
    switch (vu_decode_upper(c))
    {
    case U_ADD: case U_SUB: // VUREGS_FDFSFT ([OPS]:1967-1978)
        n.pipe = VUPIPE_FMAC;
        n.VFwrite = uint8_t(f_Fd(c)); n.VFwxyzw = uint8_t(f_XYZW(c));
        n.VFread0 = uint8_t(f_Fs(c)); n.VFr0xyzw = uint8_t(f_XYZW(c));
        n.VFread1 = uint8_t(f_Ft(c)); n.VFr1xyzw = uint8_t(f_XYZW(c));
        break;
    case U_CLIP: // _vuRegsCLIP ([OPS]:2310-2320)
        n.pipe = VUPIPE_FMAC;
        n.VFread0 = uint8_t(f_Fs(c)); n.VFr0xyzw = 0xE;
        n.VFread1 = uint8_t(f_Ft(c)); n.VFr1xyzw = 0x1;
        n.VIwrite = 1u << REG_CLIP_FLAG;
        n.VIread = 1u << REG_CLIP_FLAG;
        break;
    case U_NOP: // _vuRegsNOP ([OPS]:2291-2299)
    case U_UNKNOWN:
        break;
    }
    return n;
}

// vuDouble ([OPS]:440-461), on bits: denormals read as signed zero; exponent 255 reads as
// +-FLT_MAX when the overflow clamp is on.
inline uint32_t vu_double_bits(const Vu& vu, uint32_t f)
{
    switch (f & 0x7F800000u)
    {
    case 0x0:
        return f & 0x80000000u;
    case 0x7F800000u:
        if (vu.vu_overflow)
            return (f & 0x80000000u) | 0x7F7FFFFFu;
        break;
    }
    return f;
}

// VU_MAC_UPDATE ([FLG]:15-47): shift 3/2/1/0 = x/y/z/w. Returns the bits to store.
// MAC register layout Ox Oy Oz Ow Ux Uy Uz Uw Sx Sy Sz Sw Zx Zy Zz Zw: [TEK] "MAC Flags".
inline uint32_t vu_mac_update(Vu& vu, int shift, uint32_t v)
{
    const uint32_t exp = (v >> 23) & 0xFF;
    const uint32_t s = v & 0x80000000u;
    if (s)
        vu.macflag |= 0x0010u << shift;
    else
        vu.macflag &= ~(0x0010u << shift);
    if ((v & 0x7FFFFFFFu) == 0) // "f == 0"
    {
        vu.macflag = (vu.macflag & ~(0x1100u << shift)) | (0x0001u << shift);
        return v;
    }
    switch (exp)
    {
    case 0:
        vu.macflag = (vu.macflag & ~(0x1000u << shift)) | (0x0101u << shift);
        return s;
    case 255:
        vu.macflag = (vu.macflag & ~(0x0101u << shift)) | (0x1000u << shift);
        if (vu.vu_overflow)
            return s | 0x7F7FFFFFu;
        return v;
    default:
        vu.macflag = vu.macflag & ~(0x1101u << shift);
        return v;
    }
}
// VU_MACx_CLEAR.. ([FLG]:69-87)
inline void vu_mac_clear(Vu& vu, int shift) { vu.macflag &= ~(0x1111u << shift); }
// VU_STAT_UPDATE ([FLG]:89-97)
inline void vu_stat_update(Vu& vu)
{
    uint32_t newflag = 0;
    if (vu.macflag & 0x000F) newflag = 0x1;
    if (vu.macflag & 0x00F0) newflag |= 0x2;
    if (vu.macflag & 0x0F00) newflag |= 0x4;
    if (vu.macflag & 0xF000) newflag |= 0x8;
    vu.statusflag = newflag;
}

// _vuOpADD / _vuOpSUB on bits ([OPS]:552-555, 603-606). The float add happens here with no
// float crossing a function boundary.
inline uint32_t vu_addsub_bits(const Vu& vu, uint32_t fs, uint32_t ft, bool sub)
{
    const uint32_t a = vu_double_bits(vu, fs), b = vu_double_bits(vu, ft);
    float fa, fb;
    memcpy(&fa, &a, 4);
    memcpy(&fb, &b, 4);
    const float fr = sub ? fa - fb : fa + fb;
    uint32_t r;
    memcpy(&r, &fr, 4);
    return r;
}

inline void vu_exec_upper(Vu& vu)
{
    const uint32_t c = vu.code;
    const uint32_t Ft = f_Ft(c), Fs = f_Fs(c), Fd = f_Fd(c);
    switch (vu_decode_upper(c))
    {
    case U_NOP: // _vuNOP ([OPS]:872-874)
        return;
    case U_ADD: // _vuADD ([OPS]:557-560) via applyBinaryMACOp ([OPS]:529-538)
    case U_SUB: // _vuSUB ([OPS]:608-611)
    {
        const bool sub = vu_decode_upper(c) == U_SUB;
        for (uint32_t j = 0; j < 4; j++)
        {
            const int shift = 3 - int(j);
            if ((c >> (24 - j)) & 1)
            {
                const uint32_t r = vu_mac_update(vu, shift, vu_addsub_bits(vu, vf_bits(vu, Fs, j), vf_bits(vu, Ft, j), sub));
                if (Fd != 0) // _getDst: fd == 0 writes a scratch vector ([OPS]:519-527)
                    set_vf_bits(vu, Fd, j, r);
            }
            else
                vu_mac_clear(vu, shift);
        }
        vu_stat_update(vu);
        return;
    }
    case U_CLIP: // _vuCLIP ([OPS]:909-926). Flag layout -z +z -y +y -x +x: [TEK] "Clip Flags".
    {
        int32_t value = int32_t(vf_bits(vu, Ft, 3));
        value = (value & 0x7F800000) ? (value & 0x7FFFFFFF) : 0x007FFFFF;
        const uint32_t neg = 0x80000000u;
        vu.clipflag <<= 6;
        if (int32_t(vf_bits(vu, Fs, 0)) > value) vu.clipflag |= 0x01;
        if (int32_t(vf_bits(vu, Fs, 0) ^ neg) > value) vu.clipflag |= 0x02;
        if (int32_t(vf_bits(vu, Fs, 1)) > value) vu.clipflag |= 0x04;
        if (int32_t(vf_bits(vu, Fs, 1) ^ neg) > value) vu.clipflag |= 0x08;
        if (int32_t(vf_bits(vu, Fs, 2)) > value) vu.clipflag |= 0x10;
        if (int32_t(vf_bits(vu, Fs, 2) ^ neg) > value) vu.clipflag |= 0x20;
        vu.clipflag &= 0xFFFFFF;
        return;
    }
    case U_UNKNOWN:
        vu.unknown_ops++;
        return;
    }
}

// ---- one instruction pair: vu1Exec + _vu1Exec ([INT1]:212-215, 32-210) ------------------------
// VU0's loop ([INT0]) is the same for everything modelled here: its extra M-bit handling and the
// D/T bits are not modelled, and its "uregs.VIread & (1 << REG_CLIP_FLAG)" test ([INT0]:119)
// selects the same instruction as VU1's "uregs.VIwrite & ..." ([INT1]:123) because CLIP is the
// only upper op with either bit and it has both ([OPS]:2318-2319).
inline void vu_step(Vu& vu)
{
    const uint32_t progmask = (vu.idx == 1) ? (kVu1ProgSize - 1) : (kVu0ProgSize - 1);
    vu.r.VI[REG_TPC][0] &= progmask; // InterpVU1::Step ([INT1]:255); vu0Exec ([INT0]:201)
    vu.cycle++;                      // vu1Exec ([INT1]:214)
    vu.steps++;

    const uint32_t pc = vu.r.VI[REG_TPC][0];
    const uint32_t lo = rd32(vu.Micro + pc);     // ptr[0]
    const uint32_t up = rd32(vu.Micro + pc + 4); // ptr[1]
    vu.r.VI[REG_TPC][0] += 8;

    if (up & kUpperE) // [INT1]:41-44
        vu.ebit = 2;

    vu.code = up;
    const RegsNum uregs = vu_regs_upper(up);
    const uint64_t cyclesBeforeOp = vu.cycle - 1;
    vu_test_upper_stalls(vu, uregs);

    RegsNum lregs; // zero: "memset(&lregs, 0, sizeof(lregs))" for the I-bit case ([INT1]:86)
    if (up & kUpperI) // [INT1]:74-87: the lower word is data for the I register
    {
        vu_test_pipes(vu);
        if (vu.VIBackupCycles > 0)
        {
            const uint8_t el = uint8_t(vu.cycle - cyclesBeforeOp);
            vu.VIBackupCycles = uint8_t(vu.VIBackupCycles - (el < vu.VIBackupCycles ? el : vu.VIBackupCycles));
        }
        vu.code = up;
        vu_exec_upper(vu);
        vu.r.VI[REG_I][0] = lo;
    }
    else // [INT1]:88-162
    {
        uint32_t vfSave[4] = {}, vfCur[4] = {};
        uint32_t viSave = 0, viCur = 0;
        uint32_t vfreg = 0, vireg = 0;
        bool discard = false;

        vu.code = lo;
        lregs = vu_regs_lower(lo);
        vu_test_lower_stalls(vu, lregs);
        vu_test_pipes(vu);
        if (vu.VIBackupCycles > 0)
        {
            const uint8_t el = uint8_t(vu.cycle - cyclesBeforeOp);
            vu.VIBackupCycles = uint8_t(vu.VIBackupCycles - (el < vu.VIBackupCycles ? el : vu.VIBackupCycles));
        }

        if (uregs.VFwrite)
        {
            if (lregs.VFwrite == uregs.VFwrite)
                discard = true; // both halves write the same VF: the lower one is dropped
            if (lregs.VFread0 == uregs.VFwrite || lregs.VFread1 == uregs.VFwrite)
            {
                // the lower half reads the VF the upper half writes: it must see the old value
                for (uint32_t j = 0; j < 4; j++)
                    vfSave[j] = vf_bits(vu, uregs.VFwrite, j);
                vfreg = uregs.VFwrite;
            }
        }
        if (uregs.VIwrite & (1u << REG_CLIP_FLAG))
        {
            if (lregs.VIwrite & (1u << REG_CLIP_FLAG))
                discard = true;
            if (lregs.VIread & (1u << REG_CLIP_FLAG))
            {
                viSave = vu.r.VI[REG_CLIP_FLAG][0];
                vireg = REG_CLIP_FLAG;
            }
        }

        vu.code = up;
        vu_exec_upper(vu);

        if (!discard)
        {
            if (vfreg)
                for (uint32_t j = 0; j < 4; j++)
                {
                    vfCur[j] = vf_bits(vu, vfreg, j);
                    set_vf_bits(vu, vfreg, j, vfSave[j]);
                }
            if (vireg)
            {
                viCur = vu.r.VI[vireg][0];
                vu.r.VI[vireg][0] = viSave;
            }
            vu.code = lo;
            vu_exec_lower(vu);
            if (vfreg)
                for (uint32_t j = 0; j < 4; j++)
                    set_vf_bits(vu, vfreg, j, vfCur[j]);
            if (vireg)
                vu.r.VI[vireg][0] = viCur;
        }
    }

    if (uregs.pipe == VUPIPE_FMAC || lregs.pipe == VUPIPE_FMAC) // [INT1]:165-167
        vu_clear_fmac(vu);
    vu_add_upper_stalls(vu, uregs);
    vu_add_lower_stalls(vu, lregs);

    if (vu.branch > 0) // [INT1]:172-187: the pair after the branch is the delay slot
    {
        if (vu.branch-- == 1)
        {
            vu.r.VI[REG_TPC][0] = vu.branchpc;
            if (vu.takedelaybranch)
            {
                vu.branch = 1;
                vu.branchpc = vu.delaybranchpc;
                vu.takedelaybranch = false;
            }
        }
    }

    if (vu.ebit > 0) // [INT1]:189-207: the pair after the E-bit pair still executes
    {
        if (vu.ebit-- == 1)
        {
            vu.VIBackupCycles = 0;
            vu_flush_all(vu);
            vu.running = false; // "VU0.VI[REG_VPU_STAT].UL &= ~0x100"
            if (vu.xgkickenable) // "_vuXGKICKTransfer(0, true)": pending packet sent in full
            {
                vu.xgkick_flushes++;
                vu.xgkickenable = 0;
            }
        }
    }

    if (uregs.pipe == VUPIPE_FMAC || lregs.pipe == VUPIPE_FMAC) // [INT1]:209-210
        vu.fmacwritepos = (vu.fmacwritepos + 1) & 3;
}

// InterpVU1::Execute ([INT1]:259-279): run until the program ends (E bit) or max_steps pairs.
// Returns the number of pairs executed. `pc` is a byte address.
inline uint32_t vu_run(Vu& vu, uint32_t pc, uint32_t max_steps)
{
    vu.r.VI[REG_TPC][0] = pc;
    vu.running = true;
    uint32_t n = 0;
    while (vu.running && n < max_steps)
    {
        vu_step(vu);
        n++;
    }
    // "if (!(VPU_STAT & 0x100)) { if (VU1.branch == 1) { TPC = branchpc; branch = 0; } break; }":
    // a branch in the E-bit delay slot still redirects TPC, but its own delay slot never runs.
    if (!vu.running && vu.branch == 1)
    {
        vu.r.VI[REG_TPC][0] = vu.branchpc;
        vu.branch = 0;
    }
    return n;
}

} // namespace intctrl
} // namespace vumath
