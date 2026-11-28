// One row of an image transfer into GS local memory for the 8, 16 and 4-bit formats (gs.cpp
// Upload): writes `run` pixels from x on and returns non-zero if any stored value changed.
// The game sends the same textures again every frame, so a row is compared before it is written:
// a group of pixels that shares one 64-byte column of a block (16 at 8 and 16 bits, 32 at 4 bits)
// is read out of the column with byte shuffles and compared with the source at once; at 8 and 4
// bits a group that differs is written back the same way. The rest (16-bit groups that differ, the
// row's unaligned ends) go pixel by pixel.
#pragma once
#include <cstdint>
#include <immintrin.h>

#include "hal/gs_mem.h"

namespace hal::gsupload
{
using namespace hal::gsmem;

// pshufb masks that read a row's group out of its column: for each row of a block (by y), the
// column's first byte, and for each 16-byte output vector the mask applied to each of the
// column's four 16-byte quarters (0x80: from another quarter)
struct Masks
{
    alignas(16) uint8_t m8[16][4][16];     // 8-bit: [y & 15][quarter] -> 16 bytes
    alignas(16) uint8_t m16[8][2][4][16];  // 16-bit: [y & 7][out][quarter] -> 32 bytes
    alignas(16) uint8_t m4[2][8][2][4][16]; // 4-bit: [half][y & 7][out][quarter] -> 32 bytes (each holds its nibble)
    // 4-bit writes: for each quarter, the column bytes from pixels 0-15 / 16-31 (pshufb over the
    // pixels one to a byte) and which of its bytes the group writes (0xFF)
    alignas(16) uint8_t w4[2][8][4][2][16];
    alignas(16) uint8_t wm4[2][8][4][16];
    alignas(16) uint8_t w8[16][4][16], wm8[16][4][16]; // 8-bit: the same from the group's 16 bytes
    uint8_t c8[16], c16[8], c4[2][8], s4[2][8];
    bool ok8[16], ok16[8], ok4[2][8];
    Masks()
    {
        auto place = [](uint8_t (*m)[16], uint32_t out, uint32_t at) { // output byte `out` comes from column byte `at`
            for (uint32_t q = 0; q < 4; q++)
                m[q][out] = (at / 16 == q) ? uint8_t(at % 16) : 0x80;
        };
        for (uint32_t y = 0; y < 16; y++)
        {
            const uint32_t base = kColumn8[y][0] & ~63u;
            c8[y] = uint8_t(base), ok8[y] = true;
            for (uint32_t q = 0; q < 4; q++)
                for (uint32_t b = 0; b < 16; b++)
                    w8[y][q][b] = 0x80, wm8[y][q][b] = 0;
            for (uint32_t j = 0; j < 16; j++)
            {
                ok8[y] = ok8[y] && (kColumn8[y][j] & ~63u) == base;
                place(m8[y], j, kColumn8[y][j] - base);
                const uint32_t at = (kColumn8[y][j] - base) & 63;
                w8[y][at / 16][at % 16] = uint8_t(j), wm8[y][at / 16][at % 16] = 0xFF;
            }
        }
        for (uint32_t y = 0; y < 8; y++)
        {
            const uint32_t base = (kColumn16[y][0] * 2) & ~63u;
            c16[y] = uint8_t(base), ok16[y] = true;
            for (uint32_t j = 0; j < 16; j++)
            {
                const uint32_t b = kColumn16[y][j] * 2;
                ok16[y] = ok16[y] && (b & ~63u) == base && ((b + 1) & ~63u) == base;
                place(m16[y][(2 * j) / 16], (2 * j) % 16, b - base);
                place(m16[y][(2 * j + 1) / 16], (2 * j + 1) % 16, b + 1 - base);
            }
        }
        for (uint32_t h = 0; h < 2; h++)
            for (uint32_t y = 0; y < 8; y++)
            {
                const uint32_t n0 = kColumn4[y][0] + h * 256, base = (n0 >> 1) & ~63u;
                c4[h][y] = uint8_t(base), s4[h][y] = uint8_t((n0 & 1) * 4), ok4[h][y] = true;
                for (uint32_t q = 0; q < 4; q++)
                    for (uint32_t b = 0; b < 16; b++)
                        w4[h][y][q][0][b] = w4[h][y][q][1][b] = 0x80, wm4[h][y][q][b] = 0;
                for (uint32_t j = 0; j < 32; j++)
                {
                    const uint32_t n = kColumn4[y][j] + h * 256;
                    ok4[h][y] = ok4[h][y] && ((n >> 1) & ~63u) == base && (n & 1) * 4 == s4[h][y];
                    place(m4[h][y][j / 16], j % 16, (n >> 1) - base);
                    const uint32_t at = ((n >> 1) - base) & 63;
                    w4[h][y][at / 16][j / 16][at % 16] = uint8_t(j % 16);
                    wm4[h][y][at / 16][at % 16] = 0xFF;
                }
            }
    }
};
inline const Masks& GetMasks()
{
    static const Masks m;
    return m;
}

inline __m128i Gather(const uint8_t* column, const uint8_t (*m)[16])
{
    __m128i r = _mm_setzero_si128();
    for (int q = 0; q < 4; q++)
        r = _mm_or_si128(r, _mm_shuffle_epi8(_mm_load_si128(reinterpret_cast<const __m128i*>(column + 16 * q)), _mm_load_si128(reinterpret_cast<const __m128i*>(m[q]))));
    return r;
}
inline bool Same(__m128i a, __m128i b) { return _mm_movemask_epi8(_mm_cmpeq_epi8(a, b)) == 0xFFFF; }

// PSMT8: rowBase in words (dbp * 64 + the row of pages), blk = kBlock32[(y / 16) & 3], src = the row's bytes
inline uint32_t Row8(uint8_t* mem, uint32_t rowBase, uint32_t y, uint32_t x, uint32_t run, const uint8_t* src)
{
    const uint8_t* blk = kBlock32[(y / 16) & 3];
    const uint8_t* col = kColumn8[y & 15];
    const Masks& M = GetMasks();
    uint32_t changed = 0;
    for (uint32_t k = 0; k < run; k++, x++)
    {
        if ((x & 15) == 0 && run - k >= 16 && M.ok8[y & 15])
        {
            uint8_t* block = mem + (((rowBase + (x / 128) * 2048 + blk[(x / 16) & 7] * 64) * 4) & kMemMask);
            const __m128i s = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + k));
            if (!Same(Gather(block + M.c8[y & 15], M.m8[y & 15]), s))
            {
                // the group's 16 bytes of the column
                for (int q = 0; q < 4; q++)
                {
                    const __m128i v = _mm_shuffle_epi8(s, _mm_load_si128(reinterpret_cast<const __m128i*>(M.w8[y & 15][q])));
                    const __m128i wm = _mm_load_si128(reinterpret_cast<const __m128i*>(M.wm8[y & 15][q]));
                    __m128i* d = reinterpret_cast<__m128i*>(block + M.c8[y & 15] + 16 * q);
                    _mm_store_si128(d, _mm_or_si128(_mm_andnot_si128(wm, _mm_load_si128(d)), _mm_and_si128(v, wm)));
                }
                changed |= 1;
            }
            k += 15, x += 15;
            continue;
        }
        uint8_t& d = mem[((rowBase + (x / 128) * 2048 + blk[(x / 16) & 7] * 64) * 4 + col[x & 15]) & kMemMask];
        changed |= uint32_t(d ^ src[k]);
        d = src[k];
    }
    return changed;
}

// PSMCT16(S): blk = kBlock16(S)[(y / 8) & 7], src = the row's halfwords
inline uint32_t Row16(uint8_t* mem, uint32_t rowBase, bool s16, uint32_t y, uint32_t x, uint32_t run, const uint8_t* src)
{
    const uint8_t* blk = s16 ? kBlock16S[(y / 8) & 7] : kBlock16[(y / 8) & 7];
    const uint8_t* col = kColumn16[y & 7];
    const Masks& M = GetMasks();
    uint32_t changed = 0;
    for (uint32_t k = 0; k < run; k++, x++)
    {
        if ((x & 15) == 0 && run - k >= 16 && M.ok16[y & 7])
        {
            const uint8_t* column = mem + (((rowBase + (x / 64) * 2048 + blk[(x / 16) & 3] * 64) * 4) & kMemMask) + M.c16[y & 7];
            const __m128i s0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + size_t(k) * 2));
            const __m128i s1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + size_t(k) * 2 + 16));
            if (Same(Gather(column, M.m16[y & 7][0]), s0) && Same(Gather(column, M.m16[y & 7][1]), s1))
            {
                k += 15, x += 15;
                continue;
            }
        }
        uint8_t* d = mem + (((rowBase + (x / 64) * 2048 + blk[(x / 16) & 3] * 64) * 4 + col[x & 15] * 2) & kMemMask);
        uint16_t nv, ov;
        memcpy(&nv, src + size_t(k) * 2, 2);
        memcpy(&ov, d, 2);
        changed |= uint32_t(nv ^ ov);
        memcpy(d, &nv, 2);
    }
    return changed;
}

// PSMT4: blk = kBlock16[(y / 16) & 7]; pixel i of the chunk is nibble i of data (low first)
inline uint32_t Row4(uint8_t* mem, uint32_t rowBase, uint32_t y, uint32_t x, uint32_t run, const uint8_t* data, uint32_t i)
{
    const uint8_t* blk = kBlock16[(y / 16) & 7];
    const uint8_t* col = kColumn4[y & 7];
    const uint32_t half = (y & 8) ? 256 : 0, h = half ? 1 : 0;
    const Masks& M = GetMasks();
    const __m128i lowNibbles = _mm_set1_epi8(0x0F);
    uint32_t changed = 0;
    for (uint32_t k = 0; k < run; k++, x++, i++)
    {
        if ((x & 31) == 0 && run - k >= 32 && !(i & 1) && M.ok4[h][y & 7])
        {
            const uint32_t nb = ((rowBase + (x / 128) * 2048 + blk[(x / 32) & 3] * 64) * 8) & (kMemMask * 2 + 1);
            const uint8_t* column = mem + (nb >> 1) + M.c4[h][y & 7];
            const __m128i sh = _mm_cvtsi32_si128(M.s4[h][y & 7]);
            const __m128i e0 = _mm_and_si128(_mm_srl_epi16(Gather(column, M.m4[h][y & 7][0]), sh), lowNibbles);
            const __m128i e1 = _mm_and_si128(_mm_srl_epi16(Gather(column, M.m4[h][y & 7][1]), sh), lowNibbles);
            const __m128i s = _mm_loadu_si128(reinterpret_cast<const __m128i*>(data + (i >> 1)));
            const __m128i lo = _mm_and_si128(s, lowNibbles), hi = _mm_and_si128(_mm_srli_epi16(s, 4), lowNibbles);
            __m128i p0 = _mm_unpacklo_epi8(lo, hi), p1 = _mm_unpackhi_epi8(lo, hi);
            if (!Same(e0, p0) || !Same(e1, p1))
            {
                // the group's 32 bytes of the column, each at the same nibble
                uint8_t* out = mem + (nb >> 1) + M.c4[h][y & 7];
                if (M.s4[h][y & 7])
                    p0 = _mm_slli_epi16(p0, 4), p1 = _mm_slli_epi16(p1, 4);
                const __m128i nibble = _mm_set1_epi8(char(M.s4[h][y & 7] ? 0xF0 : 0x0F));
                for (int q = 0; q < 4; q++)
                {
                    const __m128i v = _mm_or_si128(_mm_shuffle_epi8(p0, _mm_load_si128(reinterpret_cast<const __m128i*>(M.w4[h][y & 7][q][0]))),
                                                   _mm_shuffle_epi8(p1, _mm_load_si128(reinterpret_cast<const __m128i*>(M.w4[h][y & 7][q][1]))));
                    const __m128i wm = _mm_and_si128(_mm_load_si128(reinterpret_cast<const __m128i*>(M.wm4[h][y & 7][q])), nibble);
                    __m128i* d = reinterpret_cast<__m128i*>(out + 16 * q);
                    _mm_store_si128(d, _mm_or_si128(_mm_andnot_si128(wm, _mm_load_si128(d)), _mm_and_si128(v, wm)));
                }
                changed |= 1;
            }
            k += 31, x += 31, i += 31;
            continue;
        }
        const uint32_t nib = (((rowBase + (x / 128) * 2048 + blk[(x / 32) & 3] * 64) * 8 + col[x & 31] + half) & (kMemMask * 2 + 1));
        const uint32_t v = (data[i >> 1] >> ((i & 1) * 4)) & 0xF;
        uint8_t& b = mem[nib >> 1];
        const uint32_t sh = (nib & 1) * 4;
        changed |= ((b >> sh) & 0xF) ^ v;
        b = uint8_t((b & ~(0xF << sh)) | (v << sh));
    }
    return changed;
}
} // namespace hal::gsupload
