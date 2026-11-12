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
extern "C" int func_005684E0(int mode) {
    func_0054D5C8(mode);
    u32 temp = gt4_ipu_rd(0x10002010);
    temp = (temp & 0xF8FFFFFF) | ((mode << 24) & 0x07000000);
    gt4_ipu_wr(0x10002010, (unsigned int)(temp));
    ((void)0);
    func_0054D5C8(mode);
    temp = 0x34000000;
    gt4_ipu_wr(0x10002000, (unsigned int)(temp));
    ((void)0);
    func_0054D5C8(mode);
    return (int)(gt4_ipu_rd64(0x10002000) & 0xFFFF);
}
