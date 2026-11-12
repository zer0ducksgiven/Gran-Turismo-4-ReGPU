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
struct Hook { int (*fn)(void *, int); void *arg; };
extern struct Hook D_0064C480;
static inline u32 fifo_count() { return ((gt4_ipu_rd(0x10002020)) >> 8) & 15; }
extern "C" void func_0054D888(void) {
    struct Hook *hook = &D_0064C480;
    while (fifo_count() == 0) {
        hook->fn(hook->arg, 0);
    }
}
