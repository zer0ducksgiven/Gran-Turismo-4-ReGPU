// GS local memory layouts: the swizzled address of a pixel for each storage format (pages,
// blocks and columns as the GS stores them), shared by uploads (gs.cpp) and texture decoding
// (gs_renderer.cpp). Addresses wrap at the 4 MB of local memory.
#pragma once
#include <cstdint>
#include <cstring>

namespace hal::gsmem {

constexpr uint32_t kMemMask = (4u << 20) - 1;

// block number within a page: 32-bit and 8-bit use 8x4 blocks, 16-bit and 4-bit 4x8
constexpr uint8_t kBlock32[4][8] = { { 0, 1, 4, 5, 16, 17, 20, 21 }, { 2, 3, 6, 7, 18, 19, 22, 23 }, { 8, 9, 12, 13, 24, 25, 28, 29 }, { 10, 11, 14, 15, 26, 27, 30, 31 } };
constexpr uint8_t kBlock16[8][4] = { { 0, 2, 8, 10 }, { 1, 3, 9, 11 }, { 4, 6, 12, 14 }, { 5, 7, 13, 15 }, { 16, 18, 24, 26 }, { 17, 19, 25, 27 }, { 20, 22, 28, 30 }, { 21, 23, 29, 31 } };
constexpr uint8_t kBlock16S[8][4] = { { 0, 2, 16, 18 }, { 1, 3, 17, 19 }, { 8, 10, 24, 26 }, { 9, 11, 25, 27 }, { 4, 6, 20, 22 }, { 5, 7, 21, 23 }, { 12, 14, 28, 30 }, { 13, 15, 29, 31 } };

// word / halfword / byte / nibble within a block
constexpr uint8_t kColumn32[8][8] = { { 0, 1, 4, 5, 8, 9, 12, 13 }, { 2, 3, 6, 7, 10, 11, 14, 15 }, { 16, 17, 20, 21, 24, 25, 28, 29 }, { 18, 19, 22, 23, 26, 27, 30, 31 },
                                      { 32, 33, 36, 37, 40, 41, 44, 45 }, { 34, 35, 38, 39, 42, 43, 46, 47 }, { 48, 49, 52, 53, 56, 57, 60, 61 }, { 50, 51, 54, 55, 58, 59, 62, 63 } };
constexpr uint8_t kColumn16[8][16] = {
    { 0, 2, 8, 10, 16, 18, 24, 26, 1, 3, 9, 11, 17, 19, 25, 27 },          { 4, 6, 12, 14, 20, 22, 28, 30, 5, 7, 13, 15, 21, 23, 29, 31 },
    { 32, 34, 40, 42, 48, 50, 56, 58, 33, 35, 41, 43, 49, 51, 57, 59 },    { 36, 38, 44, 46, 52, 54, 60, 62, 37, 39, 45, 47, 53, 55, 61, 63 },
    { 64, 66, 72, 74, 80, 82, 88, 90, 65, 67, 73, 75, 81, 83, 89, 91 },    { 68, 70, 76, 78, 84, 86, 92, 94, 69, 71, 77, 79, 85, 87, 93, 95 },
    { 96, 98, 104, 106, 112, 114, 120, 122, 97, 99, 105, 107, 113, 115, 121, 123 },
    { 100, 102, 108, 110, 116, 118, 124, 126, 101, 103, 109, 111, 117, 119, 125, 127 } };
constexpr uint8_t kColumn8[16][16] = {
    { 0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54 },        { 8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62 },
    { 33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23 },        { 41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31 },
    { 96, 100, 112, 116, 64, 68, 80, 84, 98, 102, 114, 118, 66, 70, 82, 86 },
    { 104, 108, 120, 124, 72, 76, 88, 92, 106, 110, 122, 126, 74, 78, 90, 94 },
    { 65, 69, 81, 85, 97, 101, 113, 117, 67, 71, 83, 87, 99, 103, 115, 119 },
    { 73, 77, 89, 93, 105, 109, 121, 125, 75, 79, 91, 95, 107, 111, 123, 127 },
    { 128, 132, 144, 148, 160, 164, 176, 180, 130, 134, 146, 150, 162, 166, 178, 182 },
    { 136, 140, 152, 156, 168, 172, 184, 188, 138, 142, 154, 158, 170, 174, 186, 190 },
    { 161, 165, 177, 181, 129, 133, 145, 149, 163, 167, 179, 183, 131, 135, 147, 151 },
    { 169, 173, 185, 189, 137, 141, 153, 157, 171, 175, 187, 191, 139, 143, 155, 159 },
    { 224, 228, 240, 244, 192, 196, 208, 212, 226, 230, 242, 246, 194, 198, 210, 214 },
    { 232, 236, 248, 252, 200, 204, 216, 220, 234, 238, 250, 254, 202, 206, 218, 222 },
    { 193, 197, 209, 213, 225, 229, 241, 245, 195, 199, 211, 215, 227, 231, 243, 247 },
    { 201, 205, 217, 221, 233, 237, 249, 253, 203, 207, 219, 223, 235, 239, 251, 255 } };
// nibble within a 4-bit block: rows 8..15 repeat rows 0..7 plus 256
constexpr uint8_t kColumn4[8][32] = {
    { 0, 8, 32, 40, 64, 72, 96, 104, 2, 10, 34, 42, 66, 74, 98, 106, 4, 12, 36, 44, 68, 76, 100, 108, 6, 14, 38, 46, 70, 78, 102, 110 },
    { 16, 24, 48, 56, 80, 88, 112, 120, 18, 26, 50, 58, 82, 90, 114, 122, 20, 28, 52, 60, 84, 92, 116, 124, 22, 30, 54, 62, 86, 94, 118, 126 },
    { 65, 73, 97, 105, 1, 9, 33, 41, 67, 75, 99, 107, 3, 11, 35, 43, 69, 77, 101, 109, 5, 13, 37, 45, 71, 79, 103, 111, 7, 15, 39, 47 },
    { 81, 89, 113, 121, 17, 25, 49, 57, 83, 91, 115, 123, 19, 27, 51, 59, 85, 93, 117, 125, 21, 29, 53, 61, 87, 95, 119, 127, 23, 31, 55, 63 },
    { 192, 200, 224, 232, 128, 136, 160, 168, 194, 202, 226, 234, 130, 138, 162, 170, 196, 204, 228, 236, 132, 140, 164, 172, 198, 206, 230, 238, 134, 142, 166, 174 },
    { 208, 216, 240, 248, 144, 152, 176, 184, 210, 218, 242, 250, 146, 154, 178, 186, 212, 220, 244, 252, 148, 156, 180, 188, 214, 222, 246, 254, 150, 158, 182, 190 },
    { 129, 137, 161, 169, 193, 201, 225, 233, 131, 139, 163, 171, 195, 203, 227, 235, 133, 141, 165, 173, 197, 205, 229, 237, 135, 143, 167, 175, 199, 207, 231, 239 },
    { 145, 153, 177, 185, 209, 217, 241, 249, 147, 155, 179, 187, 211, 219, 243, 251, 149, 157, 181, 189, 213, 221, 245, 253, 151, 159, 183, 191, 215, 223, 247, 255 } };

// byte address of a 32-bit pixel; bw in 64-pixel units
inline uint32_t Addr32(uint32_t bp, uint32_t bw, uint32_t x, uint32_t y)
{
    const uint32_t page = (y / 32) * (bw ? bw : 1) + x / 64;
    return ((bp * 64 + page * 2048 + kBlock32[(y / 8) & 3][(x / 8) & 7] * 64 + kColumn32[y & 7][x & 7]) * 4) & kMemMask;
}
// byte address of a 16-bit pixel (PSMCT16, or PSMCT16S with its own block order)
inline uint32_t Addr16(uint32_t bp, uint32_t bw, uint32_t x, uint32_t y, bool s = false)
{
    const uint32_t page = (y / 64) * (bw ? bw : 1) + x / 64;
    const uint32_t block = s ? kBlock16S[(y / 8) & 7][(x / 16) & 3] : kBlock16[(y / 8) & 7][(x / 16) & 3];
    return ((bp * 64 + page * 2048 + block * 64) * 4 + kColumn16[y & 7][x & 15] * 2) & kMemMask;
}
// byte address of an 8-bit pixel; pages are 128 wide, so bw/2 per row
inline uint32_t Addr8(uint32_t bp, uint32_t bw, uint32_t x, uint32_t y)
{
    const uint32_t ppr = bw >= 2 ? bw / 2 : 1;
    const uint32_t page = (y / 64) * ppr + x / 128;
    return ((bp * 64 + page * 2048 + kBlock32[(y / 16) & 3][(x / 16) & 7] * 64) * 4 + kColumn8[y & 15][x & 15]) & kMemMask;
}
// nibble address of a 4-bit pixel; pages are 128x128
inline uint32_t Nib4(uint32_t bp, uint32_t bw, uint32_t x, uint32_t y)
{
    const uint32_t ppr = bw >= 2 ? bw / 2 : 1;
    const uint32_t page = (y / 128) * ppr + x / 128;
    return ((bp * 64 + page * 2048 + kBlock16[(y / 16) & 7][(x / 32) & 3] * 64) * 8 + kColumn4[y & 7][x & 31] + ((y & 8) ? 256 : 0)) & (kMemMask * 2 + 1);
}

// page of local memory (0-511) holding pixel (x, y) of a buffer in format psm
inline uint32_t PageOf(uint32_t psm, uint32_t bp, uint32_t bw, uint32_t x, uint32_t y)
{
    switch (psm)
    {
    case 0x02: return (Addr16(bp, bw, x, y) >> 13) & 511;
    case 0x0A: return (Addr16(bp, bw, x, y, true) >> 13) & 511;
    case 0x13: return (Addr8(bp, bw, x, y) >> 13) & 511;
    case 0x14: return (Nib4(bp, bw, x, y) >> 14) & 511;
    default: return (Addr32(bp, bw, x, y) >> 13) & 511;
    }
}
// Calls f(page) for the pages of every 8x8 cell of the rectangle [x0, x1) x [y0, y1) (cells from
// x0 & ~7, y0 & ~7; a page may come more than once). A page-aligned bp puts each page's blocks in
// that page alone, so the pages are a rectangle of them (page sizes are multiples of 8); otherwise
// each cell's.
template <class F>
inline void ForEachPage(uint32_t psm, uint32_t bp, uint32_t bw, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, F&& f)
{
    if (x1 <= (x0 & ~7u) || y1 <= (y0 & ~7u)) // (an empty rectangle starting inside a cell still has that cell)
        return;
    if (bp & 31)
    {
        for (uint32_t y = y0 & ~7u; y < y1; y += 8)
            for (uint32_t x = x0 & ~7u; x < x1; x += 8)
                f(PageOf(psm, bp, bw, x, y));
        return;
    }
    uint32_t pw = 64, ph = 32, ppr = bw ? bw : 1;
    switch (psm)
    {
    case 0x02: case 0x0A: ph = 64; break;
    case 0x13: pw = 128, ph = 64, ppr = bw >= 2 ? bw / 2 : 1; break;
    case 0x14: pw = 128, ph = 128, ppr = bw >= 2 ? bw / 2 : 1; break;
    default: break;
    }
    for (uint32_t py = y0 / ph; py <= (y1 - 1) / ph; py++)
        for (uint32_t px = x0 / pw; px <= (x1 - 1) / pw; px++)
            f((bp / 32 + py * ppr + px) & 511);
}

inline uint32_t Load32(const uint8_t* m, uint32_t a) { uint32_t v; memcpy(&v, m + a, 4); return v; }
inline uint16_t Load16(const uint8_t* m, uint32_t a) { uint16_t v; memcpy(&v, m + a, 2); return v; }

// raw value (index or colour) of pixel (x, y) stored in format psm
inline uint32_t ReadPixel(const uint8_t* m, uint32_t psm, uint32_t bp, uint32_t bw, uint32_t x, uint32_t y)
{
    switch (psm)
    {
    case 0x00: case 0x01: return Load32(m, Addr32(bp, bw, x, y));
    case 0x02: return Load16(m, Addr16(bp, bw, x, y));
    case 0x0A: return Load16(m, Addr16(bp, bw, x, y, true));
    case 0x13: return m[Addr8(bp, bw, x, y)];
    case 0x14: { const uint32_t n = Nib4(bp, bw, x, y); return (m[n >> 1] >> ((n & 1) * 4)) & 0xF; }
    case 0x1B: return Load32(m, Addr32(bp, bw, x, y)) >> 24;
    case 0x24: return (Load32(m, Addr32(bp, bw, x, y)) >> 24) & 0xF;
    case 0x2C: return Load32(m, Addr32(bp, bw, x, y)) >> 28;
    default: return 0;
    }
}

// store a raw value at pixel (x, y) in format psm (24-bit keeps the stored top byte)
inline void WritePixel(uint8_t* m, uint32_t psm, uint32_t bp, uint32_t bw, uint32_t x, uint32_t y, uint32_t v)
{
    switch (psm)
    {
    case 0x00: memcpy(m + Addr32(bp, bw, x, y), &v, 4); break;
    case 0x01: { const uint32_t a = Addr32(bp, bw, x, y); const uint32_t o = Load32(m, a); v = (o & 0xFF000000u) | (v & 0xFFFFFF); memcpy(m + a, &v, 4); break; }
    case 0x02: case 0x0A: { const uint16_t h = uint16_t(v); memcpy(m + Addr16(bp, bw, x, y, psm == 0x0A), &h, 2); break; }
    case 0x13: m[Addr8(bp, bw, x, y)] = uint8_t(v); break;
    case 0x14: { const uint32_t n = Nib4(bp, bw, x, y); uint8_t& b = m[n >> 1]; b = (n & 1) ? uint8_t((b & 0x0F) | (v << 4)) : uint8_t((b & 0xF0) | (v & 0xF)); break; }
    case 0x1B: m[Addr32(bp, bw, x, y) + 3] = uint8_t(v); break;
    case 0x24: { uint8_t& b = m[Addr32(bp, bw, x, y) + 3]; b = uint8_t((b & 0xF0) | (v & 0xF)); break; }
    case 0x2C: { uint8_t& b = m[Addr32(bp, bw, x, y) + 3]; b = uint8_t((b & 0x0F) | (v << 4)); break; }
    default: break;
    }
}

// bits per pixel of a transfer in format psm
inline uint32_t TransferBits(uint32_t psm)
{
    switch (psm)
    {
    case 0x00: return 32;
    case 0x01: return 24;
    case 0x02: case 0x0A: return 16;
    case 0x13: case 0x1B: return 8;
    case 0x14: case 0x24: case 0x2C: return 4;
    default: return 0;
    }
}

} // namespace hal::gsmem
