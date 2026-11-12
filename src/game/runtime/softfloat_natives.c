/* The EE C library's soft-float double helpers. The EE FPU is single precision only, so gcc
 * lowers `double` arithmetic to these calls, with each double held whole in one 64-bit GPR.
 * Natively a double is a long long of the same bits. */
#include <string.h>

/* 0x0057FB50: float -> double (__extendsfdf2). The float comes in f12, the double goes out in
 * v0 (all 64 bits). */
long long sf_57FB50(float x) __asm__("_func_0057FB50");
long long sf_57FB50(float x)
{
    double d = x;
    long long r;
    memcpy(&r, &d, 8);
    return r;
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
