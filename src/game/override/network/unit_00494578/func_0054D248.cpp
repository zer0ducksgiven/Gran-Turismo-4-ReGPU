#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
/* compiler: ee-gcc2.96-no-strict-aliasing */
extern "C" void func_0054D888(...);
#define CTRL ((int)gt4_ipu_rd(0x10002010))
#define CMD (gt4_ipu_rd(0x10002000))
#define BP (gt4_ipu_rd(0x10002020))
extern "C" void func_0054D248(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3) {
    func_0054D888(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    unsigned int value=0x50000000;
    do {} while (CTRL < 0);
    gt4_ipu_wr(0x10002000, (unsigned int)(value));
    ((void)0);
    while (CTRL < 0) {
        value = BP;
        if (((value >> 8) & 15) == 0) func_0054D888(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    }
}
