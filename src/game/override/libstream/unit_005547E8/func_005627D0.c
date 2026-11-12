#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
#include "types.h"

int func_005627D0(u32 stat, u32 mask) {
    u32 pcr = ((u32)gt4_ipu_rd(0x1000E020));
    if ((pcr & ~mask) & 0x3FF) {
        return 1;
    }
    gt4_ipu_wr(0x1000E020, (unsigned int)(pcr | mask));
    ((void)0);
    gt4_ipu_wr(0x1000E010, (unsigned int)(stat));
    ((void)0);
    return 0;
}
