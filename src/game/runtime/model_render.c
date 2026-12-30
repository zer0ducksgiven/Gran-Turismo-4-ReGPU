/* The 3D model renderer's asm-only pieces (VU0 macro code, MMI), from the R5900 disassembly:
 *   0x00455708 ModelSet2::_render   the model bytecode interpreter
 *   0x0049E3E0                      flush the context, load vf20..vf23 from ctx+0xFA0
 *   0x00454F40 / 0x00455000         depth of a point on screen, for level-of-detail choices
 *   0x00456918                      screen height of a unit step in view space (LOD scale)
 *   0x004A5BF8 pglLight, 0x004ABEC0 its vector parameters, 0x004A5ED8 cosine of an angle
 *   0x004A75D8                      rotate the matrix about an axis
 * VU0 state shared with the other natives: gt4_vu0_m is vf28..vf31 (gfx_matrix.c), gt4_vu0_vf
 * the other registers (vu_natives.c). */
typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned int u32;
typedef int s32;

#include "gt4_vu0.h"
float sqrtf(float);
float cosf(float);
float sinf(float);
float fabsf(float);

#define CTX ((u8 *)0x70002000)
#define GI(a) (*(s32 *)(a))
#define GF(a) (*(float *)(a))

void game_49E480(u8 *ctx) __asm__("_func_0049E480");
void game_4A5348(int slot) __asm__("_func_004A5348");
void game_4A53F8(void) __asm__("_func_004A53F8");
void game_4A5400(void) __asm__("_func_004A5400");
void game_4A74B4(const float *m) __asm__("_func_004A74B4");
void game_4A7698(const float (*n)[4]) __asm__("_func_004A7698");
void game_4A7844(float x, float y, float z) __asm__("_func_004A7844");
void game_4A7890(float x, float y, float z) __asm__("_func_004A7890");
void game_4A7988(float deg) __asm__("_func_004A7988");
void game_4A79B0(float deg) __asm__("_func_004A79B0");
void game_4A79D8(float deg) __asm__("_func_004A79D8");

float gt4_popup_open(int car, int on); /* hal/mod_cars.cpp */
int gt4_rygar_scene_model(const void *set, int index, const void *callback); /* rygar_scene.c: a car's lit lamps */
int gt4_rygar_scene_lit(int model, int shape);
void gt4_rygar_scene_unlit(void);

/* compiled from the decomp */
void func_004AB040(u32);
void func_004A1638(u32);
int func_00455040(void *);
s32 func_004A7C00(void);
void func_00455598(void *, int, int);
void func_004A7B40(float);
int func_0049D308(int);
void func_00456850(float);
int func_00499728(void *);
void func_0049CE88(s32);
int func_004A4050(u32);
void func_00457278(void *, void *, s32, void *);
s32 func_00454FB0(float);
int func_004A26F0(int);
void func_004A28B8(int, int);
void func_004A2858(int);
void func_004A2908(int, int);
void func_004A2980(int);
void func_004A29A8(u8);
void func_004A3020(float);
void func_0049CE58(int);
void func_0049CE10(s32);
void func_004A19B0(int);
void func_004A27C8(u32);
void func_0049F7A0(float, float, float);
int func_004A7CD0(void);
void func_004A60E0(float, float, float, float);
void func_004A6100(float, float, float, float);
void func_0049F3C0(u32, float);
void func_004ABE10(void *, void *, int, float);

static float RdF(const u8 *p)
{
    float f;
    __builtin_memcpy(&f, p, 4);
    return f;
}
static u32 RdU32(const u8 *p)
{
    u32 v;
    __builtin_memcpy(&v, p, 4);
    return v;
}
static int RdU16(const u8 *p) { return p[0] | p[1] << 8; }
static int RdS16(const u8 *p) { return (s16)(p[0] | p[1] << 8); }

/* 0x0049E3E0 */
void model_49E3E0(void) __asm__("_func_0049E3E0");
void model_49E3E0(void)
{
    int i;
    if (CTX[0])
        game_49E480(CTX);
    for (i = 0; i < 16; i++)
        (&gt4_vu0_vf[20][0])[i] = ((const float *)(CTX + 0xFA0))[i];
}

/* out = (p.xyz, 1) through the screen matrix vf24..vf27 */
static void ToScreen(float out[4], const u8 *p)
{
    const float x = RdF(p), y = RdF(p + 4), z = RdF(p + 8);
    int j;
    for (j = 0; j < 4; j++)
        out[j] = gt4_vu0_vf[24][j] * x + gt4_vu0_vf[25][j] * y + gt4_vu0_vf[26][j] * z + gt4_vu0_vf[27][j];
}

/* 0x0049B330: is no part of the box a..b on the screen's wrong side of all planes alike (1: it may be seen). The recompiled
 * func_0049B2C8 takes a corner at a time by the EE's sums, thousands of times a picture for a field of cars. Host floats here, and
 * that one where they could judge otherwise: a corner within a hundred-thousandth of a plane, or numbers too large for them.
 * (vf1 and the accumulator, its scratch, are not kept; the clip flags are.) */
typedef float V4 __attribute__((vector_size(16)));
extern u32 gt4_vu0_clip;
int game_49B2C8(int x, int xh, int y, int yh, int z, int zh, int, int, int, int, int) __asm__("_func_0049B2C8"); /* (three 64-bit words) */
extern int gt4_sift_check(void); /* src/hal/car_pool.cpp: GT4_SIFT_CHECK=1, both and compared */
extern void gt4_sift_told(int which, int wrong);
int model_49B330(const u8 *a, const u8 *b) __asm__("_func_0049B330");
int model_49B330(const u8 *a, const u8 *b)
{
    static const u8 corner[8] = { 0, 7, 4, 3, 2, 5, 6, 1 }; /* x, y, z from b: bits 0, 1, 2 */
    V4 m[4], x[2], y[2], z[2];
    float near_[4];
    u32 bits = 63, clip = gt4_vu0_clip;
    int i, j, close = 0;
    model_49E3E0();
    __builtin_memcpy(m, gt4_vu0_vf[24], sizeof m);
    x[0] = m[0] * RdF(a), x[1] = m[0] * RdF(b);
    y[0] = m[1] * RdF(a + 4), y[1] = m[1] * RdF(b + 4);
    z[0] = m[2] * RdF(a + 8), z[1] = m[2] * RdF(b + 8);
    for (j = 0; j < 4; j++)
        near_[j] = 1e-5f * (__builtin_fabsf(x[0][j]) + __builtin_fabsf(x[1][j]) + __builtin_fabsf(y[0][j]) + __builtin_fabsf(y[1][j]) +
                            __builtin_fabsf(z[0][j]) + __builtin_fabsf(z[1][j]) + __builtin_fabsf(m[3][j]));
    for (j = 0; j < 4; j++)
        close |= !(near_[j] < 1e25f); /* (or no number) */
    for (i = 0; i < 8 && bits && !close; i++)
    {
        const int c = corner[i];
        const V4 at = x[c & 1] + y[c >> 1 & 1] + z[c >> 2] + m[3];
        const float w = __builtin_fabsf(at[3]);
        u32 f = 0;
        close |= !(w > near_[3]); /* (its sign counts) */
        for (j = 0; j < 3; j++)
        {
            f |= (u32)(at[j] > w) << 2 * j | (u32)(at[j] < -w) << (2 * j + 1);
            close |= !(__builtin_fabsf(__builtin_fabsf(at[j]) - w) > near_[j] + near_[3]);
        }
        clip = (clip << 6 | f) & 0xFFFFFF;
        bits &= at[3] > 0.0f ? clip : (clip >> 1 | 42) ^ (clip << 1 | 21);
    }
    if (!close && !gt4_sift_check())
    {
        gt4_vu0_clip = clip;
        return bits == 0;
    }
    {
        const int quick = bits == 0;
        for (i = 0, bits = 63; i < 8 && bits; i++)
        {
            const int c = corner[i];
            bits &= (u32)game_49B2C8((int)RdU32(c & 1 ? b : a), 0, (int)RdU32((c & 2 ? b : a) + 4), 0, (int)RdU32((c & 4 ? b : a) + 8), 0, 0, 0, 0, 0, 0);
        }
        if (!close)
            gt4_sift_told(3, quick != (bits == 0) || clip != gt4_vu0_clip);
    }
    return bits == 0;
}

/* 0x00454F40: w of the point on screen, at least 0.0001 */
float model_454F40(const u8 *p) __asm__("_func_00454F40");
float model_454F40(const u8 *p)
{
    float v[4];
    model_49E3E0();
    ToScreen(v, p);
    return v[3] > 0.0001f ? v[3] : 0.0001f;
}

/* 0x00455000 (the decomp's version drops the pointer) */
float model_455000(const u8 *p, float size) __asm__("_func_00455000");
float model_455000(const u8 *p, float size)
{
    return GF(0x008465E4) * size / model_454F40(p);
}

/* 0x00456918 */
void model_456918(float scale) __asm__("_func_00456918");
void model_456918(float scale)
{
    float y1, y2;
    model_49E3E0();
    game_4A5348(1);
    /* (0,0,-1,1) and (0,-1,-1,1) through the matrix: only y is used */
    y1 = -gt4_vu0_m[2][1] + gt4_vu0_m[3][1];
    y2 = -gt4_vu0_m[1][1] - gt4_vu0_m[2][1] + gt4_vu0_m[3][1];
    game_4A5348(0);
    y1 = y1 * gt4_vu0_vf[20][1] + gt4_vu0_vf[21][1];
    y2 = y2 * gt4_vu0_vf[20][1] + gt4_vu0_vf[21][1];
    GF(0x008465E4) = fabsf((y2 - y1) * 1.4285714f) * scale;
}

/* 0x004A5ED8: func_004A7350 + VU0 program 0x58 give (sin, cos) of an angle in degrees; this
 * returns the cosine. */
float model_4A5ED8(float deg) __asm__("_func_004A5ED8");
float model_4A5ED8(float deg)
{
    return cosf(deg * 0.0174532925f);
}

/* 0x004A75D8: M = R * M, R the rotation by deg degrees about (x, y, z) */
void model_4A75D8(float deg, float x, float y, float z) __asm__("_func_004A75D8");
void model_4A75D8(float deg, float x, float y, float z)
{
    const float r = deg * 0.0174532925f, s = sinf(r), c = cosf(r);
    const float q = 1.0f / sqrtf(x * x + y * y + z * z);
    const float sn = s * q, k = (1.0f - c) * q * q;
    float m[4][4];
    m[0][0] = c + k * x * x;  m[0][1] = k * x * y + sn * z; m[0][2] = k * x * z - sn * y; m[0][3] = 0.0f;
    m[1][0] = k * y * x - sn * z; m[1][1] = c + k * y * y;  m[1][2] = k * y * z + sn * x; m[1][3] = 0.0f;
    m[2][0] = k * z * x + sn * y; m[2][1] = k * z * y - sn * x; m[2][2] = c + k * z * z;  m[2][3] = 0.0f;
    m[3][0] = m[3][1] = m[3][2] = 0.0f;
    m[3][3] = 1.0f;
    game_4A7698(m);
}

/* 0x004ABEC0: a light's vector parameters. Positions and directions go through the current
 * matrix (or the saved one at ctx+0xED0 when another slot is selected). */
static void LightVector(u8 *ctx, u8 *light, u32 param, const u8 *value)
{
    float v[4], o[4];
    const float (*m)[4];
    int i, j;
    for (i = 0; i < 4; i++)
        v[i] = RdF(value + i * 4);
    switch (param)
    {
    case 0: __builtin_memcpy(light + 0x10, v, 16); break;
    case 1: __builtin_memcpy(light + 0x20, v, 16); break;
    case 4: __builtin_memcpy(light + 0x40, v, 16); break;
    case 5:
    case 13:
        if (param == 5 || v[3] == 0.0f)
        {
            const float q = 1.0f / sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            for (i = 0; i < 4; i++)
                v[i] *= q;
        }
        m = ctx[1] == 0 ? (const float (*)[4])gt4_vu0_m : (const float (*)[4])(ctx + 0xED0);
        for (i = 0; i < 4; i++)
            for (j = 0; j < 4; j++)
                gt4_vu0_vf[20 + i][j] = m[i][j];
        for (j = 0; j < 4; j++)
            o[j] = m[0][j] * v[0] + m[1][j] * v[1] + m[2][j] * v[2] + m[3][j] * v[3];
        __builtin_memcpy(light + (param == 5 ? 0x90 : 0x60), o, 16);
        break;
    default: break;
    }
    if (param < 14 && light[8])
        *(u16 *)(ctx + 0x48) |= 1;
}

/* 0x004A5BF8: pglLight(101..108, parameter, value) */
void model_4A5BF8(u32 selector, u32 parameter, const u8 *value) __asm__("_func_004A5BF8");
void model_4A5BF8(u32 selector, u32 parameter, const u8 *value)
{
    u8 *light;
    if (selector - 101 >= 8)
        return;
    light = CTX + 0x3E0 + (selector - 101) * 0xD0;
    switch (parameter)
    {
    case 0: case 1: case 4: case 5: case 13:
        LightVector(CTX, light, parameter, value);
        break;
    case 6: case 7: case 8: case 9: case 10:
        func_004ABE10(CTX, light, parameter, RdF(value));
        break;
    default: break;
    }
}

/* ---- lighting and material state for the VU1 shape programs ---- */

static void LdQ(float v[4], const u8 *p) { __builtin_memcpy(v, p, 16); }
static void StQ(u8 *p, const float v[4]) { __builtin_memcpy(p, v, 16); }
static void Norm(float v[4])
{
    const float q = 1.0f / sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    int j;
    for (j = 0; j < 4; j++)
        v[j] *= q;
}
static void Xform(float o[4], float (*m)[4], const float v[4])
{
    float r[4];
    int j;
    for (j = 0; j < 4; j++)
        r[j] = m[0][j] * v[0] + m[1][j] * v[1] + m[2][j] * v[2] + m[3][j] * v[3];
    for (j = 0; j < 4; j++)
        o[j] = r[j];
}

/* 0x0049E228: set the material (four colours, shininess at +0x40, flags at +0x44); the colours
 * are scaled by the global tint at 0x00624CE0 when that is on and the material allows it */
void model_49E228(const u8 *mat) __asm__("_func_0049E228");
void model_49E228(const u8 *mat)
{
    const u8 *g = (const u8 *)0x00624CC0;
    float c[4][4];
    u16 *flags = (u16 *)(CTX + 0x48);
    int i, j;
    for (i = 0; i < 4; i++)
        LdQ(c[i], mat + i * 16);
    if (g[0x60] && (mat[0x44] & 1))
        for (i = 0; i < 4; i++)
            for (j = 0; j < 4; j++)
                c[i][j] *= GF(g + 0x20 + i * 16 + j * 4);
    GF(CTX + 0xAA0) = GF(mat + 0x40);
    if (mat[0x44] & 2)
        *flags |= 0x80;
    else
        *flags &= 0xFF7F;
    *flags |= 4;
    for (i = 0; i < 4; i++)
        StQ(CTX + 0xA60 + i * 16, c[i]);
}

/* 0x0049ECF8: list the enabled lights (ctx+0xB18, count +0xB1C) and give up to four of them
 * a slot in the VU1 light block */
void model_49ECF8(u8 *ctx) __asm__("_func_0049ECF8");
void model_49ECF8(u8 *ctx)
{
    s32 flags = ((s32)(s8)ctx[0x48] | 7) & ~0x31;
    int slot = 0, i;
    u8 *light = ctx + 0x3E0;
    *(u8 **)(ctx + 0xB18) = 0;
    *(u16 *)(ctx + 0xB1C) = 0;
    for (i = 0; i < 8; i++, light += 0xD0)
    {
        int point, diffuse, specular;
        light[9] = 0xFF;
        if (!light[8])
            continue;
        *(u8 **)light = *(u8 **)(ctx + 0xB18);
        *(u8 **)(ctx + 0xB18) = light;
        (*(u16 *)(ctx + 0xB1C))++;
        point = GF(light + 0x6C) == 0.0f;
        diffuse = (GI(light + 0x20) | GI(light + 0x24) | GI(light + 0x28)) != 0;
        specular = (GI(light + 0x40) | GI(light + 0x44) | GI(light + 0x48)) != 0;
        if (!point && (diffuse || specular))
            flags |= 0x20;
        if (specular)
            flags |= 0x10;
        if (slot < 4 && (diffuse || specular) && point)
            light[9] = (u8)slot++;
    }
    *(u16 *)(ctx + 0x48) = (u16)flags;
    *(u16 *)(ctx + 0xB1E) = (u16)slot;
}

/* 0x0049EE00: the lights and the eye in model space (through the inverse of the matrix) */
void model_49EE00(u8 *ctx) __asm__("_func_0049EE00");
void model_49EE00(u8 *ctx)
{
    float (*vf)[4] = &gt4_vu0_vf[20];
    float m[4][4], t[4], eye[4], half[4], v[4];
    u8 *light;
    int i, j;
    *(u16 *)(ctx + 0x48) &= 0xFFFD;
    if (ctx[1] == 0)
        __builtin_memcpy(m, gt4_vu0_m, 64);
    else
        __builtin_memcpy(m, ctx + 0xED0, 64);
    __builtin_memset(ctx + 0x2E0, 0, 0x30);
    __builtin_memset(ctx + 0x360, 0, 0x30);
    t[0] = -m[3][0]; t[1] = -m[3][1]; t[2] = -m[3][2]; t[3] = m[3][3];
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
            vf[i][j] = m[j][i];
        vf[i][3] = 0.0f;
    }
    for (j = 0; j < 3; j++)
        vf[3][j] = vf[0][j] * t[0] + vf[1][j] * t[1] + vf[2][j] * t[2];
    vf[3][3] = t[3];
    if (ctx[0xE])
    {
        LdQ(v, ctx + 0xBE0);
        for (i = 0; i < 3; i++)
            for (j = 0; j < 4; j++)
                vf[i][j] *= v[j];
    }
    LdQ(v, ctx + 0xAB0);
    Xform(eye, vf, v);
    StQ(ctx + 0xAC0, eye);
    StQ(ctx + 0x390, eye);
    for (j = 0; j < 4; j++)
        half[j] = vf[2][j];
    Norm(half);
    StQ(ctx + 0xAD0, half);
    for (light = *(u8 **)(ctx + 0xB18); light; light = *(u8 **)light)
    {
        int slot;
        LdQ(v, light + 0x60);
        Xform(v, vf, v);
        if (GF(light + 0x6C) == 0.0f)
        {
            Norm(v);
            StQ(light + 0x70, v);
            for (j = 0; j < 4; j++)
                v[j] += half[j];
            Norm(v);
            StQ(light + 0x80, v);
        }
        else
        {
            StQ(light + 0x70, v);
            LdQ(v, light + 0x90);
            Xform(v, vf, v);
            Norm(v);
            StQ(light + 0xA0, v);
        }
        slot = (s8)light[9];
        if (slot >= 0)
        {
            u8 *b = ctx + slot * 4;
            GF(b + 0x2E0) = GF(light + 0x70);
            GF(b + 0x2F0) = GF(light + 0x74);
            GF(b + 0x300) = GF(light + 0x78);
            GF(b + 0x360) = GF(light + 0x80);
            GF(b + 0x370) = GF(light + 0x84);
            GF(b + 0x380) = GF(light + 0x88);
        }
    }
}

/* 0x0049F038: light colours times the material; the ambient and emissive sum to ctx+0x310 */
void model_49F038(u8 *ctx) __asm__("_func_0049F038");
void model_49F038(u8 *ctx)
{
    float sum[4], amb[4], dif[4], spec[4], a[4], b[4];
    u16 *flags = (u16 *)(ctx + 0x48);
    u8 *light;
    int j;
    *flags &= 0xFFFB;
    if (GI(ctx + 0xA80) | GI(ctx + 0xA84) | GI(ctx + 0xA88))
        *flags |= 8;
    else
        *flags &= 0xFFF7;
    LdQ(a, ctx + 0xAE0);
    LdQ(sum, ctx + 0xA90);
    LdQ(amb, ctx + 0xA60);
    LdQ(dif, ctx + 0xA70);
    LdQ(spec, ctx + 0xA80);
    for (j = 0; j < 4; j++)
        sum[j] += a[j] * amb[j];
    for (light = *(u8 **)(ctx + 0xB18); light; light = *(u8 **)light)
    {
        const int slot = (s8)light[9];
        LdQ(a, light + 0x20);
        LdQ(b, light + 0x40);
        for (j = 0; j < 4; j++)
        {
            a[j] *= dif[j];
            b[j] *= spec[j];
            sum[j] += GF(light + 0x10 + j * 4) * amb[j];
        }
        if (slot >= 0)
        {
            StQ(ctx + 0x320 + slot * 16, a);
            StQ(ctx + 0x3A0 + slot * 16, b);
        }
        StQ(light + 0x30, a);
        StQ(light + 0x50, b);
    }
    StQ(ctx + 0x310, sum);
}

/* 0x0049E698: put the light block (directions, colours scaled to 0..255, eye) on the packet
 * stack at ctx+0x1FC and fill in the tag that sends it to VU1 */
void model_49E698(u8 *ctx) __asm__("_func_0049E698");
void model_49E698(u8 *ctx)
{
    float q[9][4], k[4];
    u8 *p;
    int i, j;
    for (i = 0; i < 8; i++)
        LdQ(q[i], ctx + 0x2E0 + i * 16);
    k[0] = k[1] = k[2] = GF(ctx + 0xB10);
    k[3] = GF(ctx + 0xB14);
    for (i = 3; i < 8; i++)
        for (j = 0; j < 4; j++)
            q[i][j] *= k[j];
    q[8][0] = q[8][1] = q[8][2] = 255.0f;
    q[8][3] = GF(ctx + 0xB14);
    p = *(u8 **)(ctx + 0x1FC) - 0x90;
    *(u8 **)(ctx + 0x1FC) = p;
    __builtin_memcpy(p, q, 0x90);
    *(u32 *)(ctx + 0x3C) = 0x6C09C0C9;
    *(u32 *)(ctx + 0x18) = 0x169;
    *(u32 *)(ctx + 0x30) = 0x30000009;
    *(u32 *)(ctx + 0x34) = (u32)p & 0x0FFFFFFF;
    *(u32 *)(ctx + 0x38) = 0;
}

/* the tag that sends n quadwords at p (on the packet stack) to VU1 address addr */
static void PacketTag(u8 *ctx, u8 *p, u32 n, u32 addr)
{
    *(u32 *)(ctx + 0x3C) = 0x6C00C0C9 | n << 16;
    *(u32 *)(ctx + 0x18) = addr;
    *(u32 *)(ctx + 0x30) = 0x30000000 | n;
    *(u32 *)(ctx + 0x34) = (u32)p & 0x0FFFFFFF;
    *(u32 *)(ctx + 0x38) = 0;
}

/* 0x0049F0F0: three rows for VU1 0x2A1: ctx+0xAF0, (255, 255, 255, alpha scale), ctx+0xB00 */
void model_49F0F0(u8 *ctx) __asm__("_func_0049F0F0");
void model_49F0F0(u8 *ctx)
{
    float q[3][4];
    u8 *p;
    LdQ(q[0], ctx + 0xAF0);
    q[1][0] = q[1][1] = q[1][2] = 255.0f;
    q[1][3] = GF(ctx + 0xB14);
    LdQ(q[2], ctx + 0xB00);
    p = *(u8 **)(ctx + 0x1FC) - 0x30;
    *(u8 **)(ctx + 0x1FC) = p;
    __builtin_memcpy(p, q, 0x30);
    PacketTag(ctx, p, 3, 0x2A1);
}

/* 0x0049F170: the matrix at ctx+0xB20 and two rows scaled by ctx+0xBA0, for VU1 0x215 */
void model_49F170(u8 *ctx) __asm__("_func_0049F170");
void model_49F170(u8 *ctx)
{
    float q[6][4], k[4];
    u8 *p;
    int i, j;
    p = *(u8 **)(ctx + 0x1FC) - 0x60;
    *(u8 **)(ctx + 0x1FC) = p;
    for (i = 0; i < 4; i++)
        LdQ(q[i], ctx + 0xB20 + i * 16);
    LdQ(q[4], ctx + 0xBB0);
    LdQ(q[5], ctx + 0xBC0);
    LdQ(k, ctx + 0xBA0);
    for (i = 4; i < 6; i++)
        for (j = 0; j < 4; j++)
            q[i][j] *= k[j];
    __builtin_memcpy(p, q, 0x60);
    PacketTag(ctx, p, 6, 0x215);
}

/* 0x0049F1F8: the matrix for the above at ctx+0xB20: the current one (or ctx+0xED0 when ctx[1]),
 * its last row replaced by the eye in model space (optionally scaled by ctx+0xBE0 and by 1/div),
 * its rotation through ctx+0xB60 when ctx[0xF]. Leaves it in vf20..vf23, as the asm does. */
void model_49F1F8(u8 *ctx, float div) __asm__("_func_0049F1F8");
void model_49F1F8(u8 *ctx, float div)
{
    float (*m)[4] = &gt4_vu0_vf[20];
    float t[4], e[4];
    int i, j;
    if (ctx[1] == 0)
        __builtin_memcpy(m, gt4_vu0_m, 64);
    else
        __builtin_memcpy(m, ctx + 0xED0, 64);
    for (j = 0; j < 3; j++)
        t[j] = -m[3][j];
    for (j = 0; j < 3; j++)
        e[j] = m[j][0] * t[0] + m[j][1] * t[1] + m[j][2] * t[2];
    e[3] = gt4_vu0_vf[4][3]; /* vf4.w is whatever it was */
    for (j = 0; j < 3; j++)
        gt4_vu0_vf[4][j] = e[j];
    if (ctx[0xE])
    {
        float k[4];
        LdQ(k, ctx + 0xBE0);
        for (j = 0; j < 4; j++)
            e[j] *= k[j];
    }
    if (div != 0.0f)
    {
        const float r = 1.0f / div;
        for (j = 0; j < 4; j++)
            e[j] *= r;
    }
    for (j = 0; j < 4; j++)
        m[3][j] = e[j];
    if (ctx[0xF])
    {
        float r[3][4];
        for (i = 0; i < 3; i++)
            LdQ(r[i], ctx + 0xB60 + i * 16);
        for (i = 0; i < 3; i++)
        {
            const float x = m[i][0], y = m[i][1], z = m[i][2];
            for (j = 0; j < 4; j++)
                m[i][j] = r[0][j] * x + r[1][j] * y + r[2][j] * z;
        }
    }
    __builtin_memcpy(ctx + 0xB20, m, 64);
}

/* The six clip bits of vclipw: +x -x +y -y +z -z against |w| */
static u32 ClipBits(const float v[4])
{
    const float w = fabsf(v[3]);
    u32 f = 0;
    if (v[0] > w) f |= 1;
    if (v[0] < -w) f |= 2;
    if (v[1] > w) f |= 4;
    if (v[1] < -w) f |= 8;
    if (v[2] > w) f |= 16;
    if (v[2] < -w) f |= 32;
    return f;
}
/* what the code makes of the bits when w is negative */
static u32 Behind(u32 c) { return (((c << 1) | 0x15) ^ ((c >> 1) | 0x2A)) & 0x3F; }

/* Bounding points against the view volume (vf24..vf27) and the guard band (scaled by vf23):
 * 0 = not visible, 1 = inside, 2 = needs clipping. */
static int Visible(const u8 *points, u32 n)
{
    u32 all = 0x3F, any = 0, i;
    for (i = 0; i < n; i++, points += 12)
    {
        float a[4], b[4];
        u32 ca, cb;
        int j;
        ToScreen(a, points);
        for (j = 0; j < 4; j++)
            b[j] = a[j] * gt4_vu0_vf[23][j];
        ca = ClipBits(a);
        cb = ClipBits(b);
        if (*(s32 *)&a[3] < 0)
            ca = Behind(ca);
        if (*(s32 *)&b[3] < 0)
            cb = Behind(cb);
        all &= ca;
        any |= cb;
    }
    if (all)
        return 0;
    if (GI(0x00623890) && (any & 0x10))
        return 0;
    return any ? 2 : 1;
}

/* Port: whether a box of the current matrix's space, lo to hi, lies outside the picture for sure: all of it past one of its
 * sides, or behind the eye */
int gt4_box_hidden(const float *lo, const float *hi)
{
    int past[5] = { 1, 1, 1, 1, 1 }, i;
    model_49E3E0();
    for (i = 0; i < 8; i++)
    {
        const float p[3] = { i & 1 ? hi[0] : lo[0], i & 2 ? hi[1] : lo[1], i & 4 ? hi[2] : lo[2] };
        float v[4];
        ToScreen(v, (const u8 *)p);
        past[0] &= v[0] > v[3], past[1] &= -v[0] > v[3], past[2] &= v[1] > v[3], past[3] &= -v[1] > v[3], past[4] &= v[3] < 0.0f;
    }
    return past[0] | past[1] | past[2] | past[3] | past[4];
}

/* Port: how large a metre at a point of the current matrix's space is in the picture, in halves of its height (0: behind the eye) */
float gt4_metre_seen(const float *at)
{
    float a[4], b[4];
    const float up[3] = { at[0], at[1] + 1.0f, at[2] };
    model_49E3E0();
    ToScreen(a, (const u8 *)at), ToScreen(b, (const u8 *)up);
    return a[3] > 0.01f ? fabsf(b[1] - a[1]) / a[3] : 0.0f;
}

/* a gcc 2.96 virtual call: table entries are { short delta; short pad; function } */
static int VCallI(u8 *obj, int slot, int arg)
{
    const u8 *e = *(u8 **)obj + slot;
    return ((int (*)(void *, int))(*(void **)(e + 4)))(obj + *(s16 *)e, arg);
}
static int VCallF(u8 *obj, int slot, float arg)
{
    const u8 *e = *(u8 **)obj + slot;
    return ((int (*)(void *, float))(*(void **)(e + 4)))(obj + *(s16 *)e, arg);
}


/* GT4_TRACE_RACE=1 probes (task 0.4): counters per frame plus the first few calls, via the hal
 * (src/hal/gs.cpp). With the variable unset every probe is one test of a cached flag. */
extern int gt4_trace_race(void);
extern unsigned gt4_trace_frame(void);
extern void gt4_trace_logf(const char *fmt, ...);
#define TRACE_DETAIL 8 /* calls logged one by one per frame */
static struct
{
    unsigned frame;
    int renders, vis[4], d308, cmdCount, detail;
} Tr;
static void TraceFrame(const u8 *self)
{
    const unsigned f = gt4_trace_frame();
    int j;
    if (f == Tr.frame && Tr.renders + Tr.d308)
        return;
    if (Tr.renders | Tr.d308)
        gt4_trace_logf("frame %u: ModelSet2___render x%d (visible none/0/1/2 = %d/%d/%d/%d), func_0049D308 x%d, sum cmd->count %d",
                       Tr.frame, Tr.renders, Tr.vis[3], Tr.vis[0], Tr.vis[1], Tr.vis[2], Tr.d308, Tr.cmdCount);
    __builtin_memset(&Tr, 0, sizeof Tr);
    Tr.frame = f;
    gt4_trace_logf("frame %u: first ModelSet2___render self %p (render_course/render_course_2 are third_party code, not hookable here)", f, (const void *)self);
    for (j = 20; j < 28; j++)
        gt4_trace_logf("  vf%d %g %g %g %g", j, gt4_vu0_vf[j][0], gt4_vu0_vf[j][1], gt4_vu0_vf[j][2], gt4_vu0_vf[j][3]);
    for (j = 0; j < 4; j++)
        gt4_trace_logf("  vu0_m[%d] %g %g %g %g   ctx+0xED0[%d] %g %g %g %g   ctx+0xF10[%d] %g %g %g %g", j,
                       gt4_vu0_m[j][0], gt4_vu0_m[j][1], gt4_vu0_m[j][2], gt4_vu0_m[j][3],
                       j, ((float *)(CTX + 0xED0))[j * 4], ((float *)(CTX + 0xED0))[j * 4 + 1], ((float *)(CTX + 0xED0))[j * 4 + 2], ((float *)(CTX + 0xED0))[j * 4 + 3],
                       j, ((float *)(CTX + 0xF10))[j * 4], ((float *)(CTX + 0xF10))[j * 4 + 1], ((float *)(CTX + 0xF10))[j * 4 + 2], ((float *)(CTX + 0xF10))[j * 4 + 3]);
}
/* vis: Visible() result, 3 when the model has no bounds test */
static void TraceRender(const u8 *self, int index, int vis, int firstOp)
{
    TraceFrame(self);
    Tr.renders++;
    Tr.vis[vis]++;
    if (Tr.detail++ < TRACE_DETAIL)
        gt4_trace_logf("  render index %d visible %d first opcode %d", index, vis == 3 ? -1 : vis, firstOp);
}
/* func_0049D308(cmd) is func_0049D328(cmd, CTX): cmd->count is the u16 at +10 (decomp Cmd) */
static int Draw308(int cmd)
{
    if (gt4_trace_race())
    {
        const int count = cmd ? *(u16 *)(cmd + 10) : -1;
        Tr.d308++;
        if (count > 0)
            Tr.cmdCount += count;
        if (Tr.detail++ < TRACE_DETAIL)
            gt4_trace_logf("  func_0049D308 cmd %p count %d", (void *)cmd, count);
    }
    return func_0049D308(cmd);
}
void gt4_dmg_tick(void);
/* 0x00455708 */
int model_render(u8 *self, int index, u8 *arg) __asm__("_ModelSet2___render");
int model_render(u8 *self, int index, u8 *arg)
{
    u8 *model, *pc, *vars, *cb;
    const float *f;
    int inside = 0, hostDone = 0, lod = 0, colour, lamps, n, v;

    gt4_dmg_tick();

    if (!(index < *(u16 *)(self + 0x16)))
        return 0;
    model = *(u8 **)(self + 0x38) + index * 40;
    pc = *(u8 **)(model + 0x18);
    if (!pc)
        return 0;
    n = model[1];
    if (n)
    {
        model_49E3E0();
        v = Visible(*(u8 **)(model + 4), n);
        if (gt4_trace_race())
            TraceRender(self, index, v, pc[0]);
        if (v == 0)
            return 0;
        if (v == 1)
        {
            inside = 1;
            func_004AB040(0x11);
        }
    }
    else if (gt4_trace_race())
        TraceRender(self, index, 3, pc[0]);
    if (!arg)
        arg = *(u8 **)(self + 0x7C);
    if (GI(0x006238A8))
    {
        lod = GI(0x006238B0);
        if (lod < 0)
            lod = func_00455040(model);
    }
    if (!(lod < *(u16 *)(self + 0x1E)))
        lod = *(u16 *)(self + 0x1E) - 1;
    colour = func_004A7C00();
    vars = *(u8 **)(arg + 4);
    lamps = gt4_rygar_scene_model(self, index, *(void **)(arg + 0x14));

    for (;;)
    {
        const u32 op = *pc++;
        switch (op)
        {
        case 0:
            if (inside)
                func_004A1638(0x11);
            return 1;
        case 2: func_00455598(self, pc[0], 0); pc += 1; break;
        case 3: func_00455598(self, RdU16(pc), 0); pc += 2; break;
        case 4:
        case 5:
            if (op == 4) { v = pc[0]; pc += 1; }
            else { v = RdU16(pc); pc += 2; }
            n = lamps && gt4_rygar_scene_lit(lamps, v);
            Draw308((*(s32 **)(self + 0x3C))[v]);
            if (n)
                gt4_rygar_scene_unlit();
            GI(0x006238BC)++;
            break;
        case 53:
        {
            const int base = RdU16(pc), count = RdU16(pc + 2);
            const float t = GF(0x008465E8) * (float)count;
            int i = (int)t;
            pc += 4;
            if (!(i < count))
                i = count - 1;
            func_004A7B40(t - (float)i);
            Draw308((*(s32 **)(self + 0x3C))[base + i]);
            GI(0x006238BC)++;
            break;
        }
        case 52: func_00456850(RdF(pc)); pc += 4; break;
        case 10:
        {
            const u8 *points;
            n = *pc++;
            points = pc;
            pc += n * 12;
            model_49E3E0();
            v = Visible(points, n);
            if (v == 0)
            {
                pc += RdS16(pc);
                break;
            }
            pc += 2;
            if (v == 1)
                func_004AB040(0x11);
            else
                func_004A1638(0x11);
            break;
        }
        case 11: func_004A1638(0x11); break;
        case 43:
        case 44:
        {
            u8 *tex;
            if (op == 43) { v = pc[0]; pc += 1; }
            else { v = RdU16(pc); pc += 2; }
            tex = (*(u8 ****)(self + 0x44))[lod][v];
            if (tex)
            {
                func_00499728(tex);
                func_0049CE88(*(s32 *)(tex + 0x18));
            }
            break;
        }
        case 33: func_004A4050(RdU32(pc)); pc += 4; break;
        case 34: colour = func_004A7C00(); break;
        case 35: func_004A4050(colour); break;
        case 67:
            if (!hostDone)
            {
                hostDone = 1;
                func_00457278(self, (void *)2, index, arg);
            }
            break;
        case 8: pc += (s8)pc[0]; break;
        case 6:
        {
            const int key = RdS16(pc);
            n = pc[2];
            pc += 3;
            cb = *(u8 **)(arg + 0x14);
            v = cb ? VCallI(cb, 0x10, key) : 0;
            if ((u32)v < (u32)n)
            {
                pc += v * 2;
                pc += RdS16(pc);
            }
            else
                pc += n * 2;
            break;
        }
        case 89:
        case 90:
            if (op == 89) { v = pc[0]; pc += 1; }
            else { v = RdS16(pc); pc += 2; }
            cb = *(u8 **)(arg + 0x14);
            if (cb)
                VCallI(cb, 0x10, v);
            break;
        case 7:
        {
            float d = 0.0f;
            if (GI(0x006238B4))
                d = GF(0x008465E4) * RdF(pc + 12) / model_454F40(pc);
            cb = *(u8 **)(arg + 0x14);
            v = cb ? VCallF(cb, 0x18, d) : func_00454FB0(d);
            pc += 16;
            n = *pc++;
            if (!(v < n))
                v = n - 1;
            pc += v * 2;
            pc += RdS16(pc);
            break;
        }
        case 9: pc += RdS16(pc); break;
        case 12: game_4A53F8(); break;
        case 13: game_4A5400(); break;
        case 14: game_4A5348(pc[0]); pc += 1; break;
        case 15: game_4A74B4((const float *)pc); pc += 0x40; break;
        case 16: game_4A7698((const float (*)[4])pc); pc += 0x40; break;
        case 17: game_4A7844(RdF(pc), RdF(pc + 4), RdF(pc + 8)); pc += 12; break;
        case 18: game_4A7890(RdF(pc), RdF(pc + 4), RdF(pc + 8)); pc += 12; break;
        case 19: model_4A75D8(RdF(pc), RdF(pc + 4), RdF(pc + 8), RdF(pc + 12)); pc += 16; break;
        case 20: game_4A7988(RdF(pc)); pc += 4; break;
        case 21: game_4A79B0(RdF(pc)); pc += 4; break;
        case 22: game_4A79D8(RdF(pc)); pc += 4; break;
        case 23:
            if (GI(0x00623894))
                func_004A1638(5);
            break;
        case 24: func_004AB040(5); break;
        case 25: func_004A26F0(pc[0]); pc += 1; break;
        case 26: func_004A1638(4); break;
        case 27: func_004AB040(4); break;
        case 28: func_004A28B8(pc[0], pc[1]); pc += 2; break;
        case 29: func_004A1638(3); break;
        case 30: func_004AB040(3); break;
        case 31: func_004A2858(pc[0]); pc += 1; break;
        case 32: func_004A2908(pc[0], pc[1]); pc += 2; break;
        case 36:
            v = (int)RdU32(pc);
            pc += 4;
            if (GI(0x006238B8))
                func_004A2980(~v);
            break;
        case 37:
            if (GI(0x00623898))
                func_004A29A8(0);
            break;
        case 38:
            if (GI(0x00623898))
                func_004A29A8(1);
            break;
        case 39: func_004A3020(RdF(pc)); pc += 4; break;
        case 41: func_0049CE58(pc[0]); pc += 1; break;
        case 42: func_0049CE10(pc[0]); pc += 1; break;
        case 45: func_004A1638(0xF); break;
        case 46: func_004AB040(0xF); break;
        case 78: func_004A19B0(2); break;
        case 79: func_004A19B0(1); break;
        case 47: func_004A27C8(pc[0]); pc += 1; break;
        case 88:
            func_004AB040(0x13);
            func_004AB040(0xE);
            break;
        case 49: func_0049F7A0(RdF(pc), RdF(pc + 4), RdF(pc + 8)); pc += 12; break;
        case 51: pc += 16; break;
        case 50:
        case 54: pc += 4; break;
        case 40:
        case 55: pc += 16; break;
        case 64: func_004A19B0(func_004A7CD0() == 1 ? 2 : 1); break;
        case 68: game_4A7698((const float (*)[4])(vars + RdU16(pc) * 4)); pc += 2; break;
        case 69: f = (const float *)(vars + RdU16(pc) * 4); pc += 2; game_4A7844(f[0], f[1], f[2]); break;
        case 70: f = (const float *)(vars + RdU16(pc) * 4); pc += 2; game_4A7890(f[0], f[1], f[2]); break;
        case 72: f = (const float *)(vars + RdU16(pc) * 4); pc += 2; model_4A75D8(f[0], f[1], f[2], f[3]); break;
        case 73: f = (const float *)(vars + RdU16(pc) * 4); pc += 2; game_4A7988(f[0]); break;
        case 74: f = (const float *)(vars + RdU16(pc) * 4); pc += 2; game_4A79B0(f[0]); break;
        case 75: f = (const float *)(vars + RdU16(pc) * 4); pc += 2; game_4A79D8(f[0]); break;
        case 76: f = (const float *)(vars + RdU16(pc) * 4); pc += 2; func_004A7B40(f[0]); break;
        case 77:
            v = *(s32 *)(vars + RdU16(pc) * 4);
            n = pc[2];
            pc += 3;
            if (v < n && v >= 0)
            {
                pc += v * 2;
                pc += RdS16(pc);
            }
            else
                pc += n * 2;
            break;
        case 0x60: /* port: a mod car's pop-up headlamp (hal/mod_car4.cpp kHinge): the way, the degrees */
        {
            float open;
            cb = *(u8 **)(arg + 0x14);
            open = cb ? gt4_popup_open(GI(cb + 4), VCallI(cb, 0x10, 7) != 0) : 0.0f; /* 7: the car's lights are on */
            if (open > 0.0f)
                model_4A75D8(RdF(pc + 12) * open, RdF(pc), RdF(pc + 4), RdF(pc + 8));
            pc += 16;
            break;
        }
        case 65:
        case 66: pc += 3; break;
        case 80:
            v = ((s32 *)0x008465F0)[pc[0]];
            pc += 1;
            if (v)
                func_0049CE88(v);
            break;
        case 81: func_0049CE88(((s32 *)0x008465F0)[RdS16(pc)]); pc += 2; break;
        case 82: func_004A60E0(RdF(pc), RdF(pc + 4), RdF(pc + 8), RdF(pc + 12)); pc += 16; break;
        case 83: func_004A6100(RdF(pc), RdF(pc + 4), RdF(pc + 8), RdF(pc + 12)); pc += 16; break;
        case 84:
            func_004A60E0(GF(vars + RdU16(pc) * 4), GF(vars + RdU16(pc + 2) * 4), GF(vars + RdU16(pc + 4) * 4),
                          GF(vars + RdU16(pc + 6) * 4));
            pc += 8;
            break;
        case 85:
            func_004A6100(GF(vars + RdU16(pc) * 4), GF(vars + RdU16(pc + 2) * 4), GF(vars + RdU16(pc + 4) * 4),
                          GF(vars + RdU16(pc + 6) * 4));
            pc += 8;
            break;
        case 86:
            func_0049F3C0(3, GF(0x0062389C));
            func_0049F3C0(2, GF(0x006238A0));
            break;
        case 87:
            func_0049F3C0(3, 0.0f);
            func_0049F3C0(2, 1.0f);
            break;
        default: break; /* 1, 48, 56..63, 71 and anything from 91 up: no operands */
        }
    }
}


/* ---- the light blocks for specular materials (flags & 0x18 == 0x18), from 0x0049EA80 ----
 * Each puts its block on the packet stack at ctx+0x1FC, fills in the tag that sends it to VU1
 * (ctx+0x30..0x3C) and picks the VU1 shape program (ctx+0x18) by the shininess at ctx+0xAA0. */
static void Splat(float v[4], float xyz, float w) { v[0] = v[1] = v[2] = xyz; v[3] = w; }
static u8 *PushBlock(u8 *ctx, int bytes, u32 qwc, u32 unpack, u32 program)
{
    u8 *p = *(u8 **)(ctx + 0x1FC) - bytes;
    *(u8 **)(ctx + 0x1FC) = p;
    *(u32 *)(ctx + 0x18) = program;
    *(u32 *)(ctx + 0x3C) = unpack;
    *(u32 *)(ctx + 0x30) = 0x30000000 | qwc;
    *(u32 *)(ctx + 0x34) = (u32)p & 0x0FFFFFFF;
    *(u32 *)(ctx + 0x38) = 0;
    return p;
}
static u32 ByShine(const u8 *ctx, u32 a, u32 b, u32 c)
{
    const float s = GF(ctx + 0xAA0);
    return s < 6.0f ? a : s < 12.0f ? b : c;
}

/* 0x0049E780: up to four point lights, specular */
void model_49E780(u8 *ctx) __asm__("_func_0049E780");
void model_49E780(u8 *ctx)
{
    float q[16][4], k[4];
    int i, j;
    Splat(q[15], 255.0f, GF(ctx + 0xB14));
    Splat(k, GF(ctx + 0xB10), GF(ctx + 0xB14));
    for (i = 0; i < 8; i++)
        LdQ(q[i], ctx + 0x2E0 + i * 16);
    for (i = 0; i < 4; i++)
        LdQ(q[11 + i], ctx + 0x3A0 + i * 16);
    if (*(u16 *)(ctx + 0x48) & 0x80)
        for (i = 0; i < 3; i++)
            Splat(q[8 + i], GF(ctx + 0xAD0 + i * 4), GF(ctx + 0xAD0 + i * 4));
    else
        for (i = 0; i < 3; i++)
            LdQ(q[8 + i], ctx + 0x360 + i * 16);
    for (i = 3; i < 15; i++)
        if (i < 8 || i >= 11)
            for (j = 0; j < 4; j++)
                q[i][j] *= k[j];
    __builtin_memcpy(PushBlock(ctx, 0x100, 0x10, 0x6C10C0C9, ByShine(ctx, 0xB6, 0xF1, 0x12C)), q, 0x100);
}

/* 0x0049E918: up to two point lights, specular */
void model_49E918(u8 *ctx) __asm__("_func_0049E918");
void model_49E918(u8 *ctx)
{
    float q[9][4], k[4];
    int i, j;
    Splat(k, GF(ctx + 0xB10), GF(ctx + 0xB14));
    Splat(q[8], 255.0f, GF(ctx + 0xB14));
    for (i = 0; i < 3; i++)
    {
        LdQ(q[i], ctx + 0x2E0 + i * 16);       /* x, y of the directions */
        LdQ(q[3 + i], ctx + 0x310 + i * 16);
        if (*(u16 *)(ctx + 0x48) & 0x80)
            q[i][2] = q[i][3] = GF(ctx + 0xAD0 + i * 4);
        else
            __builtin_memcpy(&q[i][2], ctx + 0x360 + i * 16, 8);
    }
    LdQ(q[6], ctx + 0x3A0);
    LdQ(q[7], ctx + 0x3B0);
    for (i = 3; i < 8; i++)
        for (j = 0; j < 4; j++)
            q[i][j] *= k[j];
    __builtin_memcpy(PushBlock(ctx, 0x90, 9, 0x6C09C0C9, ByShine(ctx, 0x23, 0x52, 0x83)), q, 0x90);
}

/* 0x0049EB90: one light, specular, with the eye scaled by 1/f (f != 0) */
void model_49EB90(u8 *ctx, float f) __asm__("_func_0049EB90");
void model_49EB90(u8 *ctx, float f)
{
    float q[6][4], k[4];
    int i, j;
    if (*(u16 *)(ctx + 0x48) & 1)
        model_49ECF8(ctx);
    if (*(u16 *)(ctx + 0x48) & 2)
        model_49EE00(ctx);
    if (*(u16 *)(ctx + 0x48) & 4)
        model_49F038(ctx);
    Splat(k, GF(ctx + 0xB10), GF(ctx + 0xB14));
    for (i = 0; i < 3; i++)
        LdQ(q[i], ctx + 0x2E0 + i * 16);
    LdQ(q[3], ctx + 0xAC0);
    LdQ(q[4], ctx + 0x3A0);
    LdQ(q[5], ctx + 0x3B0);
    for (j = 0; j < 4; j++)
    {
        q[4][j] *= k[j];
        q[5][j] *= k[j];
    }
    if (f != 0.0f)
        for (j = 0; j < 4; j++)
            q[3][j] *= 1.0f / f;
    __builtin_memcpy(PushBlock(ctx, 0x60, 6, 0x6C06C0C9, ByShine(ctx, 0x195, 0x195, 0x1D4)), q, 0x60);
}
