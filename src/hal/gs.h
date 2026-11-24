// The GS back end (src/hal/gs.cpp): GS register state, vertex kicks, local-memory uploads; the
// primitives of each frame go to the D3D12 renderer (src/host/gs_renderer.cpp).
#pragma once
#include <memory>
#include "hal/gs_tex.h"
#include <cstdint>
#include <vector>

namespace hal
{
void GsPacked(int reg, uint64_t lo, uint64_t hi); // a PACKED-mode GIF quadword
void GsWrite(int address, uint64_t value);        // an A+D register write (or REGLIST)
inline void GsRegisterList(int reg, uint64_t value) { GsWrite(reg, value); }
void GsReadback(uint8_t* dst, uint32_t qwc);        // local -> host
double FrameSeconds();                              // game frames shown / 59.94 (see gs.cpp) transfer data (VIF1, FDR)
void GsImage(const uint8_t* data, uint32_t qwc);   // IMAGE-mode data (HWREG)

// Local -> host readbacks of rectangles the renderer draws: the renderer copies what it drew in
// each rectangle the game has read back, and later readbacks see that instead of local memory.
struct GsReadbackRect
{
    uint32_t bp, bw, psm, x, y, w, h;
    bool operator==(const GsReadbackRect& o) const { return bp == o.bp && bw == o.bw && psm == o.psm && x == o.x && y == o.y && w == o.w && h == o.h; }
};
std::vector<GsReadbackRect> GsReadbackRects();                      // the rectangles read back (PSMCT32/24/16), GT4's capture ones first
void GsReadbackDrawn(const GsReadbackRect& r, std::vector<uint32_t> px); // w*h pixels in GS PSMCT32 form
void GsSyncDone(uint64_t sync); // the renderer drew GsFrame::sync's frame and handed its readbacks over

struct GsVertex
{
    float x, y;     // pixels in the frame buffer (XYOFFSET removed)
    uint32_t z;
    uint32_t rgba;
    float s, t, q;  // STQ, or UV/texture size when FST
    uint8_t fog;
};
struct GsPrim
{
    int type;          // PRIM.PRIM: 0 point, 1 line, 2 strip line, 3 triangle, 4 strip, 5 fan, 6 sprite
    uint32_t prim;     // the full PRIM register
    uint64_t tex0, tex1, clamp, alpha, test, frame, zbuf, scissor, texa;
    uint64_t fogcol, colclamp, dthe, pabe, fba; // GS regs 0x3D, 0x46, 0x45, 0x49, 0x4A+ctx (ps2sdk gs_gp.h), for GT4_PRIMLOG
    uint64_t xyoffset; // XYOFFSET of the drawing context (the vertices already have it removed)
    GsVertex v[3];
    int count;         // vertices used: 1 point, 2 line/sprite, 3 triangle
    int tex = -1;      // GsFrame::textures index: the texture as local memory held it at this draw
    int fbTex = -1;    // or: the texture is a frame buffer drawn earlier, this FBP in blocks (feedback)
    // or: an 8-bit indexed texture whose indices or CLUT are in pages a frame buffer draw wrote
    // (local memory does not have them): the renderer reads those bytes from the target by GS
    // addressing. memIdxFbp/memClutFbp: the target (FBP in blocks) or -1 for local memory, then
    // memIdx/memPal: GsFrame::textures with the raw indices (in red) / the 256 CLUT colours.
    int memIdxFbp = -1, memClutFbp = -1;
    uint32_t memIdxFbw = 0, memClutFbw = 0;
    int memIdx = -1, memPal = -1;
    bool Mem() const { return memIdxFbp >= 0 || memClutFbp >= 0; }
};
struct GsFrame
{
    std::vector<GsPrim> prims;
    std::vector<std::shared_ptr<const GsTexture>> textures;
    uint64_t displayFb = 0;  // DISPFB2 (or DISPFB1) at the frame's end
    uint64_t display = 0;    // DISPLAY2
    uint64_t pmode = 0;
    uint64_t smode2 = 0;     // SMODE2: INT (bit 0), FFMD (bit 1)
    uint64_t number = 0;
    uint64_t sync = 0;       // not 0: closed early for a readback of what it drew (GsSyncDone once copied out)
};

// The last complete frame (the GS back end closes a frame at each VBLANK).
bool GsTakeFrame(GsFrame& out);
bool GsWaitFrame(unsigned ms); // waits until a finished frame is there to take; false on timeout
void GsEndFrame(); // VBLANK (src/hal/kernel.cpp): queued to the GS thread (src/hal/gif.cpp)
void GsCloseFrame(const uint64_t priv[4]); // the GS thread's end of frame
void GsDrain(); // waits until the GS thread has processed everything queued
uint8_t* GsLocalMemory(); // 4 MB, in the GS's own (swizzled) layout
uint64_t GsStats(uint64_t* prims, uint64_t* uploads);
}
