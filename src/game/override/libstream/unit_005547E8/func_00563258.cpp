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

extern "C" void func_0054D5C8(...);

extern "C" void func_00563258(u32 arg) {
    func_0054D5C8(arg);
    gt4_ipu_wr(0x10002000, (unsigned int)((arg & 0x7F) | 0x40000000));
    ((void)0);
}
