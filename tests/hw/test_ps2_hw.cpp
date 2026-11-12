// Test for src/hal/ps2_hw.h. Every expected literal below is typed from a primary source, NOT copied
// from the header: ps2sdk common/include/ee_regs.h (A_EE_* lines cited) and ps2tek bit ranges.
// Build/run (32-bit and 64-bit):
//   tools/llvm/bin/clang++.exe --target=i686-pc-windows-msvc  -std=c++17 -DPS2_HW_SELFTEST tests/hw/test_ps2_hw.cpp -o t32.exe
//   tools/llvm/bin/clang++.exe --target=x86_64-pc-windows-msvc -std=c++17 -DPS2_HW_SELFTEST tests/hw/test_ps2_hw.cpp -o t64.exe
#include "../../src/hal/ps2_hw.h"

#include <cstdio>
#include <type_traits>

static int g_fail, g_checks;
#define CHECK_EQ(name, expected)                                                                        \
    do                                                                                                  \
    {                                                                                                   \
        ++g_checks;                                                                                     \
        if ((uint32_t)(name) != (uint32_t)(expected))                                                   \
        {                                                                                               \
            ++g_fail;                                                                                   \
            std::printf("FAIL %s = 0x%08X, source says 0x%08X\n", #name, (unsigned)(name), (unsigned)(expected)); \
        }                                                                                               \
    } while (0)

// every constant is exactly uint32_t on every host (no pointer-width dependence)
static_assert(std::is_same<decltype(PS2_GIF_STAT), const uint32_t>::value, "PS2_GIF_STAT must be uint32_t");
static_assert(std::is_same<decltype(PS2_D_STAT_CIM), const uint32_t>::value, "bits must be uint32_t");

int main()
{
    // ps2sdk common/include/ee_regs.h
    CHECK_EQ(PS2_T0_COUNT, 0x10000000);   // :14
    CHECK_EQ(PS2_IPU_CTRL, 0x10002010);   // :29
    CHECK_EQ(PS2_GIF_STAT, 0x10003020);   // :34
    CHECK_EQ(PS2_VIF1_STAT, 0x10003C00);  // :61
    CHECK_EQ(PS2_D2_CHCR, 0x1000A000);    // :101
    CHECK_EQ(PS2_D8_SADR, 0x1000D080);    // :127
    CHECK_EQ(PS2_D9_CHCR, 0x1000D400);    // :128
    CHECK_EQ(PS2_D_CTRL, 0x1000E000);     // :133
    CHECK_EQ(PS2_D_STAT, 0x1000E010);     // :134
    CHECK_EQ(PS2_D_ENABLEW, 0x1000F590);  // :188
    CHECK_EQ(PS2_GS_CSR, 0x12001000);     // :204
    // ps2tek bit ranges (DMAC I/O, GIF I/O, VIF I/O)
    CHECK_EQ(PS2_D_STAT_CIS, 0x000003FF); // bits 0-9
    CHECK_EQ(PS2_D_STAT_CIM, 0x03FF0000); // bits 16-25
    CHECK_EQ(PS2_CHCR_TAG, 0xFFFF0000);   // bits 16-31
    CHECK_EQ(PS2_GIF_STAT_FQC, 0x1F000000);  // bits 24-28
    CHECK_EQ(PS2_VIF_STAT_FQC, 0x1F000000);  // bits 24-28
    CHECK_EQ(PS2_GIF_STAT_APATH, 0x00000C00); // bits 10-11
    CHECK_EQ(PS2_INTC_VBLANK_S, 2);       // INTC bit 2
    CHECK_EQ(PS2_INTC_VU0WD, 14);         // INTC bit 14
    std::printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
