#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
/* compiler: ee-gcc2.96-no-strict-aliasing */
extern int D_0086F608;
extern int D_0086F60C;
#define CTRL ((int)gt4_ipu_rd(0x10002010))
extern "C" void func_0054D530(int x, int y) {
    D_0086F608 = x;
    D_0086F60C = y;
    while (CTRL < 0) {}
    unsigned int low = D_0086F608 & 0x1FF;
    unsigned int high = (D_0086F60C << 16) & 0x01FF0000;
    unsigned int command = 0x90000000;
    command |= low;
    command |= high;
    gt4_ipu_wr(0x10002000, (unsigned int)(command));
    ((void)0);
    while (CTRL < 0) {}
}
