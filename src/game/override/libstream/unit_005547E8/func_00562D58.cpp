#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
/* compiler: ee-gcc2.96-no-strict-aliasing */
/* Writes the low 7 bits of x to the hardware register at 0x10002000 between two calls of
   func_0054D5C8, with a sync after the store; the second call is a tail call. */
typedef unsigned int u32;

extern "C" void func_0054D5C8(void);

extern "C" void func_00562D58(u32 x) {
    func_0054D5C8();
    gt4_ipu_wr(0x10002000, (unsigned int)(x & 0x7F));
    ((void)0);
    return func_0054D5C8();
}
