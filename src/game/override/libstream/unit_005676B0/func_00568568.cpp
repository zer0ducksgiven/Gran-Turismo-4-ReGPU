#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
#include "types.h"
extern "C" void func_0054D5C8(...);
extern "C" int func_00563198(int);
extern "C" void func_00563258(unsigned);
extern "C" int func_00568568(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3) {
    int total = 0;
    int value;
    while ((value = func_00563198(11)) < 24) {
        if (value != 15) total += 33;
        func_00563258(11);
    }
    if (value >= 1024) {
        func_00563258(1);
        return total + 1;
    }
    func_0054D5C8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    gt4_ipu_wr(0x10002000, (unsigned int)(0x30000000));
    ((void)0);
    func_0054D5C8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    return total + (int)(gt4_ipu_rd64(0x10002000) & 0xffff);
}
