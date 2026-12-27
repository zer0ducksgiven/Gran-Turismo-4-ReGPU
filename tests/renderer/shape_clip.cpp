#include "native/shape.cpp"
#include <cassert>
#include <cmath>
#include <cstring>

// Exercise production native::TryShape eye-plane fallback and vsn depth-bias / limit invariants.
void Log(const char*, ...) {}
bool SeatViewShown() { return false; } // (the cockpit view: not shown)

namespace hal
{
static int g_path1Calls = 0;
static int g_shapeCalls = 0;
static native::ShapeDraw g_lastShape{};

double GameSeconds() { return 0.0; }
void GifPath1(const uint8_t*, uint32_t) { g_path1Calls++; }
void GifShape(const native::ShapeDraw& s) { g_shapeCalls++; g_lastShape = s; }
}

namespace
{
// Build a valid VU1 data memory packet for a 4-vertex (2-triangle) strip at TOP = 0.
// entry 0x37F = 0x361 + 30 (slot 6, at 0 -> lit=false, clips=true, state=true, loads=true).
constexpr uint32_t kClipStateLoadEntry = 0x361 + 6 * 5; // kind = 3 (clips), state = true, loads = true
constexpr uint32_t kNoClipStateLoadEntry = 0x361 + 0 * 5; // kind = 0 (!clips), state = true, loads = true

void WriteQuad(uint8_t* mem, uint32_t q, const void* src)
{
    memcpy(mem + (q & 0x3FF) * 16, src, 16);
}

void SetupStrip(uint8_t* mem, const float pos[4][3], uint32_t prim, uint32_t k6LimitBits = 0x7FFFFFFFu, float halfWidth = 320.0f)
{
    memset(mem, 0, 0x4000);
    for (int i = 0; i < 4; i++)
    {
        const float p[4] = { pos[i][0], pos[i][1], pos[i][2], 1.0f };
        WriteQuad(mem, uint32_t(i), p);
        uint32_t t[4] = { 0, 0, 0, 0 };
        if (i == 0) t[3] = 1;      // 1 strip
        else if (i == 1) t[3] = 6; // 2 triangles -> 4 vertices (6 / 3 + 2)
        WriteQuad(mem, 0x40u + uint32_t(i), t);
        const int32_t col[4] = { 128, 128, 128, i < 2 ? 128 : 83 };
        WriteQuad(mem, 0x80u + uint32_t(i), col);
    }
    // GIF tag at TOP+0xC0: NLOOP=4, FLG=0, NREG=3, PRE=1, PRIM=prim, REGS=0x412 (ST, RGBAQ, XYZF2)
    const uint32_t tag[4] = { 4u, (3u << 28) | (1u << 14) | ((prim & 0x7FFu) << 15), 0x412u, 0u };
    WriteQuad(mem, 0xC0, tag);

    // Simple perspective-like clip matrix: X = x, Y = y, Z = z - 0.2, W = z (so W - Z = 0.2 > 0, W + Z = 2z - 0.2)
    const float m0[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    const float m1[4] = { 0.0f, 1.0f, 0.0f, 0.0f };
    const float m2[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    const float m3[4] = { 0.0f, 0.0f, -0.2f, 0.0f };
    const float k4[4] = { halfWidth, -halfWidth, -8388095.5f, 229.5f };
    const float k5[4] = { 2048.0f, 2048.0f, 8388096.5f, 25.6f };
    uint32_t k6[4] = { k6LimitBits, k6LimitBits, k6LimitBits, 0 };
    const float fogW = 60.0f;
    memcpy(&k6[3], &fogW, 4);
    const float k7[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    WriteQuad(mem, 0xC1, m0);
    WriteQuad(mem, 0xC2, m1);
    WriteQuad(mem, 0xC3, m2);
    WriteQuad(mem, 0xC4, m3);
    WriteQuad(mem, 0xC5, k4);
    WriteQuad(mem, 0xC6, k5);
    WriteQuad(mem, 0xC7, k6);
    WriteQuad(mem, 0xC8, k7);
}
}

int main()
{
    alignas(16) uint8_t mem[0x4000];
    hal::Vu1 vu{};
    vu.top = 0;
    vu.itop = 0x16;

    // 1. Clipped, fogged (PRIM.FGE = bit 5 = 32) strip crossing the eye plane (W straddles 0),
    //    matching Mid-Field's fbp 16288 road-glare dome. Must fall back to VU1 before touching
    //    VU registers or emitting GS state/draws, regardless of profile (including Enhanced).
    const float eyeCrossing[4][3] = {
        { -10.0f, -10.0f,  500.0f },
        {  10.0f,  10.0f, 2000.0f },
        { -10.0f, -10.0f, -600.0f },
        {  10.0f,  10.0f, 1500.0f },
    };
    SetupStrip(mem, eyeCrossing, 0x07Cu); // triangle strip (4) | gouraud (8) | textured (16) | fog (32) | blend (64)
    vu.vf[28].f[0] = 999.0f;
    hal::g_path1Calls = hal::g_shapeCalls = 0;
    assert(!native::TryShape(mem, vu, kClipStateLoadEntry));
    assert(hal::g_path1Calls == 0 && hal::g_shapeCalls == 0);
    assert(vu.vf[28].f[0] == 999.0f); // VU constants untouched on fallback

    // 2. Clipped, fogged strip wholly in front of the eye plane (behind == false):
    //    must take the native GPU path and emit state + shape.
    const float inFront[4][3] = {
        { -10.0f, -10.0f, 100.0f },
        {  10.0f, -10.0f, 100.0f },
        { -10.0f,  10.0f, 200.0f },
        {  10.0f,  10.0f, 200.0f },
    };
    SetupStrip(mem, inFront, 0x07Cu);
    hal::g_path1Calls = hal::g_shapeCalls = 0;
    assert(native::TryShape(mem, vu, kClipStateLoadEntry));
    assert(hal::g_path1Calls == 1 && hal::g_shapeCalls == 1);
    assert(vu.vf[28].f[0] == 1.0f);

    // In a small picture (the low sun's shine on the road, 64 x 64) every clipped shape goes one way, VU1's: with some
    // clipped by the GPU the edges they share had gaps.
    SetupStrip(mem, inFront, 0x07Cu, 0x7FFFFFFFu, 32.0f);
    hal::g_path1Calls = hal::g_shapeCalls = 0;
    assert(!native::TryShape(mem, vu, kClipStateLoadEntry));
    assert(hal::g_path1Calls == 0 && hal::g_shapeCalls == 0);

    // 3. Clipped, unfogged strip (!(prim & 32)) crossing the eye plane:
    //    must still take the native GPU path.
    SetupStrip(mem, eyeCrossing, 0x05Cu); // same without bit 5 (fog)
    hal::g_path1Calls = hal::g_shapeCalls = 0;
    assert(native::TryShape(mem, vu, kClipStateLoadEntry));
    assert(hal::g_path1Calls == 1 && hal::g_shapeCalls == 1);

    // 4. Non-clipping fogged strip in front of the eye: taken natively.
    SetupStrip(mem, inFront, 0x07Cu);
    hal::g_path1Calls = hal::g_shapeCalls = 0;
    assert(native::TryShape(mem, vu, kNoClipStateLoadEntry));
    assert(hal::g_path1Calls == 1 && hal::g_shapeCalls == 1);

    // 5. Clipped, fogged strip wholly outside the view frustum (visible == false):
    //    must be culled natively (returns true, state emitted, no shape draw).
    const float offscreen[4][3] = {
        { 500.0f, 0.0f, 100.0f },
        { 600.0f, 0.0f, 100.0f },
        { 500.0f, 10.0f, 200.0f },
        { 600.0f, 10.0f, 200.0f },
    };
    SetupStrip(mem, offscreen, 0x07Cu);
    hal::g_path1Calls = hal::g_shapeCalls = 0;
    assert(native::TryShape(mem, vu, kClipStateLoadEntry));
    assert(hal::g_path1Calls == 1 && hal::g_shapeCalls == 0);

    // 6. Verify vsn homogeneous kLayerNear depth bias stays constant across W <= 0
    //    when the W <= 0 branch includes W * sk[24].w (matching gs.hlsl vsn).
    const double k23z = -8388095.5, k24z = 8388096.5, layerNear = 12.0;
    const double Z1 = 10.0, W1 = 10.2; // in front of eye
    const double Z2 = -2.0, W2 = -1.8; // behind eye
    const double hz1Base = std::floor(Z1 / W1 * k23z + k24z) * W1;
    const double hz1Bias = (std::floor(Z1 / W1 * k23z + k24z) + layerNear) * W1;
    const double hz2Base = Z2 * k23z + W2 * k24z;
    const double hz2Bias = Z2 * k23z + W2 * (k24z + layerNear);
    for (double t : { 0.0, 0.25, 0.5, 0.75, 0.84 })
    {
        const double Wc = (1.0 - t) * W1 + t * W2;
        assert(Wc > 0.0);
        const double zBase = ((1.0 - t) * hz1Base + t * hz2Base) / Wc;
        const double zBias = ((1.0 - t) * hz1Bias + t * hz2Bias) / Wc;
        const double zUnfixed = ((1.0 - t) * hz1Bias + t * hz2Base) / Wc;
        assert(std::fabs((zBias - zBase) - layerNear) < 1e-6);
        if (t >= 0.75)
            assert((zUnfixed - zBase) > layerNear + 10.0); // demonstrates the old blowup
    }

    // 7. Verify production native::SanitizeVuLimit (0x7FFFFFFF / 0xFFFFFFFF -> +-FLT_MAX).
    const auto bitsToFloat = [](uint32_t bits) {
        float v;
        memcpy(&v, &bits, 4);
        return v;
    };
    const float posLim = native::SanitizeVuLimit(bitsToFloat(0x7FFFFFFFu));
    const float negLim = native::SanitizeVuLimit(bitsToFloat(0xFFFFFFFFu));
    assert(std::isfinite(posLim) && posLim > 3.0e38f);
    assert(std::isfinite(negLim) && negLim < -3.0e38f);
    assert(native::SanitizeVuLimit(60.0f) == 60.0f);
    assert(native::SanitizeVuLimit(-12.5f) == -12.5f);

    // Motegi East's asphalt stops short of the painted edge across the strip and tiles along it.
    // A single vertex on or beyond a tile boundary must keep that axis repeating.
    const auto inset = [&](float u0, float u1, float v0, float v1) {
        SetupStrip(mem, inFront, 0x07Cu);
        for (unsigned i = 0; i < 4; i++)
        {
            const float uv[] = { i == 3 ? u1 : u0, i == 3 ? v1 : v0 };
            memcpy(mem + (0x40 + i) * 16, uv, sizeof uv);
        }
        assert(native::TryShape(mem, vu, kClipStateLoadEntry));
        return hal::g_lastShape.inset;
    };
    assert(inset(.001f, .999f, 0, 1) == 1);
    assert(inset(0, 1, .001f, .999f) == 2);
    assert(inset(-.01f, 1.01f, 0, 1) == 0);
    assert(inset(.001f, .999f, .001f, .999f) == 0);
    assert(inset(0, .999f, 0, 1) == 0);
    assert(inset(.001f, 1, 0, 1) == 0);
    assert(inset(.001f, .999f, 0, 1) == 1); // cache hit
    return 0;
}
