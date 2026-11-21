/* compiler: ee-gcc2.96-no-strict-aliasing */
struct Ent { int a; int b; };
struct Arr { int n; Ent e[1]; };
struct S { char pad0[0x14]; int i14; int i18; };
extern "C" float func_003C8F90(void *, int, void *) throw();
extern "C" float func_003C96E0(Arr *, int, int, int, S *, int) throw();
/* GT4 port: the MIPS ends with `jal 3C96E0` and no later write to $f0, so func_003C96E0's float is
 * this function's result (func_003C9A38 reads it). Written void, the caller popped an empty x87
 * register (NaN). tools/check_int_returns.py */
extern "C" float func_003C9908(Arr *a, int a1, int a2, int a3, S *s, int t1)
{
    int idx[3];
    int cur = s->i18;
    idx[0] = cur - 1;
    idx[1] = cur;
    idx[2] = cur + 1;
    if (idx[0] < 0) idx[0] = a->n - 1;
    if (idx[2] >= a->n) idx[2] = 0;
    float f = func_003C8F90(&a->e[idx[1]], a3, &a->e[idx[0]]);
    if (f < func_003C8F90(&a->e[idx[1]], a3, &a->e[idx[2]])) cur = idx[2];
    s->i14 = cur;
    return func_003C96E0(a, a1, a2, a3, s, t1);
}
