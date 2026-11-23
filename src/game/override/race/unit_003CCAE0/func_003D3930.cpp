/* compiler: ee-gcc2.96-no-strict-aliasing */
/* MIPS: a0/a1 (self, out) and f12..f14 (dt, x, y) pass through untouched, f15 = 1.5 */
extern "C" int func_003D3950(float, float, float, float, void *, int *);
extern "C" int func_003D3930(void *self, int *out, float a, float b, float c) { return func_003D3950(a, b, c, 1.5f, self, out); }
