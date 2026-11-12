// func_001FDE68 (mStream): merges a movie's alpha plane into its decoded RGBA frame. The plane sits
// after the colour data (at (width/2)*height*4 bytes); the low byte of each of its words becomes the
// alpha byte of two neighbouring pixels. Two pixel rows (`row0`, `row1`, 64*height bytes apart in
// the frame's strip layout) are filled per pass, 16 pixels each, over height/2 passes per 64-pixel
// strip. In the non-full-screen mode (func_004A7C60 != 3) everything starts 32*height bytes in.
// Written from the EE code (MMI psllw/pextlw/pextuw); it had no decomp source and linked as a stub.
#include <stdint.h>

int func_004A7C60(void *self);

// one 16-pixel run: 8 plane words, each giving the alpha of two pixels
static const uint32_t *MergeRun(uint32_t *dst, const uint32_t *plane)
{
    for (int i = 0; i < 8; i++)
    {
        const uint32_t a = plane[i] << 24;
        dst[2 * i] = (dst[2 * i] & 0x00FFFFFFu) | a;
        dst[2 * i + 1] = (dst[2 * i + 1] & 0x00FFFFFFu) | a;
    }
    return plane + 8;
}

void movie_merge_alpha(uint8_t *self, uint8_t *frame) __asm__("_func_001FDE68");
void movie_merge_alpha(uint8_t *self, uint8_t *frame)
{
    const int mode = func_004A7C60(self);
    const int width = *(int32_t *)(self + 0x90);
    int height = *(int32_t *)(self + 0x94);
    uint8_t *row0 = frame;
    uint8_t *row1 = frame + height * 64;
    const uint8_t *plane = frame + (width / 2) * height * 4;
    if (mode != 3)
    {
        row1 += height * 32;
        plane += height * 32;
        row0 += height * 32;
    }
    for (int strip = width / 64 - 1; strip >= 0; strip--)
    {
        for (int pass = height / 2 - 1; pass >= 0; pass--)
        {
            const uint32_t *p = (const uint32_t *)plane;
            p = MergeRun((uint32_t *)row0, p);
            row0 += 64;
            p = MergeRun((uint32_t *)row1, p);
            row1 += 64;
            plane = (const uint8_t *)p;
        }
        height = *(int32_t *)(self + 0x94);
        const int half = height / 2;
        plane += half << 6;
        row1 += (half + height) << 6;
        row0 += (half + height) << 6;
    }
}
