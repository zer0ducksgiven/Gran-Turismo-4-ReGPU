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

    // 8. The part of the picture a strip shows (StripBox), as gs.hlsl's StripPart reads it back.
    struct Part { float from, to; };
    const auto part = [](uint32_t box, int axis) {
        static const float kTile[4] = { 2.0f, -1.0f, 1.0f, 0.0f };
        box = axis ? box >> 16 : box & 0xFFFFu;
        return box == 0 ? Part{ -9.0f, 9.0f } : Part{ kTile[box >> 14] + float(box & 127u) / 128.0f, kTile[box >> 14] + float((box >> 7 & 127u) + 1u) / 128.0f };
    };
    const auto shows = [&](float lo, float hi, float from, float to) { // the same along U and along V
        const float l[2] = { lo, 0.0f }, h[2] = { hi, 5.0f }, l2[2] = { 0.0f, lo }, h2[2] = { 5.0f, hi };
        const Part u = part(native::StripBox(l, h), 0), v = part(native::StripBox(l2, h2), 1);
        assert(part(native::StripBox(l, h), 1).to == 9.0f && part(native::StripBox(l2, h2), 0).to == 9.0f); // five tiles: repeats
        return u.from == from && u.to == to && v.from == from && v.to == to;
    };
    assert(shows(0.0f, 1.0f, 0.0f, 1.0f));          // Suzuka's asphalt: the white line's end is not next to the road's middle
    assert(shows(0.001f, 0.999f, 0.0f, 1.0f));      // Motegi East's, a little inside
    assert(shows(0.0f, 0.5f, 0.0f, 0.5f));
    assert(shows(0.6875f, 0.71875f, 0.6875f, 0.71875f)); // one graffito of a sheet
    assert(shows(0.687f, 0.719f, 0.6875f, 0.71875f));    // ... with ST's rounding
    assert(shows(0.3f, 0.7f, 38 / 128.0f, 90 / 128.0f)); // between two steps: the wider
    assert(shows(-1.0f, 0.0f, -1.0f, 0.0f) && shows(1.0f, 2.0f, 1.0f, 2.0f) && shows(2.0f, 3.0f, 2.0f, 3.0f));
    assert(shows(-0.25f, -0.125f, -0.25f, -0.125f));
    assert(shows(0.25f, 0.25f, 0.25f, 0.2578125f)); // one line of it
    for (const auto& r : { Part{ -0.1f, 1.0f }, Part{ 0.0f, 1.1f }, Part{ 0.5f, 1.5f }, Part{ 0.0f, 8.0f }, Part{ 3.0f, 4.0f }, Part{ -2.0f, -1.0f }, Part{ 40.0f, 41.0f } })
        assert(shows(r.from, r.to, -9.0f, 9.0f)); // it repeats inside the strip, or is far off
    const float nan2[2] = { NAN, NAN };
    assert(native::StripBox(nan2, nan2) == 0);
    // ... and cut to what CLAMP holds, as gs.hlsl's SharpGrad does it: a strip wholly outside the picture shows its edge's texel, never
    // the other side's (a Clio's bonnet had a hole)
    const auto clamped = [&](float lo, float hi, float texel) {
        const float l[2] = { lo, 0.0f }, h[2] = { hi, 5.0f };
        const Part strip = part(native::StripBox(l, h), 0);
        return Part{ (std::min)((std::max)(strip.from, 0.0f), 1.0f - texel), (std::max)((std::min)(strip.to, 1.0f), texel) };
    };
    const auto is = [](Part p, float from, float to) { return p.from == from && p.to == to; };
    assert(is(clamped(-0.25f, -0.125f, 1 / 64.0f), 0.0f, 1 / 64.0f) && is(clamped(1.25f, 1.5f, 1 / 64.0f), 63 / 64.0f, 1.0f));
    assert(is(clamped(2.0f, 2.5f, 1 / 64.0f), 63 / 64.0f, 1.0f) && is(clamped(0.25f, 0.5f, 1 / 64.0f), 0.25f, 0.5f));

    // 9. Each vertex carries its own strip's part, in the texture slot's third word, for all shapes whose texture slot holds
    //    the coordinates: as floats (no prefix) and as whole numbers, 4096 to a tile (the most of a course's shapes).
    constexpr uint32_t kLitClipStateLoadEntry = 0x361 + 18 * 5;
    int salt = 0;
    const auto draw = [&](uint32_t itop, bool whole, const float (*uv)[2]) { // two strips of three
        SetupStrip(mem, inFront, 0x07Cu);
        for (int i = 0; i < 6; i++)
        {
            const float p[3] = { i % 3 == 1 ? 10.0f : -10.0f, i % 3 == 2 ? 10.0f : -10.0f, 100.0f + float(salt) };
            int32_t t[4] = { 0, 0, 0x3F800000, i == 0 ? 2 : i < 3 ? 3 : 0 };
            if (whole)
            {
                const int32_t q[4] = { int32_t(p[0]), int32_t(p[1]), int32_t(p[2]), 1 };
                WriteQuad(mem, uint32_t(i), q);
                t[0] = int32_t(std::lround(uv[i][0] * 4096)), t[1] = int32_t(std::lround(uv[i][1] * 4096));
            }
            else
            {
                const float q[4] = { p[0], p[1], p[2], 1.0f };
                WriteQuad(mem, uint32_t(i), q);
                memcpy(t, uv[i], 8);
            }
            WriteQuad(mem, 0x40u + uint32_t(i), t);
            const int32_t col[4] = { 128, 128, 128, 128 };
            WriteQuad(mem, 0x80u + uint32_t(i), col);
        }
        const uint32_t tag[4] = { 6u, (3u << 28) | (1u << 14) | (0x07Cu << 15), 0x412u, 0u };
        WriteQuad(mem, 0xC0, tag);
        vu.itop = itop;
        hal::g_shapeCalls = 0;
        const size_t from = native::g_upData.size();
        assert(native::TryShape(mem, vu, itop == 0x16 ? kClipStateLoadEntry : kLitClipStateLoadEntry) && hal::g_shapeCalls == 1);
        return from;
    };
    const auto third = [&](size_t from, int v) {
        uint32_t w;
        memcpy(&w, native::g_upData.data() + from + size_t(v) * 40 + 20, 4);
        return w;
    };
    // the road, tiled along V, and beside it a strip of the picture's middle
    const float uv[6][2] = { { 0, 0 }, { 1, 0 }, { 0, 6 }, { 0.25f, 0.5f }, { 0.5f, 0.5f }, { 0.25f, 0.75f } };
    for (const uint32_t itop : { 0x16u, 0x10u, 0xEu }) // the prefixes 0, 1 and 2 (DecodeItop: 0, 6 and 8 before the lighting's)
    {
        salt++;
        const size_t from = draw(itop, itop != 0x16u, uv);
        assert(native::g_upData.size() > from && hal::g_lastShape.boxed);
        for (int v = 0; v < 6; v++)
        {
            const Part u = part(third(from, v), 0), w = part(third(from, v), 1);
            assert(u.from == (v < 3 ? 0.0f : 0.25f) && u.to == (v < 3 ? 1.0f : 0.5f));
            assert(w.from == (v < 3 ? -9.0f : 0.5f) && w.to == (v < 3 ? 9.0f : 0.75f));
        }
        const size_t again = draw(itop, itop != 0x16u, uv); // from the cache
        assert(native::g_upData.size() == again && hal::g_lastShape.boxed);
    }
    // A normal there instead (prefix 3), and the lights that make their own coordinates from it: as GT4 wrote it.
    for (const uint32_t itop : { 0xCu, 0x215u, 0x2C1u, 0x259u })
    {
        salt++;
        const size_t from = draw(itop, itop == 0xCu, uv);
        assert(native::g_upData.size() > from && !hal::g_lastShape.boxed);
        for (int v = 0; v < 6; v++)
            assert(third(from, v) == 0x3F800000u);
    }
    return 0;
}
