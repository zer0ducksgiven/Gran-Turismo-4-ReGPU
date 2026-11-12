#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
#define IPU_CTRL ((int)gt4_ipu_rd(0x10002010))
#define IPU_BP (gt4_ipu_rd(0x10002020))

extern "C" void func_0054D888(...);

extern "C" void func_0054D5C8(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3)
{
    while (IPU_CTRL < 0) {
        if (((IPU_BP >> 8) & 0xF) == 0)
            func_0054D888(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    }
}
