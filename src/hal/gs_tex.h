// A GS texture decoded to RGBA8 from local memory: 32/24/16-bit colour, and 8/4-bit indices
// through the CLUT (CSM1). Decoded when a primitive is recorded (gs.cpp), so each draw sees local
// memory as it was then; a frame can reuse one area for several textures (font glyph caches).
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

#include "hal/gs_mem.h"

namespace hal
{
struct GsTexture
{
    uint32_t w = 0, h = 0;
    uint64_t hash = 0;
    std::vector<uint32_t> pixels; // RGBA8, alpha already scaled (GS 0x80 = 255)
};

// False for formats with no decoder (the primitive then draws untextured).
inline bool DecodeTexture(const uint8_t* mem, uint64_t tex0, uint64_t texa, GsTexture& out)
{
    const uint32_t tbp = uint32_t(tex0 & 0x3FFF), tbw = uint32_t((tex0 >> 14) & 0x3F), psm = uint32_t((tex0 >> 20) & 0x3F);
    const uint32_t tw = 1u << std::min<uint32_t>(10, uint32_t((tex0 >> 26) & 0xF)), th = 1u << std::min<uint32_t>(10, uint32_t((tex0 >> 30) & 0xF));
    const bool tcc = (tex0 >> 34) & 1;
    const uint32_t bits = gsmem::TransferBits(psm);
    if (!bits)
        return false;
    // 16-bit colour to RGBA8: 5:5:5, alpha TA1/TA0 by the stored bit (AEM: black is transparent)
    const uint32_t ta0 = uint32_t(texa & 0xFF), ta1 = uint32_t((texa >> 32) & 0xFF);
    const bool aem = (texa >> 15) & 1;
    auto expand16 = [&](uint32_t h) {
        const uint32_t r = (h & 0x1F) << 3, g = ((h >> 5) & 0x1F) << 3, b = ((h >> 10) & 0x1F) << 3;
        const uint32_t a = (h & 0x8000) ? ta1 : (aem && !(h & 0x7FFF) ? 0 : ta0);
        return r | g << 8 | b << 16 | a << 24;
    };
    // palettized formats: CLUT at CBP in CPSM (32 or 16-bit), CSM1 layout. A 4-bit CLUT is the
    // 8x2 block at CBP; CSA only places it in the GS's CLUT buffer (TODO: model that buffer for
    // CLD=0 reuse of an older load)
    const bool indexed = bits <= 8 && psm != 0x01;
    uint32_t clut[256] = {};
    if (indexed)
    {
        const uint32_t cbp = uint32_t((tex0 >> 37) & 0x3FFF), cpsm = uint32_t((tex0 >> 51) & 0xF);
        const bool c16 = cpsm != 0;
        const uint32_t n = bits == 8 ? 256 : 16;
        for (uint32_t i = 0; i < n; i++)
        {
            uint32_t x, y;
            if (n == 256)
            {
                const uint32_t j = (i & 0xE7) | ((i & 0x08) << 1) | ((i & 0x10) >> 1); // CSM1 swaps bits 3 and 4
                x = j & 15;
                y = j >> 4;
            }
            else
            {
                x = i & 7;
                y = i >> 3;
            }
            const uint32_t raw = gsmem::ReadPixel(mem, c16 ? (cpsm == 0xA ? 0x0A : 0x02) : 0x00, cbp, 1, x, y);
            clut[i] = c16 ? expand16(raw) : raw;
        }
    }
    out.w = tw;
    out.h = th;
    out.pixels.resize(size_t(tw) * th);
    // GS alpha 0x80 = 1.0; without TCC the texture's alpha is not used
    auto fix = [tcc](uint32_t c) { return (c & 0xFFFFFF) | ((tcc ? std::min(255u, (c >> 24) * 2) : 255u) << 24); };
    if (indexed)
        for (uint32_t& c : clut)
            c = fix(c);
    // row by row, with the page and block parts of the swizzled address taken out of the pixel loop
    const uint32_t pw = tbw ? tbw : 1, ppr = tbw >= 2 ? tbw / 2 : 1, base = tbp * 64;
    using namespace gsmem;
    for (uint32_t y = 0; y < th; y++)
    {
        uint32_t* o = &out.pixels[size_t(y) * tw];
        switch (psm)
        {
        case 0x00: case 0x01: case 0x1B: case 0x24: case 0x2C:
        {
            const uint32_t row = base + (y / 32) * pw * 2048;
            const uint8_t* blk = kBlock32[(y / 8) & 3];
            const uint8_t* col = kColumn32[y & 7];
            for (uint32_t x = 0; x < tw; x++)
            {
                const uint32_t raw = Load32(mem, ((row + (x / 64) * 2048 + blk[(x / 8) & 7] * 64 + col[x & 7]) * 4) & kMemMask);
                switch (psm)
                {
                case 0x00: o[x] = fix(raw); break;
                case 0x01: o[x] = fix((raw & 0xFFFFFF) | (aem && !(raw & 0xFFFFFF) ? 0 : ta0 << 24)); break; // TA0 for 24-bit
                case 0x1B: o[x] = clut[raw >> 24]; break;
                case 0x24: o[x] = clut[(raw >> 24) & 0xF]; break;
                default: o[x] = clut[raw >> 28]; break;
                }
            }
            break;
        }
        case 0x02: case 0x0A:
        {
            const uint32_t row = base + (y / 64) * pw * 2048;
            const uint8_t* blk = psm == 0x0A ? kBlock16S[(y / 8) & 7] : kBlock16[(y / 8) & 7];
            const uint8_t* col = kColumn16[y & 7];
            for (uint32_t x = 0; x < tw; x++)
                o[x] = fix(expand16(Load16(mem, ((row + (x / 64) * 2048 + blk[(x / 16) & 3] * 64) * 4 + col[x & 15] * 2) & kMemMask)));
            break;
        }
        case 0x13:
        {
            const uint32_t row = base + (y / 64) * ppr * 2048;
            const uint8_t* blk = kBlock32[(y / 16) & 3];
            const uint8_t* col = kColumn8[y & 15];
            for (uint32_t x = 0; x < tw; x++)
                o[x] = clut[mem[((row + (x / 128) * 2048 + blk[(x / 16) & 7] * 64) * 4 + col[x & 15]) & kMemMask]];
            break;
        }
        case 0x14:
        {
            const uint32_t row = base + (y / 128) * ppr * 2048;
            const uint8_t* blk = kBlock16[(y / 16) & 7];
            const uint8_t* col = kColumn4[y & 7];
            const uint32_t hi = (y & 8) ? 256 : 0;
            for (uint32_t x = 0; x < tw; x++)
            {
                const uint32_t n = ((row + (x / 128) * 2048 + blk[(x / 32) & 3] * 64) * 8 + col[x & 31] + hi) & (kMemMask * 2 + 1);
                o[x] = clut[(mem[n >> 1] >> ((n & 1) * 4)) & 0xF];
            }
            break;
        }
        default: break;
        }
    }
    // content hash of the decoded pixels (the renderer keys its textures by it): two 32-bit lanes
    uint32_t h1 = 2166136261u ^ tw, h2 = 0x9E3779B9u ^ th;
    const uint32_t* px = out.pixels.data();
    const size_t count = out.pixels.size(); // a power of two, at least 1
    for (size_t i = 0; i + 1 < count; i += 2)
    {
        h1 = (h1 ^ px[i]) * 16777619u;
        h2 = (h2 + px[i + 1]) * 0x85EBCA6Bu;
        h2 ^= h2 >> 15;
    }
    if (count & 1)
        h1 = (h1 ^ px[0]) * 16777619u;
    const uint64_t hash = (uint64_t(h1) << 32 | h2) ^ (uint64_t(tw) << 20) ^ th;
    out.hash = hash;
    return true;
}
}
