/*
 * VU0 macro-mode natives for the 2D/sprite render context (scratchpad context at 0x70002000).
 * Besides the matrix in vf28..vf31 (gt4_vu0_m), these functions keep state in other VU0
 * registers across calls (vf15 colour, vf16..vf19 2D transform, vf20..vf23 from ctx+0xFA0,
 * vf24..vf27 screen matrix loaded by func_0049E480); that state is gt4_vu0_vf.
 */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef int s32;
typedef long long s64;

float gt4_vu0_vf[32][4];

#define CTX ((u8 *)0x70002000)

void func_0049FE28(void);
int func_00579708(int key, const u16 *table, int n);
void game_49E480(u8 *ctx) __asm__("_func_0049E480");
void game_49A200(u8 *ctx, int a, int n, int xy) __asm__("_func_0049A200");
void game_49A360(u8 *ctx, int a, int n, int xy, int st) __asm__("_func_0049A360");
void game_49A4F8(u8 *ctx, int a, int n, int xy, int col) __asm__("_func_0049A4F8");
void game_49A6A0(u8 *ctx, int a, int n, int xy, int st, int col) __asm__("_func_0049A6A0");

extern float gt4_vu0_m[4][4];  /* vf28..vf31 (gfx_matrix.c) */
void gt4_vu0_prog678(void);
void gt4_vu0_prog700(void);
void gt4_vu0_prog858(void);

static void LoadQ(int r, const u8 *p)
{
    const float *f = (const float *)p;
    for (int i = 0; i < 4; i++)
        gt4_vu0_vf[r][i] = f[i];
}

/* Shared body of 4998A8/499F18: vf20..23 = ctx rows at +0xFA0; m is a 3x3 (12-byte rows) 2D
 * affine whose x,y columns are combined with the screen rows vf24/vf25/vf27 into vf16..vf19. */
static void Setup2D(u8 *ctx, const float *m)
{
    float (*vf)[4] = gt4_vu0_vf;
    if (ctx[0])
        game_49E480(ctx);
    for (int i = 0; i < 4; i++)
        LoadQ(20 + i, ctx + 0xFA0 + i * 0x10);
    for (int j = 0; j < 4; j++) {
        vf[16][j] = vf[24][j] * m[0] + vf[25][j] * m[1];
        vf[17][j] = vf[24][j] * m[3] + vf[25][j] * m[4];
        vf[18][j] = 0.0f;  /* vf0 * vf0.x */
        vf[19][j] = vf[24][j] * m[6] + vf[25][j] * m[7] + vf[27][j];
    }
}

void game_4998A8(const float *m) __asm__("_func_004998A8");
void game_4998A8(const float *m)
{
    Setup2D(CTX, m);
}

void game_499F18(void *ctx, const float *m) __asm__("_func_00499F18");
void game_499F18(void *ctx, const float *m)
{
    Setup2D((u8 *)ctx, m);
}

/* ---- VU0 register helpers. qmtc2 of a 64-bit GPR load: the GPR upper half is not known, so
 * z/w are zeroed (vf18 is 0 and the z of STQ is overwritten by program 0x678). ---- */
static void Load2(int r, const void *p)
{
    __builtin_memcpy(gt4_vu0_vf[r], p, 8);
    gt4_vu0_vf[r][2] = gt4_vu0_vf[r][3] = 0.0f;
}

static u32 VI(int r, int j)
{
    u32 v;
    __builtin_memcpy(&v, &gt4_vu0_vf[r][j], 4);
    return v;
}

/* xy word (ppach of the ftoi4 x,y) */
static u32 PackXY(int r) { return (VI(r, 0) & 0xFFFF) | VI(r, 1) << 16; }
/* zf word after program 0x678 (z, f were ftoi4'd; dsrl 4 drops the fraction) */
static u32 PackZF4(int r) { return ((VI(r, 2) >> 4) & 0xFFFFFF) | (VI(r, 3) >> 4) << 24; }
/* zf word after program 0x700 (z, f ftoi0) */
static u32 PackZF0(int r) { return (VI(r, 2) & 0xFFFFFF) | VI(r, 3) << 24; }
/* ppach + ppacb of an ftoi0 colour */
static u32 PackRGBA(int r)
{
    return (VI(r, 0) & 0xFF) | (VI(r, 1) & 0xFF) << 8 | (VI(r, 2) & 0xFF) << 16 | VI(r, 3) << 24;
}

/* DMA cnt(qwc) + FLUSH + DIRECT(qwc) at the packet pointer ctx+0x1F8, advancing it; returns the
 * old pointer. As in the asm, the header is skipped only when qwc is 0. */
static u8 *DmaHead(u8 *ctx, u32 qwc)
{
    u8 *t = *(u8 **)(ctx + 0x1F8);
    if (qwc) {
        u32 *w = (u32 *)t;
        w[0] = qwc | 0x10000000;
        w[2] = 0x11000000;
        w[3] = qwc | 0x50000000;
        w[1] = 0;
        *(u8 **)(ctx + 0x1F8) += qwc * 16 + 16;
    }
    return t;
}

/* Context flush (dirty byte ctx+0): screen matrix vf24..vf27 = program 0x858 over the VU0
 * matrix (vf28..31) and the matrices at ctx+0xED0 / ctx+0xF10 per mode ctx+1, rows scaled by
 * ctx+0xBD0 when ctx+0xE is set; then ctx+0x48 |= 2, ctx+0 = ctx+3 = 0. */
void game_49E480(u8 *ctx) __asm__("_func_0049E480");
void game_49E480(u8 *ctx)
{
    float (*vf)[4] = gt4_vu0_vf;
    u8 mode = ctx[1];
    if (mode == 1) {
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++)
                vf[1 + i][j] = gt4_vu0_m[i][j];
            LoadQ(24 + i, ctx + 0xED0 + i * 0x10);
        }
    } else if (mode == 0) {
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++)
                vf[24 + i][j] = gt4_vu0_m[i][j];
            LoadQ(1 + i, ctx + 0xF10 + i * 0x10);
        }
    } else {
        for (int i = 0; i < 4; i++) {
            LoadQ(24 + i, ctx + 0xED0 + i * 0x10);
            LoadQ(1 + i, ctx + 0xF10 + i * 0x10);
        }
    }
    if (ctx[0xE]) {
        LoadQ(5, ctx + 0xBD0);
    } else {
        vf[5][0] = vf[5][1] = vf[5][2] = 1.0f;  /* vaddw vf5, vf0, vf0w */
        vf[5][3] = 2.0f;
    }
    gt4_vu0_prog858();
    ctx[0] = 0;
    ctx[3] = 0;
    *(u16 *)(ctx + 0x48) |= 2;
}

/* Primitive dispatcher (a: PRIM bits, n: vertex count, xy: float x,y pairs, st: float s,t
 * pairs or 0, col: float RGBA quads or 0). With colours, vf15 = (255,255,255,alpha*128). */
void game_49A150(u8 *ctx, int a, int n, int xy, int st, int col, float alpha) __asm__("_func_0049A150");
void game_49A150(u8 *ctx, int a, int n, int xy, int st, int col, float alpha)
{
    if (col) {
        float *c = (float *)(ctx + 0xFE0);
        c[2] = 255.0f;
        c[0] = 255.0f;
        c[1] = 255.0f;
        c[3] = alpha * 128.0f;
        LoadQ(15, ctx + 0xFE0);
        if (st)
            game_49A6A0(ctx, a, n, xy, st, col);
        else
            game_49A4F8(ctx, a, n, xy, col);
        return;
    }
    if (st)
        game_49A360(ctx, a, n, xy, st);
    else
        game_49A200(ctx, a, n, xy);
}

/* untextured, flat colour ctx+0xC20: PRIM, RGBAQ, then n XYZF2 */
void game_49A200(u8 *ctx, int a, int n, int xy) __asm__("_func_0049A200");
void game_49A200(u8 *ctx, int a, int n, int xy)
{
    s64 prim = (s32)((*(u16 *)(ctx + 0x4A) | a) & -0x11);
    u32 rgba = *(u32 *)(ctx + 0xC20);
    u8 *t = DmaHead(ctx, ((n + 1) >> 1) + 3);
    u64 *g = (u64 *)(t + 0x10);
    g[0] = 0x2400000000000001ull;
    g[1] = 0x10;
    g[2] = (u64)prim;
    *(u32 *)(t + 0x28) = rgba;
    *(u32 *)(t + 0x2C) = 0x3F800000;
    *(u64 *)(t + 0x38) = 4;
    *(u64 *)(t + 0x30) = (u64)(s64)(n | 0x8000) | (u64)0xA000 << 45;
    const u8 *p = (const u8 *)xy;
    u32 *o = (u32 *)(t + 0x40);
    for (; n > 0; n--, p += 8, o += 2) {
        Load2(1, p);
        gt4_vu0_prog678();
        o[0] = PackXY(1);
        o[1] = PackZF4(1);
    }
}

/* textured, flat colour ctx+0xC24: PRIM, then n x (ST, RGBAQ, XYZF2) */
void game_49A360(u8 *ctx, int a, int n, int xy, int st) __asm__("_func_0049A360");
void game_49A360(u8 *ctx, int a, int n, int xy, int st)
{
    u32 rgba = *(u32 *)(ctx + 0xC24);
    s64 prim = (s32)(*(u16 *)(ctx + 0x4A) | a | 0x10);
    u8 *t = DmaHead(ctx, ((n * 3 + 1) >> 1) + 3);
    u64 *g = (u64 *)(t + 0x10);
    g[0] = 0x1400000000000001ull;
    g[1] = 0;
    g[2] = (u64)prim;
    *(u64 *)(t + 0x38) = 0x412;
    *(u64 *)(t + 0x30) = (u64)(s64)(n | 0x8000) | (u64)0xD000 << 46;
    const u8 *p = (const u8 *)xy, *q = (const u8 *)st;
    u8 *o = t + 0x40;
    for (; n > 0; n--, p += 8, q += 8, o += 0x18) {
        Load2(1, p);
        Load2(2, q);
        gt4_vu0_prog678();
        __builtin_memcpy(o, gt4_vu0_vf[2], 8);
        *(u32 *)(o + 8) = rgba;
        __builtin_memcpy(o + 0xC, &gt4_vu0_vf[2][2], 4);
        *(u32 *)(o + 0x10) = PackXY(1);
        *(u32 *)(o + 0x14) = PackZF4(1);
    }
}

/* untextured, per-vertex colour (float RGBA quads, clamped 0..1 and scaled by vf15):
 * PRIM, then n x (RGBAQ with Q=1, XYZF2) */
void game_49A4F8(u8 *ctx, int a, int n, int xy, int col) __asm__("_func_0049A4F8");
void game_49A4F8(u8 *ctx, int a, int n, int xy, int col)
{
    s64 prim = (s32)((*(u16 *)(ctx + 0x4A) | a) & -0x11);
    u8 *t = DmaHead(ctx, n + 3);
    u64 *g = (u64 *)(t + 0x10);
    g[0] = 0x1400000000000001ull;
    g[1] = 0;
    g[2] = (u64)prim;
    *(u64 *)(t + 0x38) = 0x41;
    *(u64 *)(t + 0x30) = (u64)(s64)(n | 0x8000) | (u64)0x9000 << 46;
    const u8 *p = (const u8 *)xy, *c = (const u8 *)col;
    u32 *o = (u32 *)(t + 0x40);
    for (; n > 0; n--, p += 8, c += 16, o += 4) {
        Load2(1, p);
        LoadQ(3, c);
        gt4_vu0_prog678();
        o[0] = PackRGBA(3);
        o[1] = 0x3F800000;
        o[2] = PackXY(1);
        o[3] = PackZF4(1);
    }
}

/* textured, per-vertex colour: PRIM, then n x (ST, RGBAQ, XYZF2) */
void game_49A6A0(u8 *ctx, int a, int n, int xy, int st, int col) __asm__("_func_0049A6A0");
void game_49A6A0(u8 *ctx, int a, int n, int xy, int st, int col)
{
    s64 prim = (s32)(*(u16 *)(ctx + 0x4A) | a | 0x10);
    u8 *t = DmaHead(ctx, ((n * 3 + 1) >> 1) + 3);
    u64 *g = (u64 *)(t + 0x10);
    g[0] = 0x1400000000000001ull;
    g[1] = 0;
    g[2] = (u64)prim;
    *(u64 *)(t + 0x38) = 0x412;
    *(u64 *)(t + 0x30) = (u64)(s64)(n | 0x8000) | (u64)0xD000 << 46;
    const u8 *p = (const u8 *)xy, *q = (const u8 *)st, *c = (const u8 *)col;
    u8 *o = t + 0x40;
    for (; n > 0; n--, p += 8, q += 8, c += 16, o += 0x18) {
        Load2(1, p);
        Load2(2, q);
        LoadQ(3, c);
        gt4_vu0_prog678();
        __builtin_memcpy(o, gt4_vu0_vf[2], 8);
        *(u32 *)(o + 8) = PackRGBA(3);
        __builtin_memcpy(o + 0xC, &gt4_vu0_vf[2][2], 4);
        *(u32 *)(o + 0x10) = PackXY(1);
        *(u32 *)(o + 0x14) = PackZF4(1);
    }
}

/* the corners (x0,y0),(x1,y0),(x0,y1),(x1,y1) into vf01..vf04 (pextlw + qmtc2) */
static void Corners(float x0, float y0, float x1, float y1)
{
    float (*vf)[4] = gt4_vu0_vf;
    const float c[4][2] = { { x0, y0 }, { x1, y0 }, { x0, y1 }, { x1, y1 } };
    for (int i = 0; i < 4; i++) {
        vf[1 + i][0] = c[i][0];
        vf[1 + i][1] = c[i][1];
        vf[1 + i][2] = vf[1 + i][3] = 0.0f;
    }
}

/* Textured quad (x0,y0)-(x1,y1), UV (u0,v0)-(u1,v1) in texels, through the current vf16..vf23
 * state (no flush): PRIM (ctx+0x4A|0x114), RGBAQ ctx+0xC24, 4 x (UV, XYZF2/XYZ2). */
void game_499948(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1)
    __asm__("_func_00499948");
void game_499948(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1)
{
    u8 *ctx = CTX;
    Corners(x0, y0, x1, y1);
    gt4_vu0_prog700();
    int iv1 = (int)(v1 * 16.0f + 0.5f);
    int iu0 = (int)(u0 * 16.0f + 0.5f);
    int iv0 = (int)(v0 * 16.0f + 0.5f);
    int iu1 = (int)(u1 * 16.0f + 0.5f);
    u8 *t = *(u8 **)(ctx + 0x1F8);
    u32 prim = (*(u16 *)(ctx + 0x4A) | 0x114) & 0xFFFF;
    u32 rgba = *(u32 *)(ctx + 0xC24);
    u32 *w = (u32 *)t;
    w[0] = 0x10000007;
    w[3] = 0x50000007;
    w[2] = 0x11000000;
    w[1] = 0;
    *(u8 **)(ctx + 0x1F8) += 0x80;
    u8 *g = t + 0x10;
    *(u64 *)(g + 0x00) = 0x2400000000000001ull;
    *(u64 *)(g + 0x08) = 0x10;
    *(u64 *)(g + 0x10) = prim;
    *(u32 *)(g + 0x18) = rgba;
    *(u32 *)(g + 0x1C) = 0x3F800000;
    *(u64 *)(g + 0x28) = 0x4343C3C3;
    *(u64 *)(g + 0x20) = 0x8400000000008001ull;
    const int us[4] = { iu0, iu1, iu0, iu1 }, vs[4] = { iv0, iv0, iv1, iv1 };
    for (int i = 0; i < 4; i++) {
        u8 *o = g + 0x30 + i * 0x10;
        *(u16 *)(o + 0) = (u16)us[i];
        *(u16 *)(o + 2) = (u16)vs[i];
        *(u32 *)(o + 4) = 0;
        *(u32 *)(o + 8) = PackXY(1 + i);
        *(u32 *)(o + 0xC) = PackZF0(1 + i);
    }
}

/* Flat rectangle (x,y,w,h) through 2D matrix m (3x3, 12-byte rows): vf16..vf19 from
 * vf24/vf25/vf27 as in 4998A8, program 0x700 on the corners, then PRIM, RGBAQ (ctx+0xC20),
 * XYZF3 x2, XYZF2 x2 (REGLIST 0x44CC10). */
void game_499D00(const float *m, float x, float y, float w, float h) __asm__("_func_00499D00");
void game_499D00(const float *m, float x, float y, float w, float h)
{
    u8 *ctx = CTX;
    float (*vf)[4] = gt4_vu0_vf;
    func_0049FE28();
    if (ctx[0])
        game_49E480(ctx);
    float x1 = x + w, y1 = y + h;
    for (int i = 0; i < 4; i++)
        LoadQ(20 + i, ctx + 0xFA0 + i * 0x10);
    Load2(1, m);
    Load2(2, m + 3);
    Load2(3, m + 6);
    for (int j = 0; j < 4; j++) {
        vf[16][j] = vf[24][j] * vf[1][0] + vf[25][j] * vf[1][1];
        vf[17][j] = vf[24][j] * vf[2][0] + vf[25][j] * vf[2][1];
        vf[18][j] = 0.0f;  /* vmulx vf18, vf0, vf0x */
        vf[19][j] = vf[24][j] * vf[3][0] + vf[25][j] * vf[3][1] + vf[27][j];
    }
    Corners(x, y, x1, y1);
    gt4_vu0_prog700();

    u8 *t = *(u8 **)(ctx + 0x1F8);
    u32 prim = (*(u16 *)(ctx + 0x4A) | 4) & 0xFFEF;
    u32 rgba = *(u32 *)(ctx + 0xC20);
    u32 *wd = (u32 *)t;
    wd[0] = 0x10000004;
    wd[2] = 0x11000000;
    wd[3] = 0x50000004;
    wd[1] = 0;
    *(u8 **)(ctx + 0x1F8) += 0x50;
    u8 *g = t + 0x10;
    *(u64 *)(g + 0x00) = 0x6400000000008001ull;
    *(u64 *)(g + 0x08) = 0x44CC10;
    *(u64 *)(g + 0x10) = prim;
    *(u32 *)(g + 0x18) = rgba;
    *(u32 *)(g + 0x1C) = 0x3F800000;
    for (int i = 0; i < 4; i++)
        *(u64 *)(g + 0x20 + i * 8) = PackXY(1 + i) | (u64)PackZF0(1 + i) << 32;
}

/* Day number -> date (proleptic Gregorian; 400/100/4-year cycles with cumulative-day tables
 * at 0x6CC718 (years in a 4-year cycle) and 0x6CC728 (months, normal then leap)). */
typedef struct { u16 year; u8 month; u8 day; } GT4Date;

GT4Date game_579898(int days) __asm__("_func_00579898");
GT4Date game_579898(int days)
{
    GT4Date r;
    int n = days - 0x1A4451;
    int q400 = n / 146097;
    int rem = n % 146097;
    int q100 = rem / 36524;
    int r100 = rem % 36524;
    if (q100 == 4) {
        q100 = 3;
        r100 = 36524;
    }
    int q4 = r100 / 1461;
    int r4 = r100 % 1461;
    int yi = func_00579708(r4, (const u16 *)0x006CC718, 5);
    int cent = q100 + q400 * 4;
    int leap = yi == 3 && (q4 != 24 || q100 == 3);
    r.year = (u16)(yi + (q4 + cent * 25) * 4 + 1);
    int doy = r4 - ((const u16 *)0x006CC718)[yi];
    const u16 *mt = (const u16 *)0x006CC728 + leap * 13;
    int mi = func_00579708(doy, mt, 13);
    r.month = (u8)(mi + 1);
    r.day = (u8)(doy - mt[mi] + 1);
    return r;
}

/* 0x0049E548: packet for the screen matrix: GIF-less tag (0x10000008, word3 = mode | 0x6C08C000),
 * rows vf24..vf26 scaled by f (unscaled when f is 0), vf27, then the four qwords at ctx+0xFA0;
 * ctx+0x20 = f, the write pointer ctx+0x1F8 moves 0x90 bytes. */
void game_49E548(u8 *ctx, int mode, float f) __asm__("_func_0049E548");
void game_49E548(u8 *ctx, int mode, float f)
{
    u32 *p = *(u32 **)(ctx + 0x1F8);
    float *q = (float *)(p + 4);
    int i, j;
    *(float *)(ctx + 0x20) = f;
    p[0] = 0x10000008;
    p[1] = p[2] = 0;
    p[3] = (u32)mode | 0x6C08C000u;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            q[i * 4 + j] = (f != 0.0f && i < 3) ? gt4_vu0_vf[24 + i][j] * f : gt4_vu0_vf[24 + i][j];
    __builtin_memcpy(p + 20, ctx + 0xFA0, 0x40);
    *(u8 **)(ctx + 0x1F8) = (u8 *)p + 0x90;
}
