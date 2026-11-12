#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int); void gt4_ipu_wr128(unsigned int, const void *);
#ifdef __cplusplus
}
#endif
/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef unsigned int u128 __attribute__((mode(TI)));
extern u128 D_0064C410[4];
#define CTRL ((int)gt4_ipu_rd(0x10002010))
#define FIFO (gt4_ipu_rd(0x10007010))
extern "C" void func_0054D3A8(void) {
 while (CTRL < 0) {}
 gt4_ipu_wr128(0x10007010, &(D_0064C410[0]));
 ((void)0);
 gt4_ipu_wr128(0x10007010, &(D_0064C410[1]));
 ((void)0);
 gt4_ipu_wr128(0x10007010, &(D_0064C410[2]));
 ((void)0);
 gt4_ipu_wr128(0x10007010, &(D_0064C410[3]));
 ((void)0);
 while (CTRL < 0) {}
 gt4_ipu_wr(0x10002000, (unsigned int)(0x50000000));
 ((void)0);
 while (CTRL < 0) {}
}
