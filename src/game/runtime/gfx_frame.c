/* The graphics library's per-frame GS state and clear packets (asm-only in the decomp, MMI and
 * VU0 macro code), written from the R5900 disassembly. Render state block at scratchpad
 * 0x70002000 (S): +0x1F8 packet write pointer (VIF1 chain, a cnt tag + FLUSH + DIRECT per
 * packet), +0x1D8 dirty bits for the context registers func_0049FE28 flushes, +0x1A8..+0x1D0
 * the pending register values, +0x48 VU1 constant dirty bits, +0xA60..+0xA90 colour rows,
 * +0xC20/+0xC24 clear colour (as given / halved to GS alpha range). */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;

#define S ((u8 *)0x70002000)
#define S8(o) (*(volatile u8 *)(S + (o)))
#define S16(o) (*(volatile u16 *)(S + (o)))
#define S32(o) (*(volatile u32 *)(S + (o)))
#define S64(o) (*(volatile u64 *)(S + (o)))

void func_0049FE28(void);

/* 0x0049CC48: take a draw context's register set (TEST, ALPHA, FRAME, ZBUF, ...) as the pending
 * state, with the global overrides at 0x00624CC0 masked in, and mark what changed. */
void game_49CC48(const u64 *c) __asm__("_func_0049CC48");
void game_49CC48(const u64 *c)
{
    const u8 *g = (const u8 *)0x00624CC0;
    u64 t3 = c[0], t5 = c[1], t6 = c[4];
    u64 t7 = S64(0x1D8);
    if (g[0x1C])
    {
        const u64 m0 = *(const u64 *)(g + 0), m1 = *(const u64 *)(g + 8), m2 = *(const u64 *)(g + 0x10);
        t3 = (t3 & ~m0) | (S64(0x1C0) & m0);
        t5 = (t5 & ~m1) | (S64(0x1B8) & m1);
        t6 = (t6 & ~m2) | (S64(0x1A8) & m2);
    }
    S64(0x1A8) = t6;
    t7 |= 0x06800680u;
    S64(0x1B8) = t5;
    S64(0x1C0) = t3 & 0x1FFFFFFFFFFFFFFFull;
    if (t3 >> 61)
    {
        if ((t3 >> 56) & 0x1F)
            t3 = (t3 & ~0x1F00000003F00000ull) | 0x01300000u;
        S64(0x1B0) = t3;
        t7 |= 0x01000100u;
    }
    {
        const u32 kind = (u32)t5 & 0x1C;
        if (kind)
        {
            int a2 = (int)((u32)((t5 >> 32) & 0xFFF) << 20) >> 16;
            const u32 sh = (u32)(t5 >> 19) & 3;
            u64 a0;
            a2 = (int)((u32)a2 + (S32(0x44) << sh));
            a0 = S64(0x1B8) & 0xFFFFF000FFFFFFFFull;
            a0 |= (u64)((u32)(a2 >> 4) & 0xFFF) << 32;
            t7 |= 0x08000800u;
            S64(0x1B8) = a0;
            S64(0x1C8) = c[2];
            if (kind >= 0xD)
            {
                t7 |= 0x10001000u;
                S64(0x1D0) = c[3];
            }
        }
    }
    S64(0x1D8) = t7;
}

/* Append a VIF1 packet header at the write pointer: cnt tag of qwc, FLUSH, DIRECT qwc. */
static void Header(u32 *p, u32 qwc)
{
    p[0] = 0x10000000u | qwc;
    p[1] = 0;
    p[2] = 0x11000000u;
    p[3] = 0x50000000u | qwc;
}

/* 0x004A30B0: a clear of `rect` (an XYOFFSET-relative rectangle: +0xC x0,y0, +0x10 x1, +0x12 y1)
 * with colour and depth: TEST, ZBUF (ZMSK from S+0x2D4), sprite PRIM, RGBAQ, then 64-pixel-wide
 * sprite strips across it (the GS page width, as the hardware clears fastest). */
void game_4A30B0(u8 *st, u64 test, u32 color, u32 depth, const u8 *rect) __asm__("_func_004A30B0");
void game_4A30B0(u8 *st, u64 test, u32 color, u32 depth, const u8 *rect)
{
    u8 *p = (u8 *)(*(u32 *)(st + 0x1F8));
    u8 *data = p + 0x10;
    u32 *w;
    u32 a0, v1, x1, qwc, loops;
    *(u64 *)(p + 0x10) = 0x1000000000000004ull; /* GIFtag: 4 x A+D */
    *(u64 *)(p + 0x18) = 0xE;
    *(u64 *)(p + 0x20) = test;
    *(u64 *)(p + 0x28) = 0x47; /* TEST_1 */
    *(u64 *)(p + 0x30) = (*(u64 *)(st + 0x188) & 0xFFFFFFFEFFFFFFFFull) | ((u64)st[0x2D4] << 32);
    *(u64 *)(p + 0x38) = 0x4E; /* ZBUF_1 */
    *(u64 *)(p + 0x40) = 6;    /* PRIM: sprite */
    *(u64 *)(p + 0x48) = 0;
    *(u32 *)(p + 0x50) = color;
    *(u32 *)(p + 0x54) = 0x3F800000u;
    *(u64 *)(p + 0x58) = 1; /* RGBAQ */
    a0 = *(const u32 *)(rect + 0xC);
    v1 = ((u32)*(const u16 *)(rect + 0xC) + 0x400) | ((u32)*(const u16 *)(rect + 0x12) << 16);
    x1 = *(const u16 *)(rect + 0x10);
    w = (u32 *)(p + 0x70);
    do
    {
        w[0] = a0;
        w[1] = depth;
        w[2] = v1;
        w[3] = depth;
        w += 4;
        a0 += 0x400;
        v1 += 0x400;
    } while ((a0 & 0xFFFF) < x1);
    qwc = (u32)((u8 *)w - data) >> 4;
    if (qwc)
    {
        Header((u32 *)p, qwc);
        *(u32 *)(st + 0x1F8) = (u32)(p + qwc * 16 + 0x10);
    }
    loops = (u32)((u8 *)w - (p + 0x60)) / 16 - 1;
    *(u64 *)(p + 0x60) = (u64)(loops | 0x8000u) | 0x2400000000000000ull; /* REGLIST, 2 regs, EOP */
    *(u64 *)(p + 0x68) = 0x5D; /* XYZ3, XYZ2 */
    *(volatile u64 *)(st + 0x1D8) |= 0x48;
}

/* 0x004A6538: one textured or flat sprite (PRIM from S+0x4A | sprite, textured, UV), colour
 * S+0xC24, depth S+0x248, after flushing the pending context. */
void game_4A6538(u8 *s, int x1, int y1, int x2, int y2, int u0, int v0, int u1, int v1) __asm__("_func_004A6538");
void game_4A6538(u8 *s, int x1, int y1, int x2, int y2, int u0, int v0, int u1, int v1)
{
    u8 *p, *q;
    u32 z, rgba, prim;
    func_0049FE28();
    p = (u8 *)(*(u32 *)(s + 0x1F8));
    q = p + 0x10;
    prim = (u32)(*(u16 *)(s + 0x4A) | 0x116) & 0xFFFF;
    z = *(u32 *)(s + 0x248);
    rgba = *(u32 *)(s + 0xC24);
    Header((u32 *)p, 4);
    *(u32 *)(s + 0x1F8) += 0x50;
    *(u64 *)(q + 0x00) = 0x6400000000008001ull; /* REGLIST, 6 regs, EOP */
    *(u64 *)(q + 0x08) = 0x0043C310ull;         /* PRIM RGBAQ UV XYZF3 UV XYZF2 */
    *(u64 *)(q + 0x10) = prim;
    *(u32 *)(q + 0x18) = rgba;
    *(u32 *)(q + 0x1C) = 0x3F800000u;
    *(u16 *)(q + 0x20) = (u16)u0;
    *(u16 *)(q + 0x22) = (u16)v0;
    *(u32 *)(q + 0x24) = 0;
    *(u16 *)(q + 0x28) = (u16)x1;
    *(u16 *)(q + 0x2A) = (u16)y1;
    *(u32 *)(q + 0x2C) = z;
    *(u16 *)(q + 0x30) = (u16)u1;
    *(u16 *)(q + 0x32) = (u16)v1;
    *(u32 *)(q + 0x34) = 0;
    *(u16 *)(q + 0x38) = (u16)x2;
    *(u16 *)(q + 0x3A) = (u16)y2;
    *(u32 *)(q + 0x3C) = z;
}

/* 0x004ABD40: set a VU1 colour constant (flags bit 0). Mode 11 is a scalar (the colour as an
 * unsigned integer, clamped to 0..128) at S+0xAA0; modes 0..4 take the colour's four bytes as
 * floats scaled by 1/255 into rows S+0xA60.. (0x004ABCE0). Either way, constants dirty. */
static void SetColorConstant(u32 flags, u32 mode, u32 color)
{
    if (!(flags & 1))
        return;
    if (mode == 11)
    {
        float f = (float)color;
        if (!(f > 0.0f))
            f = 0.0f;
        if (f > 128.0f)
            f = 128.0f;
        *(volatile float *)(S + 0xAA0) = f;
    }
    else
    {
        static const short row[5][2] = { { 0, -1 }, { 1, -1 }, { 1, 0 }, { 3, -1 }, { 2, -1 } };
        float v[4];
        int i;
        for (i = 0; i < 4; i++)
            v[i] = (float)((color >> (8 * i)) & 0xFF) * (1.0f / 255.0f);
        if (mode < 5)
            for (i = 0; i < 2; i++)
                if (row[mode][i] >= 0)
                {
                    volatile float *r = (volatile float *)(S + 0xA60 + 16 * row[mode][i]);
                    r[0] = v[0]; r[1] = v[1]; r[2] = v[2]; r[3] = v[3];
                }
    }
    S16(0x48) |= 4;
}

/* 0x004AA1D8: the draw colour from floats 0..1 (negatives clamped to 0): S+0xC24 every channel
 * x128 (the GS's 0..0x80 range), S+0xC20 RGB x255 with alpha x128, each rounded and capped at
 * 255; with S+6 set, also the VU1 colour constant (as 0x004AA168). */
static u32 Byte(float v, float scale)
{
    v = (v > 0.0f ? v : 0.0f) * scale + 0.5f;
    return (u32)(int)(v < 255.0f ? v : 255.0f);
}
void game_4AA1D8(float r, float g, float b, float a) __asm__("_func_004AA1D8");
void game_4AA1D8(float r, float g, float b, float a)
{
    const u32 a128 = Byte(a, 128.0f) << 24;
    S32(0xC24) = Byte(r, 128.0f) | Byte(g, 128.0f) << 8 | Byte(b, 128.0f) << 16 | a128;
    S32(0xC20) = Byte(r, 255.0f) | Byte(g, 255.0f) << 8 | Byte(b, 255.0f) << 16 | a128;
    if (S8(6))
        SetColorConstant(S32(0xC2C), S32(0xC28), a128);
}

/* 0x004AA168: the clear colour. S+0xC20 as given; S+0xC24 with RGB halved into the GS's
 * 0..0x80 range (c * 129 >> 8) and alpha kept; with S+6 set, also the VU1 colour constant. */
void game_4AA168(u32 color) __asm__("_func_004AA168");
void game_4AA168(u32 color)
{
    u32 scaled = 0, i;
    for (i = 0; i < 3; i++)
        scaled |= ((((color >> (8 * i)) & 0xFF) * 129u >> 8) & 0xFF) << (8 * i);
    S32(0xC20) = color;
    S32(0xC24) = scaled | (color & 0xFF000000u);
    if (S8(6))
        SetColorConstant(S32(0xC2C), S32(0xC28), color & 0xFF000000u);
}
