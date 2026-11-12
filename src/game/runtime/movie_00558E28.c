// func_00558E28: computes the gain of channel `ch` (0 or 1) from `pos` against the curve points of
// both channels, scales the object's two levels (0x4C, 0x4E) by it and stores them in the channel's
// slot at +0xC/+0xE. With `limit` set, each level's magnitude may move at most 0x1000 from the
// stored one (keeping the new sign).
#include <stdint.h>

#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))

static int Limit(int v, int16_t cur)
{
    int neg = 0;
    if (v < 0)
    {
        neg = 1;
        v = -v;
    }
    int c = cur < 0 ? -cur : cur;
    int lo = c - 0x1000, hi = c + 0x1000;
    int over = hi < v, under = v < lo;
    if (under)
        v = lo;
    if (over)
        v = hi;
    return neg ? -v : v;
}

void pan_level(uint8_t *p, int ch, int pos, int limit) __asm__("_func_00558E28");
void pan_level(uint8_t *p, int ch, int pos, int limit)
{
    uint8_t *slot = p + ch * 24;
    int32_t other = *(int32_t *)(p + (1 - ch) * 24 + 4);
    uint8_t *pts = (uint8_t *)(uintptr_t) * (uint32_t *)(p + 0x30);
    uint8_t *a = pts + (*(int32_t *)(slot + 4) << 4);
    int g = 0x4000;
    if (other >= 0)
    {
        uint8_t *b = pts + (other << 4);
        int ah = S16(a, 2);
        if (pos < ah)
        {
            int bl = S16(b, 4);
            g = ((pos - bl) << 14) / (ah - bl);
        }
        else
        {
            int al = S16(a, 4);
            if (al < pos)
            {
                int bh = S16(b, 2);
                g = ((bh - pos) << 14) / (bh - al);
            }
        }
    }
    if (g < 0)
        g = 0;
    // s16 curve table at 0x0064D3F8, indexed by g / 16
    int t = *(int16_t *)(uintptr_t)(0x0064D3F8 + (((uint32_t)g >> 3) & 0x1FFE));
    t = (t * 0x3FFF) >> 12;
    int v = (S16(a, 6) * t) >> 14;
    int r = (S16(p, 0x4E) * v) >> 14;
    int l = (S16(p, 0x4C) * v) >> 14;
    if (limit)
    {
        l = Limit(l, S16(slot, 0xC));
        r = Limit(r, S16(slot, 0xE));
    }
    S16(slot, 0xE) = (int16_t)r;
    S16(slot, 0xC) = (int16_t)l;
}
