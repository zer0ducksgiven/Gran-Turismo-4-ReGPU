#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef unsigned int u32;
typedef unsigned long long u64;

void func_0054D5C8();

u32 func_00563200(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3) {
    func_0054D5C8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    gt4_ipu_wr(0x10002000, (unsigned int)(0x40000000));
    ((void)0);
    func_0054D5C8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    return (u32)(gt4_ipu_rd64(0x10002000) & 0xFFFFFFFF) >> 8;
}
