#include "types.h"
/* GT4 port: the game heap's set-up. With the bigger grid option past eight cars the launcher maps more
   guest RAM than the PS2's 32 MB (src/hal/memory.cpp) and the heap runs on to its end: the PS2 heap
   ends at 0x01FF8000, under the EE main stack's 32 KB, which the port's native threads never use. */
extern "C" void func_005720F0(void *arg0, s32 arg1, s32 arg2);
extern "C" void func_005A48D8(void *arg0, s32 arg1, s32 arg2);
extern "C" unsigned gt4_guest_ram_top(void); /* src/hal/memory.cpp */
extern "C" void gt4_dbg(const char *, ...);
extern s32 D_0065586C;
extern s32 D_00655870;
extern char D_008744D0[];
extern "C" void func_00575C78(void) {
    s32 s0 = (D_0065586C + 0xF) & -0x10;
    s32 end = D_00655870;
    const unsigned top = gt4_guest_ram_top();
    if (top > 0x02000000u && (unsigned)end <= 0x02000000u) {
        end = (s32)top;
        gt4_dbg("heap: the game heap runs to %08X (%u MB of guest RAM)", top, top >> 20);
    }
    s32 s1 = (end - s0) & -0x10;
    func_005A48D8((void *)s0, 0, s1);
    if (D_008744D0 != 0) {
        return func_005720F0(D_008744D0, s0, s1);
    }
}
