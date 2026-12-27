// What a VU1 program start (MSCAL) asks for, read from VU1 data memory: one of GT4's shapes (up to
// 63 vertices in strips, src/native/shape_math.inl) or something else, which the old way draws.
//
// VU1 data memory at a start, from TOP (docs/NATIVE-RENDERER.md):
//   00..3F positions   40..7F texture coordinates (w: [40] the number of strips, [41+k] 3 * triangles
//   of strip k)   80..BF colours or normals   C0 x: vertex pairs (rounded up)   C0 the packet's GIF tag (programs 20xx
//   on: C0 for the plain, BF + vi02 for the others)   C1..C4 matrix C5 scale C6 offset C7 limits C8 guard band
//   C9.. lighting constants   D9.. GS registers to set first
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace native
{
struct ShapeCall
{
    uint32_t top = 0, entry = 0;
    uint32_t pre = 0, light = 0;
    uint32_t cull = 0;   // 0 none, 1 and 2 the two facings
    float mix = 0;       // how far from the first set of vertices to the second (SH_PRE_MIX)
    bool nothing = false; // the program draws nothing this time (2DF: a light that is off)
    bool clips = false;  // the program clips against the view volume
    bool state = false;  // GS registers at TOP+D9 go first
    bool loads = false;  // the matrix and viewport are read from memory, into the registers
    uint32_t verts = 0, strips = 0;
    uint8_t strip[64];   // vertices in each
    alignas(16) float k[24][4]; // shape_math.inl's constants
};

inline const uint8_t* Q(const uint8_t* mem, uint32_t a) { return mem + (a & 0x3FF) * 16; }

// the ITOP entry: a lighting routine, entered 0xA, 8 or 6 instructions early for a prefix
inline bool DecodeItop(uint32_t itop, uint32_t& pre, uint32_t& light)
{
    static const struct { uint16_t at; uint8_t light; } kAt[] = { { 0x16, 0 }, { 0x23, 1 }, { 0x52, 2 }, { 0x83, 3 }, { 0x169, 4 }, { 0x1D4, 5 }, { 0x215, 6 }, { 0x2A1, 7 }, { 0x2C1, 8 }, { 0x259, 9 }, { 0x2DF, 10 },
                                                             { 0xB6, 11 }, { 0xF1, 12 }, { 0x12C, 13 }, { 0x195, 14 } };
    for (const auto& a : kAt)
    {
        const uint32_t d = a.at - itop;
        if (d <= 10 && !(d & 1))
        {
            static const uint8_t kPre[6] = { 0, 5, 4, 1, 2, 3 };
            pre = kPre[d / 2], light = a.light;
            return true;
        }
    }
    return false;
}

// Whether the texture slot holds the coordinates it is drawn with: not a normal, not two sets to mix, not a light that
// makes its own from the position or the normal (shape_math.inl). Its third word is then nobody's.
inline bool HoldsSt(const ShapeCall& c) { return c.pre < 3 && c.light != 6 && c.light != 8 && c.light != 9; }

// The part of the picture a strip shows, for sharp_textures' filter to stay in (gs.hlsl, StripPart): for U in the low
// half and V in the high one, bits 0..6 the first 128th of a tile, 7..13 the last, 14..15 the tile (2, -1, 1, 0).
// 0: more than one tile, or one far off: the picture repeats there, and there is nothing to stay in.
inline uint32_t StripBox(const float lo[2], const float hi[2])
{
    uint32_t box = 0;
    for (int axis = 0; axis < 2; axis++)
    {
        // (a third of a step short of a line still is on it: 0.687 for 22/32, 0.9998 for 1)
        if (!(lo[axis] > -1.002f && hi[axis] < 3.002f))
            continue;
        const int a = int(lo[axis] * 128.0f + 128.0f + 0.3f), b = (std::max)(a, int(hi[axis] * 128.0f + 128.0f + 0.7f - 0.001f) - 1);
        const int tile = a >> 7;
        if (tile > 3 || b >> 7 != tile)
            continue;
        static const uint32_t kTile[4] = { 1, 3, 2, 0 }; // -1, 0, 1, 2
        box |= (uint32_t(a & 127) | uint32_t(b & 127) << 7 | kTile[tile] << 14) << (axis * 16);
    }
    return box;
}

// Number of lighting constant rows (TOP+0xC9.., mapped to c.k[8..]) read by shape_math.inl / AlphaMin.
inline uint32_t LightRows(uint32_t light)
{
    switch (light)
    {
    case 0: return 0;
    case 7: return 3;
    case 10: return 1; // rows 1..2 overwritten below when DecodeCall converts 10 -> 7
    case 5: case 8: case 14: return 5;
    case 6: case 9: return 6;
    case 1: case 2: case 3: case 4: return 9;
    default: return 16; // 11..13
    }
}

// vf: the VU's registers as they are at the start (the programs that don't load use vf24..vf31)
inline bool DecodeCall(const uint8_t* mem, uint32_t top, uint32_t itop, uint32_t entry, const float* vf, ShapeCall& c)
{
    // the jump table at 1B08: 12 programs in fours of five instructions (GS registers first or not,
    // each with the load of the constants or entered after it); the first six without lighting
    const uint32_t from = entry - 0x361;
    if (entry < 0x361 || from >= 120)
        return false;
    const uint32_t slot = from / 5, at = from % 5;
    if (at > 1)
        return false;
    c.top = top & 0x3FF, c.entry = entry;
    c.loads = at == 0, c.state = (slot & 1) == 0;
    const uint32_t kind = slot / 2 % 6; // 1EC8, 2058, 2070, 2300, 27A8, 2AD8
    const bool lit = slot >= 12;
    c.clips = kind >= 3;
    c.cull = kind == 1 || kind == 4 ? 1 : kind == 2 || kind == 5 ? 2 : 0;
    c.pre = c.light = 0;
    if (lit && !DecodeItop(itop, c.pre, c.light))
        return false;
    uint32_t w[4];
    memcpy(w, Q(mem, c.top + 0x40), 16);
    c.strips = w[3];
    if (c.strips == 0 || c.strips > 31)
        return false;
    c.verts = 0;
    for (uint32_t n = 0; n < c.strips; n++)
    {
        memcpy(w, Q(mem, c.top + 0x41 + n), 16);
        if (w[3] == 0 || w[3] % 3 || w[3] > 3 * 62)
            return false;
        c.strip[n] = uint8_t(w[3] / 3 + 2);
        c.verts += c.strip[n];
    }
    if (c.verts > 64)
        return false;
    if (c.loads)
    {
        if (c.top + 0xC1 + 8 <= 0x400)
            memcpy(c.k[0], mem + (c.top + 0xC1) * 16, 8 * 16);
        else
            for (int i = 0; i < 8; i++)
                memcpy(c.k[i], Q(mem, c.top + 0xC1 + i), 16);
    }
    else
    {
        memcpy(c.k[0], vf + 28 * 4, 64);
        memcpy(c.k[4], vf + 25 * 4, 16);
        memcpy(c.k[5], vf + 26 * 4, 16);
        memcpy(c.k[6], vf + 24 * 4, 16);
        memcpy(c.k[7], vf + 23 * 4, 16);
    }
    const uint32_t lightRows = LightRows(c.light);
    if (lightRows)
    {
        if (c.top + 0xC9 + lightRows <= 0x400)
            memcpy(c.k[8], mem + (c.top + 0xC9) * 16, lightRows * 16);
        else
            for (uint32_t i = 0; i < lightRows; i++)
                memcpy(c.k[8 + i], Q(mem, c.top + 0xC9 + i), 16);
    }
    c.mix = 0, c.nothing = false;
    if (c.pre >= 4)
    {
        if (c.verts > 32)
            return false;
        memcpy(&c.mix, Q(mem, c.top + 0xF2) + 12, 4);
    }
    if (c.light == 10) // 2DF: a tint whose alpha is an entry (0..255) of a table after it: lights that blink
    {
        uint32_t at, v;
        memcpy(&at, Q(mem, c.top + 0xCA), 4);
        memcpy(&v, Q(mem, c.top + (at & 0xFFFF) + 0xCB), 4);
        c.nothing = (v & 0xFFFF) == 0;
        c.light = 7;
        c.k[8][3] = float(int32_t(v)) * 0.00392156886f;
        for (int j = 0; j < 4; j++)
            c.k[9][j] = 255.0f, c.k[10][j] = 0.0f;
    }
    return true;
}
}
