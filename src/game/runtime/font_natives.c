/* Font text layout helpers with no decomp source (asm-only), from the R5900 disassembly. */
#include <string.h>

/* Glyph draw callback (func_00491FC0 / shadow pass): font, texel rect u0,v0,u1,v1, screen rect. */
typedef void (*GlyphDrawFn)(void *font, int u0, int v0, int u1, int v1,
                            float x0, float y0, float x1, float y1);

extern int func_004924C0(int code, void *draw, void *ctx);
extern void func_00490760(void *ctx);                    /* line break */
extern int func_00490660(void *ctx, float advance);      /* advance pen; nonzero = stop */
extern unsigned char *func_00491A80(void *font, int code); /* glyph record lookup */
extern int func_00491AC0(void *font);                    /* proportional space width */
extern void func_00491F98(void);                         /* re-apply current draw colour */
extern char *PDISTD__global_font_manager;               /* +0x2C: the texture of the set in use */
/* host (ui_font.cpp): the PC font option learns which atlas holds this font's glyphs */
extern void gt4_ui_font_seen(const void *font, unsigned long long tex0);

/* font +0x1C: its texture set (+0x18: 0x28-byte register sets, TEX0 first), placed in VRAM by the draw */
static void ui_font_note(char *font)
{
    char *set = *(char **)(font + 0x1C), *regs;
    if (!set || !PDISTD__global_font_manager)
        return;
    regs = *(char **)(set + 0x18);
    if (regs)
        gt4_ui_font_seen(font, *(unsigned long long *)(regs + *(int *)(PDISTD__global_font_manager + 0x2C) * 0x28));
}

#define U8(p, o) (*(unsigned char *)((char *)(p) + (o)))
#define S8(p, o) (*(signed char *)((char *)(p) + (o)))
#define U16(p, o) (*(unsigned short *)((char *)(p) + (o)))
#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define F32(p, o) (*(float *)((char *)(p) + (o)))

static int sat8(int v) { return v < -128 ? -128 : (v > 127 ? 127 : v); }

/* Kerning between prev and cur glyph: per-row (prev right gap + cur left gap) min, as the
 * MMI paddsb/pminh loop did. Rows past font+0xF are padded with 0x7F. Even bytes are masked
 * to 7 bits and odd bytes taken unsigned, exactly like the halfword split in the original. */
static int kern_min(const signed char *cur, const signed char *prev, int rows)
{
    int m = 0x80;
    while (rows > 0)
    {
        int pad = 16 - rows, i;
        if (pad < 0) pad = 0;
        for (i = 0; i < 16; i++)
        {
            int v = sat8(sat8(prev[i] + cur[i]) + (i >= 16 - pad ? 0x7F : 0));
            int h = (i & 1) ? (v & 0xFF) : (v & 0x7F);
            if (h < m) m = h;
        }
        rows -= 16;
        cur += 16;
        prev += 16;
    }
    return m & 0x7F;
}

/* Lay out / draw one character.  ctx: +0x14 font, +0x1C/+0x20 clip w/h, +0x24/+0x28 scale x/y,
 * +0x30/+0x34 pen x/y, +0x48 colour, +0x54/+0x58 clip offset, +0x68 word-wrap, +0x6C
 * proportional, +0x70 shadow offset, +0x78 previous glyph, +0xA0 (nonzero: use glyph advance; also compared to . , ' for wrap).
 * font: +8/+0xA code range, +0xF profile rows, +0x14 cell width, +0x15 kern base.
 * glyph: +0 x off, +1 y off, +2 w, +3 h, +4 advance, +8/+0xA u/v, +0xC/+0x10 left/right profile. */
int game_492978(int ch, GlyphDrawFn draw, void *draw2, char *ctx) __asm__("_func_00492978");
int game_492978(int ch, GlyphDrawFn draw, void *draw2, char *ctx)
{
    char *font;
    unsigned char *g, *prev;
    float sx, sy, kx, ky, x0, y0, x1, y1, adv;
    int prop, w, h;

    if (ch >= 0x300)
        return func_004924C0(ch, draw2, ctx);

    font = *(char **)(ctx + 0x14);
    sx = F32(ctx, 0x24);
    sy = F32(ctx, 0x28);

    if (ch == 0xA)
    {
        func_00490760(ctx);
        return 0;
    }
    if (ch == 0x20 || ch < U16(font, 8) || ch > U16(font, 0xA))
    {
        /* space or missing glyph */
        int sw;
        prop = I32(ctx, 0x6C);
        I32(ctx, 0x78) = 0;
        sw = prop ? func_00491AC0(font) : (U8(font, 0x14) >> 1);
        if (func_00490660(ctx, (float)sw * sx) == 0)
            func_00490760(ctx);
        return 0;
    }

    g = func_00491A80(font, ch);
    prev = *(unsigned char **)(ctx + 0x78);
    kx = 0.0f;
    ky = 0.0f;
    prop = I32(ctx, 0x6C);
    if (prev && prop && (unsigned)(ch - 0x30) >= 10 && ch != 0x7F)
    {
        int m = kern_min(*(signed char **)(g + 0xC), *(signed char **)(prev + 0x10), U8(font, 0xF));
        kx += (float)U8(font, 0x15) - (float)m;
    }
    *(unsigned char **)(ctx + 0x78) = g;
    if (prev)
        kx += (float)(signed char)g[0];
    ky += (float)(signed char)g[1];

    w = g[2];
    if (!prop)
    {
        /* monospace: centre glyph in half-width cell */
        int cell = U8(font, 0x14) >> 1, ww = w;
        if (w < cell)
            kx = (float)(cell - w) * 0.5f;
        else
            ww = cell;
        x0 = F32(ctx, 0x30) + kx * sx;
        x1 = x0 + (float)ww * sx;
    }
    else
    {
        x0 = F32(ctx, 0x30) + kx * sx;
        x1 = x0 + (float)w * sx;
    }
    h = g[3];
    y0 = F32(ctx, 0x34) + ky * sy;
    y1 = y0 + (float)h * sy;

    if (draw && x0 + F32(ctx, 0x54) < F32(ctx, 0x1C) && 0.0f < x1 + F32(ctx, 0x54) &&
        y0 + F32(ctx, 0x58) < F32(ctx, 0x20) && 0.0f < y1 + F32(ctx, 0x58))
    {
        float o = F32(ctx, 0x70);
        int u = U16(g, 8), v = U16(g, 0xA);
        if (0.0f < o)
        {
            /* drop shadow in ctx colour, then restore global draw colour */
            int *col = (int *)0x00624988;
            int save = *col;
            *col = I32(ctx, 0x48);
            func_00491F98();
            draw(font, u, v, u + w, v + h, x0 + o, y0 + o, x1 + o, y1 + o);
            *col = save;
            func_00491F98();
        }
        draw(font, u, v, u + w, v + h, x0, y0, x1, y1);
        ui_font_note(font);
        prop = I32(ctx, 0x6C);
    }

    if (prop)
        adv = ((float)(I32(ctx, 0xA0) ? g[4] : g[2]) + kx) * sx;
    else
        adv = (float)(U8(font, 0x14) >> 1) * sx;
    if (func_00490660(ctx, adv) != 0)
        return 0;
    if (I32(ctx, 0x68))
    {
        int last = I32(ctx, 0xA0);
        if (last != '.' && last != ',' && last != '\'')
            func_00490760(ctx);
    }
    return 0;
}
