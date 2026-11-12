#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
/* compiler: ee-gcc2.96-no-strict-aliasing */
extern "C" void func_0054D5C8(...);
extern "C" void func_00563258(unsigned int);

extern "C" void func_00562D20(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3)
{
    func_0054D5C8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    unsigned int low = gt4_ipu_rd(0x10002020) & 0x7F;
    return func_00563258(((low + 7) & 0xF8) - low);
}
