/* The EE C library's soft-float double helpers. The EE FPU is single precision only, so gcc
 * lowers `double` arithmetic to these calls, with each double held whole in one 64-bit GPR.
 * Natively a double is a long long of the same bits. */
#include <string.h>

/* 0x0057FB50: float -> double (__extendsfdf2). The float comes in f12, the double goes out in
 * v0 (all 64 bits). Returned as a double: the recompiled callers (tools/gen_recomp.py
 * DP_DOUBLE_RET) read it from the x87 stack. As a long long they read whatever was left there,
 * a NaN, so the race sound update (0x3B5E80) took every car for one with its boost on
 * (func_00354EB0 != 0) and played the boost/induction loop in the in-car views. */
double sf_57FB50(float x) __asm__("_func_0057FB50");
double sf_57FB50(float x)
{
    return x;
}

/* 0x0057F6F8: compare two doubles (__cmpdf2 family): -1, 0 or 1, and 1 when either is a NaN
 * (the EE code's movn on its NaN test). */
int sf_57F6F8(long long a, long long b) __asm__("_func_0057F6F8");
int sf_57F6F8(long long a, long long b)
{
    double x, y;
    memcpy(&x, &a, 8);
    memcpy(&y, &b, 8);
    if (x != x || y != y)
        return 1;
    return x < y ? -1 : x > y ? 1 : 0;
}
