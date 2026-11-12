// func_0055D890 (libstream sound voice): per-tick update of a playing voice. It advances the voice's
// sequence, steps its two envelopes, and when anything changed recomputes the left/right volumes
// (0x96/0x98, flag 0x2B). It then applies the pitch slide and vibrato and, when the pitch changed,
// converts it to a hardware pitch through the table at 0x00654738 (0x90, flag 0x2C).
#include <stdint.h>

int32_t func_0055E6A8(int32_t id);
void func_0055D708(void *voice, int32_t flag);
int func_0055D470(void *env, void *out);

#define U8(o) (*(uint8_t *)(v + (o)))
#define S16(o) (*(int16_t *)(v + (o)))
#define I32(o) (*(int32_t *)(v + (o)))
#define F32(p, o) (*(float *)((p) + (o)))
#define W32(p, o) (*(int32_t *)((p) + (o)))

void voice_update(uint8_t *v) __asm__("_func_0055D890");
void voice_update(uint8_t *v)
{
    if (!(*(uint16_t *)(v + 0x1A) & 1))
        return;

    if (I32(0x30) != 0)
    {
        if (I32(0x14) == 0)
        {
            if (func_0055E6A8(*(uint16_t *)(v + 0x18)) != 0)
                I32(0x14)++;
        }
        else
        {
            I32(0x14)++;
            if (func_0055E6A8(*(uint16_t *)(v + 0x18)) == 0)
                func_0055D708(v, 0);
        }
    }

    int changed = U8(0x1F) != 0;
    U8(0x1F) = 0;
    if (U8(0x23))
    {
        uint8_t *env = v + 0xBC;
        if (func_0055D470(env, v + 0x60))
            changed = 1;
        U8(0x23) = (uint8_t)(W32(env, 0xC) ^ 1);
    }
    if (U8(0x21))
    {
        uint8_t *env = v + 0x9C;
        if (func_0055D470(env, v + 0x70))
            changed = 1;
        U8(0x21) = (uint8_t)(W32(env, 0xC) ^ 1);
    }

    if (changed)
    {
        if (U8(0x1D))
        {
            S16(0x96) = 0;
            U8(0x2B) = 1;
            S16(0x98) = 0;
        }
        else
        {
            int mode = I32(0x30);
            uint8_t *tbl = (uint8_t *)(uintptr_t)(uint32_t)I32(0x8);
            int a = (I32(0x4C) * I32(0x54)) >> 14;
            a = (*(int32_t *)(tbl + mode * 12 + 0x4C) * a) >> 14;
            int vol = I32(0x58) * a;
            int pan = I32(0x68) + I32(0x6C) + I32(0x70) - 0x80;
            if (pan < 0)
                pan = 0;
            if (pan > 0x7F)
                pan = 0x7F;
            vol = vol / 127;
            vol = vol * I32(0x5C) / 127;
            vol = vol * I32(0x60) / 127;
            if (mode == 2)
                vol = I32(0x50) * vol / 127;

            // pan table at 0x006C8AC0: {left, right} byte pairs
            const uint8_t *pt = (const uint8_t *)(uintptr_t)(0x006C8AC0 + pan * 2);
            int l = (int)pt[0] * vol / 127;
            int r = (int)pt[1] * vol / 127;
            l = (l * S16(0x64)) >> 14;
            r = (r * S16(0x66)) >> 14;
            int16_t vl = (int16_t)(l < -0x4000 ? -0x4000 : l);
            int16_t vr = (int16_t)(r < -0x4000 ? -0x4000 : r);
            if (r > 0x3FFF)
                vr = 0x3FFF;
            if (l > 0x3FFF)
                vl = 0x3FFF;
            S16(0x98) = vr;
            S16(0x96) = vl;
            if (*(int32_t *)tbl == 0) // mono: both sides get the mean magnitude
            {
                int al = vl < 0 ? -vl : vl;
                int ar = vr < 0 ? -vr : vr;
                int m = (al + ar) / 2;
                S16(0x98) = (int16_t)m;
                S16(0x96) = (int16_t)m;
            }
            U8(0x2B) = 1;
        }
    }

    int dirty = 0;
    int pitch = I32(0x7C);
    int fine = I32(0x88);
    if (U8(0x1E) == 0)
    {
        if (U8(0x22))
        {
            // pitch slide {float target; float step; float cur; int done}
            uint8_t *s = v + 0xAC;
            int r = W32(s, 0xC);
            if (r == 0)
            {
                float cur = F32(s, 8) + F32(s, 4);
                float step = F32(s, 4);
                F32(s, 8) = cur;
                if ((0.0f < step && F32(s, 0) <= cur) || (!(0.0f < step) && step < 0.0f && cur <= F32(s, 0)))
                {
                    F32(s, 8) = F32(s, 0);
                    W32(s, 0xC) = 1;
                    W32(s, 4) = 0;
                    r = 1 ^ 1;
                }
                else if (0.0f < step || !(step < 0.0f))
                    r = r ^ 1;
                // else (step < 0, target not reached): the EE code branches past the xor and
                // stores the unflipped done value 0, which ends the slide.
            }
            else
                r = r ^ 1;
            U8(0x22) = (uint8_t)r;
            dirty = 1;
            pitch += (int32_t)(F32(s, 8) * 1.3333334f);
        }
        if (U8(0x24))
        {
            // vibrato {u8 *wave; u32 depth; u32 rate; u32 acc; u32 phase}
            uint8_t *w = v + 0xCC;
            uint32_t div = *(uint32_t *)(uintptr_t)0x00654734;
            dirty = 1;
            uint32_t acc = (uint32_t)W32(w, 0xC) + (uint32_t)W32(w, 8);
            uint32_t steps = acc / div;
            uint32_t depth = (uint32_t)W32(w, 4);
            uint32_t ph = (uint32_t)W32(w, 0x10) + steps;
            if (ph >= 60)
                ph -= 60;
            uint8_t *wave = (uint8_t *)(uintptr_t)(uint32_t)W32(w, 0) + ph;
            W32(w, 0x10) = (int32_t)ph;
            W32(w, 0xC) = (int32_t)(acc - div * steps);
            fine = (int)(0x40 - ((depth + 1) >> 1)) + (int)(*wave * depth / 0xFF);
        }
    }
    if (U8(0x20))
    {
        U8(0x20) = 0;
        dirty = 1;
    }
    if (!dirty)
        return;

    int bend = I32(0x84);
    if (I32(0x30) == 1)
    {
        int b = (I32(0x88) - 0x40) * bend;
        pitch += b / 4;
        fine = 0x40;
        bend = 1;
    }
    int n = pitch + I32(0x80) - I32(0x78) + (((fine - 0x40) * bend) >> 2);
    int q = n / 192, rem = n % 192;
    int shift = 12 - q;
    if (rem < 0)
    {
        shift += 1;
        rem += 192;
    }
    uint32_t hw = *(uint32_t *)(uintptr_t)(0x00654738 + rem * 4) >> (shift & 31);
    U8(0x2C) = 1;
    S16(0x90) = (int16_t)(hw < 0x3FFF ? hw : 0x3FFF);
}
