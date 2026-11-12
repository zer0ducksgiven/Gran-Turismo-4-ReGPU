// test_vu_intctrl.cpp - unit tests for src/vumath/vu_intctrl.h (VU integer / memory / flag /
// control-flow reference model).
//
// Every expected value below is derived by hand from the semantics cited next to it:
//   [OPS] ref_src/pcsx2/pcsx2/VUops.cpp            [INT1] ref_src/pcsx2/pcsx2/VU1microInterp.cpp
//   [FLG] ref_src/pcsx2/pcsx2/VUflags.cpp          [MVU]  ref_src/pcsx2/pcsx2/x86/microVU_*.inl
//   [TEK] ref_src/ps2tek/ps2tek.html, "Vector Unit (VU)"
// Instruction WORDS are assembled with the encoders in namespace enc; the field layout and the
// opcode numbers are PCSX2's dispatch tables ([OPS]:3607-3766, tabulated at the top of
// vu_intctrl.h), with field positions from [OPS]:13-31.
//
// Nothing here is a "known hardware value": where behaviour is a PCSX2 interpreter artefact that
// microVU (the other PCSX2 backend) treats differently, the test is labelled DOCUMENTED.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../../src/vumath/vu_intctrl.h"

using namespace vumath::intctrl;

static_assert(sizeof(float) == 4, "float must be 32-bit");
static_assert(sizeof(uint32_t) == 4 && sizeof(int32_t) == 4 && sizeof(int16_t) == 2, "fixed widths");

// ---- tiny test framework ---------------------------------------------------------------------
static int g_checks = 0, g_fail = 0, g_tests = 0;
static const char* g_cur = "";
struct TestReg
{
    const char* name;
    void (*fn)();
};
static std::vector<TestReg>& registry()
{
    static std::vector<TestReg> r;
    return r;
}
struct Registrar
{
    Registrar(const char* n, void (*f)()) { registry().push_back({n, f}); }
};
#define TEST(nm)                                  \
    static void nm();                             \
    static Registrar reg_##nm(#nm, nm);           \
    static void nm()

static void check_eq(uint64_t got, uint64_t want, const char* expr, int line)
{
    g_checks++;
    if (got != want)
    {
        g_fail++;
        printf("FAIL %s:%d  %s  got 0x%llx want 0x%llx   (test %s)\n", "test_vu_intctrl.cpp", line, expr,
               (unsigned long long)got, (unsigned long long)want, g_cur);
    }
}
#define CHECK_EQ(a, b) check_eq((uint64_t)(a), (uint64_t)(b), #a " == " #b, __LINE__)
#define CHECK(c) check_eq((c) ? 1 : 0, 1, #c, __LINE__)

// ---- instruction encoders --------------------------------------------------------------------
namespace enc
{
constexpr uint32_t X = 8, Y = 4, Z = 2, W = 1, XYZW = 15; // dest mask, bit3 = x ... bit0 = w
constexpr uint32_t LOWER_NOP = 0x8000033Cu;              // MOVE vf0,vf0: LowerOP, T3_00[0C] ([OPS]:3607-3649)
constexpr uint32_t UPPER_NOP = 0x000002FFu;              // UPPER_FD_11[0B] ([OPS]:3738-3747)
constexpr uint32_t LOP = 0x80000000u;                    // lower opcode 0x40 in bits 31..25
inline uint32_t rr(uint32_t d, uint32_t s, uint32_t t, uint32_t fn) { return LOP | (t << 16) | (s << 11) | (d << 6) | fn; }
inline uint32_t IADD(uint32_t id, uint32_t is, uint32_t it) { return rr(id, is, it, 0x30); }
inline uint32_t ISUB(uint32_t id, uint32_t is, uint32_t it) { return rr(id, is, it, 0x31); }
inline uint32_t IAND(uint32_t id, uint32_t is, uint32_t it) { return rr(id, is, it, 0x34); }
inline uint32_t IOR(uint32_t id, uint32_t is, uint32_t it) { return rr(id, is, it, 0x35); }
inline uint32_t IADDI(uint32_t it, uint32_t is, int32_t imm5) { return LOP | (it << 16) | (is << 11) | ((uint32_t(imm5) & 0x1F) << 6) | 0x32; }
inline uint32_t i15(uint32_t op, uint32_t it, uint32_t is, uint32_t imm)
{
    return (op << 25) | (((imm >> 11) & 0xF) << 21) | (it << 16) | (is << 11) | (imm & 0x7FF);
}
inline uint32_t IADDIU(uint32_t it, uint32_t is, uint32_t imm15) { return i15(0x08, it, is, imm15); }
inline uint32_t ISUBIU(uint32_t it, uint32_t is, uint32_t imm15) { return i15(0x09, it, is, imm15); }
inline uint32_t t3(uint32_t fn, uint32_t idx, uint32_t m, uint32_t hi, uint32_t lo)
{
    return LOP | (m << 21) | (hi << 16) | (lo << 11) | (idx << 6) | fn;
}
inline uint32_t MFIR(uint32_t m, uint32_t ft, uint32_t is) { return t3(0x3D, 0x0F, m, ft, is); }
inline uint32_t MTIR(uint32_t fsf, uint32_t it, uint32_t fs) { return LOP | (fsf << 21) | (it << 16) | (fs << 11) | (0x0F << 6) | 0x3C; }
inline uint32_t LQI(uint32_t m, uint32_t ft, uint32_t is) { return t3(0x3C, 0x0D, m, ft, is); }
inline uint32_t SQI(uint32_t m, uint32_t fs, uint32_t it) { return t3(0x3D, 0x0D, m, it, fs); }
inline uint32_t LQD(uint32_t m, uint32_t ft, uint32_t is) { return t3(0x3E, 0x0D, m, ft, is); }
inline uint32_t SQD(uint32_t m, uint32_t fs, uint32_t it) { return t3(0x3F, 0x0D, m, it, fs); }
inline uint32_t ILWR(uint32_t m, uint32_t it, uint32_t is) { return t3(0x3E, 0x0F, m, it, is); }
inline uint32_t ISWR(uint32_t m, uint32_t it, uint32_t is) { return t3(0x3F, 0x0F, m, it, is); }
inline uint32_t MFP(uint32_t m, uint32_t ft) { return t3(0x3C, 0x19, m, ft, 0); }
inline uint32_t XTOP(uint32_t it) { return t3(0x3C, 0x1A, 0, it, 0); }
inline uint32_t XITOP(uint32_t it) { return t3(0x3D, 0x1A, 0, it, 0); }
inline uint32_t XGKICK(uint32_t is) { return t3(0x3C, 0x1B, 0, 0, is); }
inline uint32_t MOVE(uint32_t m, uint32_t ft, uint32_t fs) { return t3(0x3C, 0x0C, m, ft, fs); }
inline uint32_t mem(uint32_t op, uint32_t m, uint32_t a, uint32_t b, int32_t imm11)
{
    return (op << 25) | (m << 21) | (a << 16) | (b << 11) | (uint32_t(imm11) & 0x7FF);
}
inline uint32_t LQ(uint32_t m, uint32_t ft, uint32_t is, int32_t imm) { return mem(0x00, m, ft, is, imm); }
inline uint32_t SQ(uint32_t m, uint32_t fs, uint32_t it, int32_t imm) { return mem(0x01, m, it, fs, imm); }
inline uint32_t ILW(uint32_t m, uint32_t it, uint32_t is, int32_t imm) { return mem(0x04, m, it, is, imm); }
inline uint32_t ISW(uint32_t m, uint32_t it, uint32_t is, int32_t imm) { return mem(0x05, m, it, is, imm); }
inline uint32_t fs12(uint32_t op, uint32_t it, uint32_t imm12)
{
    return (op << 25) | (((imm12 >> 11) & 1) << 21) | (it << 16) | (imm12 & 0x7FF);
}
inline uint32_t FCEQ(uint32_t imm24) { return (0x10u << 25) | (imm24 & 0xFFFFFF); }
inline uint32_t FCSET(uint32_t imm24) { return (0x11u << 25) | (imm24 & 0xFFFFFF); }
inline uint32_t FCAND(uint32_t imm24) { return (0x12u << 25) | (imm24 & 0xFFFFFF); }
inline uint32_t FCOR(uint32_t imm24) { return (0x13u << 25) | (imm24 & 0xFFFFFF); }
inline uint32_t FSEQ(uint32_t it, uint32_t imm12) { return fs12(0x14, it, imm12); }
inline uint32_t FSSET(uint32_t imm12) { return fs12(0x15, 0, imm12); }
inline uint32_t FSAND(uint32_t it, uint32_t imm12) { return fs12(0x16, it, imm12); }
inline uint32_t FSOR(uint32_t it, uint32_t imm12) { return fs12(0x17, it, imm12); }
inline uint32_t fm(uint32_t op, uint32_t it, uint32_t is) { return (op << 25) | (it << 16) | (is << 11); }
inline uint32_t FMEQ(uint32_t it, uint32_t is) { return fm(0x18, it, is); }
inline uint32_t FMAND(uint32_t it, uint32_t is) { return fm(0x1A, it, is); }
inline uint32_t FMOR(uint32_t it, uint32_t is) { return fm(0x1B, it, is); }
inline uint32_t FCGET(uint32_t it) { return fm(0x1C, it, 0); }
inline uint32_t B(int32_t imm) { return (0x20u << 25) | (uint32_t(imm) & 0x7FF); }
inline uint32_t BAL(uint32_t it, int32_t imm) { return (0x21u << 25) | (it << 16) | (uint32_t(imm) & 0x7FF); }
inline uint32_t JR(uint32_t is) { return (0x24u << 25) | (is << 11); }
inline uint32_t JALR(uint32_t it, uint32_t is) { return (0x25u << 25) | (it << 16) | (is << 11); }
inline uint32_t br2(uint32_t op, uint32_t it, uint32_t is, int32_t imm) { return (op << 25) | (it << 16) | (is << 11) | (uint32_t(imm) & 0x7FF); }
inline uint32_t IBEQ(uint32_t it, uint32_t is, int32_t imm) { return br2(0x28, it, is, imm); }
inline uint32_t IBNE(uint32_t it, uint32_t is, int32_t imm) { return br2(0x29, it, is, imm); }
inline uint32_t IBLTZ(uint32_t is, int32_t imm) { return br2(0x2C, 0, is, imm); }
inline uint32_t IBGTZ(uint32_t is, int32_t imm) { return br2(0x2D, 0, is, imm); }
inline uint32_t IBLEZ(uint32_t is, int32_t imm) { return br2(0x2E, 0, is, imm); }
inline uint32_t IBGEZ(uint32_t is, int32_t imm) { return br2(0x2F, 0, is, imm); }
// upper: ADD = UPPER_OPCODE[0x28], dest in 24..21, ft 20..16, fs 15..11, fd 10..6 ([OPS]:3749-3766)
inline uint32_t ADD(uint32_t m, uint32_t fd, uint32_t fs, uint32_t ft) { return (m << 21) | (ft << 16) | (fs << 11) | (fd << 6) | 0x28; }
// CLIPw.xyz: UPPER_FD_11[07] ([OPS]:3738-3747); dest bits are not decoded by _vuCLIP ([OPS]:909-926)
inline uint32_t CLIP(uint32_t fs, uint32_t ft) { return (0xEu << 21) | (ft << 16) | (fs << 11) | (0x07 << 6) | 0x3F; }
} // namespace enc
using namespace enc;

// ---- fixtures --------------------------------------------------------------------------------
constexpr uint32_t F1 = 0x3F800000u, FM1 = 0xBF800000u, F2 = 0x40000000u, FM2 = 0xC0000000u;
constexpr uint32_t FMAX = 0x7F7FFFFFu;

static Vu g_vu[3];
static Vu& fresh(uint32_t idx, uint32_t slot = 0)
{
    Vu& v = g_vu[slot];
    vu_reset(v, idx);
    return v;
}
static void put(Vu& v, uint32_t pair, uint32_t lo, uint32_t up)
{
    wr32(v.Micro + pair * 8, lo);
    wr32(v.Micro + pair * 8 + 4, up);
}
static void nop_fill(Vu& v, uint32_t pairs)
{
    for (uint32_t i = 0; i < pairs; i++)
        put(v, i, LOWER_NOP, UPPER_NOP);
}
static Vu& prog(uint32_t idx = 1)
{
    Vu& v = fresh(idx);
    nop_fill(v, 64);
    return v;
}
static void put_end(Vu& v, uint32_t pair, uint32_t lo = LOWER_NOP) { put(v, pair, lo, UPPER_NOP | kUpperE); }
static uint32_t run(Vu& v, uint32_t max = 500) { return vu_run(v, 0, max); }
static void vi(Vu& v, uint32_t n, uint32_t val) { v.r.VI[n][0] = val; }
static uint32_t vi(const Vu& v, uint32_t n) { return v.r.VI[n][0]; }
static void qw(Vu& v, uint32_t addr, uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    wr32(v.Mem + addr + 0, x);
    wr32(v.Mem + addr + 4, y);
    wr32(v.Mem + addr + 8, z);
    wr32(v.Mem + addr + 12, w);
}
static void exec(Vu& v, uint32_t lo)
{
    v.code = lo;
    vu_exec_lower(v);
}
static bool vf_is(const Vu& v, uint32_t r, uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    return vf_bits(v, r, 0) == x && vf_bits(v, r, 1) == y && vf_bits(v, r, 2) == z && vf_bits(v, r, 3) == w;
}
static bool mem_is(Vu& v, uint32_t addr, uint32_t x, uint32_t y, uint32_t z, uint32_t w)
{
    return rd32(v.Mem + addr) == x && rd32(v.Mem + addr + 4) == y && rd32(v.Mem + addr + 8) == z && rd32(v.Mem + addr + 12) == w;
}

// ================================================================================================
// 1. Integer ALU ([OPS]:1014-1084). All results are the low 16 bits; vi00 is hardwired 0 ([TEK] VU Registers)
// ================================================================================================
TEST(iadd_basic) { Vu& v = fresh(1); vi(v,2,100); vi(v,3,23); exec(v, IADD(1,2,3)); CHECK_EQ(vi(v,1), 123); }
TEST(iadd_wraps_16bit)
{
    Vu& v = fresh(1);
    vi(v, 2, 0x7FFF); vi(v, 3, 1); exec(v, IADD(1, 2, 3)); CHECK_EQ(vi_us(v, 1), 0x8000); // SS[0] sum truncated to 16 bits
    vi(v, 2, 0xFFFF); vi(v, 3, 1); exec(v, IADD(4, 2, 3)); CHECK_EQ(vi_us(v, 4), 0);
}
TEST(iadd_vi0_dest_ignored) { Vu& v = fresh(1); vi(v,2,5); vi(v,3,6); exec(v, IADD(0,2,3)); CHECK_EQ(vi(v,0), 0); } // [OPS]:1038 "_Id_ == 0 return"
TEST(iadd_reads_vi0_as_zero) { Vu& v = fresh(1); vi(v,2,77); exec(v, IADD(1,2,0)); CHECK_EQ(vi(v,1), 77); exec(v, IADD(4,0,0)); CHECK_EQ(vi(v,4), 0); }
TEST(iadd_upper_half_of_vi_preserved) { Vu& v = fresh(1); vi(v,1,0xABCD0000u); vi(v,2,1); vi(v,3,2); exec(v, IADD(1,2,3)); CHECK_EQ(vi(v,1), 0xABCD0003u); } // .SS[0] write touches 16 bits ([VUH] VU.h:62-71)
TEST(isub_basic_and_wrap)
{
    Vu& v = fresh(1);
    vi(v, 2, 10); vi(v, 3, 3); exec(v, ISUB(1, 2, 3)); CHECK_EQ(vi_us(v, 1), 7);
    vi(v, 2, 0); vi(v, 3, 1); exec(v, ISUB(4, 2, 3)); CHECK_EQ(vi_us(v, 4), 0xFFFF);
    vi(v, 2, 0x8000); vi(v, 3, 1); exec(v, ISUB(5, 2, 3)); CHECK_EQ(vi_us(v, 5), 0x7FFF);
}
TEST(isub_vi0_dest_ignored) { Vu& v = fresh(1); vi(v,2,9); exec(v, ISUB(0,2,0)); CHECK_EQ(vi(v,0), 0); }
TEST(iaddi_positive_imm) { Vu& v = fresh(1); vi(v,2,10); exec(v, IADDI(1,2,15)); CHECK_EQ(vi_us(v,1), 25); } // imm5 = bits 10..6, 0xF max positive ([OPS]:1016-1017)
TEST(iaddi_negative_imm)
{
    Vu& v = fresh(1);
    vi(v, 2, 20); exec(v, IADDI(1, 2, -16)); CHECK_EQ(vi_us(v, 1), 4);  // 0x10 -> 0xFFF0 = -16 ([OPS]:1017)
    vi(v, 2, 0); exec(v, IADDI(3, 2, -1)); CHECK_EQ(vi_us(v, 3), 0xFFFF); // 0x1F -> -1
}
TEST(iaddi_vi0_dest_ignored) { Vu& v = fresh(1); exec(v, IADDI(0,0,7)); CHECK_EQ(vi(v,0), 0); }
TEST(iaddiu_15bit_imm)
{
    Vu& v = fresh(1);
    vi(v, 2, 1); exec(v, IADDIU(1, 2, 0x7FFF)); CHECK_EQ(vi_us(v, 1), 0x8000); // imm15 = (code>>10)&0x7800 | code&0x7FF ([OPS]:1033)
    vi(v, 2, 0); exec(v, IADDIU(3, 2, 0x0800)); CHECK_EQ(vi_us(v, 3), 0x0800); // bit 21 of the word = imm bit 11
    vi(v, 2, 0); exec(v, IADDIU(4, 2, 0x0123)); CHECK_EQ(vi_us(v, 4), 0x0123);
}
TEST(iaddiu_wraps) { Vu& v = fresh(1); vi(v,2,0x7FFF); exec(v, IADDIU(1,2,0x7FFF)); CHECK_EQ(vi_us(v,1), 0xFFFE); }
TEST(iaddiu_immediate_is_unsigned) { Vu& v = fresh(1); vi(v,2,0); exec(v, IADDIU(1,2,0x4000)); CHECK_EQ(vi_us(v,1), 0x4000); } // no sign extension of imm15
TEST(iaddiu_vi0_dest_ignored) { Vu& v = fresh(1); exec(v, IADDIU(0,0,5)); CHECK_EQ(vi(v,0), 0); }
TEST(isubiu_basic_and_wrap)
{
    Vu& v = fresh(1);
    vi(v, 2, 100); exec(v, ISUBIU(1, 2, 7)); CHECK_EQ(vi_us(v, 1), 93);
    vi(v, 2, 5); exec(v, ISUBIU(3, 2, 7)); CHECK_EQ(vi_us(v, 3), 0xFFFE); // [OPS]:1083
    vi(v, 2, 0); exec(v, ISUBIU(4, 2, 0x7FFF)); CHECK_EQ(vi_us(v, 4), 0x8001);
}
TEST(isubiu_vi0_dest_ignored) { Vu& v = fresh(1); exec(v, ISUBIU(0,0,5)); CHECK_EQ(vi(v,0), 0); }
TEST(iand_basic) { Vu& v = fresh(1); vi(v,2,0xF0F0); vi(v,3,0x0FF0); exec(v, IAND(1,2,3)); CHECK_EQ(vi_us(v,1), 0x00F0); }
TEST(ior_basic) { Vu& v = fresh(1); vi(v,2,0xF0F0); vi(v,3,0x0F00); exec(v, IOR(1,2,3)); CHECK_EQ(vi_us(v,1), 0xFFF0); }
TEST(iand_ior_vi0)
{
    Vu& v = fresh(1);
    vi(v, 2, 0x1234); exec(v, IAND(1, 2, 0)); CHECK_EQ(vi_us(v, 1), 0);       // vi0 reads as 0
    exec(v, IOR(3, 2, 0)); CHECK_EQ(vi_us(v, 3), 0x1234);
    exec(v, IAND(0, 2, 2)); exec(v, IOR(0, 2, 2)); CHECK_EQ(vi(v, 0), 0);      // dest vi0 ignored ([OPS]:1049, 1059)
}
TEST(iand_ior_use_only_low16)
{
    Vu& v = fresh(1);
    vi(v, 2, 0xFFFF1234u); vi(v, 3, 0xFFFF00FFu);
    exec(v, IAND(1, 2, 3)); CHECK_EQ(vi_us(v, 1), 0x0034);
    exec(v, IOR(4, 2, 3)); CHECK_EQ(vi_us(v, 4), 0x12FF);
}
TEST(mfir_sign_extends_not_converts)
{
    Vu& v = fresh(1);
    vi(v, 2, 0x8000); exec(v, MFIR(XYZW, 1, 2));
    CHECK(vf_is(v, 1, 0xFFFF8000u, 0xFFFF8000u, 0xFFFF8000u, 0xFFFF8000u)); // (s32)SS[0] into SL ([OPS]:1103); not an int->float conversion
    vi(v, 2, 0x7FFF); exec(v, MFIR(XYZW, 3, 2));
    CHECK(vf_is(v, 3, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF));
}
TEST(mfir_dest_mask)
{
    Vu& v = fresh(1);
    set_vf_bits4(v, 4, 1, 2, 3, 4); vi(v, 2, 9);
    exec(v, MFIR(Y | W, 4, 2)); CHECK(vf_is(v, 4, 1, 9, 3, 9));
    exec(v, MFIR(X, 4, 0)); CHECK(vf_is(v, 4, 0, 9, 3, 9)); // vi0 = 0
}
TEST(mfir_ft0_ignored) { Vu& v = fresh(1); vi(v,2,5); exec(v, MFIR(XYZW,0,2)); CHECK(vf_is(v,0,0,0,0,F1)); } // [OPS]:1099 and vf0=(0,0,0,1) ([TEK])
TEST(mtir_selects_field_low16)
{
    Vu& v = fresh(1);
    set_vf_bits4(v, 5, 0x11112221u, 0x33334442u, 0x55556663u, 0x77778884u);
    exec(v, MTIR(0, 1, 5)); CHECK_EQ(vi_us(v, 1), 0x2221);
    exec(v, MTIR(1, 1, 5)); CHECK_EQ(vi_us(v, 1), 0x4442);
    exec(v, MTIR(2, 1, 5)); CHECK_EQ(vi_us(v, 1), 0x6663);
    exec(v, MTIR(3, 1, 5)); CHECK_EQ(vi_us(v, 1), 0x8884); // US[0] = low half of F[fsf] ([OPS]:1115)
}
TEST(mtir_vi0_dest_ignored) { Vu& v = fresh(1); set_vf_bits4(v,5,7,7,7,7); exec(v, MTIR(0,0,5)); CHECK_EQ(vi(v,0), 0); }

// ================================================================================================
// 2. Memory: LQ/SQ/ILW/ISW and the I/D variants. addr = (vi + imm)*16 as u16, then GET_VU_MEM wrap.
// ================================================================================================
TEST(lq_full_vector)
{
    Vu& v = fresh(1); qw(v, 0x20, 1, 2, 3, 4); vi(v, 2, 2);
    exec(v, LQ(XYZW, 1, 2, 0)); CHECK(vf_is(v, 1, 1, 2, 3, 4));
}
TEST(lq_each_dest_field_alone)
{
    Vu& v = fresh(1); qw(v, 0, 0xA, 0xB, 0xC, 0xD);
    const uint32_t m[4] = {X, Y, Z, W};
    for (int k = 0; k < 4; k++)
    {
        set_vf_bits4(v, 1, 0x91, 0x92, 0x93, 0x94);
        exec(v, LQ(m[k], 1, 0, 0));
        for (int f = 0; f < 4; f++)
            CHECK_EQ(vf_bits(v, 1, f), f == k ? 0xAu + f : 0x91u + f); // [OPS]:1154-1157 dest mask X=bit24 .. W=bit21
    }
}
TEST(lq_imm_added_to_base) { Vu& v = fresh(1); qw(v,0x50,5,6,7,8); vi(v,2,3); exec(v, LQ(XYZW,1,2,2)); CHECK(vf_is(v,1,5,6,7,8)); } // (2+3)*16 = 0x50
TEST(lq_negative_imm_and_sign_of_base)
{
    Vu& v = fresh(1); qw(v, 0, 9, 9, 9, 9); vi(v, 2, 1);
    exec(v, LQ(XYZW, 1, 2, -1)); CHECK(vf_is(v, 1, 9, 9, 9, 9));    // imm11 0x7FF sign-extends to -1 ([OPS]:1150)
    qw(v, 0x3FF0, 7, 7, 7, 7); vi(v, 2, 0xFFFF);
    exec(v, LQ(XYZW, 2, 2, 0)); CHECK(vf_is(v, 2, 7, 7, 7, 7));      // base 0xFFFF = -1 (SS[0]) -> -16 -> u16 0xFFF0 -> &0x3FFF = 0x3FF0
}
TEST(lq_imm11_extremes)
{
    Vu& v = fresh(1); qw(v, 0x3FF0, 1, 1, 1, 1); qw(v, 0x3F0, 2, 2, 2, 2);
    exec(v, LQ(XYZW, 1, 0, -1)); CHECK(vf_is(v, 1, 1, 1, 1, 1));     // -1*16 = 0xFFF0 -> 0x3FF0
    exec(v, LQ(XYZW, 2, 0, 0x3F)); CHECK(vf_is(v, 2, 2, 2, 2, 2));    // 0x3F*16 = 0x3F0
    exec(v, LQ(XYZW, 3, 0, 0x3FF)); CHECK(vf_is(v, 3, 1, 1, 1, 1));    // max positive imm11 0x3FF -> 0x3FF0
}
TEST(lq_ft0_ignored) { Vu& v = fresh(1); qw(v,0,5,5,5,5); exec(v, LQ(XYZW,0,0,0)); CHECK(vf_is(v,0,0,0,0,F1)); }
TEST(lq_vu1_wraps_16k)
{
    Vu& v = fresh(1); qw(v, 0x10, 1, 2, 3, 4);
    vi(v, 2, 0x401); exec(v, LQ(XYZW, 1, 2, 0)); CHECK(vf_is(v, 1, 1, 2, 3, 4));  // 0x4010 & 0x3FFF
    vi(v, 2, 0x1001); exec(v, LQ(XYZW, 2, 2, 0)); CHECK(vf_is(v, 2, 1, 2, 3, 4)); // 0x10010 -> u16 0x0010
}
TEST(lq_vu0_wraps_4k)
{
    Vu& v = fresh(0); qw(v, 0x50, 1, 2, 3, 4);
    vi(v, 2, 0x105); exec(v, LQ(XYZW, 1, 2, 0)); CHECK(vf_is(v, 1, 1, 2, 3, 4));  // 0x1050 & 0xFFF ([OPS]:1141)
    vi(v, 2, 0x205); exec(v, LQ(XYZW, 2, 2, 0)); CHECK(vf_is(v, 2, 1, 2, 3, 4));  // 0x2050: bit 0x4000 clear -> wraps
}
TEST(lq_u16_address_truncation_matters)
{
    Vu& v = fresh(1); qw(v, 0, 3, 3, 3, 3); vi(v, 2, 0x1000);
    exec(v, LQ(XYZW, 1, 2, 0)); CHECK(vf_is(v, 1, 3, 3, 3, 3)); // 0x1000*16 = 0x10000 -> u16 0
}
TEST(sq_full_and_masked)
{
    Vu& v = fresh(1); set_vf_bits4(v, 1, 1, 2, 3, 4); vi(v, 2, 1);
    exec(v, SQ(XYZW, 1, 2, 1)); CHECK(mem_is(v, 0x20, 1, 2, 3, 4));
    qw(v, 0x40, 0xAA, 0xBB, 0xCC, 0xDD);
    exec(v, SQ(Y | Z, 1, 2, 3)); CHECK(mem_is(v, 0x40, 0xAA, 2, 3, 0xDD)); // unselected words untouched ([OPS]:1196-1199)
}
TEST(sq_base_is_it_source_is_fs)
{
    Vu& v = fresh(1); set_vf_bits4(v, 3, 7, 7, 7, 7); set_vf_bits4(v, 4, 8, 8, 8, 8); vi(v, 3, 1); vi(v, 4, 2);
    exec(v, SQ(XYZW, 3, 4, 0)); CHECK(mem_is(v, 0x20, 7, 7, 7, 7)); // base = vi4 (It), data = vf3 (Fs)
}
TEST(sq_negative_imm_wrap_vu1) { Vu& v = fresh(1); set_vf_bits4(v,1,1,2,3,4); exec(v, SQ(XYZW,1,0,-1)); CHECK(mem_is(v,0x3FF0,1,2,3,4)); }
TEST(sq_wrap_vu0)
{
    Vu& v = fresh(0); set_vf_bits4(v, 1, 1, 2, 3, 4); vi(v, 2, 0x100);
    exec(v, SQ(XYZW, 1, 2, 0)); CHECK(mem_is(v, 0, 1, 2, 3, 4)); // 0x1000 -> 0
    exec(v, SQ(XYZW, 1, 2, -1)); CHECK(mem_is(v, 0xFF0, 1, 2, 3, 4));
}
TEST(lqi_loads_then_increments)
{
    Vu& v = fresh(1); qw(v, 0x30, 1, 2, 3, 4); vi(v, 2, 3);
    exec(v, LQI(XYZW, 1, 2)); CHECK(vf_is(v, 1, 1, 2, 3, 4)); CHECK_EQ(vi_us(v, 2), 4); // [OPS]:1176-1190
}
TEST(lqi_is0_no_increment) { Vu& v = fresh(1); qw(v,0,4,4,4,4); exec(v, LQI(XYZW,1,0)); CHECK(vf_is(v,1,4,4,4,4)); CHECK_EQ(vi(v,0), 0); }
TEST(lqi_ft0_still_increments) { Vu& v = fresh(1); vi(v,2,3); exec(v, LQI(XYZW,0,2)); CHECK_EQ(vi_us(v,2), 4); CHECK(vf_is(v,0,0,0,0,F1)); }
TEST(lqi_increment_wraps_16bit) { Vu& v = fresh(1); vi(v,2,0xFFFF); exec(v, LQI(XYZW,1,2)); CHECK_EQ(vi_us(v,2), 0); }
TEST(lqd_decrements_then_loads)
{
    Vu& v = fresh(1); qw(v, 0x20, 1, 2, 3, 4); vi(v, 2, 3);
    exec(v, LQD(XYZW, 1, 2)); CHECK(vf_is(v, 1, 1, 2, 3, 4)); CHECK_EQ(vi_us(v, 2), 2); // [OPS]:1160-1174
}
TEST(lqd_is0_no_decrement) { Vu& v = fresh(1); qw(v,0,4,4,4,4); exec(v, LQD(XYZW,1,0)); CHECK_EQ(vi(v,0), 0); CHECK(vf_is(v,1,4,4,4,4)); }
TEST(lqd_ft0_still_decrements) { Vu& v = fresh(1); vi(v,2,3); exec(v, LQD(XYZW,0,2)); CHECK_EQ(vi_us(v,2), 2); }
TEST(lqd_decrement_wraps_and_address_wraps)
{
    Vu& v = fresh(1); qw(v, 0x3FF0, 6, 6, 6, 6); vi(v, 2, 0);
    exec(v, LQD(XYZW, 1, 2)); CHECK_EQ(vi_us(v, 2), 0xFFFF); // US[0]-- wraps; (0xFFFF*16)&0x3FFF = 0x3FF0
    CHECK(vf_is(v, 1, 6, 6, 6, 6));
}
TEST(lqi_lqd_dest_mask) { Vu& v = fresh(1); qw(v,0x10,1,2,3,4); qw(v,0x20,5,6,7,8); set_vf_bits4(v,1,9,9,9,9); vi(v,2,1); exec(v, LQI(Z,1,2)); CHECK(vf_is(v,1,9,9,3,9)); vi(v,2,3); exec(v, LQD(X,1,2)); CHECK(vf_is(v,1,5,9,3,9)); }
TEST(sqi_stores_then_increments)
{
    Vu& v = fresh(1); set_vf_bits4(v, 1, 1, 2, 3, 4); vi(v, 2, 2);
    exec(v, SQI(XYZW, 1, 2)); CHECK(mem_is(v, 0x20, 1, 2, 3, 4)); CHECK_EQ(vi_us(v, 2), 3); // [OPS]:1216-1226
}
TEST(sqi_it0_no_increment_stores_at_0) { Vu& v = fresh(1); set_vf_bits4(v,1,1,2,3,4); exec(v, SQI(XYZW,1,0)); CHECK(mem_is(v,0,1,2,3,4)); CHECK_EQ(vi(v,0), 0); }
TEST(sqi_mask) { Vu& v = fresh(1); set_vf_bits4(v,1,1,2,3,4); qw(v,0,9,9,9,9); vi(v,2,0); exec(v, SQI(W|X,1,2)); CHECK(mem_is(v,0,1,9,9,4)); }
TEST(sqd_decrements_then_stores)
{
    Vu& v = fresh(1); set_vf_bits4(v, 1, 1, 2, 3, 4); vi(v, 2, 3);
    exec(v, SQD(XYZW, 1, 2)); CHECK(mem_is(v, 0x20, 1, 2, 3, 4)); CHECK_EQ(vi_us(v, 2), 2); // [OPS]:1203-1214
}
TEST(sqd_it0_no_decrement) { Vu& v = fresh(1); set_vf_bits4(v,1,1,2,3,4); exec(v, SQD(XYZW,1,0)); CHECK_EQ(vi(v,0), 0); CHECK(mem_is(v,0,1,2,3,4)); }
TEST(sqi_sqd_vu0_wrap) { Vu& v = fresh(0); set_vf_bits4(v,1,1,2,3,4); vi(v,2,0x100); exec(v, SQI(XYZW,1,2)); CHECK(mem_is(v,0,1,2,3,4)); CHECK_EQ(vi_us(v,2), 0x101); exec(v, SQD(XYZW,1,2)); CHECK_EQ(vi_us(v,2), 0x100); CHECK(mem_is(v,0,1,2,3,4)); }
TEST(ilw_each_field_loads_low_half)
{
    Vu& v = fresh(1); qw(v, 0, 0x1111AAAAu, 0x2222BBBBu, 0x3333CCCCu, 0x4444DDDDu);
    const uint32_t m[4] = {X, Y, Z, W}; const uint32_t want[4] = {0xAAAA, 0xBBBB, 0xCCCC, 0xDDDD};
    for (int k = 0; k < 4; k++)
    {
        vi(v, 1, 0); exec(v, ILW(m[k], 1, 0, 0));
        CHECK_EQ(vi_us(v, 1), want[k]); // [OPS]:1237-1240 ptr[0], ptr[2], ptr[4], ptr[6] as u16
    }
}
TEST(ilw_multiple_fields_last_wins)
{
    Vu& v = fresh(1); qw(v, 0, 1, 2, 3, 4);
    exec(v, ILW(XYZW, 1, 0, 0)); CHECK_EQ(vi_us(v, 1), 4);
    exec(v, ILW(X | Y, 1, 0, 0)); CHECK_EQ(vi_us(v, 1), 2);
}
TEST(ilw_it0_ignored_and_imm) { Vu& v = fresh(1); qw(v,0x20,8,8,8,8); exec(v, ILW(XYZW,0,0,2)); CHECK_EQ(vi(v,0), 0); exec(v, ILW(X,3,0,2)); CHECK_EQ(vi_us(v,3), 8); }
TEST(ilw_wraps_vu1_and_vu0)
{
    Vu& a = fresh(1); qw(a, 0x10, 5, 5, 5, 5); vi(a, 2, 0x401); exec(a, ILW(X, 1, 2, 0)); CHECK_EQ(vi_us(a, 1), 5);
    Vu& b = fresh(0); qw(b, 0x10, 6, 6, 6, 6); vi(b, 2, 0x101); exec(b, ILW(X, 1, 2, 0)); CHECK_EQ(vi_us(b, 1), 6);
}
TEST(isw_writes_low_half_and_zeroes_high)
{
    Vu& v = fresh(1); qw(v, 0, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu); vi(v, 3, 0xBEEF);
    exec(v, ISW(X | W, 3, 0, 0)); CHECK(mem_is(v, 0, 0x0000BEEF, 0xFFFFFFFFu, 0xFFFFFFFFu, 0x0000BEEF)); // [OPS]:1248-1251
}
TEST(isw_base_is_Is_value_is_It) { Vu& v = fresh(1); vi(v,2,2); vi(v,3,0x1234); exec(v, ISW(Y,3,2,1)); CHECK_EQ(rd32(v.Mem+0x30+4), 0x1234); }
TEST(isw_negative_imm_wrap) { Vu& v = fresh(1); vi(v,3,0x55); exec(v, ISW(Z,3,0,-1)); CHECK_EQ(rd32(v.Mem+0x3FF0+8), 0x55); }
TEST(ilwr_basic_and_vi0)
{
    Vu& v = fresh(1); qw(v, 0x30, 9, 8, 7, 6); vi(v, 2, 3);
    exec(v, ILWR(Z, 1, 2)); CHECK_EQ(vi_us(v, 1), 7);
    exec(v, ILWR(XYZW, 0, 2)); CHECK_EQ(vi(v, 0), 0);
}
TEST(ilwr_no_imm_and_wrap) { Vu& v = fresh(0); qw(v,0x10,4,4,4,4); vi(v,2,0x101); exec(v, ILWR(X,1,2)); CHECK_EQ(vi_us(v,1), 4); } // US[0]*16 = 0x1010 & 0xFFF
TEST(iswr_basic_and_wrap)
{
    Vu& v = fresh(1); vi(v, 2, 0x401); vi(v, 3, 0x7777);
    exec(v, ISWR(Y | Z, 3, 2)); CHECK_EQ(rd32(v.Mem + 0x10 + 4), 0x7777); CHECK_EQ(rd32(v.Mem + 0x10 + 8), 0x7777); CHECK_EQ(rd32(v.Mem + 0x10), 0);
}
TEST(vu0_data_addresses_with_bit14_alias_vu1_registers)
{
    // [OPS]:1135-1143 GET_VU_MEM: VU0 address with 0x4000 set -> (u8*)VU1.VF + (addr & 0x3ff); VF[32] then VI[32] ([VUH] VU.h:121-122)
    Vu& v0 = fresh(0, 0); Vu& v1 = fresh(1, 1); v0.vu1 = &v1;
    set_vf_bits4(v1, 2, 0x11, 0x22, 0x33, 0x44);
    vi(v0, 2, 0x402); exec(v0, LQ(XYZW, 1, 2, 0)); CHECK(vf_is(v0, 1, 0x11, 0x22, 0x33, 0x44)); // 0x4020 -> VF[2]
    set_vf_bits4(v0, 5, 0xA, 0xB, 0xC, 0xD); vi(v0, 3, 0x401);
    exec(v0, SQ(XYZW, 5, 3, 0)); CHECK(vf_is(v1, 1, 0xA, 0xB, 0xC, 0xD));                       // 0x4010 -> VF[1]
    vi(v0, 4, 0x1234); vi(v0, 2, 0x423); exec(v0, ISW(X, 4, 2, 0));                              // 0x4230 -> offset 0x230 = VI[3]
    CHECK_EQ(v1.r.VI[3][0], 0x1234);
    vi(v0, 2, 0x421); v1.r.VI[1][0] = 0xCAFE; exec(v0, ILW(X, 6, 2, 0)); CHECK_EQ(vi_us(v0, 6), 0xCAFE); // 0x4210 -> VI[1]
}
TEST(vu1_bit14_is_not_an_alias_on_vu1)
{
    Vu& v = fresh(1); qw(v, 0x20, 1, 2, 3, 4); vi(v, 2, 0x402);
    exec(v, LQ(XYZW, 1, 2, 0)); CHECK(vf_is(v, 1, 1, 2, 3, 4)); // VU1: addr & 0x3FFF
}
TEST(mem_helper_functions)
{
    CHECK_EQ(vu_addr_imm(2, LQ(XYZW, 1, 2, 3)), 0x50);
    CHECK_EQ(vu_addr_imm(0xFFFF, LQ(XYZW, 1, 2, 0)), 0xFFF0);
    CHECK_EQ(vu_addr_reg(0xFFFF), 0xFFFF0u);
    CHECK_EQ(vu_xgkick_addr(0x7FF), 0x3FF0);
    CHECK_EQ(vu_xgkick_advance(0x3FF0, 2), 0x10);
    CHECK_EQ(vu_xgkick_advance(0x3FF0, 1), 0);
}

// ================================================================================================
// 3. MFP and the flag-read ops (functional, on a settled flag file)
// ================================================================================================
TEST(mfp_reads_p_bit_exact)
{
    Vu& v = fresh(1); vi(v, REG_P, 0x7FA00001u);
    exec(v, MFP(XYZW, 1)); CHECK(vf_is(v, 1, 0x7FA00001u, 0x7FA00001u, 0x7FA00001u, 0x7FA00001u)); // [OPS]:1637-1646; signalling-NaN pattern preserved
}
TEST(mfp_dest_mask_and_ft0)
{
    Vu& v = fresh(1); vi(v, REG_P, 0x12345678u); set_vf_bits4(v, 1, 1, 2, 3, 4);
    exec(v, MFP(X | Z, 1)); CHECK(vf_is(v, 1, 0x12345678u, 2, 0x12345678u, 4));
    exec(v, MFP(XYZW, 0)); CHECK(vf_is(v, 0, 0, 0, 0, F1));
}
TEST(fsand_masks_12bits_and_imm_bit11)
{
    Vu& v = fresh(1); vi(v, REG_STATUS_FLAG, 0xABCD);
    exec(v, FSAND(1, 0xFFF)); CHECK_EQ(vi_us(v, 1), 0xBCD);   // (status & 0xFFF) & imm ([OPS]:1356)
    exec(v, FSAND(2, 0x800)); CHECK_EQ(vi_us(v, 2), 0x800);   // imm bit 11 comes from word bit 21 ([OPS]:1352)
    exec(v, FSAND(3, 0x00F)); CHECK_EQ(vi_us(v, 3), 0x00D);
}
TEST(fseq_equal_and_not)
{
    Vu& v = fresh(1); vi(v, REG_STATUS_FLAG, 0x1841);
    exec(v, FSEQ(1, 0x841)); CHECK_EQ(vi_us(v, 1), 1);          // upper nibble of the VI ignored
    exec(v, FSEQ(2, 0x041)); CHECK_EQ(vi_us(v, 2), 0);
}
TEST(fsor_ors_imm) { Vu& v = fresh(1); vi(v,REG_STATUS_FLAG,0x041); exec(v, FSOR(1,0x800)); CHECK_EQ(vi_us(v,1), 0x841); exec(v, FSOR(2,0)); CHECK_EQ(vi_us(v,2), 0x041); }
TEST(fs_ops_vi0_dest_ignored)
{
    Vu& v = fresh(1); vi(v, REG_STATUS_FLAG, 0x3);
    exec(v, FSAND(0, 0xFFF)); exec(v, FSEQ(0, 0x3)); exec(v, FSOR(0, 0x1)); CHECK_EQ(vi(v, 0), 0); // [OPS]:1352-1381
}
TEST(fmand_ands_vi_with_mac16)
{
    Vu& v = fresh(1); vi(v, REG_MAC_FLAG, 0xFFFF1234u); vi(v, 2, 0x00FF);
    exec(v, FMAND(1, 2)); CHECK_EQ(vi_us(v, 1), 0x0034); // [OPS]:1391-1397
}
TEST(fmeq_equal_and_not)
{
    Vu& v = fresh(1); vi(v, REG_MAC_FLAG, 0x1234); vi(v, 2, 0x1234);
    exec(v, FMEQ(1, 2)); CHECK_EQ(vi_us(v, 1), 1);
    vi(v, 2, 0x1235); exec(v, FMEQ(3, 2)); CHECK_EQ(vi_us(v, 3), 0);
}
TEST(fmor_ors) { Vu& v = fresh(1); vi(v,REG_MAC_FLAG,0x1200); vi(v,2,0x0034); exec(v, FMOR(1,2)); CHECK_EQ(vi_us(v,1), 0x1234); }
TEST(fm_ops_vi0_dest_ignored) { Vu& v = fresh(1); vi(v,REG_MAC_FLAG,0xFFFF); vi(v,2,0xFFFF); exec(v, FMAND(0,2)); exec(v, FMEQ(0,2)); exec(v, FMOR(0,2)); CHECK_EQ(vi(v,0), 0); }
TEST(fcand_result_in_vi1)
{
    Vu& v = fresh(1); vi(v, REG_CLIP_FLAG, 0xAB0000F0u);
    exec(v, FCAND(0x0000F0)); CHECK_EQ(vi_us(v, 1), 1);  // ((clip & 0xFFFFFF) & (code & 0xFFFFFF)) != 0 ([OPS]:1418-1424)
    exec(v, FCAND(0x00000F)); CHECK_EQ(vi_us(v, 1), 0);
    exec(v, FCAND(0xAB0000)); CHECK_EQ(vi_us(v, 1), 0);  // clip bits 24..31 (0xAB) are outside the 24-bit register
}
TEST(fceq_compares_24_bits)
{
    Vu& v = fresh(1); vi(v, REG_CLIP_FLAG, 0xFF123456u);
    exec(v, FCEQ(0x123456)); CHECK_EQ(vi_us(v, 1), 1);        // clip bits 24..31 ignored
    exec(v, FCEQ(0x123457)); CHECK_EQ(vi_us(v, 1), 0);
    exec(v, (0x10u << 25) | 0x1123456u); CHECK_EQ(vi_us(v, 1), 1); // code bit 24 ignored (& 0xFFFFFF)
}
TEST(fcor_needs_all_24_bits)
{
    Vu& v = fresh(1); vi(v, REG_CLIP_FLAG, 0x0F0F0F);
    exec(v, FCOR(0xF0F0F0)); CHECK_EQ(vi_us(v, 1), 1);        // [OPS]:1434-1441
    exec(v, FCOR(0xF0F0E0)); CHECK_EQ(vi_us(v, 1), 0);
}
TEST(fcget_low12) { Vu& v = fresh(1); vi(v,REG_CLIP_FLAG,0xABCDEF); exec(v, FCGET(3)); CHECK_EQ(vi_us(v,3), 0xDEF); exec(v, FCGET(0)); CHECK_EQ(vi(v,0), 0); } // [OPS]:1448-1454
TEST(fsset_fcset_touch_only_working_flags)
{
    Vu& v = fresh(1); vi(v, REG_STATUS_FLAG, 0x111); vi(v, REG_CLIP_FLAG, 0x222);
    v.statusflag = 0x3F; // working flags
    exec(v, FSSET(0xFFF)); CHECK_EQ(v.statusflag, 0xFFF);        // (imm & 0xFC0) | (statusflag & 0x3F) ([OPS]:1383-1389)
    CHECK_EQ(vi(v, REG_STATUS_FLAG), 0x111);                      // visible flag untouched until the pipe delivers it
    exec(v, FCSET(0xABCDEF)); CHECK_EQ(v.clipflag, 0xABCDEF);     // [OPS]:1443-1446
    CHECK_EQ(vi(v, REG_CLIP_FLAG), 0x222);
}

// ================================================================================================
// 4. Branches through the step interpreter. A branch at pair p has its delay slot at p+1 and its
//    target at pair p+1+imm11 ([OPS]:1456-1461: TPC is already advanced).
// ================================================================================================
// markers: IADDIU vi(n),vi0,1
static uint32_t MARK(uint32_t n) { return IADDIU(n, 0, 1); }

TEST(branch_addr_helper)
{
    Vu& v = fresh(1);
    v.r.VI[REG_TPC][0] = 0x10; v.code = B(2); CHECK_EQ(vu_branch_addr(v), 0x20);
    v.code = B(-1); CHECK_EQ(vu_branch_addr(v), 0x08);               // _Imm11_ sign extension ([OPS]:30)
    v.r.VI[REG_TPC][0] = 0x3FF8; v.code = B(2); CHECK_EQ(vu_branch_addr(v), 0x08); // VU1 wraps at 0x3FFF
    Vu& u = fresh(0);
    u.r.VI[REG_TPC][0] = 0xFF8; u.code = B(2); CHECK_EQ(vu_branch_addr(u), 0x08);  // VU0 wraps at 0x0FFF
    u.code = B(-1024); u.r.VI[REG_TPC][0] = 0x08; CHECK_EQ(vu_branch_addr(u), uint32_t(0x08 - 8192) & 0xFFF);
}
TEST(b_skips_and_delay_slot_executes)
{
    Vu& v = prog();
    put(v, 0, B(2), UPPER_NOP);   // target = pair 0+1+2 = 3
    put(v, 1, MARK(6), UPPER_NOP); // delay slot
    put(v, 2, MARK(7), UPPER_NOP); // skipped
    put_end(v, 3);
    run(v);
    CHECK_EQ(vi(v, 6), 1); CHECK_EQ(vi(v, 7), 0);
}
TEST(b_backward_loop_with_delay_slot_counter)
{
    // p0: vi1=3; p1: vi2++ ; p2: NOP; p3: vi1-- ; p4: NOP ; p5: IBNE vi1,vi0 -> p1 ; p6: delay vi3++ ; p7: E
    // IBNE at p5 is two pairs after the IADDI at p3, so it sees the NEW vi1.
    Vu& v = prog();
    put(v, 0, IADDIU(1, 0, 3), UPPER_NOP);
    put(v, 1, IADDIU(2, 2, 1), UPPER_NOP);
    put(v, 3, IADDI(1, 1, -1), UPPER_NOP);
    put(v, 5, IBNE(1, 0, -5), UPPER_NOP); // target = 5+1-5 = 1
    put(v, 6, IADDIU(3, 3, 1), UPPER_NOP);
    put_end(v, 7);
    run(v);
    CHECK_EQ(vi(v, 2), 3); CHECK_EQ(vi(v, 3), 3); CHECK_EQ(vi(v, 1), 0);
}
TEST(loop_adjacent_decrement_branch_sees_old_value)
{
    // Same loop with IADDI directly before IBNE: the branch reads vi1 as it was BEFORE the decrement
    // ([OPS]:1478-1490 VIBackupCycles). Iterations: vi1 seen 3,2,1 (taken) then 0 (falls through).
    Vu& v = prog();
    put(v, 0, IADDIU(1, 0, 3), UPPER_NOP);
    put(v, 1, IADDIU(2, 2, 1), UPPER_NOP);
    put(v, 2, IADDI(1, 1, -1), UPPER_NOP);
    put(v, 3, IBNE(1, 0, -3), UPPER_NOP); // target = 3+1-3 = 1
    put(v, 4, IADDIU(3, 3, 1), UPPER_NOP);
    put_end(v, 5);
    run(v);
    CHECK_EQ(vi(v, 2), 4); CHECK_EQ(vi(v, 3), 4); CHECK_EQ(vi_us(v, 1), 0xFFFF);
}
// generic taken/not-taken probes: p1.. IBxx at pair 1, delay marker vi6 at p2, skipped marker vi7 at p3, end at p4
static bool probe(Vu& v, uint32_t branch_word, uint32_t delay_marker_vi = 6)
{
    put(v, 0, LOWER_NOP, UPPER_NOP);
    put(v, 1, branch_word, UPPER_NOP);
    put(v, 2, MARK(delay_marker_vi), UPPER_NOP);
    put(v, 3, MARK(7), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, delay_marker_vi), 1); // the delay slot always runs, taken or not
    return vi(v, 7) == 0;                // true = the marker was skipped = branch taken
}
TEST(ibeq_taken_and_not)
{
    { Vu& v = prog(); vi(v, 1, 5); vi(v, 2, 5); CHECK(probe(v, IBEQ(1, 2, 2))); }
    { Vu& v = prog(); vi(v, 1, 5); vi(v, 2, 6); CHECK(!probe(v, IBEQ(1, 2, 2))); }
}
TEST(ibeq_compares_low16_only) { Vu& v = prog(); vi(v,1,0x10005); vi(v,2,0x20005); CHECK(probe(v, IBEQ(1,2,2))); } // s16 dest/src ([OPS]:1479-1480)
TEST(ibne_taken_and_not)
{
    { Vu& v = prog(); vi(v, 1, 5); vi(v, 2, 6); CHECK(probe(v, IBNE(1, 2, 2))); }
    { Vu& v = prog(); vi(v, 1, 5); vi(v, 2, 5); CHECK(!probe(v, IBNE(1, 2, 2))); }
}
TEST(ibltz_signed16)
{
    { Vu& v = prog(); vi(v, 1, 0x8000); CHECK(probe(v, IBLTZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 0xFFFF); CHECK(probe(v, IBLTZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 0); CHECK(!probe(v, IBLTZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 0x7FFF); CHECK(!probe(v, IBLTZ(1, 2))); }
}
TEST(ibgtz_signed16)
{
    { Vu& v = prog(); vi(v, 1, 1); CHECK(probe(v, IBGTZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 0x7FFF); CHECK(probe(v, IBGTZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 0); CHECK(!probe(v, IBGTZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 0x8000); CHECK(!probe(v, IBGTZ(1, 2))); }
}
TEST(iblez_signed16)
{
    { Vu& v = prog(); vi(v, 1, 0); CHECK(probe(v, IBLEZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 0x8000); CHECK(probe(v, IBLEZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 1); CHECK(!probe(v, IBLEZ(1, 2))); }
}
TEST(ibgez_signed16)
{
    { Vu& v = prog(); vi(v, 1, 0); CHECK(probe(v, IBGEZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 0x7FFF); CHECK(probe(v, IBGEZ(1, 2))); }
    { Vu& v = prog(); vi(v, 1, 0xFFFF); CHECK(!probe(v, IBGEZ(1, 2))); }
}
TEST(conditional_branches_on_vi0)
{
    { Vu& v = prog(); CHECK(probe(v, IBEQ(0, 0, 2))); }  // vi0 == vi0
    { Vu& v = prog(); CHECK(probe(v, IBGEZ(0, 2))); }    // vi0 = 0
    { Vu& v = prog(); CHECK(!probe(v, IBNE(0, 0, 2))); }
}
TEST(bal_links_pair_after_delay_slot)
{
    Vu& v = prog();
    put(v, 0, BAL(5, 2), UPPER_NOP);  // target pair 3; link = (TPC(=8) + 8)/8 = 2 ([OPS]:1595-1611)
    put(v, 1, MARK(6), UPPER_NOP);
    put(v, 2, MARK(7), UPPER_NOP);
    put_end(v, 3);
    run(v);
    CHECK_EQ(vi(v, 5), 2); CHECK_EQ(vi(v, 6), 1); CHECK_EQ(vi(v, 7), 0);
}
TEST(bal_vi0_link_discarded) { Vu& v = prog(); put(v,0,BAL(0,2),UPPER_NOP); put_end(v,3); run(v); CHECK_EQ(vi(v,0), 0); }
TEST(jr_target_is_vi_times_8)
{
    Vu& v = prog(); vi(v, 3, 4);
    put(v, 0, JR(3), UPPER_NOP);
    put(v, 1, MARK(6), UPPER_NOP);
    put(v, 2, MARK(7), UPPER_NOP);
    put(v, 3, MARK(8), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, 6), 1); CHECK_EQ(vi(v, 7), 0); CHECK_EQ(vi(v, 8), 0); // [OPS]:1613-1617
}
TEST(jalr_links_and_jumps)
{
    Vu& v = prog(); vi(v, 3, 4);
    put(v, 0, JALR(5, 3), UPPER_NOP);
    put(v, 1, MARK(6), UPPER_NOP);
    put(v, 2, MARK(7), UPPER_NOP);
    put(v, 3, MARK(8), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, 5), 2); CHECK_EQ(vi(v, 6), 1); CHECK_EQ(vi(v, 7), 0); CHECK_EQ(vi(v, 8), 0); // [OPS]:1620-1635
}
TEST(jalr_same_reg_reads_target_before_link)
{
    Vu& v = prog(); vi(v, 3, 4);
    put(v, 0, JALR(3, 3), UPPER_NOP); // bpc taken from vi3 before vi3 is overwritten with the link
    put(v, 1, MARK(6), UPPER_NOP);
    put(v, 2, MARK(7), UPPER_NOP);
    put(v, 3, MARK(8), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, 3), 2); CHECK_EQ(vi(v, 7), 0); CHECK_EQ(vi(v, 8), 0);
}
TEST(jr_target_wraps_through_tpc_mask)
{
    Vu& v = prog(1); vi(v, 3, 0x800 + 4); // *8 = 0x4020, vu_step masks TPC with 0x3FFF -> pair 4
    put(v, 0, JR(3), UPPER_NOP);
    put(v, 1, MARK(6), UPPER_NOP);
    put(v, 2, MARK(7), UPPER_NOP);
    put(v, 3, MARK(8), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, 6), 1); CHECK_EQ(vi(v, 7), 0); CHECK_EQ(vi(v, 8), 0);
}
TEST(jr_target_wraps_vu0_4k)
{
    Vu& v = prog(0); vi(v, 3, 0x200 + 4); // 0x1020 & 0xFFF = 0x20 = pair 4
    put(v, 0, JR(3), UPPER_NOP);
    put(v, 2, MARK(7), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, 7), 0);
}
TEST(branch_in_branch_delay_slot_is_queued)
{
    // [OPS]:1463-1476 _setBranch + [INT1]:172-187: B1 at p0 -> p4; B2 at p1 (B1's delay slot) -> p5.
    // Execution order is p0,p1,p4,p5,p6(E),p7.
    Vu& v = prog();
    put(v, 0, B(3), UPPER_NOP);     // target 0+1+3 = 4
    put(v, 1, B(3), UPPER_NOP);     // target 1+1+3 = 5
    put(v, 2, MARK(10), UPPER_NOP);
    put(v, 3, MARK(11), UPPER_NOP);
    put(v, 4, MARK(8), UPPER_NOP);  // runs as the delay slot of B2
    put(v, 5, MARK(9), UPPER_NOP);  // B2's target
    put_end(v, 6);
    uint32_t n = run(v);
    CHECK_EQ(vi(v, 8), 1); CHECK_EQ(vi(v, 9), 1); CHECK_EQ(vi(v, 10), 0); CHECK_EQ(vi(v, 11), 0);
    CHECK_EQ(n, 6);
}
TEST(bal_in_branch_delay_slot_links_first_branchs_target_plus_one)
{
    // [OPS]:1604-1607: in a delay slot, link = (branchpc + 8)/8 where branchpc = the FIRST branch's target.
    Vu& v = prog();
    put(v, 0, B(3), UPPER_NOP);      // -> p4
    put(v, 1, BAL(5, 3), UPPER_NOP); // delay slot; its own target p5
    put_end(v, 5);
    run(v);
    CHECK_EQ(vi(v, 5), 5); // (4*8 + 8)/8
}
TEST(not_taken_branch_falls_through) { Vu& v = prog(); vi(v,1,0); CHECK(!probe(v, IBNE(1,0,2))); }

// ---- the branch-reads-old-VI rule ---------------------------------------------------------------
// [OPS]:420-434 _vuBackupVI keeps the value from before a write for 2 cycles; every IBxx reads it
// ([OPS]:1478-1490). microVU's equivalent is analyzeBranchVI ([MVU] microVU_Analyze.inl:494-570):
// readFlags at :538 stops the search (the writer is a flag-read op -> the branch sees the NEW value),
// and microVU_Compile.inl:266-272 sets backupVI only "&& !mVUlow.readFlags"; microVU_IR.h:137-140:
// "branch uses old VI value unless opcode is ILW or ILWR".
// The probe program: writer at p0, `gap` NOPs, IBNE vi1,vi0 -> taken iff the branch sees vi1 != 0.
static bool writer_probe(Vu& v, uint32_t writer, uint32_t gap)
{
    put(v, 0, writer, UPPER_NOP);
    const uint32_t b = 1 + gap;
    put(v, b, IBNE(1, 0, 2), UPPER_NOP); // target b+3
    put(v, b + 1, MARK(6), UPPER_NOP);
    put(v, b + 2, MARK(7), UPPER_NOP);
    put_end(v, b + 3);
    run(v);
    return vi(v, 7) == 0;
}
#define OLD_VALUE_TEST(nm, setup, writer) \
    TEST(nm) { Vu& v = prog(); setup; CHECK(!writer_probe(v, writer, 0)); } /* old vi1 (0) seen: not taken */ \
    TEST(nm##_visible_after_one_gap) { Vu& v = prog(); setup; CHECK(writer_probe(v, writer, 1)); } /* new value one instruction later */
OLD_VALUE_TEST(brsees_old_iaddiu, (void)0, IADDIU(1, 0, 5))
OLD_VALUE_TEST(brsees_old_iaddi, (void)0, IADDI(1, 0, 5))
OLD_VALUE_TEST(brsees_old_isubiu, (void)0, ISUBIU(1, 0, 5))
OLD_VALUE_TEST(brsees_old_iadd, vi(v, 2, 3), IADD(1, 2, 0))
OLD_VALUE_TEST(brsees_old_isub, vi(v, 2, 3), ISUB(1, 2, 0))
OLD_VALUE_TEST(brsees_old_iand, vi(v, 2, 3), IAND(1, 2, 2))
OLD_VALUE_TEST(brsees_old_ior, vi(v, 2, 3), IOR(1, 2, 0))
OLD_VALUE_TEST(brsees_old_mtir, set_vf_bits4(v, 1, 5, 0, 0, 0), MTIR(0, 1, 1))
OLD_VALUE_TEST(brsees_old_lqi, (void)0, LQI(XYZW, 2, 1))  // vi1 0 -> 1 post-increment ([OPS]:1176-1190 backs up Is)
OLD_VALUE_TEST(brsees_old_sqi, (void)0, SQI(XYZW, 2, 1))  // vi1 0 -> 1: It=1, Ft=1 != 0 ([OPS]:1216-1226)

// chain of writes: the value from BEFORE the chain is kept ([OPS]:420-428 "On repeat writes ...")
TEST(brsees_old_value_through_write_chain)
{
    Vu& v = prog(); vi(v, 1, 0);
    put(v, 0, IADDIU(1, 0, 5), UPPER_NOP);
    put(v, 1, IADDIU(1, 1, 5), UPPER_NOP);
    put(v, 2, IBNE(1, 0, 2), UPPER_NOP); // target 5
    put(v, 3, MARK(6), UPPER_NOP);
    put(v, 4, MARK(7), UPPER_NOP);
    put_end(v, 5);
    run(v);
    CHECK_EQ(vi(v, 1), 10);  // both writes landed
    CHECK_EQ(vi(v, 7), 1);   // branch saw the pre-chain 0 -> not taken
}
TEST(brsees_old_lqd_and_sqd)
{
    // vi1 starts at 1 so the decrement makes it 0: old (1) -> taken, new (0) -> not taken
    { Vu& v = prog(); vi(v, 1, 1); CHECK(writer_probe(v, LQD(XYZW, 2, 1), 0)); }
    { Vu& v = prog(); vi(v, 1, 1); CHECK(writer_probe(v, SQD(XYZW, 2, 1), 0)); }
    { Vu& v = prog(); vi(v, 1, 1); CHECK(!writer_probe(v, LQD(XYZW, 2, 1), 1)); }
}
TEST(brsees_old_both_operands_ibeq)
{
    // IBEQ vi1,vi2 with vi1 just rewritten: old vi1 (4) != vi2 (9) but new (9) == vi2
    Vu& v = prog(); vi(v, 1, 4); vi(v, 2, 9);
    put(v, 0, IADDIU(1, 0, 9), UPPER_NOP);
    put(v, 1, IBEQ(1, 2, 2), UPPER_NOP); // target 4
    put(v, 2, MARK(6), UPPER_NOP);
    put(v, 3, MARK(7), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, 7), 1); // not taken
}
TEST(brsees_old_via_Is_operand_of_ibltz)
{
    Vu& v = prog(); vi(v, 1, 0x8000); // negative
    put(v, 0, IADDIU(1, 0, 1), UPPER_NOP); // now positive
    put(v, 1, IBLTZ(1, 2), UPPER_NOP);
    put(v, 2, MARK(6), UPPER_NOP);
    put(v, 3, MARK(7), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, 7), 0); // taken: saw the old negative value
}
TEST(brsees_old_only_matches_the_written_register)
{
    Vu& v = prog(); vi(v, 2, 0);
    // writer changes vi2; the branch reads vi1 (nonzero) -> current value, taken
    vi(v, 1, 3);
    put(v, 0, IADDIU(2, 0, 5), UPPER_NOP);
    put(v, 1, IBNE(1, 0, 2), UPPER_NOP);
    put(v, 2, MARK(6), UPPER_NOP);
    put(v, 3, MARK(7), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, 7), 0);
}
TEST(brsees_new_after_flag_read_writers)
{
    // The exception: the writer is a flag-read op ([MVU] readFlags :538). Interpreter: FS*/FM*/FC* never call _vuBackupVI.
    struct { uint32_t w; } cases[] = {
        {FMAND(1, 2)}, {FMOR(1, 2)}, {FSAND(1, 0xFFF)}, {FSOR(1, 0x001)}, {FCGET(1)},
    };
    for (auto& c : cases)
    {
        Vu& v = prog(); vi(v, 2, 0xFF); vi(v, REG_MAC_FLAG, 0xFF); vi(v, REG_STATUS_FLAG, 0x03); vi(v, REG_CLIP_FLAG, 0x7);
        CHECK(writer_probe(v, c.w, 0)); // new nonzero value seen immediately -> taken
    }
    { Vu& v = prog(); vi(v, 2, 0xFF); vi(v, REG_MAC_FLAG, 0xFF); CHECK(writer_probe(v, FMEQ(1, 2), 0)); }
    { Vu& v = prog(); vi(v, REG_STATUS_FLAG, 0x5); CHECK(writer_probe(v, FSEQ(1, 0x5), 0)); }
    { Vu& v = prog(); vi(v, REG_CLIP_FLAG, 0x1); CHECK(writer_probe(v, FCAND(0x1), 0)); }  // FCAND writes vi1
    { Vu& v = prog(); vi(v, REG_CLIP_FLAG, 0x1); CHECK(writer_probe(v, FCEQ(0x1), 0)); }
    { Vu& v = prog(); vi(v, REG_CLIP_FLAG, 0x1); CHECK(writer_probe(v, FCOR(0xFFFFFE), 0)); }
}
TEST(brsees_new_after_ilw_with_load_stall)
{
    // microVU_IR.h:137-140 "unless opcode is ILW or ILWR". The ILW load takes 4 cycles; the branch stalls
    // for it ([OPS]:278-297 _vuTestALUStalls) and then reads the loaded value.
    Vu& v = prog(); qw(v, 0, 5, 0, 0, 0);
    CHECK(writer_probe(v, ILW(X, 1, 0, 0), 0));
}
TEST(ilw_branch_stall_advances_cycle_counter)
{
    // p0 ILW at cycle 1 (IALU entry, 4 cycles: [OPS]:2494); p1 IBNE at cycle 2 stalls to 1+4 = 5.
    Vu& v = prog(); qw(v, 0, 5, 0, 0, 0);
    put(v, 0, ILW(X, 1, 0, 0), UPPER_NOP);
    put(v, 1, IBNE(1, 0, 2), UPPER_NOP);
    put(v, 2, MARK(6), UPPER_NOP);   // c6
    put(v, 3, MARK(7), UPPER_NOP);
    put_end(v, 4);                   // c7
    run(v);                          // delay slot pair p5 at c8
    CHECK_EQ(v.cycle, 8); CHECK_EQ(vi(v, 7), 0); CHECK_EQ(vi(v, 6), 1);
}
TEST(brsees_new_after_ilwr)
{
    Vu& v = prog(); qw(v, 0, 5, 0, 0, 0);
    CHECK(writer_probe(v, ILWR(X, 1, 0), 0));
}
TEST(brsees_new_after_xitop_xtop_DOCUMENTED_interpreter_semantics)
{
    // DOCUMENTED: PCSX2's INTERPRETER ([OPS]:1807-1816, 1930-1939) does not call _vuBackupVI for XITOP/XTOP, so
    // a following branch sees the new value. microVU instead allocates the XITOP destination with
    // mVUlow.backupVI ([MVU] microVU_Lower.inl:1685), i.e. it would see the OLD one. The two PCSX2 backends disagree;
    // this model mirrors the interpreter.
    { Vu& v = prog(); v.vif_itop = 5; CHECK(writer_probe(v, XITOP(1), 0)); }
    { Vu& v = prog(); v.vif_top = 5; CHECK(writer_probe(v, XTOP(1), 0)); }
}
TEST(brsees_old_after_xitop_xtop_microvu_backend_DOCUMENTED)
{
    // DOCUMENTED: microVU backend ([MVU] microVU_Lower.inl:1649-1691, backupVI) -> branch sees the OLD value.
    { Vu& v = prog(); v.microvu_xtop_backup = true; v.vif_itop = 5; CHECK(!writer_probe(v, XITOP(1), 0)); }
    { Vu& v = prog(); v.microvu_xtop_backup = true; v.vif_top = 5; CHECK(!writer_probe(v, XTOP(1), 0)); }
    { Vu& v = prog(); v.microvu_xtop_backup = true; v.vif_itop = 5; CHECK(writer_probe(v, XITOP(1), 1)); }
}
TEST(xitop_microvu_masks_0x3ff_on_vu1_DOCUMENTED)
{
    // [MVU] microVU_Lower.inl:1685 "xAND(regT, isVU1 ? 0x3ff : 0xff)"; interpreter keeps all 16 bits ([OPS]:1815).
    Vu& v = prog(); v.microvu_xtop_backup = true; v.vif_itop = 0x2345; exec(v, XITOP(1)); CHECK_EQ(vi_us(v, 1), 0x345);
}
TEST(backup_window_is_two_cycles)
{
    Vu& v = prog();
    put(v, 0, IADDIU(1, 0, 5), UPPER_NOP);
    vu_step(v); // cycle 1: backup armed
    CHECK_EQ(v.VIBackupCycles, 2); CHECK_EQ(v.VIRegNumber, 1); CHECK_EQ(v.VIOldValue, 0);
    vu_step(v); // next pair: decremented by one before it executes
    CHECK_EQ(v.VIBackupCycles, 1);
    vu_step(v);
    CHECK_EQ(v.VIBackupCycles, 0);
}
TEST(backup_shortened_by_stalls)
{
    // A stall cycle counts against the window ([INT1]:109-110 "VIBackupCycles -= min(cycle - cyclesBeforeOp, ...)").
    // p0 ILW vi2 (loads 5, 4 cycle latency); p1 IADDIU vi1 = 5; p2 IBEQ vi1,vi2 reads vi2 -> stalls on the load
    // ([OPS]:278-297), the stall expires the backup, so the branch sees the NEW vi1 (5 == 5) and is taken.
    { Vu& v = prog(); qw(v, 0, 5, 0, 0, 0);
      put(v, 0, ILW(X, 2, 0, 0), UPPER_NOP); put(v, 1, IADDIU(1, 0, 5), UPPER_NOP); put(v, 2, IBEQ(1, 2, 2), UPPER_NOP);
      put(v, 3, MARK(6), UPPER_NOP); put(v, 4, MARK(7), UPPER_NOP); put_end(v, 5); run(v);
      CHECK_EQ(vi(v, 7), 0); }
    // Same program with vi2 preloaded and a NOP instead of the ILW: no stall, backup still live, old vi1 (0) != 5.
    { Vu& v = prog(); vi(v, 2, 5);
      put(v, 1, IADDIU(1, 0, 5), UPPER_NOP); put(v, 2, IBEQ(1, 2, 2), UPPER_NOP);
      put(v, 3, MARK(6), UPPER_NOP); put(v, 4, MARK(7), UPPER_NOP); put_end(v, 5); run(v);
      CHECK_EQ(vi(v, 7), 1); }
}

// ================================================================================================
// 5. E-bit, I-bit, XGKICK, XTOP, XITOP
// ================================================================================================
TEST(ebit_delay_slot_executes_next_pair_does_not)
{
    Vu& v = prog();
    put(v, 0, MARK(1), UPPER_NOP);
    put(v, 1, MARK(2), UPPER_NOP | kUpperE); // the E-bit pair's own lower op runs
    put(v, 2, MARK(3), UPPER_NOP);           // delay slot: runs
    put(v, 3, MARK(4), UPPER_NOP);           // never
    uint32_t n = run(v);
    CHECK_EQ(n, 3); CHECK_EQ(vi(v, 1), 1); CHECK_EQ(vi(v, 2), 1); CHECK_EQ(vi(v, 3), 1); CHECK_EQ(vi(v, 4), 0);
    CHECK(!v.running);
}
TEST(ebit_on_first_pair)
{
    Vu& v = prog(); put(v, 0, MARK(1), UPPER_NOP | kUpperE); put(v, 1, MARK(2), UPPER_NOP); put(v, 2, MARK(3), UPPER_NOP);
    CHECK_EQ(run(v), 2); CHECK_EQ(vi(v,1), 1); CHECK_EQ(vi(v,2), 1); CHECK_EQ(vi(v,3), 0);
}
TEST(ebit_with_branch_in_delay_slot_redirects_tpc_only)
{
    // [INT1]:259-279 / vu_run: a branch in the E-bit delay slot still sets TPC; its own delay slot never runs.
    Vu& v = prog();
    put(v, 0, LOWER_NOP, UPPER_NOP | kUpperE);
    put(v, 1, B(10), UPPER_NOP);
    put(v, 2, MARK(5), UPPER_NOP);
    uint32_t n = run(v);
    CHECK_EQ(n, 2); CHECK_EQ(vi(v, 5), 0); CHECK_EQ(vi(v, REG_TPC), (1 + 1 + 10) * 8); CHECK_EQ(v.branch, 0);
}
TEST(ebit_flushes_flag_pipeline_and_advances_cycle)
{
    // ADD at c1; E pair c2; delay slot c3. _vuFlushAll ([OPS]:130-186) delivers the MAC flags and moves the
    // cycle counter to when they would have landed (1 + 4 = 5).
    Vu& v = prog();
    set_vf_bits4(v, 1, FM1, 0, 0, 0); set_vf_bits4(v, 2, FM1, 0, 0, 0);
    put(v, 0, LOWER_NOP, ADD(X, 3, 1, 2)); // -1 + -1 = -2, sign flag on x
    put_end(v, 1);
    run(v);
    CHECK_EQ(vi(v, REG_MAC_FLAG), 0x0080); CHECK_EQ(v.cycle, 5); CHECK_EQ(vf_bits(v, 3, 0), FM2);
}
TEST(ebit_clears_backup_window) { Vu& v = prog(); put(v,0,IADDIU(1,0,5),UPPER_NOP|kUpperE); run(v); CHECK_EQ(v.VIBackupCycles, 0); } // [INT1]:192
TEST(loi_loads_lower_word_into_I)
{
    Vu& v = prog();
    put(v, 0, 0x3F800000u, UPPER_NOP | kUpperI);
    put_end(v, 1);
    run(v);
    CHECK_EQ(vi(v, REG_I), 0x3F800000u); CHECK_EQ(v.unknown_ops, 0); // [INT1]:74-87
}
TEST(loi_lower_word_is_not_executed)
{
    Vu& v = prog();
    put(v, 0, IADDIU(1, 0, 5), UPPER_NOP | kUpperI); // would be an IADDIU if it were executed
    put_end(v, 1);
    run(v);
    CHECK_EQ(vi(v, 1), 0); CHECK_EQ(vi(v, REG_I), IADDIU(1, 0, 5));
}
TEST(loi_any_bit_pattern_including_nan)
{
    Vu& v = prog();
    put(v, 0, 0x7FA55A5Au, UPPER_NOP | kUpperI);
    put(v, 1, 0xFFFFFFFFu, UPPER_NOP | kUpperI | kUpperE);
    put(v, 2, 0x00000001u, UPPER_NOP | kUpperI);
    run(v);
    CHECK_EQ(vi(v, REG_I), 1u);
    CHECK_EQ(v.unknown_ops, 0);
}
TEST(loi_with_upper_op_still_executes_upper)
{
    Vu& v = prog(); set_vf_bits4(v, 1, F1, 0, 0, 0); set_vf_bits4(v, 2, F1, 0, 0, 0);
    put(v, 0, 0x40490FDBu, ADD(X, 3, 1, 2) | kUpperI);
    put_end(v, 1);
    run(v);
    CHECK_EQ(vf_bits(v, 3, 0), F2); CHECK_EQ(vi(v, REG_I), 0x40490FDBu);
}
TEST(i_bit_not_set_executes_lower) { Vu& v = prog(); put(v,0,IADDIU(1,0,5),UPPER_NOP); put_end(v,1); run(v); CHECK_EQ(vi(v,1), 5); }
TEST(xgkick_latches_address_masked_to_10_bits)
{
    Vu& v = fresh(1);
    vi(v, 1, 0x0123); exec(v, XGKICK(1));
    CHECK_EQ(v.xgkickenable, 1); CHECK_EQ(v.xgkickaddr, 0x1230); CHECK_EQ(v.xgkickdiff, 0x4000 - 0x1230); // [OPS]:1909-1928
    CHECK_EQ(v.xgkickendpacket, 0); CHECK_EQ(v.xgkicksizeremaining, 0); CHECK_EQ(v.xgkickcyclecount, 1);
}
TEST(xgkick_address_wrap)
{
    Vu& v = fresh(1);
    vi(v, 1, 0x7FF); exec(v, XGKICK(1)); CHECK_EQ(v.xgkickaddr, 0x3FF0); // (0x7FF & 0x3FF)*16
    vi(v, 1, 0x400); exec(v, XGKICK(1)); CHECK_EQ(v.xgkickaddr, 0);
    vi(v, 1, 0xFFFF); exec(v, XGKICK(1)); CHECK_EQ(v.xgkickaddr, 0x3FF0);
    vi(v, 1, 0); exec(v, XGKICK(1)); CHECK_EQ(v.xgkickaddr, 0);           // vi0 reads as 0
}
TEST(xgkick_second_kick_flushes_first)
{
    Vu& v = fresh(1); vi(v, 1, 1);
    exec(v, XGKICK(1)); CHECK_EQ(v.xgkick_flushes, 0);
    exec(v, XGKICK(1)); CHECK_EQ(v.xgkick_flushes, 1); // _vuXGKICKTransfer(0, true) ([OPS]:1911-1912)
}
TEST(xgkick_pending_is_flushed_at_program_end)
{
    Vu& v = prog(); vi(v, 1, 2);
    put(v, 0, XGKICK(1), UPPER_NOP);
    put_end(v, 1);
    run(v);
    CHECK_EQ(v.xgkick_flushes, 1); CHECK_EQ(v.xgkickenable, 0); // [INT1]:196-197
}
TEST(xgkick_is_nop_on_vu0) { Vu& v = fresh(0); vi(v,1,5); exec(v, XGKICK(1)); CHECK_EQ(v.xgkickenable, 0); } // VU0MI_XGKICK empty ([OPS]:3045)
TEST(xgkick_read_pointer_advance_wraps_16k) { CHECK_EQ(vu_xgkick_advance(0x3FE0, 4), 0x20); CHECK_EQ(vu_xgkick_advance(0, 0x400), 0); } // [OPS]:1882
TEST(xitop_xtop_truncate_to_16_bits)
{
    Vu& v = fresh(1); v.vif_itop = 0x12345; v.vif_top = 0x2ABCD;
    exec(v, XITOP(1)); CHECK_EQ(vi_us(v, 1), 0x2345);
    exec(v, XTOP(2)); CHECK_EQ(vi_us(v, 2), 0xABCD); // [OPS]:1807-1816, 1930-1939
}
TEST(xitop_xtop_vi0_dest_ignored) { Vu& v = fresh(1); v.vif_itop = 3; v.vif_top = 4; exec(v, XITOP(0)); exec(v, XTOP(0)); CHECK_EQ(vi(v,0), 0); }
TEST(xtop_is_nop_on_vu0_xitop_is_not)
{
    Vu& v = fresh(0); v.vif_top = 0x55; v.vif_itop = 0x66; vi(v, 1, 0x1111); vi(v, 2, 0x2222);
    exec(v, XTOP(1)); CHECK_EQ(vi(v, 1), 0x1111);      // VU0MI_XTOP empty ([OPS]:3046)
    exec(v, XITOP(2)); CHECK_EQ(vi(v, 2), 0x66);
}

// ================================================================================================
// 6. Flag pipelines. ADD/SUB/CLIP/FSSET/FCSET feed a 4-deep pipe ([OPS]:325-349 _vuAddFMACStalls Cycle=4);
//    a flag-read op issued at cycle C sees every producer issued at cycle <= C-4 ([OPS]:37-72
//    _vuFMACflush). [TEK]: "every modification to the MAC flags has a delay of four cycles (not necessarily
//    four instructions)". Pair p executes at cycle p+1 when nothing stalls.
// ================================================================================================
static void add_x(Vu& v, uint32_t pair, uint32_t fd, uint32_t a, uint32_t b, uint32_t fsreg, uint32_t ftreg)
{
    set_vf_bits4(v, fsreg, a, 0, 0, 0);
    set_vf_bits4(v, ftreg, b, 0, 0, 0);
    put(v, pair, LOWER_NOP, ADD(X, fd, fsreg, ftreg));
}
TEST(mac_flag_values_for_add_results)
{
    // Pure-flag semantics, derived from VU_MAC_UPDATE ([FLG]:15-47) and VU_STAT_UPDATE ([FLG]:89-97); x lane = shift 3.
    Vu& v = fresh(1);
    set_vf_bits4(v, 1, FM1, 0, 0, 0); set_vf_bits4(v, 2, FM1, 0, 0, 0);
    v.code = ADD(X, 3, 1, 2); vu_exec_upper(v);
    CHECK_EQ(vf_bits(v, 3, 0), FM2); CHECK_EQ(v.macflag, 0x0080); CHECK_EQ(v.statusflag, 0x2);      // S on x: 0x10<<3
    set_vf_bits4(v, 1, F1, 0, 0, 0); v.code = ADD(X, 3, 1, 2); vu_exec_upper(v);                  // 1 + -1 = +0
    CHECK_EQ(v.macflag, 0x0008); CHECK_EQ(v.statusflag, 0x1);                                      // Z on x: 0x0001<<3
    set_vf_bits4(v, 1, F1, 0, 0, 0); set_vf_bits4(v, 2, F1, 0, 0, 0); v.code = ADD(X, 3, 1, 2); vu_exec_upper(v);
    CHECK_EQ(v.macflag, 0); CHECK_EQ(v.statusflag, 0);
    set_vf_bits4(v, 1, FMAX, 0, 0, 0); set_vf_bits4(v, 2, FMAX, 0, 0, 0); v.code = ADD(X, 3, 1, 2); vu_exec_upper(v);
    CHECK_EQ(v.macflag, 0x8000); CHECK_EQ(v.statusflag, 0x8); CHECK_EQ(vf_bits(v, 3, 0), FMAX);  // O on x: 0x1000<<3, result clamped
}
TEST(mac_flag_pipeline_flag_read_sees_issue_minus_4)
{
    // ADD(-2) at p0 (c1). FMAND readers at p1..p5: only the readers at cycle >= 5 (p4, p5) see it.
    Vu& v = prog(); vi(v, 2, 0xFFFF);
    add_x(v, 0, 3, FM1, FM1, 1, 2);
    for (uint32_t k = 1; k <= 5; k++)
        put(v, k, FMAND(10 + k, 2), UPPER_NOP);
    put_end(v, 6);
    run(v);
    CHECK_EQ(vi(v, 11), 0); CHECK_EQ(vi(v, 12), 0); CHECK_EQ(vi(v, 13), 0); // c2,c3,c4: 4-1 < 4 -> old (0)
    CHECK_EQ(vi(v, 14), 0x80); CHECK_EQ(vi(v, 15), 0x80);                     // c5, c6
}
TEST(mac_flag_pipeline_four_instances_in_flight)
{
    // Four different MAC values issued on c1..c4 ; readers at p4..p7 (c5..c8) each see the instance issued 4 earlier.
    Vu& v = prog(); vi(v, 2, 0xFFFF);
    add_x(v, 0, 3, FM1, FM1, 1, 2);       // A: -2  -> 0x0080
    add_x(v, 1, 4, F1, FM1, 7, 8);        // B:  0  -> 0x0008
    add_x(v, 2, 5, F1, F1, 9, 11);        // C: +2  -> 0x0000
    add_x(v, 3, 6, FMAX, FMAX, 12, 13);   // D: ovf -> 0x8000
    for (uint32_t k = 4; k <= 7; k++)
        put(v, k, FMAND(k, 2), UPPER_NOP);
    put_end(v, 8);
    run(v);
    CHECK_EQ(vi(v, 4), 0x0080); CHECK_EQ(vi(v, 5), 0x0008); CHECK_EQ(vi(v, 6), 0x0000); CHECK_EQ(vi(v, 7), 0x8000);
}
TEST(mac_flag_pipeline_reader_before_any_delivery_sees_initial)
{
    Vu& v = prog(); vi(v, 2, 0xFFFF); vi(v, REG_MAC_FLAG, 0x0F0F);
    add_x(v, 0, 3, FM1, FM1, 1, 2);
    put(v, 1, FMAND(4, 2), UPPER_NOP); put(v, 2, FMEQ(5, 2), UPPER_NOP); put(v, 3, FMOR(6, 2), UPPER_NOP);
    put_end(v, 4);
    run(v);
    CHECK_EQ(vi(v, 4), 0x0F0F); CHECK_EQ(vi(v, 6), 0xFFFF);
}
TEST(flag_read_in_same_pair_as_producer_sees_old)
{
    Vu& v = prog(); vi(v, 2, 0xFFFF);
    set_vf_bits4(v, 1, FM1, 0, 0, 0); set_vf_bits4(v, 2, FM1, 0, 0, 0);
    put(v, 0, FMAND(4, 2), ADD(X, 3, 1, 2));
    for (uint32_t k = 1; k <= 3; k++) put(v, k, FMAND(4 + k, 2), UPPER_NOP);
    put(v, 4, FMAND(8, 2), UPPER_NOP);
    put_end(v, 5);
    run(v);
    CHECK_EQ(vi(v, 4), 0); CHECK_EQ(vi(v, 7), 0); CHECK_EQ(vi(v, 8), 0x80);
}
TEST(mac_flag_cycles_not_instructions_stall_shortens_the_wait)
{
    // [TEK]: "a delay of four cycles (not necessarily four instructions)". ADD vf3 at c1; p1 MOVE reads vf3 -> FMAC stall
    // to c5 ([OPS]:210-232); the FMAND at p2 (c6) therefore already sees the flags though only 2 pairs followed the ADD.
    Vu& v = prog(); vi(v, 2, 0xFFFF);
    add_x(v, 0, 3, FM1, FM1, 1, 2);
    put(v, 1, MOVE(XYZW, 4, 3), UPPER_NOP);
    put(v, 2, FMAND(5, 2), UPPER_NOP);
    put_end(v, 3);
    run(v);
    CHECK_EQ(vi(v, 5), 0x80); CHECK_EQ(vf_bits(v, 4, 0), FM2);
    CHECK_EQ(v.steps, 5);
}
TEST(status_flag_sticky_bits_and_pipeline)
{
    // ADD(-2): status 0x2; delivered as (old & 0xFF0) | 0x2 | (0x2 << 6) = 0x82 ([OPS]:56-58)
    Vu& v = prog();
    add_x(v, 0, 3, FM1, FM1, 1, 2);
    put(v, 3, FSAND(10, 0xFFF), UPPER_NOP);
    put(v, 4, FSAND(11, 0xFFF), UPPER_NOP);
    put_end(v, 5);
    run(v);
    CHECK_EQ(vi(v, 10), 0); CHECK_EQ(vi(v, 11), 0x82);
}
TEST(status_flag_sticky_survive_later_clean_result)
{
    // A later +2 result clears S/Z/U/O but the sticky half keeps the earlier S ([TEK] "sticky flags ... ORed").
    Vu& v = prog();
    add_x(v, 0, 3, FM1, FM1, 1, 2);       // S, sticky S -> 0x82
    add_x(v, 1, 4, F1, F1, 7, 8);         // clean -> status low 0, sticky preserved (old & 0xFF0) -> 0x80
    put(v, 5, FSAND(10, 0xFFF), UPPER_NOP);
    put(v, 6, FSEQ(11, 0x080), UPPER_NOP);
    put_end(v, 7);
    run(v);
    CHECK_EQ(vi(v, 10), 0x80); CHECK_EQ(vi(v, 11), 1);
}
TEST(status_flag_zero_and_overflow_values)
{
    { Vu& v = prog(); add_x(v, 0, 3, F1, FM1, 1, 2); put(v, 4, FSAND(10, 0xFFF), UPPER_NOP); put_end(v, 5); run(v); CHECK_EQ(vi(v, 10), 0x41); }   // Z | ZS(0x40)
    { Vu& v = prog(); add_x(v, 0, 3, FMAX, FMAX, 1, 2); put(v, 4, FSAND(10, 0xFFF), UPPER_NOP); put_end(v, 5); run(v); CHECK_EQ(vi(v, 10), 0x208); } // O | OS(0x200)
}
TEST(fsset_sets_sticky_half_via_pipeline)
{
    // FSSET at p0: working status = (imm & 0xFC0) | (status & 0x3F); delivered with the FSSET branch of _vuFMACflush:
    // (old & 0x30) | (st & 0xFC0) | (st & 0xF) ([OPS]:55-56).
    Vu& v = prog();
    put(v, 0, FSSET(0xFC0), UPPER_NOP);
    put(v, 3, FSAND(10, 0xFFF), UPPER_NOP);
    put(v, 4, FSAND(11, 0xFFF), UPPER_NOP);
    put_end(v, 5);
    run(v);
    CHECK_EQ(vi(v, 10), 0); CHECK_EQ(vi(v, 11), 0xFC0);
}
TEST(fsset_overrides_sticky_bits_that_adds_set)
{
    Vu& v = prog();
    add_x(v, 0, 3, FM1, FM1, 1, 2);       // 0x82 delivered at c5
    put(v, 1, FSSET(0x040), UPPER_NOP);   // working = 0x040 | (0x2 & 0x3F) = 0x042; delivered at c6 with the FSSET rule
    put(v, 5, FSAND(10, 0xFFF), UPPER_NOP);  // c6 -> sees FSSET's
    put_end(v, 6);
    run(v);
    CHECK_EQ(vi(v, 10), 0x042); // (0x82 & 0x30) | (0x042 & 0xFC0) | (0x042 & 0xF)
}
TEST(clip_flag_values_and_history)
{
    // CLIP vf1.xyz against vf2.w = 1.0 ([OPS]:909-926). Flag layout [TEK]: bit0 +x, bit1 -x, bit2 +y, bit3 -y, bit4 +z, bit5 -z.
    Vu& v = fresh(1);
    set_vf_bits4(v, 2, 0, 0, 0, F1);
    set_vf_bits4(v, 1, F2, 0, FM2, 0);
    v.code = CLIP(1, 2); vu_exec_upper(v);
    CHECK_EQ(v.clipflag, 0x21); // +x (x=2.0 > 1.0) and -z (z=-2.0, |z| > 1.0)
    set_vf_bits4(v, 1, FM2, F2, 0, 0); v.code = CLIP(1, 2); vu_exec_upper(v);
    CHECK_EQ(v.clipflag, (0x21u << 6) | 0x02 | 0x04); // history shifts left 6; -x and +y
    for (int k = 0; k < 3; k++) { v.code = CLIP(1, 2); vu_exec_upper(v); }
    CHECK_EQ(v.clipflag & ~0xFFFFFFu, 0);              // 24-bit register
}
TEST(clip_flag_pipeline_flag_read_sees_issue_minus_4)
{
    Vu& v = prog();
    set_vf_bits4(v, 2, 0, 0, 0, F1); set_vf_bits4(v, 1, F2, 0, 0, 0); set_vf_bits4(v, 3, 0, 0, FM2, 0);
    put(v, 0, LOWER_NOP, CLIP(1, 2));  // 0x01
    put(v, 1, LOWER_NOP, CLIP(3, 2));  // (0x01<<6) | 0x20 = 0x60
    put(v, 3, FCGET(10), UPPER_NOP);   // c4: nothing yet
    put(v, 4, FCGET(11), UPPER_NOP);   // c5: first CLIP
    put(v, 5, FCGET(12), UPPER_NOP);   // c6: second CLIP
    put_end(v, 6);
    run(v);
    CHECK_EQ(vi(v, 10), 0); CHECK_EQ(vi(v, 11), 0x001); CHECK_EQ(vi(v, 12), 0x060);
}
TEST(fcset_delivery_follows_clip_delivery)
{
    // CLIP (c1) delivers 0x01 at c5; FCSET (c2) delivers 0xABC at c6 (its flagreg carries the clip bit, [OPS]:51-52).
    Vu& v = prog();
    set_vf_bits4(v, 2, 0, 0, 0, F1); set_vf_bits4(v, 1, F2, 0, 0, 0);
    put(v, 0, LOWER_NOP, CLIP(1, 2));
    put(v, 1, FCSET(0xABC), ADD(X, 3, 2, 2));
    put(v, 4, FCGET(10), UPPER_NOP);   // c5: CLIP's
    put(v, 5, FCGET(11), UPPER_NOP);   // c6: FCSET's
    put_end(v, 6);
    run(v);
    CHECK_EQ(vi(v, 10), 0x001); CHECK_EQ(vi(v, 11), 0xABC);
}
TEST(fcset_pipeline_then_fcand_fceq_fcor)
{
    // FCSET(0x0F0F0F) at p0 (c1) is visible to a reader at cycle >= 5 (pair >= 4); readers all write vi1.
    auto fc = [](uint32_t k, uint32_t op) { Vu& v = prog(); put(v, 0, FCSET(0x0F0F0F), UPPER_NOP); put(v, k, op, UPPER_NOP); put_end(v, k + 1); run(v); return vi(v, 1); };
    CHECK_EQ(fc(3, FCAND(0x00000F)), 0); CHECK_EQ(fc(4, FCAND(0x00000F)), 1);
    CHECK_EQ(fc(3, FCEQ(0x0F0F0F)), 0);  CHECK_EQ(fc(4, FCEQ(0x0F0F0F)), 1);
    CHECK_EQ(fc(3, FCOR(0xF0F0F0)), 0);  CHECK_EQ(fc(4, FCOR(0xF0F0F0)), 1);
    CHECK_EQ(fc(4, FCOR(0xF0F0E0)), 0);
}
TEST(clip_and_fcget_in_same_pair_lower_sees_old)
{
    Vu& v = prog(); vi(v, REG_CLIP_FLAG, 0x123);
    set_vf_bits4(v, 2, 0, 0, 0, F1); set_vf_bits4(v, 1, F2, 0, 0, 0);
    put(v, 0, FCGET(10), CLIP(1, 2));
    put_end(v, 1);
    run(v);
    CHECK_EQ(vi(v, 10), 0x123); CHECK_EQ(vi(v, REG_CLIP_FLAG), 0x01); // flushed by the E-bit end
}

// ================================================================================================
// 7. Pair-level interactions in [INT1]:88-162
// ================================================================================================
TEST(upper_and_lower_writing_same_vf_drops_lower)
{
    Vu& v = prog();
    set_vf_bits4(v, 1, F1, F1, F1, F1); set_vf_bits4(v, 2, F1, F1, F1, F1);
    put(v, 0, MOVE(XYZW, 3, 1), ADD(XYZW, 3, 1, 2)); // both write vf3: the lower op is discarded ([INT1]:96-101)
    put_end(v, 1);
    run(v);
    CHECK(vf_is(v, 3, F2, F2, F2, F2));
}
TEST(lower_reading_vf_written_by_upper_sees_old_value)
{
    Vu& v = prog();
    set_vf_bits4(v, 1, F1, F1, F1, F1); set_vf_bits4(v, 2, F1, F1, F1, F1); set_vf_bits4(v, 3, 0x77, 0x77, 0x77, 0x77);
    put(v, 0, MOVE(XYZW, 4, 3), ADD(XYZW, 3, 1, 2)); // lower MOVE reads vf3 while the upper ADD writes it ([INT1]:102-107)
    put_end(v, 1);
    run(v);
    CHECK(vf_is(v, 4, 0x77, 0x77, 0x77, 0x77)); CHECK(vf_is(v, 3, F2, F2, F2, F2));
}
TEST(plain_pair_costs_one_cycle_each)
{
    Vu& v = prog(); put_end(v, 3); run(v);
    CHECK_EQ(v.steps, 5); CHECK_EQ(v.cycle, 5); // vu1Exec: cycle++ per pair ([INT1]:214)
}
TEST(unknown_ops_are_counted_not_executed)
{
    Vu& v = prog();
    put(v, 0, 0x7C000000u, UPPER_NOP);          // lower opcode 0x3E: unassigned in LOWER_OPCODE
    put(v, 1, LOWER_NOP, 0x00000000u);          // upper ADDx: outside this model
    put_end(v, 2);
    run(v);
    CHECK_EQ(v.unknown_ops, 2);
}
TEST(vi0_never_written_by_any_vi_writing_op)
{
    Vu& v = prog();
    v.vif_top = 1; v.vif_itop = 1; qw(v, 0, 1, 1, 1, 1);
    set_vf_bits4(v, 1, 1, 1, 1, 1);
    const uint32_t ops[] = {IADD(0, 1, 1), ISUB(0, 1, 1), IADDI(0, 1, 1), IADDIU(0, 1, 1), ISUBIU(0, 1, 1), IAND(0, 1, 1), IOR(0, 1, 1),
                            MTIR(0, 0, 1), ILW(XYZW, 0, 0, 0), ILWR(XYZW, 0, 0), XITOP(0), XTOP(0), FSAND(0, 0xFFF), FSOR(0, 1), FSEQ(0, 0),
                            FMAND(0, 0), FMOR(0, 0), FMEQ(0, 0), FCGET(0)};
    for (uint32_t w : ops) { vi(v, 1, 1); exec(v, w); }
    CHECK_EQ(vi(v, 0), 0);
}

// ================================================================================================
int main()
{
    for (const TestReg& t : registry())
    {
        g_cur = t.name;
        const int before = g_fail;
        t.fn();
        g_tests++;
        if (g_fail != before)
            printf("  ^^ test %s failed\n", t.name);
    }
    printf("vu_intctrl: %d tests, %d checks, %d failures (sizeof(void*)=%d)\n", g_tests, g_checks, g_fail, int(sizeof(void*)));
    // Result digest so 32/64-bit and -O0/-O2 runs can be compared for identical behaviour: the
    // register file of one deterministic run mixed into a hash.
    uint32_t h = 2166136261u;
    for (const TestReg& t : registry())
        for (const char* p = t.name; *p; ++p) h = (h ^ uint8_t(*p)) * 16777619u;
    {
        Vu& v = prog();
        v.vif_itop = 0x77; qw(v, 0, 1, 2, 3, 4);
        set_vf_bits4(v, 1, FM1, 0, 0, 0); set_vf_bits4(v, 2, FM1, 0, 0, 0);
        vi(v, 2, 0xFFFF);
        put(v, 0, XITOP(3), ADD(X, 3, 1, 2));
        put(v, 1, ILW(XYZW, 4, 0, 0), UPPER_NOP);
        put(v, 2, IBNE(4, 0, 3), UPPER_NOP);
        put(v, 5, FMAND(5, 2), UPPER_NOP);
        put(v, 6, FSAND(6, 0xFFF), UPPER_NOP);
        put_end(v, 7);
        run(v);
        for (uint32_t i = 0; i < 16; i++) h = (h ^ vi(v, i)) * 16777619u;
        h = (h ^ uint32_t(v.cycle)) * 16777619u;
        h = (h ^ vf_bits(v, 3, 0)) * 16777619u;
    }
    printf("digest %08x\n", h);
    return g_fail ? 1 : 0;
}
