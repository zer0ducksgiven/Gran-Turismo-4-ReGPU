#pragma once
#include "native/shape_decode.h"

namespace native
{
// Only cache the mesh lookup. The live draw still executes DecodeCall,
// Box, VU register loads, GIF state and mesh pinning on every invocation.
// Compare all three input arrays, including their unused lanes, so a key
// collision or a write through another EE alias can only cause a miss.
struct GeometrySnapshot
{
    uint8_t vertex[3][64 * 16];
    uint8_t strip[64];
    uint32_t verts = 0, strips = 0, pre = 0;
    bool st = false;

    static uint32_t Rows(const ShapeCall& c) { return c.verts + (c.pre >= 4 ? 32 : 0); }
    static bool Fits(const ShapeCall& c)
    {
        return c.verts && c.verts <= 64 && c.strips && c.strips <= 64 &&
               Rows(c) <= 64 && c.top <= 1024 - 128 - Rows(c);
    }

    bool Matches(const uint8_t* mem, const ShapeCall& c) const
    {
        if (verts != c.verts || pre != c.pre || st != HoldsSt(c) || strips != c.strips || memcmp(strip, c.strip, strips))
            return false;
        for (unsigned i = 0; i < 3; ++i)
            if (memcmp(vertex[i], Q(mem, c.top + i * 64), Rows(c) * 16))
                return false;
        return true;
    }

    void Capture(const uint8_t* mem, const ShapeCall& c)
    {
        verts = c.verts;
        pre = c.pre;
        st = HoldsSt(c);
        strips = c.strips;
        memcpy(strip, c.strip, strips);
        for (unsigned i = 0; i < 3; ++i)
            memcpy(vertex[i], Q(mem, c.top + i * 64), Rows(c) * 16);
    }
};
}
