#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
/* compiler: ee-gcc2.9-991111 */
/* Issue IPU FDEC with an eight-bit shift; preserve the original sync barrier.
   This helper does not wait for the decoder before issuing the command. */
typedef unsigned int u32;

void func_00563298(void) {
    gt4_ipu_wr(0x10002000, (unsigned int)(0x40000008));
    ((void)0);
}
