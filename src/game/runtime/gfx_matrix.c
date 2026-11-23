/* The graphics library's matrix stack (asm-only, VU0 macro code), from the R5900 disassembly.
 * On the EE the current matrix lives in VU0 registers vf28..vf31 (rows r0..r3; a vector v maps
 * to v.x*r0 + v.y*r1 + v.z*r2 + v.w*r3) and vi13 holds a per-matrix word, across calls. Natively
 * that state is gt4_vu0_m / gt4_vu0_vi13, shared by every native that reads those registers.
 * Each change sets the "matrix dirty" byte at scratchpad 0x70002000. */
typedef unsigned char u8;
typedef unsigned short u16;
#include "gt4_vu0.h"


#define S ((volatile u8 *)0x70002000)
#define DIRTY() (S[0] = 1)

static void Mul(float out[4][4], const float a[4][4], const float b[4][4]) /* out = a * b */
{
    float t[4][4];
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            out[i][j] = t[i][j];
}

/* 0x004A747C: rotation part to identity (w components kept, as vsub.xyz leaves them) */
void game_4A747C(void) __asm__("_func_004A747C");
void game_4A747C(void)
{
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            gt4_vu0_m[i][j] = i == j ? 1.0f : 0.0f;
    DIRTY();
}

/* 0x004A74A0: no translation */
void game_4A74A0(void) __asm__("_func_004A74A0");
void game_4A74A0(void)
{
    gt4_vu0_m[3][0] = gt4_vu0_m[3][1] = gt4_vu0_m[3][2] = 0.0f;
    DIRTY();
}

/* 0x004A74B4 / 0x004A7550: load / store the matrix */
void game_4A74B4(const float *m) __asm__("_func_004A74B4");
void game_4A74B4(const float *m)
{
    int i;
    for (i = 0; i < 16; i++)
        (&gt4_vu0_m[0][0])[i] = m[i];
    DIRTY();
}
void game_4A7550(float *m) __asm__("_func_004A7550");
void game_4A7550(float *m)
{
    int i;
    for (i = 0; i < 16; i++)
        m[i] = (&gt4_vu0_m[0][0])[i];
}

/* 0x004A7698: M = N * M (N applied first) */
void game_4A7698(const float (*n)[4]) __asm__("_func_004A7698");
void game_4A7698(const float (*n)[4])
{
    Mul(gt4_vu0_m, n, gt4_vu0_m);
    DIRTY();
}

/* 0x004A7774: M = M * N */
void game_4A7774(const float (*n)[4]) __asm__("_func_004A7774");
void game_4A7774(const float (*n)[4])
{
    Mul(gt4_vu0_m, gt4_vu0_m, n);
    DIRTY();
}

/* 0x004A7844: translate in the matrix's own frame: r3 += x*r0 + y*r1 + z*r2 */
void game_4A7844(float x, float y, float z) __asm__("_func_004A7844");
void game_4A7844(float x, float y, float z)
{
    int j;
    for (j = 0; j < 4; j++)
        gt4_vu0_m[3][j] = gt4_vu0_m[0][j] * x + gt4_vu0_m[1][j] * y + gt4_vu0_m[2][j] * z + gt4_vu0_m[3][j];
    DIRTY();
}

/* 0x004A7890: scale rows r0..r2 */
void game_4A7890(float x, float y, float z) __asm__("_func_004A7890");
void game_4A7890(float x, float y, float z)
{
    int j;
    for (j = 0; j < 4; j++)
    {
        gt4_vu0_m[0][j] *= x;
        gt4_vu0_m[1][j] *= y;
        gt4_vu0_m[2][j] *= z;
    }
    DIRTY();
}

/* 0x004A7A54: inverse of a rigid transform: the 3x3 transposed (w of r0..r2 cleared, as the
 * MMI shuffle does), translation -t through it (r3.w kept) */
void game_4A7A54(void) __asm__("_func_004A7A54");
void game_4A7A54(void)
{
    float r[3][4], t[3];
    int i, j;
    for (i = 0; i < 3; i++)
    {
        t[i] = -gt4_vu0_m[3][i];
        for (j = 0; j < 3; j++)
            r[i][j] = gt4_vu0_m[j][i];
        r[i][3] = 0.0f;
    }
    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++)
            gt4_vu0_m[i][j] = r[i][j];
    for (j = 0; j < 3; j++)
        gt4_vu0_m[3][j] = r[0][j] * t[0] + r[1][j] * t[1] + r[2][j] * t[2];
    DIRTY();
}

/* 0x004A7AA8: dst = v transformed by M */
void game_4A7AA8(float *dst, const float *v) __asm__("_func_004A7AA8");
void game_4A7AA8(float *dst, const float *v)
{
    float o[4];
    int j;
    for (j = 0; j < 4; j++)
        o[j] = v[0] * gt4_vu0_m[0][j] + v[1] * gt4_vu0_m[1][j] + v[2] * gt4_vu0_m[2][j] + v[3] * gt4_vu0_m[3][j];
    for (j = 0; j < 4; j++)
        dst[j] = o[j];
}

/* 0x004A5348: select matrix slot 0/1/2 (scratchpad +0xED0/+0xF10/+0xF50, their vi13 words at
 * +0xF90/+0xF92/+0xF94; current slot at +1): save the current one, load the new one. */
void game_4A5348(int slot) __asm__("_func_004A5348");
void game_4A5348(int slot)
{
    static const unsigned mat[3] = { 0xED0, 0xF10, 0xF50 }, vi[3] = { 0xF90, 0xF92, 0xF94 };
    const int cur = S[1], s = (u8)slot;
    const int c = cur == 0 ? 0 : cur == 1 ? 1 : 2, n = s == 0 ? 0 : s == 1 ? 1 : 2;
    float *save = (float *)(S + mat[c]), *load = (float *)(S + mat[n]);
    int i;
    if (cur == s)
        return;
    *(volatile u16 *)(S + vi[c]) = gt4_vu0_vi13;
    for (i = 0; i < 16; i++)
        save[i] = (&gt4_vu0_m[0][0])[i];
    for (i = 0; i < 16; i++)
        (&gt4_vu0_m[0][0])[i] = load[i];
    gt4_vu0_vi13 = *(volatile u16 *)(S + vi[n]);
    S[1] = (u8)s;
}

/* VU0 data memory (4 KB, 256 qwords), as far as the matrix push/pop microprograms use it */
#define g_vu0_mem GT4_VU0_DATA

/* 0x004A53F8: vcallms 0x900, push the matrix: sqi vf28..vf31, (vi13++) */
void game_4A53F8(void) __asm__("_func_004A53F8");
void game_4A53F8(void)
{
    int i, j;
    for (i = 0; i < 4; i++, gt4_vu0_vi13++)
        for (j = 0; j < 4; j++)
            g_vu0_mem[gt4_vu0_vi13 & 0xFF][j] = gt4_vu0_m[i][j];
}

/* 0x004A5400: mark the matrix dirty and vcallms 0x930, pop it: lqd vf31..vf28, (--vi13) */
void game_4A5400(void) __asm__("_func_004A5400");
void game_4A5400(void)
{
    int i, j;
    DIRTY();
    for (i = 3; i >= 0; i--) {
        --gt4_vu0_vi13;
        for (j = 0; j < 4; j++)
            gt4_vu0_m[i][j] = g_vu0_mem[gt4_vu0_vi13 & 0xFF][j];
    }
}

/* 0x004A7988 / 0x004A79B0 / 0x004A79D8: rotate the matrix about X / Y / Z by deg degrees.
 * func_004A7350 turns the angle into vf01 = (sin, cos) and VU0 programs 0x78 / 0xB8 / 0xF8 mix
 * two rows: a' = c*a + s*b, b' = c*b - s*a for (r1,r2), (r2,r0), (r0,r1). */
float sinf(float);
float cosf(float);
extern int gt4_trace_race(void);
extern void gt4_trace_logf(const char *fmt, ...);
/* GT4_TRACE_RACE=1: log the first rotations whose angle or matrix rows are not finite (task NAN) */
static void TraceRotate(int a, int b, float deg, float s, float c)
{
    static int n;
    int j, bad = !(deg - deg == 0.0f) || !(s - s == 0.0f);
    for (j = 0; j < 4; j++)
        bad |= !(gt4_vu0_m[a][j] - gt4_vu0_m[a][j] == 0.0f) || !(gt4_vu0_m[b][j] - gt4_vu0_m[b][j] == 0.0f);
    if (bad && n++ < 12) {
        unsigned du;
        __builtin_memcpy(&du, &deg, 4);
        gt4_trace_logf("rotate rows %d,%d deg %g (0x%08X) s %g c %g; row a %g %g %g %g row b %g %g %g %g", a, b, deg, du, s, c,
                       gt4_vu0_m[a][0], gt4_vu0_m[a][1], gt4_vu0_m[a][2], gt4_vu0_m[a][3],
                       gt4_vu0_m[b][0], gt4_vu0_m[b][1], gt4_vu0_m[b][2], gt4_vu0_m[b][3]);
    }
}
static void Rotate(int a, int b, float deg)
{
    const float r = deg * 0.0174532925f, s = sinf(r), c = cosf(r);
    int j;
    if (gt4_trace_race())
        TraceRotate(a, b, deg, s, c);
    DIRTY();
    for (j = 0; j < 4; j++) {
        const float x = gt4_vu0_m[a][j], y = gt4_vu0_m[b][j];
        gt4_vu0_m[a][j] = c * x + s * y;
        gt4_vu0_m[b][j] = c * y - s * x;
    }
}
void game_4A7988(float deg) __asm__("_func_004A7988");
void game_4A7988(float deg) { Rotate(1, 2, deg); }
void game_4A79B0(float deg) __asm__("_func_004A79B0");
void game_4A79B0(float deg) { Rotate(2, 0, deg); }
void game_4A79D8(float deg) __asm__("_func_004A79D8");
void game_4A79D8(float deg) { Rotate(0, 1, deg); }
void game_4A7988p(float deg) __asm__("__Z13func_004A7988f");
void game_4A7988p(float deg) { Rotate(1, 2, deg); }
void game_4A79B0p(float deg) __asm__("__Z13func_004A79B0f");
void game_4A79B0p(float deg) { Rotate(2, 0, deg); }
void game_4A79D8p(float deg) __asm__("__Z13func_004A79D8f");
void game_4A79D8p(float deg) { Rotate(0, 1, deg); }

/* 0x004AC034: copy 64 bytes (a matrix) from src to dst (lq/sq, or ldl/ldr + sdl/sdr when either side
 * is not 16-byte aligned); v0 = dst & 0xF from the delay slot. func_004A7B18 loads a matrix into
 * scratchpad +0x2B60 with it. The unaligned-dst path stores the third doubleword's high part with
 * `sdl $t1, 0xA7($a0)` where 0x17 was meant; kept, as the game does it. */
static void Sdr(u8 *a, unsigned long long r) /* low bytes of r up to a's doubleword end */
{
    unsigned k = (unsigned)a & 7, i;
    for (i = 0; i <= 7 - k; i++)
        a[i] = (u8)(r >> (8 * i));
}
static void Sdl(u8 *b, unsigned long long r) /* high bytes of r from b's doubleword start up to b */
{
    unsigned k = (unsigned)b & 7, i;
    for (i = 0; i <= k; i++)
        (b - k)[i] = (u8)(r >> (8 * (7 - k + i)));
}
int game_4AC034(u8 *dst, const u8 *src) __asm__("_func_004AC034");
int game_4AC034(u8 *dst, const u8 *src)
{
    unsigned long long d[8];
    unsigned i;
    __builtin_memcpy(d, src, 64);
    if (((unsigned)dst & 0xF) == 0)
        __builtin_memcpy(dst, d, 64);
    else
        for (i = 0; i < 8; i++) {
            Sdr(dst + 8 * i, d[i]);
            Sdl(dst + 8 * i + (i == 2 ? 0x97 : 7), d[i]);
        }
    return (int)((unsigned)dst & 0xF);
}
