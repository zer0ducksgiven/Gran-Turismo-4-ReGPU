#ifdef __cplusplus
extern "C" {
#endif
unsigned int gt4_ipu_rd(unsigned int); void gt4_ipu_wr(unsigned int, unsigned int);
unsigned long long gt4_ipu_rd64(unsigned int);
#ifdef __cplusplus
}
#endif
typedef int s32;

extern void func_005AEB68(s32);

s32 func_0054D070(s32 unused, s32 arg) {
    if (gt4_ipu_rd(0x10002010) & 0x4000)
        func_005AEB68(arg);
    __asm__ volatile("sync
	ei");
    return 0;
}
