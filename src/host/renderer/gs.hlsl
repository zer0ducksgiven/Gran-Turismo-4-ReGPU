
cbuffer C : register(b0) { float2 scale; float2 pad; float4 mode; float4 m0; float4 m1; float4 m2; float4 m3; float4 m4; float4 m5; float4 m6; float4 m7; float4 m8; float4 m9; float4 m10; };
// m8, m9: a car paint reflection drawn as a clear coat (PaintCoat): m8 x its strength (0: GT4's), y depthK (the view
// distance w = y / depth), zw the camera's fx, fy; m9 xy its ox, oy, zw the world's picture in GS pixels (sslight.h);
// m10 xyz the sun's direction in the view, w 1 when there is one (its glint on the coat); else w -2, -3: SCANMSK
Texture2D tex : register(t0);
Texture2D pal : register(t1);
Texture2D abi : register(t2); // the alpha bytes (0..255) of the index target, or of a target read as a texture (m6.z 2)
Texture2D abc : register(t3);
Texture2D dstc : register(t4); // TEST.DATE: the target as it was before the draw (its alpha bit 7)
// DST_AT(p): dstc where the draw draws. DSTC_FETCH (the Mac's GPU layer, src/platform/macos/d3d12_sdl.cpp): when dstc is a
// copy of render target DSTC_FETCH made just before the draw, the target itself is read where the draw is (Apple GPUs
// read the pixel under them: no copy, which ended the pass and stored and reloaded every target)
#if defined(DSTC_FETCH) && DSTC_FETCH == 1
[[vk::input_attachment_index(1)]] SubpassInput<float> dstFetch;
#define DST_AT(p) float4(dstFetch.SubpassLoad(), 0, 0, 1)
#elif defined(DSTC_FETCH)
[[vk::input_attachment_index(0)]] SubpassInput<float4> dstFetch;
#define DST_AT(p) dstFetch.SubpassLoad()
#else
#define DST_AT(p) dstc.Load(int3(p, 0))
#endif
SamplerState samp : register(s0);
SamplerState sampA : register(s2); // SHARP: anisotropic over the mipmaps, repeating
SamplerState sampW : register(s3); // and bilinear, repeating
SamplerState sampQ : register(s8); // QUICK: bilinear, repeating, no mipmaps (a driver told to filter better than it is asked to leaves it alone)
SamplerState sampL : register(s1); // linear, clamped: targets read at their own resolution, the picture to the window
SamplerState packRR : register(s4); // a texture pack's pictures (Packed): repeat or clamp along U and V
SamplerState packCC : register(s5);
SamplerState packRC : register(s6);
SamplerState packCR : register(s7);
// m7: x clarity (settings.h: target reads keep every sample, not one per GS pixel), y the run's sprites cover
// whole target pixels (GS pixel i at [i, i+1) * m3.xy: the 8-bit index passes), z FOGCOL (24 bits), w the
// shader's own blend (BlendFloors): 1 + ALPHA's low byte | PSMCT24 << 8 | FIX << 9, 0 for none
// PLAIN (PsoFast): a draw that is none of the special kinds, known when the shader is compiled; FILTERED, its texture
// always read bilinear; REPEATED, with CLAMP at repeat on both axes: the same arithmetic without the rest
#ifdef PLAIN
#define IS_MEM false
#ifdef TARGET // (a render target for its texture)
#define IS_TARGET true
#else
#define IS_TARGET false
#endif
#define IS_UPSCALED false
#ifdef DATED // (with TEST.DATE)
#define IS_DATE true
#else
#define IS_DATE false
#endif
#ifdef GLARE // (FoldDarken's pass)
#define OWN_BLEND true
#else
#define OWN_BLEND false
#endif
#define IS_COAT false
#ifdef CURVED // (and the picture's colour curves applied: FoldCurves)
#define IS_CURVED true
#else
#define IS_CURVED false
#endif
#else
#define IS_MEM (m0.x > 0.5)
#define IS_TARGET (m6.z > 0.5)
#define IS_UPSCALED (m6.x > 1.5 && m0.x < 0.5)
#define IS_DATE (m6.w > 0.5)
#define OWN_BLEND (m7.w > 0.5)
#define IS_CURVED (m0.y > 1.5 && m0.x < 0.5)
#define IS_COAT (m8.x > 0.0 || (m8.x < 0.0 && i.p.x / m3.x < m9.z * 0.5))
#endif
static uint g_page;     // pages (2048 words) on from the target's address: the tile this sprite is of (BatchTiles)
static int2 g_sub;      // this sample's place inside its GS pixel (clarity: read the same place of a target)
static float2 g_cut; // a sprite drawn with room round it (VertexRun::room): its first and last U and V, packed
static float2 g_dx, g_dy; // the UVs' derivatives (clarity: a target read's footprint)
// GS local memory addressing (src/hal/gs_mem.h): 32-bit blocks and columns, 8-bit columns
static const uint kB32[32] = { 0, 1, 4, 5, 16, 17, 20, 21, 2, 3, 6, 7, 18, 19, 22, 23, 8, 9, 12, 13, 24, 25, 28, 29, 10, 11, 14, 15, 26, 27, 30, 31 };
static const uint kInvB32[32] = { 0, 1, 8, 9, 2, 3, 10, 11, 16, 17, 24, 25, 18, 19, 26, 27, 4, 5, 12, 13, 6, 7, 14, 15, 20, 21, 28, 29, 22, 23, 30, 31 };
static const uint kC32[64] = { 0, 1, 4, 5, 8, 9, 12, 13, 2, 3, 6, 7, 10, 11, 14, 15, 16, 17, 20, 21, 24, 25, 28, 29, 18, 19, 22, 23, 26, 27, 30, 31, 32, 33, 36, 37, 40, 41, 44, 45, 34, 35, 38, 39, 42, 43, 46, 47, 48, 49, 52, 53, 56, 57, 60, 61, 50, 51, 54, 55, 58, 59, 62, 63 };
static const uint kInvC32[64] = { 0, 1, 8, 9, 2, 3, 10, 11, 4, 5, 12, 13, 6, 7, 14, 15, 16, 17, 24, 25, 18, 19, 26, 27, 20, 21, 28, 29, 22, 23, 30, 31, 32, 33, 40, 41, 34, 35, 42, 43, 36, 37, 44, 45, 38, 39, 46, 47, 48, 49, 56, 57, 50, 51, 58, 59, 52, 53, 60, 61, 54, 55, 62, 63 };
static const uint kC8[256] = { 0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54, 8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62, 33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23, 41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31, 96, 100, 112, 116, 64, 68, 80, 84, 98, 102, 114, 118, 66, 70, 82, 86, 104, 108, 120, 124, 72, 76, 88, 92, 106, 110, 122, 126, 74, 78, 90, 94, 65, 69, 81, 85, 97, 101, 113, 117, 67, 71, 83, 87, 99, 103, 115, 119, 73, 77, 89, 93, 105, 109, 121, 125, 75, 79, 91, 95, 107, 111, 123, 127, 128, 132, 144, 148, 160, 164, 176, 180, 130, 134, 146, 150, 162, 166, 178, 182, 136, 140, 152, 156, 168, 172, 184, 188, 138, 142, 154, 158, 170, 174, 186, 190, 161, 165, 177, 181, 129, 133, 145, 149, 163, 167, 179, 183, 131, 135, 147, 151, 169, 173, 185, 189, 137, 141, 153, 157, 171, 175, 187, 191, 139, 143, 155, 159, 224, 228, 240, 244, 192, 196, 208, 212, 226, 230, 242, 246, 194, 198, 210, 214, 232, 236, 248, 252, 200, 204, 216, 220, 234, 238, 250, 254, 202, 206, 218, 222, 193, 197, 209, 213, 225, 229, 241, 245, 195, 199, 211, 215, 227, 231, 243, 247, 201, 205, 217, 221, 233, 237, 249, 253, 203, 207, 219, 223, 235, 239, 251, 255 };
// A word of a 32-bit target (relative to its FBP, FBW pages a row) to its GS pixel
uint2 WordPixel(uint w, uint fbw) {
    fbw = max(fbw, 1u);
    uint page = w >> 11, r = w & 2047, b = kInvB32[r >> 6], c = kInvC32[r & 63];
    return uint2((page % fbw) * 64 + (b & 7) * 8 + (c & 7), (page / fbw) * 32 + (b >> 3) * 8 + (c >> 3));
}
// CLAMP for one axis: 0 REPEAT, 1 CLAMP, 2 REGION_CLAMP (min, max), 3 REGION_REPEAT (mask, fix)
uint GsWrap(int t, uint size, uint mode, uint a, uint b) {
    if (mode == 0) return uint(t) & (size - 1);
    if (mode == 1) return uint(clamp(t, 0, int(size) - 1));
    if (mode == 2) return uint(clamp(t, int(a), int(b)));
    return (uint(t) & a) | b;
}
// m0: on, indices from the target (t0) else raw indices (t0), CLUT from the target (t1) else colours (t1), TEX1.L
// m1: TW, TH, TBW, the index target's FBW; m2: TBP and CBP as words into their targets, the CLUT target's FBW,
// PSMT8H (the indices are the alpha bytes of 32-bit words, t2)
// m3: target samples per GS pixel (x, y), CLAMP.WMS | WMT << 2, the field's line offset (dy); m4: CLAMP MINU, MAXU, MINV, MAXV
// a GS pixel of a target: its first sample, or with clarity the sample at this one's own place in it
int3 SubLoad(uint2 p) { return int3(int2(p * uint2(m3.xy)) + (m7.x > 0.5 ? g_sub : int2(0, 0)), 0); }
float4 MemTexel(uint x, uint y) {
    uint idx;
    if (m0.y > 0.5 && m2.w > 0.5) {
        uint tbw = max(uint(m1.z), 1u);
        uint w = uint(m2.x) + ((y >> 5) * tbw + (x >> 6)) * 2048 + kB32[((y >> 3) & 3) * 8 + ((x >> 3) & 7)] * 64 + kC32[(y & 7) * 8 + (x & 7)];
        uint2 p = WordPixel(w, uint(m1.w));
        idx = min(uint(abi.Load(SubLoad(p)).r * 255.0 + 0.5), 255u);
    } else if (m0.y > 0.5) {
        uint tbw = uint(m1.z), ppr = tbw >= 2 ? tbw / 2 : 1;
        uint a = (uint(m2.x) + g_page * 2048) * 4 + (((y >> 6) * ppr + (x >> 7)) * 2048 + kB32[((y >> 4) & 3) * 8 + ((x >> 4) & 7)] * 64) * 4 + kC8[(y & 15) * 16 + (x & 15)];
        uint2 p = WordPixel(a >> 2, uint(m1.w));
        float4 c = tex.Load(SubLoad(p));
        uint lane = a & 3;
        float v = lane == 0 ? c.r * 255.0 : lane == 1 ? c.g * 255.0 : lane == 2 ? c.b * 255.0 : abi.Load(SubLoad(p)).r * 255.0;
        idx = min(uint(v + 0.5), 255u);
    } else
        idx = min(uint(tex.Load(int3(x, y, 0)).r * 255.0 + 0.5), 255u);
    if (m0.z > 0.5) { // CSM1: entry i at (j & 15, j >> 4) of a 16x16 32-bit block group, bits 3 and 4 of i swapped
        uint j = (idx & 0xE7) | ((idx & 8) << 1) | ((idx & 16) >> 1), cx = j & 15, cy = j >> 4;
        uint2 p = WordPixel(uint(m2.y) + (m0.y > 0.5 ? 0u : g_page * 2048) + kB32[((cy >> 3) & 3) * 8 + ((cx >> 3) & 7)] * 64 + kC32[(cy & 7) * 8 + (cx & 7)], uint(m2.z));
        int3 l = SubLoad(p);
        return float4(pal.Load(l).rgb, abc.Load(l).r * (255.0 / 128.0)); // alpha 0x80 = 1.0, up to 0xFF
    }
    float4 e = pal.Load(int3(idx, 0, 0)); // the colours as they are (hal::MemTexture): alpha 0x80 = 1.0 here
    return float4(e.rgb, e.a * (255.0 / 128.0));
}
// One texel of the texture at integer texel coordinates, CLAMP (m3.z, m4) applied
float4 Texel(int2 tc) {
    uint tw = uint(m1.x), th = uint(m1.y);
#ifdef REPEATED
    return tex.Load(int3(uint(tc.x) & (tw - 1), uint(tc.y) & (th - 1), 0));
#else
    uint x = GsWrap(tc.x, tw, uint(m3.z) & 3, uint(m4.x), uint(m4.y)), y = GsWrap(tc.y, th, uint(m3.z) >> 2, uint(m4.z), uint(m4.w));
#ifdef PLAIN
    return tex.Load(int3(x, y, 0));
#else
    return m0.x > 0.5 ? MemTexel(x, y) : tex.Load(int3(x, y, 0));
#endif
#endif
}
#ifdef LIVERY
// How solid a point of a cut-out picture is (the cockpit's window frames): its alpha, or whether that passes the test. Read
// plainly: Texel in the loops that ask for it took the compiler ten seconds
float CutAlpha(int2 p, int2 turn, int4 cut, bool glass, float aref) {
    p = clamp(p & turn, cut.xz, cut.yw);
    const float a = tex.Load(int3(p, 0)).a;
    return glass ? a : step(aref, floor(a * 128.0 + 0.5));
}
#endif
// One GS texel of a render target bound whole: CLAMP within TW x TH, read at the GS pixel's first
// target sample (m3.xy target samples per GS pixel)
// A target texel's alpha from its alpha bytes (abi, m6.z 2) where the target holds 1.0 (0x80 and up):
// the target keeps 1.0 at most, the GS the byte (up to 0xFF, 2.0). A byte under 0x80 there (alpha
// bytes not kept by some path) leaves 1.0.
float4 FbAlpha(float4 t, float ab) {
    if (m6.z > 1.5 && t.a > 254.5 / 255.0) t.a = max(ab * (255.0 / 128.0), 1.0);
    return t;
}
float4 FbTexel(int2 tc) {
    uint x = GsWrap(tc.x, uint(m1.x), uint(m3.z) & 3, uint(m4.x), uint(m4.y)), y = GsWrap(tc.y, uint(m1.y), uint(m3.z) >> 2, uint(m4.z), uint(m4.w));
    uint tw, th; // (its own samples a GS pixel: a target drawn with fewer lines, SceneSy)
    tex.GetDimensions(tw, th);
    const int3 at = int3(int(float(x) * float(tw) / m6.x + 0.01), int(float(y) * float(th) / m6.y + 0.01), 0);
    return FbAlpha(tex.Load(at), m6.z > 1.5 ? abi.Load(at).r : 0.0);
}
// A texel of a UI texture drawn s times larger (UpscaledFor; m6.x): tc in its texels, CLAMP applied
// to the GS texel it lies in (clamps hold to the GS texels' outer edges, repeats keep the place within one).
uint WrapHi(int t, uint size, uint mode, uint a, uint b, uint s) {
    if (mode == 1) return uint(clamp(t, 0, int(size * s) - 1));
    if (mode == 2) return uint(clamp(t, int(a * s), int(b * s + s) - 1));
    int g = t >= 0 ? t / int(s) : -((-t + int(s) - 1) / int(s));
    return GsWrap(g, size, mode, a, b) * s + uint(t - g * int(s));
}
// A region clamp's (part of an atlas) edge texels come from the texture as decoded (t1): the upscale filter
// reached past them into art the draw never shows (the grey row under a car maker's logo)
float4 TexelHi(int2 tc, uint s) {
    const uint wms = uint(m3.z) & 3, wmt = uint(m3.z) >> 2;
    uint x = WrapHi(tc.x, uint(m1.x), wms, uint(m4.x), uint(m4.y), s), y = WrapHi(tc.y, uint(m1.y), wmt, uint(m4.z), uint(m4.w), s);
    const uint gx = x / s, gy = y / s;
    if ((wms == 2 && (gx <= uint(m4.x) || gx >= uint(m4.y))) || (wmt == 2 && (gy <= uint(m4.z) || gy >= uint(m4.w))))
        return pal.Load(int3(gx, gy, 0));
    return tex.Load(int3(x, y, 0));
}
#include "bilinear.inl"

// One step of the GS's bilinear filter, on bytes: a + ((b - a) * w >> 4), w in 1/16ths (colours;
// alpha, kept in its own scale, mixes as before)
float4 Lerp16(float4 a, float4 b, float w) {
    const float3 A = floor(a.rgb * 255.0 + 0.5), B = floor(b.rgb * 255.0 + 0.5);
    precise float alpha = a.a + (b.a - a.a) * w;
    return float4((A + floor((B - A) * w)) / 255.0, alpha);
}
// The GS's texture filter (TEX1, m5: MMAG linear, MMIN linear, LCM, K; m0.w: L): LOD from Q
// (LCM 0) or K alone (LCM 1); LOD <= 0 magnifies (MMAG), else minifies (MMIN). Bilinear takes
// the four texels around uv - half a texel, weighted in the 1/16ths UVs carry.
// A texture pack's picture (m6.z -1) in the texture's place, or in that of the part CLAMP cuts out of it
// (m6.x: 1 along U, 2 along V): filtered with its own smaller levels, the GS's point sampling or no. Its alpha
// is the GS's (0x80 = 1.0), here as the decoded textures have it.
float4 Packed(float2 uv) {
    const uint wms = uint(m3.z) & 3, wmt = uint(m3.z) >> 2, cut = uint(m6.x);
    const float2 size = m1.xy;
    float2 at = uv * size, lo = 0, part = size;
    if (wms == 1) at.x = clamp(at.x, 0.0, size.x);
    if (wms == 2) at.x = clamp(at.x, m4.x, min(m4.y + 1.0, size.x));
    if (wmt == 1) at.y = clamp(at.y, 0.0, size.y);
    if (wmt == 2) at.y = clamp(at.y, m4.z, min(m4.w + 1.0, size.y));
    if (cut & 1) lo.x = m4.x, part.x = m4.y + 1.0 - m4.x;
    if (cut & 2) lo.y = m4.z, part.y = m4.w + 1.0 - m4.z;
    at = (at - lo) / part;
    const float2 dx = g_dx * size / part, dy = g_dy * size / part;
    float4 t;
    if (wms == 0) {
        if (wmt == 0) t = tex.SampleGrad(packRR, at, dx, dy); else t = tex.SampleGrad(packRC, at, dx, dy);
    } else {
        if (wmt == 0) t = tex.SampleGrad(packCR, at, dx, dy); else t = tex.SampleGrad(packCC, at, dx, dy);
    }
    t.a = min(t.a * (255.0 / 128.0), 1.0);
    return t;
}
#ifdef SHARP
// The part of the picture this pixel's strip shows (native/shape_decode.h, StripBox), an axis at a time
static uint g_box;
void StripPart(uint box, inout float from, inout float to) {
    if (box == 0u) return; // more than a tile: it repeats
    static const float kTile[4] = { 2.0, -1.0, 1.0, 0.0 };
    const float tile = kTile[box >> 14];
    from = max(from, tile + float(box & 127u) / 128.0), to = min(to, tile + float(((box >> 7) & 127u) + 1u) / 128.0);
}
// A far pixel takes in many texels, and at a strip's edge half of them lie past it, in whatever the picture has there: the
// white line at the other end of Suzuka's asphalt, the next graffito on the Nordschleife's sheet. The GS reads a texel
// or two there and shows none of it. So the footprint is cut to the strip's own part, and to what CLAMP holds (from, to).
float4 SharpGrad(float2 uv, float2 gx, float2 gy, float2 from, float2 to) {
    // (uv may lie outside: a line's strip runs on past its picture, and CLAMP shows the picture's last texel there. A strip
    // wholly out there keeps that texel for its part: cut to nothing, it read the picture's other side, a hole in a bonnet)
    const float2 size = m1.xy, first = from + 1.0 / size, last = to - 1.0 / size;
    StripPart(g_box & 0xFFFFu, from.x, to.x);
    StripPart(g_box >> 16, from.y, to.y);
    from = min(from, last), to = max(to, first);
    const float2 reach = 0.5 * (abs(gx) + abs(gy));
    const float2 a = clamp(uv - reach, from, to), b = clamp(uv + reach, from, to);
    const bool2 cut = uv - reach < from || uv + reach > to;
    const float2 k = cut ? (b - a) / max(2.0 * reach, 1e-9) : 1.0;
    gx *= k, gy *= k;
    // What the narrower footprint still reads around it: the filter's own samples are a texel of their level wide (at least
    // one of the picture's), and a long footprint has no more than 16 of them. (No more: a fence's top rail is the first
    // rows of its picture.)
    const float2 tx = gx * size, ty = gy * size;
    const float major = sqrt(max(dot(tx, tx), dot(ty, ty)));
    const float texel = max(abs(tx.x * ty.y - tx.y * ty.x) / max(major, 1e-6), major / 16.0);
    const float2 pad = min(max(0.6 * texel, 0.5) / size, (to - from) * 0.5);
    return tex.SampleGrad(sampA, clamp(cut ? (a + b) * 0.5 : uv, from + pad, to - pad), gx, gy);
}
#endif
float4 Sampled(float2 uv, float q) {
#ifdef FILTERED
    const bool bilinear = true;
#else
    if (m6.z < -0.5) return Packed(uv);
    float lod = m5.z > 0.5 ? m5.w : log2(1.0 / max(abs(q), 1e-30)) * exp2(m0.w) + m5.w;
    bool bilinear = lod <= 0.0 ? m5.x > 0.5 : m5.y > 0.5;
#endif
    if (IS_TARGET) { // a render target bound whole (m6.xy: its GS size, the UVs' unit)
        if (!bilinear) // at the target's own scale: an upscaled copy keeps its detail
            return FbAlpha(tex.Sample(samp, uv), m6.z > 1.5 ? abi.Sample(samp, uv).r : 0.0);
        if (m7.x > 0.5) { // clarity: filtered at the target's own resolution, over the sample's footprint
            uint tw, th;
            tex.GetDimensions(tw, th);
            const float2 dim = float2(tw, th), per = dim / m6.xy;
            float2 d = clamp(float2(abs(g_dx.x) + abs(g_dy.x), abs(g_dx.y) + abs(g_dy.y)) * dim, 1.0, 4.0);
            int2 n = int2(ceil(d - 0.01));
            // CLAMP keeps the taps inside TW x TH (1) or MINU..MAXU, MINV..MAXV (2), not the whole
            // target: Motegi's sun glare reads a 64 x 64 corner of a wider target at u 64.5, and the
            // texels past it darkened the screen's right edge
            float2 lo = 0, hi = m6.xy;
            const uint wms = uint(m3.z) & 3, wmt = uint(m3.z) >> 2;
            if (wms == 1) hi.x = min(hi.x, m1.x);
            if (wms == 2) lo.x = m4.x, hi.x = min(hi.x, m4.y + 1.0);
            if (wmt == 1) hi.y = min(hi.y, m1.y);
            if (wmt == 2) lo.y = m4.z, hi.y = min(hi.y, m4.w + 1.0);
            lo = ceil(lo * per - 0.01) + 0.5, hi = max(floor(hi * per + 0.01) - 0.5, lo); // (whole samples inside)
            float4 acc = 0;
            for (int ty = 0; ty < n.y; ty++)
                for (int tx = 0; tx < n.x; tx++)
                {
                    const float2 at = clamp(uv * dim + ((float2(tx, ty) + 0.5) / float2(n) - 0.5) * d, lo, hi) / dim;
                    acc += FbAlpha(tex.SampleLevel(sampL, at, 0), m6.z > 1.5 ? abi.SampleLevel(sampL, at, 0).r : 0.0);
                }
            return acc / float(n.x * n.y);
        }
        float2 f = uv * m6.xy - 0.5;
        const BilinearTaps taps = Bilinear(f);
        int2 a = int2(taps.base);
        float2 w = taps.weight;
        return Lerp16(Lerp16(FbTexel(a), FbTexel(a + int2(1, 0)), w.x), Lerp16(FbTexel(a + int2(0, 1)), FbTexel(a + int2(1, 1)), w.x), w.y);
    }
    float2 size = m1.xy;
#ifndef PLAIN
    if (frac(m6.x) > 0.1 && m0.x < 0.5) { // a race HUD picture redrawn m6.x times larger (hud_art.h): averaged over the pixel, MMAG or no
        const float2 up = float2(floor(m6.x), m6.y), dim = size * up;
        float2 whole; // (a tall picture has no rows past the part drawn)
        tex.GetDimensions(whole.x, whole.y);
        const float2 d = clamp((abs(g_dx) + abs(g_dy)) * dim, 1.0, 12.0);
        const int2 n = int2(ceil(d * 0.5 + 0.5)); // (a bilinear tap takes in two texels)
        float2 lo = m4.xz, hi = m4.yw + 1.0; // (always a region clamp)
        if (frac(m6.x) > 0.6) { // never past the sprite's own part: the next numeral begins there
            const uint2 cut = uint2(g_cut + 0.5);
            lo = max(lo, float2(cut & 2047) * 0.5 - 1.0), hi = min(hi, float2(cut >> 11) * 0.5 - 1.0);
        }
        lo = lo * up + 0.5, hi = hi * up - 0.5;
        const bool live = frac(m6.x) > 0.4 && frac(m6.x) < 0.6; // its colours are in t1: hud_art.h
        float2 lanes = 1;
        if (live)
            pal.GetDimensions(lanes.x, lanes.y);
        float4 acc = 0;
        float3 clear = 0; // (the tyres go into a picture of the game's own first, smoothed on the screen: a clear texel's colour counts)
        for (int ty = 0; ty < n.y; ty++)
            for (int tx = 0; tx < n.x; tx++) {
                float4 c = tex.SampleLevel(sampL, clamp(uv * dim + ((float2(tx, ty) + 0.5) / float2(n) - 0.5) * d, lo, hi) / whole, 0);
                if (live)
                    c.rgb = pal.SampleLevel(sampL, (float2(c.g * 40.0, c.b * (255.0 / 32.0)) + 0.5) / lanes, 0).rgb * c.r;
                acc += float4(c.rgb * c.a, c.a), clear += c.rgb;
            }
        return acc.a > 0.0 ? float4(acc.rgb / acc.a, acc.a / float(n.x * n.y)) : float4(clear / float(n.x * n.y), 0.0);
    }
#endif
    if (IS_UPSCALED) { // a UI texture drawn m6.x times larger: the same UVs and filter, its finer texels
        const uint s = uint(m6.x);
        float2 hs = size * float(s);
        if (!bilinear)
            return TexelHi(int2(floor(uv * hs + 1.0 / 64.0)), s);
        float2 fh = uv * hs - 0.5, ih = floor(fh), wh = fh - ih;
        int2 b = int2(ih);
        return lerp(lerp(TexelHi(b, s), TexelHi(b + int2(1, 0), s), wh.x), lerp(TexelHi(b + int2(0, 1), s), TexelHi(b + int2(1, 1), s), wh.x), wh.y);
    }
#ifdef SHARP
    // (sharp_textures) the same texels through the GPU's own filter: mipmaps (MipLevels), 16x anisotropic. Up close,
    // where a texel covers several pixels, Catmull-Rom instead of bilinear: crisper, no blur between texels
    const float2 gx = ddx(uv), gy = ddy(uv);
#ifndef REPEATED
    const uint wms = uint(m3.z) & 3u, wmt = uint(m3.z) >> 2; // (1: the whole texture, 2: MIN to MAX)
    const float2 lo = float2(wms == 0u ? -1e9 : (wms == 2u ? m4.x + 0.5 : 0.5) / size.x, wmt == 0u ? -1e9 : (wmt == 2u ? m4.z + 0.5 : 0.5) / size.y);
    const float2 hi = float2(wms == 0u ? 1e9 : (wms == 2u ? m4.y + 0.5 : size.x - 0.5) / size.x, wmt == 0u ? 1e9 : (wmt == 2u ? m4.w + 0.5 : size.y - 0.5) / size.y);
    const float2 from = float2(wms == 0u ? -1e6 : lo.x - 0.5 / size.x, wmt == 0u ? -1e6 : lo.y - 0.5 / size.y);
    const float2 to = float2(wms == 0u ? 1e6 : hi.x + 0.5 / size.x, wmt == 0u ? 1e6 : hi.y + 0.5 / size.y);
    const float2 whole = uv;
    uv = clamp(uv, lo, hi);
#else
    const float2 whole = uv, lo = -1e9, hi = 1e9, from = -1e6, to = 1e6;
#endif
    const float texels = max(dot(gx * size, gx * size), dot(gy * size, gy * size)); // across a pixel, squared
    if (texels > 0.5)
        return SharpGrad(whole, gx, gy, from, to);
    const float2 at = uv * size, c = floor(at - 0.5) + 0.5, f = at - c;
    const float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f);
    const float2 w12 = w1 + w2, p0 = max((c - 1.0) / size, lo), p3 = min((c + 2.0) / size, hi), p12 = clamp((c + w2 / w12) / size, lo, hi);
    float4 s = tex.SampleLevel(sampW, float2(p12.x, p0.y), 0) * w12.x * w0.y + tex.SampleLevel(sampW, float2(p0.x, p12.y), 0) * w0.x * w12.y +
               tex.SampleLevel(sampW, p12, 0) * w12.x * w12.y + tex.SampleLevel(sampW, float2(p3.x, p12.y), 0) * w3.x * w12.y +
               tex.SampleLevel(sampW, float2(p12.x, p3.y), 0) * w12.x * w3.y;
    s = saturate(s / (w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y));
    return lerp(s, SharpGrad(whole, gx, gy, from, to), smoothstep(0.25, 0.5, texels));
#else
    if (!bilinear)
        return Texel(int2(floor(uv * size + 1.0 / 64.0))); // GS UVs are exact fixed point: a texel edge must not round down
    // (precise: no fused multiply-adds, which the driver picks shader by shader: PLAIN's texels and weights are ps's)
    precise float2 f = uv * size - 0.5;
    const BilinearTaps taps = Bilinear(f);
    int2 a = int2(taps.base);
    float2 w = taps.weight;
    return Lerp16(Lerp16(Texel(a), Texel(a + int2(1, 0)), w.x), Lerp16(Texel(a + int2(0, 1)), Texel(a + int2(1, 1)), w.x), w.y);
#endif
}

struct V { float4 p : POSITION; float4 c : COLOR; float4 t : TEXCOORD; float f : FOG; };
struct P { float4 p : SV_Position; noperspective float4 c : COLOR; float4 t : TEXCOORD; noperspective float f : FOG;
#ifdef NATIVE
    nointerpolation uint box : TEXCOORD8;
#endif
#ifdef LIVERY
    float4 mp : TEXCOORD1; // a car body's point from its box's middle (metres), w 1: the livery's decals go on it (livery.h)
    float4 mn : TEXCOORD2; // the surface's direction, model space; w how lit it is against its first light's full (the livery's colours lit so), -1 not known
    nointerpolation float4 k0 : TEXCOORD3; // half the box's size (metres), w the livery's number
    nointerpolation float4 k1 : TEXCOORD4; // sk[28] and sk[29]: the eye's place, the light's direction
    nointerpolation float4 k2 : TEXCOORD5;
#endif
#ifdef SUNNY
    float4 sm : TEXCOORD1; // the cabin's part in the sun (cabin_sun.inl): its place in the sun's map, how squarely the sun meets it
    nointerpolation float4 sc : TEXCOORD2; // its colour in the sun; w where the map is in the meshes' buffer
    float3 dp : TEXCOORD3; // the point in the part's own space (metres), and the surface's direction, as long as it is open to the light
    float3 dn : TEXCOORD4;
    nointerpolation float4 de : TEXCOORD5; // the eye there; w what it is made of (cockpit_cabin.h Live::Stuff)
    nointerpolation float4 dk : TEXCOORD6; // the way to the windscreen's light, as long as it is bright outside; w how glossy
    nointerpolation float3 ds : TEXCOORD7; // the way to the sun
#endif
};
P vs(V i) { P o = (P)0; o.p = float4(i.p.x * scale.x - 1.0, 1.0 - i.p.y * scale.y, i.p.z, 1.0); o.c = i.c; o.t = i.t; o.f = i.f; return o; }
struct PO { float4 c : SV_Target0; float a : SV_Target1; };

#ifdef NATIVE
// GT4's shapes (src/native, docs/NATIVE-RENDERER.md): the mesh from the ring, the constants baked for this
// picture (BakeShape): 0..3 VU transform, 4 fog (scale, offset, w's limit) and the mix of two shapes, 5 the texture's size in
// its target, the mesh's place in the ring, the flags, 6 VU limits, 7..22 light, 23..25 viewport
ByteAddressBuffer meshes : register(t8);
#if defined(MERGED) || defined(INSTANCED)
// (GT4_SHAPE_MERGE / GT4_SHAPE_INDIRECT: shape constants read from the picture's buffer of them)
ByteAddressBuffer shapeK : register(t9);
static float4 sk[26];
#else
// (the livery's, handed on to its pixel shader as they are (a root parameter more cost every shape 3 %): 26, 27 a car body's box and livery (livery.h), 28 the eye's place from
// the box's middle (metres), w 1: the vertices have normals; 29 towards the main light, w 1: known)
cbuffer S2 : register(b2) { float4 sk[32]; };
#endif
#define SH_OUT(n) out float n
#define SH_K(i, j) sk[(i) < 4 ? (i) : (i) - 1][j]
#define SH_F(b) asfloat(b)
#define SH_I(b) float(asint(b))
#define SH_BITS(f) asuint(f)
#define SH_IBITS(f) asuint(int(f))
#include "native/shape_math.inl"
struct NV { P v; float2 cd : SV_ClipDistance0; };
#ifdef LIVERY
// (LIVERY: a car body's shapes with a livery on it alone, kLiveryBit; carried by every shape of the picture it took a
// fifth of the frame rate, whether a car had a livery or not)
// The livery (livery.h): its table at the end of the mesh ring, then a 2048 x 2048 RGBA atlas
static const uint kLivery = 64u << 20;
float4 LiveryPaintTexel(uint at, int2 p) {
    const uint v = meshes.Load(at + (uint(p.y) * 512u + uint(p.x)) * 4u);
    return float4(v & 255u, (v >> 8) & 255u, (v >> 16) & 255u, v >> 24) / 255.0;
}
float4 LiveryTexel(int2 at) {
    const uint v = meshes.Load(kLivery + 4096u + (uint(at.y) * 2048u + uint(at.x)) * 4u);
    return float4(v & 255u, (v >> 8) & 255u, (v >> 16) & 255u, v >> 24) / 255.0;
}
// Metallic paint (how much of it: 0 solid, 1 heavy flake): aluminium flakes lying about flat in the colour. They throw the
// light back the way they face: bright where the surface looks at you or halfway to the light, dark towards its edges,
// and each flake, a little tilted, flashes by itself. Set by ps for the pixel: the surface's, the eye's and the light's
// directions and the point (metres), all in the car's own space
static float3 g_mN, g_mV, g_mL, g_mP;
static float g_mPixel;
static float3 g_mDx, g_mDy; // (the point's steps to the next pixels)
float3 LiveryHash(int3 c) {
    uint3 h = uint3(c) * uint3(73856093u, 19349663u, 83492791u);
    uint n = h.x ^ h.y ^ h.z;
    n = (n ^ (n >> 13)) * 1274126177u; const uint a = n ^ (n >> 16);
    n = a * 2246822519u; const uint b = n ^ (n >> 15);
    n = b * 3266489917u; const uint d = n ^ (n >> 14);
    return float3(a & 65535u, b & 65535u, d & 65535u) / 65535.0;
}
float LiveryFlakes(float3 H, float size) {
    const float3 at = g_mP / size;
    const int3 cell = int3(floor(at));
    const float3 r = LiveryHash(cell), r2 = LiveryHash(cell + 7919);
    const float3 n = normalize(g_mN + (r - 0.5) * 1.1);
    // (a flake in its cell, off its middle, round)
    const float spot = 1.0 - smoothstep(0.3, 0.62, length(frac(at) - 0.5 - (r2 - 0.5) * 0.3));
    return spot * (pow(saturate(dot(n, H)), 48.0) * 1.1 + pow(saturate(dot(n, g_mV)), 60.0) * 0.35);
}
float3 LiveryMetal(float3 rgb, float shade, float metal) {
    if (metal < 0.004) return saturate(rgb * shade);
    const float3 H = normalize(g_mL + g_mV + 1e-5);
    const float nv = abs(dot(g_mN, g_mV)), nh = saturate(dot(g_mN, H)), nl = smoothstep(-0.1, 0.25, dot(g_mN, g_mL));
    // (the sky from above, whichever way the light is)
    const float sheen = 0.38 + 0.42 * nv * nv + 0.3 * saturate(g_mN.y) + nl * (0.55 * pow(nh, 6.0) + 0.75 * pow(nh, 28.0));
    // (flakes no smaller than a pixel: further off, fewer and larger ones, fainter; two sizes blended as it changes)
    const float level = log2(max(g_mPixel * 1.1 / 0.0012, 1.0)), l0 = floor(level);
    float two = 0.0;
    [loop] for (int f = 0; f < 2; f++) two += LiveryFlakes(H, 0.0012 * exp2(l0 + float(f))) * (f ? level - l0 : 1.0 - level + l0); // (loops, here and over the faces: written out they took the compiler ten seconds)
    const float sparkle = two * exp2(-0.3 * level) * (0.25 + 0.75 * nl);
    const float3 flash = lerp(rgb / max(max(rgb.r, max(rgb.g, rgb.b)), 0.05), 1.0, 0.25);
    float3 m = rgb * shade * sheen + flash * shade * (sparkle * 1.25 * metal + 0.10 * nl * pow(nh, 40.0));
    // (a light colour, silver above all, is seen by its shades: kept from going white)
    m *= lerp(1.0, 0.66, dot(rgb, float3(0.299, 0.587, 0.114))), m /= 1.0 + 0.3 * m * m;
    return saturate(lerp(rgb * shade, m, saturate(metal * 1.6)));
}
// (GT4's reflection over it: in the paint's colour, as its flakes throw it back)
float3 LiverySheen(float3 rgb, float metal) { return lerp(1.0, rgb / max(max(rgb.r, max(rgb.g, rgb.b)), 0.05) * 1.15, 0.6 * saturate(metal * 1.6)); }
float LiveryMetalTexel(uint at, int2 p) {
    const uint i = at + uint(p.y) * 512u + uint(p.x);
    return float((meshes.Load(i & ~3u) >> ((i & 3u) * 8u)) & 255u) / 255.0;
}
// The livery's paint (the editor's brush and spray can): for each kind of surface (paint, lights and trim, glass) a
// 512 x 512 picture for each face of the body's box, in slot s after the atlas; each face's where the surface faces it,
// blended where two meet. Its colour goes on c, how much of it covers there on cover, its gloss on gloss
void LiveryPaint(float3 mp, float4 mh, float3 nrm, uint surf, uint s, float shade, float paintGloss, bool metallic, float keep, inout float3 c, inout float cover, inout float gloss, inout float3 sheen) {
    const uint base = kLivery + 4096u + 2048u * 2048u * 4u + (s * 15u + surf * 5u) * 512u * 512u * 4u;
    [loop] for (uint face = 0; face < 5; face++) {
        const uint axis = face < 2u ? 0u : face == 2u ? 1u : 2u;
        const float sign = face == 0u || face == 4u ? -1.0 : 1.0;
        const float along = axis == 0u ? mp.x : axis == 1u ? mp.y : mp.z;
        const float facing = abs(axis == 0u ? nrm.x : axis == 1u ? nrm.y : nrm.z);
        // (the top: whatever its height, a bumper's upper edge too; every surface has a face it is turned to enough)
        if ((axis != 1u && along * sign < 0.0) || facing < 0.3) continue;
        const float2 uv = axis == 0u ? mp.zy / mh.zy : axis == 1u ? mp.xz / mh.xz : mp.xy / mh.xy;
        const float2 px = clamp((float2(uv.x, -uv.y) * 0.5 + 0.5) * 512.0 - 0.5, 0.0, 511.0);
        const int2 i0 = int2(floor(px)), i1 = min(i0 + 1, 511);
        const float2 w = px - float2(i0);
        const uint at = base + face * 512u * 512u * 4u;
        const float4 t = lerp(lerp(LiveryPaintTexel(at, i0), LiveryPaintTexel(at, int2(i1.x, i0.y)), w.x),
                              lerp(LiveryPaintTexel(at, int2(i0.x, i1.y)), LiveryPaintTexel(at, i1), w.x), w.y);
        const float a = t.a * smoothstep(0.3, 0.55, facing) * keep;
        float metal = 0.0;
        if (metallic && a > 0.0) { // (how metallic it is: a byte a point, after all the paint)
            const uint mt = kLivery + 4096u + 2048u * 2048u * 4u + 60u * 512u * 512u * 4u + (s * 15u + surf * 5u + face) * 512u * 512u;
            metal = lerp(lerp(LiveryMetalTexel(mt, i0), LiveryMetalTexel(mt, int2(i1.x, i0.y)), w.x),
                         lerp(LiveryMetalTexel(mt, int2(i0.x, i1.y)), LiveryMetalTexel(mt, i1), w.x), w.y);
        }
        c = lerp(c, LiveryMetal(t.rgb, shade, metal), a);
        sheen = lerp(sheen, LiverySheen(t.rgb, metal), a);
        cover = max(cover, a), gloss = lerp(gloss, paintGloss, a);
    }
}
// The cars' scratches (scratches.h): how worn a face is at a point of it (u -1..1 along it, h metres up), x; y who did it
float2 ScratchWorn(uint car, uint face, float u, float h) {
    const uint base = kLivery + 4096u + 2048u * 2048u * 4u + 60u * 512u * 512u * 5u + 512u + ((car * 4u + face) * 1024u) * 4u;
    const float2 at = float2(clamp((u * 0.5 + 0.5) * 64.0 - 0.5, 0.0, 63.0), clamp(h / 0.08 - 0.5, 0.0, 15.0));
    const uint2 a = uint2(at), b = min(a + 1u, uint2(63u, 15u));
    const float2 w = at - float2(a);
    const uint c00 = meshes.Load(base + (a.y * 64u + a.x) * 4u), c10 = meshes.Load(base + (a.y * 64u + b.x) * 4u),
               c01 = meshes.Load(base + (b.y * 64u + a.x) * 4u), c11 = meshes.Load(base + (b.y * 64u + b.x) * 4u);
    const float4 worn = float4(c00 & 255u, c10 & 255u, c01 & 255u, c11 & 255u) / 255.0;
    return float2(lerp(lerp(worn.x, worn.y, w.x), lerp(worn.z, worn.w, w.x), w.y), float((max(max(c00, c10), max(c01, c11)) >> 8) & 255u));
}
float ScratchNoise(float2 p, int seed) {
    const float2 b = floor(p), f = p - b, u = f * f * (3.0 - 2.0 * f);
    // (LiveryHash's first number at the cell's four corners, their products worked out together: it is asked for eight times a pixel)
    const uint2 i = uint2(int2(b)) * uint2(73856093u, 19349663u), j = i + uint2(73856093u, 19349663u);
    uint4 n = uint4(i.x ^ i.y, j.x ^ i.y, i.x ^ j.y, j.x ^ j.y) ^ (uint(seed) * 83492791u);
    n = (n ^ (n >> 13)) * 1274126177u;
    const float4 r = float4((n ^ (n >> 16)) & 65535u) / 65535.0;
    return lerp(lerp(r.x, r.y, u.x), lerp(r.z, r.w, u.x), u.y);
}
// The same where its cells may be smaller than a pixel: there its mean, for nothing (what a pixel holds several of only sparkles)
float ScratchGrain(float2 p, int seed, float cells) { // (cells: how many of them a pixel holds)
    const float far = smoothstep(0.6, 1.4, cells);
    float n = 0.5;
    [branch] if (far < 1.0) n = lerp(ScratchNoise(p, seed), 0.5, far);
    return n;
}
// The scratches at a point of a worn face: x the fine ones and y the gouges, how much of each covers the pixel (0..1);
// z the rubbed haze between them. Lines along the face, each of its own height, length and width; what is thinner than a pixel is as faint
float3 ScratchLines(float a, float h, float worn, int seed) {
    const float px = max(g_mPixel, 0.0004);
    h += 0.010 * (ScratchNoise(float2(a * 1.7, 0.5), seed) - 0.5) + 0.004 * a; // (not dead level)
    // (worn in patches: some of it took more than the rest)
    const float spots = ScratchNoise(float2(a * 2.3, h * 16.0), seed + 11) * 0.65 + ScratchGrain(float2(a * 9.0, h * 60.0), seed + 13, px * 60.0) * 0.35;
    const float much = saturate(pow(worn, 0.75) * (0.45 + 1.1 * spots));
    float2 cover = 0.0;
    [loop] for (int k = 0; k < 3; k++) {
        const float pitch = k == 0 ? 0.0042 : k == 1 ? 0.013 : 0.041, len = k == 0 ? 0.16 : k == 1 ? 0.42 : 0.80;
        // (further off, where a pixel holds several lines: their mean)
        const float mean = smoothstep(0.5, 1.5, px / pitch);
        float c = much * 0.8 * (k == 2 ? 0.14 : 0.26); // (of a line's width, wide below, in the middle)
        [branch] if (mean < 1.0) {
        const float y = h / pitch;
        const int row = int(floor(y));
        const float3 r = LiveryHash(int3(row, k, seed));
        const float s = a / (len * (0.6 + 0.8 * r.y)) + r.x * 37.0;
        const float3 q = LiveryHash(int3(row, int(floor(s)), seed + 31 * (k + 1)));
        const float t = frac(s), wide = pitch * (k == 2 ? 0.06 + 0.16 * q.y : 0.14 + 0.24 * q.y);
        const float on = smoothstep(0.0, 0.25, much * (k == 2 ? 0.75 : 0.95) - q.x) * smoothstep(0.0, 0.12, t) * smoothstep(1.0, 0.55, t);
        const float d = abs(frac(y) - (0.3 + 0.4 * q.z)) * pitch, line1 = saturate((wide * 0.5 - d) / px + 0.5) * pow(min(wide / px, 1.0), 0.6); // (a glint shows further off than its width would)
        c = lerp(line1 * on, much * 0.8 * wide / pitch, mean);
        }
        if (k == 2) cover.y = c; else cover.x = 1.0 - (1.0 - cover.x) * (1.0 - c);
    }
    // (the haze in streaks too)
    const float streaks = ScratchGrain(float2(a * 3.1, h * 140.0), seed + 17, px * 140.0) * 0.6 + ScratchGrain(float2(a * 1.3, h * 45.0), seed + 19, px * 45.0) * 0.4;
    return float3(cover, much * smoothstep(0.05, 0.6, much) * smoothstep(0.15, 0.75, streaks) * 1.3);
}
// How worn the body is at a point of a shape's surface (x; y who did it), and where that is: asked first, as most of a scratched body is not
// (mp: from the box's middle as the game has it, x + on the car's left in the world, z + at the back)
static float2 g_sWorn = 0.0, g_sIn = 0.0;
static float g_sHigh = 0.0;
float ScratchesAt(float3 mp, float4 mh, float3 nrm, uint surf, uint car) {
    g_sWorn = 0.0;
    [branch] if (surf > 1u) return 0.0; // (paint, and lights and trim: there the faint ones alone)
    mp.z = -mp.z; // (the collisions' is + at the front)
    const float h = mp.y + mh.y, upright = smoothstep(0.3, 0.6, length(nrm.xz));
    [branch] if (upright <= 0.0) return 0.0;
    // (each height's lines start and stop at a place of their own, over some 40 cm)
    const float ragged = (ScratchNoise(float2(h * 38.0, 3.5), int(car) + 5) * 0.65 + ScratchGrain(float2(h * 170.0, 8.5), int(car) + 6, g_mPixel * 170.0) * 0.35 - 0.5) * 0.6;
    // A face's scratches run on round the corner onto the next, fading over some 60 cm: a bumper's corner turns from the one
    // to the other, and they would stop dead where its panel faces the other way. (in: how far in from the side, from the end)
    const float2 in2 = max(mh.xz - abs(mp.xz), 0.0);
    // (by the place alone, not by how the panel is turned: that jumps from one flat of a bumper to the next)
    const float2 on = 1.0 - smoothstep(0.0, 1.0, saturate((in2 - in2.yx - 0.05 + ragged * 0.5) / 0.6));
    const float side = upright * on.x, end = upright * on.y;
    float2 s = 0.0, e = 0.0;
    [branch] if (side > 0.0) s = ScratchWorn(car, mp.x < 0.0 ? 0u : 1u, (mp.z + ragged) / mh.z, h) * float2(side, 1.0);
    [branch] if (end > 0.0) e = ScratchWorn(car, mp.z < 0.0 ? 2u : 3u, (mp.x + ragged * 0.6) / mh.x, h) * float2(end, 1.0);
    const float2 worn = s.x >= e.x ? s : e;
    g_sWorn = worn, g_sIn = in2, g_sHigh = h;
    return worn.x;
}
void Scratches(float3 mp, uint surf, uint car, float shade, float keep, inout float3 c, inout float cover, inout float gloss, inout float3 sheen) {
    const float2 worn = g_sWorn, in2 = g_sIn;
    const float h = g_sHigh;
    [branch] if (worn.x < 0.01 || keep <= 0.0) return;
    // (one way along for both, side and end: the same lines go round)
    const float along = mp.z + clamp(mp.z * 2.0, -1.0, 1.0) * in2.x;
    const float3 l = ScratchLines(along, h, worn.x, int(car) * 97) * keep * (surf == 1u ? 0.6 : 1.0);
    // the other car's paint rubbed on, or a wall's dust
    const uint by = uint(worn.y + 0.5);
    const float3 other = by > 0u ? asfloat(meshes.Load3(kLivery + 4096u + 2048u * 2048u * 4u + 60u * 512u * 512u * 5u + (by - 1u) * 16u)) : float3(0.42, 0.41, 0.39);
    const float haze = saturate(l.z) * (by > 0u ? 0.45 : 0.36);
    c = lerp(c, saturate(other * shade * (by > 0u ? 1.5 : 1.0)), haze);
    // fine ones whiten the lacquer; gouges are down to the primer and the metal
    c = lerp(c, saturate(float3(0.80, 0.80, 0.79) * shade), l.x * 0.85);
    c = lerp(c, saturate(float3(0.66, 0.67, 0.68) * shade * 1.3), l.y * 0.95);
    const float all = 1.0 - (1.0 - haze) * (1.0 - l.x * 0.85) * (1.0 - l.y);
    cover = max(cover, all), gloss *= 1.0 - 0.75 * saturate(l.z * 0.7 + l.x + l.y), sheen = lerp(sheen, 1.0, all);
}
// The livery on a car body's shape of kind cls (0 paint, 1 lights and trim, 2 glass, 3 GT4's reflection layer: the
// paint's livery, for its gloss alone): its paint, then its decals over it
void LiveryApply(float3 mp, float4 mh, uint decals, uint cls, uint scratched, float3 vc, float lit, float tex, float shine, inout float3 c, out float cover, out float gloss, out float3 sheen) {
    cover = 0.0, gloss = 1.0, sheen = 1.0;
    const float livery = floor(mh.w + 0.001), paintLum = mh.w - livery; // (the body's livery; its paint's own brightness, 0 unknown)
    const uint n = min(decals, 51u);
    const uint surf = cls == 3u ? 0u : cls; // (4: a badge)
    mp.xz = -mp.xz; // (GT4's cars face -z, their left at +x: x made + on the right, z + at the front)
    // the surface's direction (the plane of this pixel's 2x2 quad): a decal only where the surface faces its side
    const float3 nrm = normalize(cross(g_mDx, g_mDy) + 1e-12) * float3(-1.0, 1.0, -1.0); // (taken before the branch this is in)
    // How lit the surface is here, for the decal's and paint's own colour. On the paint: its brightness as drawn over its
    // own (its texture's: GT4's light, shading and the scene's darkness all in it, as a white decal there would be lit).
    // Elsewhere, and where the paint's is not known: GT4's lighting, the vertex colour's brightness (the texture times it
    // twice over: half is as the texture is)
    // (lit: GT4's lighting against its first light's full, from the shape's lighting constants; the most trusted, where
    // the shape is lit by them.) GT4's textures are made darker than the colours they show, its lighting taking them up
    // 1.4 to 2 times; a picture's colours are full: they are brought down as a texture's would be (kTexture: a red stripe on
    // a silver bumper in the garage came out at 202 of 255 where the light the bumper shows gives 150-180, and white
    // decals stood out from any GT4 white)
    static const float kTexture = 0.62;
    const float3 kLum = float3(0.299, 0.587, 0.114);
    // GT4's shadows drawn into its textures stay as they are: nothing on black (the inside of a wheel arch, behind a grille),
    // and on the paint less where its texture is much darker than the paint's own (panel gaps, seams, a bumper's slots)
    // (a near-black paint's own shades lie that low too: the limits come down with it, and its texture shades less)
    const bool painted = surf == 0u && paintLum > 0.002 && shine < 1.5;
    const float dark = painted ? 1.0 - smoothstep(0.08, 0.25, paintLum) : 0.0;
    // (black paint, a stripe or lettering or a black bonnet, is not a shadow: GT4's reflection runs over it, by the texture's
    // alpha (shine: 0.4 up); its drawn-in shadows are matte (0 to 0.25). The livery covers it, and takes no shade from its black)
    const float black = painted ? smoothstep(0.3, 0.38, shine) : 0.0;
    const float keep = surf == 2u || cls == 3u || shine > 1.5 ? 1.0 : max(black, smoothstep(min(0.02 - 0.015 * dark, painted ? 0.15 * paintLum : 1.0), min(0.05 - 0.035 * dark, painted ? 0.6 * paintLum : 1.0), tex) * (painted ? smoothstep(0.3 - 0.2 * dark, 0.6 - 0.35 * dark, tex / paintLum) : 1.0));
    // ... and what is drawn a little darker or lighter into the paint's texture (a recess, a fold, the lower bumper) shades
    // the livery as it does the paint
    const float baked = painted ? lerp(clamp(tex / paintLum, 0.0, 1.2), 1.0, max(0.7 * dark, black * (1.0 - smoothstep(0.15, 0.35, tex / paintLum)))) : 1.0;
    const float light = lit >= 0.0 ? lit * kTexture * baked
                      : painted ? max(c.r, max(c.g, c.b)) / paintLum * (kTexture / 0.85)
                      : dot(vc, kLum) * (255.0 / 128.0) * (kTexture / 0.85);
    // (ever slower the stronger the light, to 1 at most: a limit made a brightly lit front one flat colour)
    const float shade = max(light / sqrt(1.0 + light * light), 0.02);
    for (uint k = 0; k < n; k++) {
        const uint at = kLivery + 16u + k * 80u;
        const float4 e0 = asfloat(meshes.Load4(at)), e1 = asfloat(meshes.Load4(at + 16u)), e2 = asfloat(meshes.Load4(at + 32u)),
                     e3 = asfloat(meshes.Load4(at + 48u)), e4 = asfloat(meshes.Load4(at + 64u));
        if (abs(e3.z - livery) > 0.5) continue; // (another car's livery)
        if (uint(e0.x) == 5u) { // its paint (the decals after it go over it; on badges the paint's, when it is to go over them: e1.y)
            if (surf != 4u || e1.y > 0.5)
                LiveryPaint(mp, mh, nrm, surf == 4u ? 0u : surf, uint(e2.x), shade, e1.x, e1.z > 0.5, keep, c, cover, gloss, sheen);
            continue;
        }
        // (e4.x: 1 on glass too, 2 on lights and trim too, 4 on badges too)
        const uint on = uint(e4.x + 0.5);
        if ((surf == 1u && !(on & 2u)) || (surf == 2u && !(on & 1u)) || (surf == 4u && !(on & 4u))) continue;
        const uint axis = uint(e0.x);
        const float along = axis == 0u ? mp.x : axis == 1u ? mp.y : mp.z;
        const float facing = abs(axis == 0u ? nrm.x : axis == 1u ? nrm.y : nrm.z);
        float side = e0.y;
        if (e0.z > 0.5) side = along >= 0.0 ? 1.0 : -1.0; // mirrored onto the other side
        if ((axis != 1u && along * side < 0.0) || facing < 0.35) continue; // (the top: whatever its height)
        // (u, v) on that face in metres: sides along the car and up; top across and along; ends across and up. The
        // picture's middle at e1.xy of the face (-1..1), half its size e1.zw, turned by e3.xy (cos, sin)
        const float2 p = axis == 0u ? mp.zy : axis == 1u ? mp.xz : mp.xy;
        const float2 half = axis == 0u ? mh.zy : axis == 1u ? mh.xz : mh.xy;
        const float2 d = p - e1.xy * half;
        const float2 r = float2(d.x * e3.x + d.y * e3.y, -d.x * e3.y + d.y * e3.x);
        float2 f = r / (2.0 * e1.zw) + 0.5;
        if (any(f < 0.0) || any(f > 1.0)) continue;
        f.y = 1.0 - f.y; // (picture rows go down)
        // the picture the right way round from outside: on the right side the front is to the viewer's left, and on the
        // back the car's left is
        if ((axis == 0u && side > 0.0) || (axis == 2u && side < 0.0)) f.x = 1.0 - f.x;
        // bilinear, in the picture's rectangle of the atlas
        const float2 px = e2.xy + clamp(f * e2.zw - 0.5, 0.0, e2.zw - 1.0);
        const int2 i0 = int2(floor(px));
        const float2 w = px - float2(i0);
        const int2 i1 = min(i0 + 1, int2(e2.xy + e2.zw - 1.0));
        const float4 t = lerp(lerp(LiveryTexel(i0), LiveryTexel(int2(i1.x, i0.y)), w.x), lerp(LiveryTexel(int2(i0.x, i1.y)), LiveryTexel(i1), w.x), w.y);
        const float a = t.a * e0.w * smoothstep(0.35, 0.5, facing) * keep;
        c = lerp(c, LiveryMetal(t.rgb, shade, e4.z), a);
        cover = max(cover, a), gloss = lerp(gloss, e4.y, a), sheen = lerp(sheen, LiverySheen(t.rgb, e4.z), a);
        // the decal being edited: its frame drawn (editor, livery.cpp)
        if (e3.w > 0.5) {
            const float2 edge = min(f, 1.0 - f) * 2.0 * e1.zw; // metres from the frame
            if (min(edge.x, edge.y) < 0.012) c = float3(1.0, 0.85, 0.1), cover = 1.0;
        }
    }
    // (bare metal is as light as the place it is in: how lit it is above is against GT4's light there, which a shadow dims)
    const float there = dot(vc, kLum) * (255.0 / 128.0) * (kTexture / 0.85) * 1.6;
    [branch] if (scratched > 0u) Scratches(mp, surf, scratched - 1u, min(shade, max(there / sqrt(1.0 + there * there), 0.02)), keep, c, cover, gloss, sheen);
}
#endif
#ifdef INSTANCED
NV vsn(uint vid : SV_VertexID, uint slot : SHAPEID) {
    const uint id = vid;
    [unroll] for (uint k = 0; k < 26; k++) sk[k] = asfloat(shapeK.Load4(slot * 512u + k * 16u));
#else
NV vsn(uint vid : SV_VertexID) {
#ifdef MERGED
    const uint slot = vid >> 16, id = vid & 0xFFFFu;
    [unroll] for (uint k = 0; k < 26; k++) sk[k] = asfloat(shapeK.Load4(slot * 512u + k * 16u));
#else
    const uint id = vid;
#endif
#endif
    const uint at = asuint(sk[5].z) + id * 40, flags = asuint(sk[5].w);
    uint3 p = meshes.Load3(at), t = meshes.Load3(at + 12);
    uint4 c = meshes.Load4(at + 24);
    uint pre = flags & 255u;
    if (pre >= SH_PRE_MIX) { // two sets of vertices, the second right after the first: sk[4].w of the way between
        const uint b = at + ((flags >> 18) & 127u) * 40;
        const uint3 p2 = meshes.Load3(b), t2 = meshes.Load3(b + 12);
        const uint4 c2 = meshes.Load4(b + 24);
        const float m = sk[4].w;
        p = uint3(ShMix(p.x, p2.x, m), ShMix(p.y, p2.y, m), ShMix(p.z, p2.z, m));
        t = uint3(ShMix(t.x, t2.x, m), ShMix(t.y, t2.y, m), ShMix(t.z, t2.z, m));
        if (pre == SH_PRE_MIX) c = uint4(ShMix(c.x, c2.x, m), ShMix(c.y, c2.y, m), ShMix(c.z, c2.z, m), ShMix(c.w, c2.w, m));
        else c = uint4(ShMixI(c.x, c2.x, m), ShMixI(c.y, c2.y, m), ShMixI(c.z, c2.z, m), ShMixI(c.w, c2.w, m));
        pre = SH_PRE_NONE;
    }
    float X, Y, Z, W, S, T, R, G, B, A;
    ShShape(pre, (flags >> 8) & 63u, p.x, p.y, p.z, t.x, t.y, t.z, c.x, c.y, c.z, c.w, X, Y, Z, W, S, T, R, G, B, A);
    // Keep clip tests in VU space. The GS gets FTOI4 X/Y, integer
    // XYZF depth and perspective-correct STQ. Behind the eye, keep the
    // homogeneous position finite so the hardware can clip crossing edges.
    NV o;
    precise float3 h = float3(X, Y, Z);
    if (W > 0.0) {
        precise float q = 1.0 / W;
        precise float3 gs = min(h, sk[6].xyz) * q * sk[23].xyz + sk[24].xyz;
        gs.xy = trunc(gs.xy * 16.0) / 16.0;
        gs.z = floor(gs.z) + sk[24].w;
        h = gs * W;
    } else {
        h = h * sk[23].xyz + W * float3(sk[24].xy, sk[24].z + sk[24].w);
    }
    o.v.p = float4((h.xy + sk[25].xy * W) * sk[25].zw + float2(-W, W), h.z * sk[23].w, W);
    o.v.c = float4(saturate(floor(float3(R, G, B)) / 255.0), clamp(trunc(A), 0.0, 255.0) / 128.0);
    if (flags >> 31) { // the inner side of the bodywork, from the cockpit: painted ahead of the windscreen's foot, black about the cabin and behind (the tail lights would show inside out)
#if defined(MERGED) || defined(INSTANCED)
        const float4 b0 = asfloat(shapeK.Load4(slot * 512u + 416u)), b1 = asfloat(shapeK.Load4(slot * 512u + 432u));
#else
        const float4 b0 = sk[26], b1 = sk[27];
#endif
        const float3 at = (pre == SH_PRE_NONE ? asfloat(p) : float3(asint(p))) * b0.w;
        const float ahead = at.z * sign(b1.x) - b0.z, painted = saturate(ahead * 8.0) * saturate((b0.y - at.y) * 12.0);
        // (a rear wing, from 1.5 m behind the eye: in shadow, not a black board; about the cabin a trace of its colour, or it is a hole. The paint's shine goes with its black, or it was one)
        o.v.c.rgb *= max(max(painted, 0.10), 0.45 * saturate((-ahead - 2.45) * 4.0) * saturate((at.y - b0.y) * 12.0));
        if (((flags >> 8) & 63u) == 6u) o.v.c.a *= painted;
        if (abs(at.x) > b0.x && abs(at.y - b1.y) < b1.w && abs(at.z - b1.z) < b1.w) // (the door mirrors' shells: no triangle with a corner here)
            o.v.p = asfloat(0x7fc00000u | (flags & 1u));
        if (abs(b1.x) > 1.5 && at.y > b0.y) // (a window's frame only painted on a piece, cut out by its picture: ragged from in here)
            o.v.p = asfloat(0x7fc00000u | (flags & 1u));
        o.v.p.z *= 0.965; // (some 3 cm further off at a metre: where they and the cabin are all but in one place, the cabin is seen)
    }
    o.v.t = float4(S * sk[5].x, T * sk[5].y, W, float((flags >> 25) & 1u));
    o.v.box = (flags >> 14) & 1u ? t.z : 0u;
    o.v.f = !((flags >> 17) & 1u) ? -1.0 : W <= 0.0 ? 1.0 : saturate(floor(min(W, sk[4].z) / W * sk[4].x + sk[4].y) / 255.0);
    if ((flags >> 15) & 1u) // a car's lamp as light (LampKeeps): -2 where it looks ahead, -3 elsewhere
        o.v.f = ((flags >> 8) & 63u) == SH_LIGHT_DIFFUSE && (pre == SH_PRE_INT_NORMAL ? float(asint(c.z)) : asfloat(c.z)) < 0.0 ? -2.0 : -3.0;
    o.cd = (flags >> 16) & 1u ? float2(W - Z, W + Z) : float2(1.0, 1.0);
#ifdef LIVERY
    const float3 pos = pre == SH_PRE_NONE ? asfloat(p) : float3(asint(p));
    // a car body's piece (flag 26, BakeShape): its point from the body's middle (sk[26], w the livery), half the box (sk[27])
    // (sk[27].w: metres to the unit: about 1 / 4096 for a race's whole-number vertices, 1 for the menus' models)
    // (w: 1 + what the shape is: 1 paint, 2 lights and trim, 3 glass, 4 GT4's reflection layer, 5 a badge)
    o.v.mp = (flags >> 26) & 1u ? float4((pos - sk[26].xyz) * sk[27].w, 1.0 + float((flags >> 27) & 7u)) : float4((pos - sk[26].xyz) * sk[27].w, 0.0);
    o.v.mp.w += 16.0 * float((flags >> 30) & 1u); // (the car the eye is in)
    // (GT4's lighting: the ambient and each light's colour, the material's in them, times how much the surface faces
    // it. Over the first light's colour: how lit it is, whatever the paint's colour, 1 facing that light fully)
    const uint lk = (flags >> 8) & 63u;
    const float keyLum = dot(sk[11].xyz, float3(0.299, 0.587, 0.114));
    o.v.k0 = float4(sk[27].xyz * sk[27].w, sk[26].w), o.v.k1 = sk[28], o.v.k2 = sk[29];
    o.v.mn.xyz = sk[28].w > 0.5 ? (pre == SH_PRE_INT_NORMAL ? float3(asint(c.xyz)) / 127.0 : asfloat(c.xyz)) : float3(0.0, 0.0, 0.0);
    o.v.mn.w = ((lk >= SH_LIGHT_SPEC4 && lk <= SH_LIGHT_DIFFUSE) || (lk >= SH_LIGHT_FULL4 && lk <= SH_LIGHT_FULL16)) && keyLum > 1.0
           ? dot(float3(R, G, B), float3(0.299, 0.587, 0.114)) / keyLum : -1.0;
#endif
#ifdef SUNNY
    // (its points are ours: metres and normals as they are; a little off the surface, against the map's grain)
    {
        const bool ours = pre == SH_PRE_NONE; // (a window's piece is GT4's: whole numbers)
        const float3 at = ours ? asfloat(p) : float3(asint(p)), n = pre == SH_PRE_INT_NORMAL ? float3(asint(c.xyz)) / 127.0 : asfloat(c.xyz), away = sk[28].xyz, sun = dot(away, away) > 1e-12 ? -normalize(away) : float3(0.0, 1.0, 0.0);
        const float l = max(length(n), 1e-5);
        const float4 q = float4(at + n / l * (ours ? 0.006 : 0.0), 1.0);
        // (its soft shadows' share, the normal's length, counts for less in the sun)
        o.v.sm = float4(dot(sk[26], q), dot(sk[27], q), dot(sk[28], q), dot(n, sun) / l * lerp(1.0, min(l, 1.0), 0.5));
        o.v.sc = sk[29];
        o.v.dp = at, o.v.dn = n, o.v.de = sk[30], o.v.dk = sk[31], o.v.ds = sun;
        if (dot(sk[29].xyz, 1.0) <= 0.0) o.v.sm.w = 0.0; // (no sun: no map either)
    }
#endif
#ifdef NORMALS
    // (car_normals.inl) which way its surface faces as the camera sees it: right, up and ahead are the ways x and y grow over the picture,
    // straight across the way w does (a side screen's or a mirror's picture is slanted in its projection)
    {
        const float3 n = pre == SH_PRE_INT_NORMAL ? float3(asint(c.xyz)) / 127.0 : asfloat(c.xyz);
        const float3 ahead = normalize(float3(sk[0].w, sk[1].w, sk[2].w)), x = float3(sk[0].x, sk[1].x, sk[2].x) * sk[23].x, y = float3(sk[0].y, sk[1].y, sk[2].y) * -sk[23].y;
        o.v.t = float4(dot(n, normalize(x - ahead * dot(x, ahead))), dot(n, normalize(y - ahead * dot(y, ahead))), dot(n, ahead), 1.0);
        o.v.p.z *= scale.x;
    }
#endif
    return o;
}
#ifdef NORMALS
float4 normalps(P i) : SV_Target { return float4(normalize(i.t.xyz + 1e-9) * 0.5 + 0.5, 1.0); }
#endif
#ifdef SUNNY
// How much of the sun gets to a place in its map (cabin_sun.inl): 5 x 5 points of it, soft at the edges
float SunIn(float3 s, uint at) {
    const float2 px = s.xy * 1024.0 - 0.5;
    if (any(px < 3.0) || any(px > 1020.0)) return 1.0;
    const int2 b = int2(floor(px)) - 1;
    const float2 f = frac(px);
    const float z = s.z - 0.0012;
    float sum = 0.0;
    [unroll] for (int y = 0; y < 4; y++) {
        const float4 d = asfloat(meshes.Load4(at + uint((b.y + y) * 1024 + b.x) * 4u));
        const float4 lit = step(z, d);
        const float row = dot(lit, float4(1.0 - f.x, 1.0, 1.0, f.x));
        sum += row * (y == 0 ? 1.0 - f.y : y == 3 ? f.y : 1.0);
    }
    return sum / 9.0;
}
// What a cabin's surfaces are made of, up close (cockpit_detail): the grain of leather and plastic, a cloth's weave, a carpet's
// pile, by the point in the part's own space, so sharp at any size. Each gives how its relief leans (in the plane, per
// unit) and how dark its hollows are; what is finer than a pixel fades out before it can shimmer
float2 StuffHash2(float2 c) {
    uint2 q = uint2(int2(c)) * uint2(1597334673u, 3812015801u);
    uint n = (q.x ^ q.y) * 1597334673u;
    return float2(n >> 16, n & 65535u) / 65535.0;
}
float StuffNoise(float2 p) {
    const float2 b = floor(p), f = p - b, u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(StuffHash2(b).x, StuffHash2(b + float2(1, 0)).x, u.x), lerp(StuffHash2(b + float2(0, 1)).x, StuffHash2(b + float2(1, 1)).x, u.x), u.y);
}
// (cells: xy the way from the nearest one's middle, z how near the next one's edge is, w the cell's own number)
float4 StuffCells(float2 p, float loose) {
    const float2 b = floor(p);
    float2 best = 0.0;
    float d1 = 9.0, d2 = 9.0, id = 0.0;
    [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++) {
        const float2 c = b + float2(x, y), h = StuffHash2(c), v = p - (c + 0.5 + (h - 0.5) * loose);
        const float d = dot(v, v);
        if (d < d1) d2 = d1, d1 = d, best = v, id = h.x;
        else d2 = min(d2, d);
    }
    return float4(best, sqrt(d2) - sqrt(d1), id);
}
// xy: the lean, z: how light
float3 StuffAt(uint kind, float2 p, float pixel) {
    if (kind == 1u) { // leather: pebbles, some larger, with creases between, and longer creases where it has been bent
        const float2 q = p / 0.0017 + (StuffNoise(p / 0.006) - 0.5) * 1.3;
        const float4 c = StuffCells(q, 0.95);
        const float crease = smoothstep(0.30, 0.0, c.z) * (0.40 + 0.60 * StuffNoise(p / 0.0042));
        const float k = saturate(1.5 - pixel / 0.0010);
        const float2 u = p / 0.011 + (float2(StuffNoise(p / 0.008), StuffNoise(p / 0.008 + 19.0)) - 0.5) * 1.5;
        const float4 g = StuffCells(u, 1.0);
        const float fold = smoothstep(0.16, 0.0, g.z) * smoothstep(0.35, 0.75, StuffNoise(p / 0.05 + 5.0)) * saturate(1.5 - pixel / 0.0025);
        return float3(c.xy * (0.22 + 0.55 * crease) * k + g.xy * 0.30 * fold, 1.0 - 0.10 * crease * k - 0.07 * fold);
    }
    if (kind == 5u) { // vinyl: leather's look pressed into a skin, finer, shallower and the same all over
        const float4 c = StuffCells(p / 0.0013 + (StuffNoise(p / 0.005) - 0.5) * 0.8, 0.9);
        const float k = saturate(1.4 - pixel / 0.0008);
        return float3(c.xy * 0.34 * k, 1.0 - 0.05 * smoothstep(0.26, 0.0, c.z) * k);
    }
    if (kind == 2u) { // woven cloth: a thread over, a thread under
        const float2 q = p / 0.0014, b = floor(q), f = q - b - 0.5;
        const bool over = (int(b.x) + int(b.y)) & 1;
        const float k = saturate(1.4 - pixel / 0.0006);
        const float2 lean = over ? float2(f.x * 1.5, f.y * 0.5) : float2(f.x * 0.5, f.y * 1.5);
        const float edge = over ? abs(f.x) : abs(f.y);
        const float thread = StuffHash2(over ? float2(b.x, 7.0) : float2(9.0, b.y)).x;
        // (and what is seen from the seat: threads lighter and darker, a few together, and the twill's slanted ribs)
        const float far = saturate(1.6 - pixel / 0.0022), wide = saturate(1.6 - pixel / 0.0040);
        const float yarn = StuffNoise(float2(p.x / 0.0019, p.y / 0.0065)) + StuffNoise(float2(p.x / 0.0065 + 31.0, p.y / 0.0019)) - 1.0;
        const float rib = abs(frac((p.x + p.y) / 0.0046) * 2.0 - 1.0);
        return float3(lean * 0.7 * k + (rib - 0.5) * 0.25 * wide, 1.0 + (0.07 - 0.36 * edge * edge * 2.0) * k + (thread - 0.5) * 0.12 * k + yarn * 0.26 * far + (rib - 0.5) * 0.13 * wide + (StuffNoise(p / 0.05) - 0.5) * 0.05);
    }
    if (kind == 3u) { // moulded plastic: one even colour; what grain it has shows in its shine alone
        const float4 c = StuffCells(p / 0.0011, 0.8);
        const float k = saturate(1.35 - pixel / 0.0006);
        return float3(c.xy * 0.20 * k, 1.0 - 0.02 * smoothstep(0.28, 0.0, c.z) * k);
    }
    if (kind == 4u) { // carpet: tufts leaning all ways
        const float4 c = StuffCells(p / 0.0030, 0.95);
        const float k = saturate(1.35 - pixel / 0.0013);
        const float a = c.w * 6.2832;
        return float3((c.xy * 0.8 + float2(cos(a), sin(a)) * 0.38) * k, 1.0 + ((c.w - 0.5) * 0.42 - 0.40 * smoothstep(0.32, 0.0, c.z)) * k + (StuffNoise(p / 0.035) - 0.5) * 0.16);
    }
    if (kind == 6u) { // suede: a short nap, brushed this way and that
        const float k = saturate(1.35 - pixel / 0.0008);
        const float a = StuffNoise(p / 0.0011), b = StuffNoise(p / 0.0011 + 37.0);
        return float3((float2(a, b) - 0.5) * 0.7 * k, 1.0 + (a - 0.5) * 0.16 * k + (StuffNoise(p / 0.011) - 0.5) * 0.08);
    }
    if (kind == 7u) { // a roof's lining: a flat fine knit
        const float2 q = p / 0.0015, f = q - floor(q) - 0.5;
        const float k = saturate(1.35 - pixel / 0.0007);
        return float3(f * 0.45 * k, 1.0 + (0.05 - 0.30 * dot(f, f)) * k + (StuffNoise(p / 0.03) - 0.5) * 0.05);
    }
    return float3(0.0, 0.0, 1.0);
}
// How rough each is, and how much of the light it is given comes back as shine (cloth, carpet: none, but a soft edge of light)
static const float2 kStuffShine[10] = { float2(1, 0), float2(0.42, 1.0), float2(1, 0), float2(0.50, 0.85), float2(1, 0), float2(0.56, 0.70), float2(1, 0), float2(1, 0), float2(0.16, 1.0), float2(0.2, 1.0) };
// The windscreen and the windows, seen from inside (dash.inl PanePictures; metres, the car's space: x right, y up, the front at
// -z). What there is to see of clear glass is faint: the top of the dashboard mirrored low in the windscreen, with the sun's
// patches on it, a little of the far side's sky in a side window, a haze of fine dust when the sun stands ahead, a trace of
// green. Comes back as a colour to lay over the picture and how much of it. the picture: that top from above
float4 PaneLight(P i, float2 px) {
    const float3 way = float3(i.dk.w, abs(i.dk.w), i.dk.w); // (the piece's units to metres, turned as the car is)
    const float3 p = i.dp * way, eye = i.de.xyz * way, to = normalize(p - eye), turn = sign(way);
    float3 n = i.dn * turn;
    n = dot(n, n) > 0.01 ? normalize(n) : normalize(cross(ddx(p), ddy(p)) + 1e-12);
    if (dot(n, to) > 0.0) n = -n;
    const float3 sun = normalize(i.ds * turn);
    const float much = i.c.a * 6.4; // (1; the tests' more)
    const float c = saturate(-dot(n, to)), once = 0.04 + 0.96 * pow(1.0 - c, 5.0), back = min(2.0 * once / (1.0 + once), 0.45);
    const float3 r = reflect(to, n);
    const float bright = i.c.g, deck = i.c.r;
    float3 light = 0.0;
    // the dashboard's top, where the way back down meets it
    [branch] if (r.y < -0.02) {
        const float along = max(p.y - i.dk.x, 0.0) / -r.y;
        const float3 at = p + r * along;
        const float2 q = float2(at.x / 1.6 + 0.5, (at.z - i.dk.z) / max(i.dk.y - i.dk.z, 0.05)), edge = smoothstep(0.0, 0.06, q) * smoothstep(1.0, 0.94, q);
        const float on = edge.x * edge.y * smoothstep(1.8, 1.0, along);
        // (that place in the sun's map from this one's: cabin_sun.inl's ways across it, and 3 cm up from it)
        const float3 own = tex.SampleLevel(sampL, saturate(q), 0).rgb;
        float3 lit = own * deck;
        [branch] if (dot(i.sc.rgb, 1.0) > 0.001 && on > 0.01) {
            const float3 a = normalize(float3(sun.z, 0.0, -sun.x) + 1e-6), b = cross(sun, a), d = at + sun * 0.03 - p;
            const float3 there = i.sm.xyz + float3(dot(a, d) / 3.0, dot(b, d) / 3.0, -dot(sun, d) / 4.0);
            float in_ = 0.0;
            [unroll] for (int k = 0; k < 4; k++) in_ += SunIn(there + float3(k & 1 ? 0.0045 : -0.0045, k & 2 ? 0.0045 : -0.0045, 0.0), asuint(i.sc.w)) * 0.25; // (soft: 3 cm)
            lit += own * i.sc.rgb * (1.65 * saturate(sun.y + 0.15) * in_);
        }
        light += lit * 3.0 / (1.0 + 12.0 * max(lit.r, max(lit.g, lit.b))) * on; // (and past its edge the dark of the footwell and the driver)
    }
    light += bright * float3(0.30, 0.34, 0.38) * smoothstep(0.55, 0.95, abs(r.x)) * smoothstep(-0.12, 0.25, r.y) * 1.6; // (a side window: the one across)
    light *= back * 0.58;
    // fine dust and the wipers' film: the sun behind it lights them
    [branch] if (dot(i.sc.rgb, 1.0) > 0.001) {
        const float ahead = saturate(dot(to, sun));
        const float2 on = p.xy + p.zz * float2(0.0, 0.6);
        const float dust = 0.70 + 0.35 * StuffNoise(on / 0.045) + 0.25 * (StuffNoise(on / 0.007) - 0.5);
        light += i.sc.rgb * (dust * (0.022 * pow(ahead, 4.0) + 0.060 * pow(ahead, 24.0)));
    }
    light += bright * float3(0.0012, 0.0040, 0.0032);
    // (not over what the same piece has low down: lamps and their glass)
    const float here = smoothstep(eye.y - 0.52, eye.y - 0.42, p.y) * much;
    light = min(light * here, 0.45);
    // (a few levels over much of the picture: a fine grain where 8 bits would show steps)
    light += (frac(52.9829189 * frac(dot(floor(px), float2(0.06711056, 0.00583715)))) - 0.5) / 255.0 * saturate(here * 4.0);
    const float veil = max(0.030 * min(here, 2.0), max(light.r, max(light.g, light.b)) * 1.02);
    return veil > 0.002 ? float4(saturate(light / veil), veil) : 0.0;
}
// What the way r leads to in a cabin: the sky through the windscreen, less of it through the side windows, else the dark
float WindowsIn(float3 r, float3 key, float rough) {
    const float front = smoothstep(0.62 - 0.95 * rough, 0.92 + 0.10 * rough, dot(r, key));
    const float side = smoothstep(0.55 - 0.60 * rough, 0.95, abs(r.x)) * smoothstep(-0.10 - 0.5 * rough, 0.30, r.y) * 0.55;
    return min(front + side, 1.0);
}
#endif
#endif

// What shines of a lit lamp's picture (gs.cpp, LampLight): the housing about the lens is in it too, a fifth as bright (a grey square
// round the MX-5's at night), and a strip of a red car's paint: no red light looks ahead
float LampKeeps(float3 t, float f) {
    const float most = max(t.r, max(t.g, t.b)), least = min(t.r, min(t.g, t.b)), bright = smoothstep(0.25, 0.55, most);
    if (f > -2.5) return t.r > 2.5 * max(t.g, t.b) ? 0.0 : bright;
    return max(bright, smoothstep(0.35, 0.6, (most - least) / max(most, 0.004))); // (a tail lamp's dark red is light too)
}
// SV_Target1: the alpha byte as the GS writes it (Target::ab), beside the target's own alpha (0x80 = 1.0 at most)
PO ps(P i) {
#ifdef QUICK
    // (quick_shading: GT4's own shapes, with the GPU's filter for the GS's. The places in the texture are the GS's sixteenths of
    // a texel, so the weights are the GS's too; its rounding down at each of three steps is one here: a level or two at most
    // between them. For graphics that ps, exact, is too much for: a third of its instructions, one read of the texture for four)
    const float3 qc = floor(i.c.rgb * 255.0 + 0.01);
    const float qa = floor(i.c.a * 128.0 + 0.5);
    float3 v = qc;      // (bytes)
    float ga = i.c.a * 128.0; // (GS units)
    if (i.t.w > 0.5) {
#ifdef TARGET
#ifdef NATIVE
        const float2 qst = i.t.xy;
#else
        const float2 qst = i.t.xy / i.t.z;
#endif
        const float2 qat = clamp(qst, m9.xy, m9.zw); // (m9: what CLAMP leaves of it)
        float4 t = FbAlpha(tex.SampleLevel(sampL, qat, 0), m6.z > 1.5 ? abi.SampleLevel(sampL, qat, 0).r : 0.0);
#else
#ifdef NATIVE
        const float2 qt = i.t.xy * m1.xy;
#else
        const float2 qt = i.t.xy / i.t.z * m1.xy;
#endif
#ifdef FILTERED
        const float2 qat = floor(qt * 16.0 + (1.0 / 64.0 - 8.0)) / 16.0 + 0.5;
#else
        #ifdef NATIVE
        const float qw = i.t.z;
#else
        const float qw = 1.0 / max(abs(i.t.z), 1e-30);
#endif
        const float lod = m5.z > 0.5 ? m5.w : log2(max(abs(qw), 1e-30)) * exp2(m0.w) + m5.w;
        const float2 qat = (lod <= 0.0 ? m5.x : m5.y) > 0.5 ? floor(qt * 16.0 + (1.0 / 64.0 - 8.0)) / 16.0 + 0.5 : floor(qt + 1.0 / 64.0) + 0.5;
#endif
        // (frac: the sampler keeps fewer bits of a place many repeats off)
        float4 t = tex.SampleLevel(sampQ, frac(clamp(qat, m9.xy, m9.zw) / m1.xy), 0);
#endif
        if (mode.w > 0.5) t.a = mode.w - 1.0;
        const float3 tc = floor(t.rgb * 255.0 + 0.05);
        const float ta = t.a * 128.0;
        v = mode.x > 0.5 && mode.x < 1.5 ? tc : floor(tc * qc / 128.0) + (mode.x > 1.5 ? i.c.a * 128.0 : 0.0);
        if (mode.y > 0.5)
            ga = mode.x < 0.5 ? floor(floor(ta + 0.5) * qa / 128.0) : mode.x > 1.5 && mode.x < 2.5 ? ta + i.c.a * 128.0 : ta;
        v = min(v, 255.0);
        if (i.f < -1.5) v = floor(v * LampKeeps(t.rgb, i.f));
    }
#ifndef NOTEST
    const float a8 = floor(min(ga, 255.0) + 0.5), d8 = a8 - pad.y;
    const bool ok = pad.x < 0.5 ? false : pad.x < 1.5 ? true : pad.x < 2.5 ? d8 < 0.0 : pad.x < 3.5 ? d8 <= 0.0 : pad.x < 4.5 ? d8 == 0.0 : pad.x < 5.5 ? d8 >= 0.0 : pad.x < 6.5 ? d8 > 0.0 : d8 != 0.0;
    if (ok == (mode.z > 0.5)) discard;
#endif
    const uint fc = uint(m7.z);
    const float3 fog = float3(fc & 255u, (fc >> 8) & 255u, fc >> 16);
    v = floor((v - fog) * (i.f < 0.0 ? 256.0 : floor(i.f * 255.0 + 0.5)) / 256.0) + fog;
    PO qo;
    qo.c = float4(v / 255.0, mode.y > 0.5 ? saturate(ga / 128.0) : i.c.a);
    if (m7.w < -0.5) { // (the blend's rounding a floor: below)
        const float C = m7.w > -1.5 ? saturate(qo.c.a) : min((-m7.w - 2.0) / 128.0, 1.0);
        if (C > 0.0 && C < 1.0) qo.c.rgb = saturate(qo.c.rgb - (127.0 / 256.0) / (255.0 * C));
    }
    qo.a = clamp(floor(ga + 0.5), 0.0, 255.0) / 255.0;
    return qo;
#elif defined(LEAN)
    // A render target drawn over the screen by sprites, filtered, no larger than it is (one sample does): the passes over a
    // whole race picture. What is below for such a draw and nothing else (MODULATE, no fog, no alpha test): a few
    // instructions where the rest, though it was skipped, took several times as long.
    uint lw, lh;
    tex.GetDimensions(lw, lh);
    const float2 ldim = float2(lw, lh), lper = ldim / m6.xy;
    const uint lu = uint(m3.z) & 3, lv = uint(m3.z) >> 2;
    float2 lmin = 0, lmax = m6.xy;
    if (lu == 1) lmax.x = min(lmax.x, m1.x);
    if (lu == 2) lmin.x = m4.x, lmax.x = min(lmax.x, m4.y + 1.0);
    if (lv == 1) lmax.y = min(lmax.y, m1.y);
    if (lv == 2) lmin.y = m4.z, lmax.y = min(lmax.y, m4.w + 1.0);
    lmin = ceil(lmin * lper - 0.01) + 0.5, lmax = max(floor(lmax * lper + 0.01) - 0.5, lmin);
    float4 lt = tex.SampleLevel(sampL, clamp(i.t.xy / i.t.z * ldim, lmin, lmax) / ldim, 0);
    if (mode.w > 0.5) lt.a = mode.w - 1.0;
    const float3 lc = floor(floor(i.c.rgb * 255.0 + 0.01) + 0.5);
    PO lo;
    lo.c.rgb = min(floor(floor(lt.rgb * 255.0 + 0.5) * lc / 128.0), 255.0);
#ifdef GLARE
    const float4 ld = DST_AT(i.p.xy);
    const uint lcode = uint(m7.w) - 1u;
    if (lcode & (1u << 18)) {
        // The shine is a few levels at most over much of the road, and it follows the eye: rounded to whole levels (its own
        // target, the halving, the scene's alpha, each colour at another place) its fall-off became faint tinted
        // patches with edges that slid over the road as the view turned. Here it is kept in fractions to the end, its
        // target's own steps softened, and what an 8 bit picture cannot hold spread as a fine grain. A pixel with no
        // shine comes out as below, to the bit.
        const float2 lt1 = lper * 1.5;
        const float2 lat = i.t.xy / i.t.z * ldim;
        float3 shine = lt.rgb * 2.0;
        [unroll] for (uint n = 0; n < 4; n++)
            shine += tex.SampleLevel(sampL, clamp(lat + lt1 * float2(n & 1 ? 1.0 : -1.0, n & 2 ? 1.0 : -1.0), lmin, lmax) / ldim, 0).rgb;
        shine *= 255.0 / 6.0 * lc / 128.0 * ld.a;
        const float3 was = floor(ld.rgb * 255.0 + 0.5);
        float3 by = float((lcode >> 9) & 255u) / 128.0;
        float3 v = floor(was * by);
#ifdef CURVED
        const uint sby = uint(m2.z);
        const float3 sc = float3(sby & 255u, (sby >> 8) & 255u, sby >> 16) / 128.0;
        v = floor(v * sc), by *= sc;
#endif
        v = min(v + shine * by, 255.0);
#ifdef CURVED
        const uint3 k0 = uint3(v), k1 = min(k0 + 1u, 255u);
        v = lerp(float3(pal.Load(int3(k0.r, 0, 0)).r, pal.Load(int3(k0.g, 0, 0)).g, pal.Load(int3(k0.b, 0, 0)).b),
                 float3(pal.Load(int3(k1.r, 0, 0)).r, pal.Load(int3(k1.g, 0, 0)).g, pal.Load(int3(k1.b, 0, 0)).b), v - float3(k0)) * 255.0;
#endif
        const float grain = frac(52.9829189 * frac(dot(floor(i.p.xy), float2(0.06711056, 0.00583715))));
        lo.c.rgb = min(floor(v + 1.0 / 128.0 + grain * (126.0 / 128.0)), 255.0) / 255.0;
        lo.c.a = min(m2.x / 128.0, 1.0);
        lo.a = clamp(floor(m2.x + 0.5), 0.0, 255.0) / 255.0;
        return lo;
    }
    lo.c.rgb = min(floor(lo.c.rgb * ld.a + floor(ld.rgb * 255.0 + 0.5) + 0.5), 255.0);
    lo.c.rgb = floor(lo.c.rgb * float((lcode >> 9) & 255u) / 128.0);
#ifdef CURVED
    const uint lby = uint(m2.z);
    lo.c.rgb = min(floor(lo.c.rgb * float3(lby & 255u, (lby >> 8) & 255u, lby >> 16) / 128.0), 255.0);
#endif
    lo.c.a = min(m2.x / 128.0, 1.0);
    lo.a = clamp(floor(m2.x + 0.5), 0.0, 255.0) / 255.0;
#else
    const float la = mode.y > 0.5 ? floor(floor(lt.a * 128.0 + 0.5) * floor(i.c.a * 128.0 + 0.5) / 128.0) / 128.0 : i.c.a;
    lo.c.a = mode.y > 0.5 ? saturate(la) : i.c.a;
    lo.a = clamp(floor(la * 128.0 + 0.5), 0.0, 255.0) / 255.0;
#endif
#ifdef CURVED
    const uint3 lk = uint3(lo.c.rgb);
    lo.c.rgb = float3(pal.Load(int3(lk.r, 0, 0)).r, pal.Load(int3(lk.g, 0, 0)).g, pal.Load(int3(lk.b, 0, 0)).b);
#else
    lo.c.rgb /= 255.0;
#endif
    return lo;
#else

#ifdef NATIVE
    const float gsq = 1.0 / i.t.z; // (S, T, w, each in perspective)
#endif
#ifdef SUNNY
    float3 sheen = 0.0; // (what is reflected: over the picture's colours, below)
    const bool pane = i.de.w > 9.5;
    [branch] if (pane) i.c = PaneLight(i, i.p.xy), i.sm.w = 0.0, i.t.w = 0.0; // (its picture is the light in it, not on it)
    else if (i.de.w > 0.5) {
        const uint kind = uint(i.de.w + 0.5);
        const float open = clamp(length(i.dn), 0.05, 1.1);
        const float3 n = i.dn / max(length(i.dn), 1e-5), to = i.de.xyz - i.dp, v = normalize(to);
        const float bright = length(i.dk.xyz);
        const float3 key = i.dk.xyz / max(bright, 1e-4);
        float3 m = n;
        if (kind < 8u) {
            // (from the two sides it faces most, each as it would lie flat there)
            const float pixel = max(length(ddx(i.dp)), length(ddy(i.dp)));
            float3 w = pow(abs(n), 6.0);
            w /= w.x + w.y + w.z;
            w = saturate(w * 1.25 - 0.125), w /= w.x + w.y + w.z;
            float3 lean = 0.0;
            float tone = 0.0;
            [branch] if (w.x > 0.0) { const float3 a = StuffAt(kind, i.dp.zy, pixel); lean += float3(0.0, a.y, a.x) * w.x, tone += a.z * w.x; }
            [branch] if (w.y > 0.0) { const float3 a = StuffAt(kind, i.dp.xz, pixel); lean += float3(a.x, 0.0, a.y) * w.y, tone += a.z * w.y; }
            [branch] if (w.z > 0.0) { const float3 a = StuffAt(kind, i.dp.xy, pixel); lean += float3(a.xy, 0.0) * w.z, tone += a.z * w.z; }
            lean -= n * dot(n, lean);
            m = normalize(n + lean * 0.55);
            const float body = kind == 3u || kind == 5u ? 0.22 : 0.55; // (a grain pressed in plastic is seen in its shine)
            i.c.rgb *= tone * (1.0 + body * (dot(m, key) - dot(n, key)));
            i.sm.w = i.sm.w > 0.0 ? max(i.sm.w + (dot(m, i.ds) - dot(n, i.ds)) * 1.45 * body, 0.0) * tone : 0.0;
        }
        // the light of the windscreen and the windows in it: more of it the flatter it is looked along
        const float gloss = i.dk.w, facing = saturate(dot(m, v)), graze = pow(1.0 - facing, 5.0);
        const float3 r = reflect(-v, m);
        const float rough = kStuffShine[min(kind, 9u)].x, give = kStuffShine[min(kind, 9u)].y;
        if (kind >= 9u) { // (metal: what it reflects is most of what it shows)
            // (down in the footwell there is no sky to see: foot plates shone like white paper)
            const float sky = dot(r, key), high = smoothstep(0.12, 0.55, i.dp.y);
            const float seen = lerp(0.42, lerp(0.85, 1.55, high), smoothstep(-0.35, 0.75, sky)) + 0.8 * high * smoothstep(0.86, 0.97, sky);
            i.c.rgb *= lerp(1.0, seen, saturate(gloss * 0.12));
            i.sm.w *= 0.38; // (the sun on it goes off one way, not all ways as from paint: trim was white card in the sun)
        } else if (give > 0.0) {
            const float back = 0.04 + (max(1.0 - rough, 0.04) - 0.04) * graze;
            sheen = float3(0.93, 0.97, 1.0) * (bright * open * open * WindowsIn(r, key, rough) * back * give * saturate(gloss * 0.4) * 1.15);
        } else // (cloth: its loose fibres catch the light at the edge of what is seen)
            i.c.rgb *= 1.0 + 0.45 * pow(1.0 - facing, 3.0) * open;
        [branch] if (i.sm.w > 0.004 && gloss > 0.3 && (give > 0.0 || kind >= 9u)) {
            const float nh = saturate(dot(m, normalize(i.ds + v)));
            const float a2 = pow(rough, 4.0), d = nh * nh * (a2 - 1.0) + 1.0;
            const float spot = kind >= 9u ? pow(nh, 120.0) * gloss * 0.14 : (a2 / d) * (a2 / d) * lerp(0.30, 0.075, saturate((rough - 0.16) / 0.34)) * give * saturate(gloss * 0.4);
            sheen += i.sc.rgb * (SunIn(i.sm.xyz, asuint(i.sc.w)) * spot);
        }
    }
    [branch] if (i.sm.w > 0.004) {
        const float3 lit = i.c.rgb + i.sc.rgb * (i.sm.w * SunIn(i.sm.xyz, asuint(i.sc.w)));
        const float most = max(lit.r, max(lit.g, lit.b)); // (the brightest: rounded off, its colour kept)
        i.c.rgb = most > 0.45 ? lit * ((0.45 + 0.43 * (1.0 - exp((0.45 - most) / 0.43))) / most) : lit;
    }
#endif
    // TEST.DATE (m6.w: 1 + DATM): only pixels whose alpha bit 7 is DATM are drawn. The target holds
    // alpha 0x80 as 1.0 and nothing above it, so bit 7 is set exactly where it is 1.0.
    if (IS_DATE) {
        // (m6.w 3 and up: the copy is of the target's alpha bytes instead, in red: a quarter of the data, and the
        // colours stay as the GPU has them compressed)
        const float4 was = DST_AT(i.p.xy);
        if (m6.w > 2.5 ? (was.r > 127.5 / 255.0) != (m6.w > 3.5) : (was.a > 254.5 / 255.0) != (m6.w > 1.5)) discard;
    }
    float4 c = i.c;
    // the GS steps colours across a primitive in fixed point and keeps the integer part (a float
    // interpolation written to an 8-bit target rounds instead: gouraud skies came out a level brighter)
    precise float3 stepped = floor(c.rgb * 255.0 + 0.01) / 255.0;
    c.rgb = stepped;
    float ga = c.a * 128.0; // alpha in GS units (0x80 = 1.0), for the alpha test
    float af = c.a;
#ifdef LIVERY
    float liveryAlpha = 1.0; // (and how solid)
    float insideCut = -1.0; // (the car the eye is in: how solid the picture is about here, -1 as GT4 has it)
    float liveryTex = 1.0; // (the texture's brightness here, for the livery: its baked shadows and gaps; 1 untextured)
#endif
    if (i.t.w > 0.5) {
        g_page = uint(i.t.w + 0.5) - 1u;
#ifdef NATIVE
        precise float2 uv = i.t.xy;
#else
        const float gsq = i.t.z;
        precise float2 uv = i.t.xy / i.t.z;
#endif
        // GS addressing samples at the GS pixel's own position: with more than one target row per
        // GS line, a target row's centre is a fraction of a line off it, which a minifying
        // sprite (the colour-LUT tiles read every 4th row) turns into the wrong texel
        float2 duvx = ddx(uv), duvy = ddy(uv);
        g_dx = duvx, g_dy = duvy, g_cut = i.t.zw;
        if (IS_MEM) {
            // both target rows of a GS line take the line's own sample point: its centre, where the
            // geometry (moved by the field offset m3.w) puts it
            float2 p0 = floor(i.p.xy / m3.xy + 1.0 / 1024.0) * m3.xy + 0.5; // the GS line's first target row
            g_sub = int2(i.p.xy - p0);
            float2 g = m7.y > 0.5 ? p0 / m3.xy : float2(p0.x / m3.x - 0.5, p0.y / m3.y - 0.5 - m3.w);
            float2 dh = (floor(g + 0.5 - 1.0 / 64.0) - g) * m3.xy + (p0 - i.p.xy);
            if (m3.x > 1.5 || m7.y > 0.5) uv += duvx * dh.x;
            uv += duvy * dh.y;
        }
#ifdef SHARP
#ifdef NATIVE
        g_box = i.box;
#else
        g_box = 0u; // (a triangle: no strip known)
#endif
#endif
        float4 t = Sampled(uv, gsq);
        if (mode.w > 0.5) t.a = mode.w - 1.0;
#ifdef NATIVE
        [branch] if (m10.w < -0.5 && m10.w > -1.5) { // (a car's reflection: what a ray found there, rt_reflect.inl)
            const float4 found = pal.Load(int3(i.p.xy, 0));
            t.rgb = t.rgb * (1.0 - found.a) + found.rgb;
        }
#endif
#ifdef LIVERY
        // The car the eye is in: its window frames, mirrors and wheel are cut out of small pictures whose points are solid
        // or clear, nothing between: steps as large as a finger from the driver's seat. How solid it is about this point,
        // seen a little out of focus, and cut where that is half: a smooth edge
        const bool glass = i.mp.w > 15.5 && i.mp.w < 16.5 && i.k2.w > 0.5; // (a frame drawn with its tinted glass, blended: out of focus alone)
        if (i.mp.w > 15.5 && (glass || (pad.x > 4.5 && pad.x < 6.5)) && m6.z > -0.5 && !IS_TARGET) {
            const float aref = pad.y + (pad.x > 5.5 ? 1.0 : 0.0); // (at least this much: GT4's test is "more than")
            const uint wms = uint(m3.z) & 3, wmt = uint(m3.z) >> 2;
            const int4 cut = int4(wms == 2 ? int2(m4.xy) : int2(0, m1.x - 1.0), wmt == 2 ? int2(m4.zw) : int2(0, m1.y - 1.0)); // (CLAMP's: the places read stay in it)
            const int2 turn = int2(wms == 0 ? int(m1.x) - 1 : -1, wmt == 0 ? int(m1.y) - 1 : -1);
            const float2 at = uv * m1.xy - 0.5, base = floor(at), w = at - base;
            float sum = 0.0, all = 0.0;
            [loop] for (int n = 0; n < 36; n++) {
                const int2 o = int2(n % 6, n / 6) - 2;
                const float2 d = float2(o) - w;
                const float g = exp(-dot(d, d) / (2.0 * 1.25 * 1.25)), ta = CutAlpha(int2(base) + o, turn, cut, glass, aref);
                sum += g * ta, all += g;
            }
            // Near an edge: a slope of one point in ten is a wave of steps ten points long, more than that evens out. The edge's
            // way from a wider look, then how solid it is along it, ten points to each side
            [branch] if (sum > 0.002 * all && sum < 0.998 * all) {
                float2 grad = 0.0;
                [loop] for (int m = 0; m < 100; m++) {
                    const int2 o = int2(m % 10, m / 10) - 4;
                    const float2 d = float2(o) - w;
                    const float near_ = saturate(1.0 - dot(d, d) / 20.25); // (none left at the window's rim: cut off there, it jumped from point to point)
                    grad += d * (near_ * near_ * CutAlpha(int2(base) + o, turn, cut, glass, aref));
                }
                const float strong = length(grad);
                [branch] if (strong > 5.0) { // (a straight edge's is about 14; a corner's or a thin bar's less: those stay as they are)
                    const float2 along = float2(-grad.y, grad.x) / strong;
                    float line_ = 0.0, weights = 0.0;
                    [loop] for (int k = 0; k < 84; k++) { // (21 places, the four points about each)
                        const float far_ = float(k / 4 - 10);
                        const float2 p = at + along * far_, pb = floor(p), pw = p - pb;
                        const int2 o = int2(k & 1, (k >> 1) & 1);
                        const float g = exp(-far_ * far_ / (2.0 * 5.0 * 5.0)) * (o.x ? pw.x : 1.0 - pw.x) * (o.y ? pw.y : 1.0 - pw.y);
                        line_ += g * CutAlpha(int2(pb) + o, turn, cut, glass, aref), weights += g;
                    }
                    sum = lerp(sum / all, line_ / weights, smoothstep(5.0, 10.0, strong)) * all;
                }
            }
            if (glass) t.a = sum / all, t.a *= lerp(0.25, 1.0, smoothstep(0.80, 0.97, t.a)); // (GT4 tints it against looking in: nearly clear from inside)
            else insideCut = sum / all;
            if (!glass && insideCut < 0.999) t.rgb *= saturate(t.a); // (what lies under the clear part is a marker colour)
        }
        liveryAlpha = t.a;
        liveryTex = max(t.r, max(t.g, t.b)); // (its strongest colour: a red or blue logo is not a shadow, GT4's are dark in all three)
#endif
        // GS texture functions (TEX0.TFX), alpha from the texture only with TEX0.TCC (mode.y)
        float3 rgb; float a;
        // colours: vertex 0x80 is 0.5 here, so x2 makes it 1.0; alphas (texture and vertex) are
        // already 0x80 = 1.0
        // the GS's integer arithmetic: (T * C) >> 7 on bytes, so vertex 0x80 leaves a texel as it is
        // (a float T * C * 2 made it 256/255 of itself, rounded to nearest: race pictures were a
        // few levels brighter than PCSX2's once through the colour curve)
        const float3 mod = floor(floor(t.rgb * 255.0 + 0.5) * floor(c.rgb * 255.0 + 0.5) / 128.0) / 255.0;
        const float amod = floor(floor(t.a * 128.0 + 0.5) * floor(c.a * 128.0 + 0.5) / 128.0); // (Ta * Ca) >> 7, GS units
        if (mode.x < 0.5)      { rgb = mod;                     a = amod / 128.0; }    // MODULATE
        else if (mode.x < 1.5) { rgb = t.rgb;                   a = t.a; }             // DECAL
        else if (mode.x < 2.5) { rgb = mod + c.a * (128.0 / 255.0); a = t.a + c.a; } // HIGHLIGHT
        else                   { rgb = mod + c.a * (128.0 / 255.0); a = t.a; } // HIGHLIGHT2
        if (mode.y > 0.5) {
            if (mode.x < 0.5)      ga = amod;
            else if (mode.x < 2.5 && mode.x > 1.5) ga = t.a * 128.0 + c.a * 128.0;
            else                   ga = t.a * 128.0;
        }
        af = mode.y > 0.5 ? a : c.a;
        c = float4(saturate(rgb), mode.y > 0.5 ? saturate(a) : c.a);
        if (i.f < -1.5) c.rgb *= LampKeeps(t.rgb, i.f);
#ifdef SUNNY
        if (i.de.w > 0.5) c.rgb = rgb; // (rounded off below)
#endif
    }
#ifdef SUNNY
    c.rgb += min(sheen, 0.5);
    [branch] if (i.de.w > 0.5 && !pane) { // (a pale trim in the sun: rounded off below white, so that its shape is still seen)
        const float top = max(c.r, max(c.g, c.b));
        c.rgb *= top > 0.70 ? (0.70 + 0.25 * (1.0 - exp((0.70 - top) / 0.25))) / top : 1.0;
    }
    c.rgb = saturate(c.rgb);
#endif
#ifdef LIVERY
    // the livery's decals (livery.h): projected from the sides, top or ends of the car body's box onto its paint
    const float body = i.mp.w > 15.5 ? i.mp.w - 16.0 : i.mp.w;
    if (i.mp.w > 15.5 && body < 0.5 && i.k0.w >= 0.0) {
        // the cabin (GT4_CABIN_LIGHT=1): GT4 draws it black, to be seen through glass from outside. A little of the daylight in it, from
        // above and ahead, so that a dashboard, a door and a pillar have a shape
        const float3 to = normalize(i.k1.xyz - i.mp.xyz);
        float3 n = normalize(i.k1.w > 0.5 && dot(i.mn.xyz, i.mn.xyz) > 0.01 ? i.mn.xyz : cross(ddx(i.mp.xyz), ddy(i.mp.xyz)) + 1e-12);
        if (dot(n, to) < 0.0) n = -n;
        const float day = 0.15 + 0.85 * i.k0.w;
        const float lit = 0.020 + 0.055 * saturate(n.y) * saturate(0.4 - i.mp.z * i.k2.x * 0.6) + 0.018 * saturate(-n.z * i.k2.x) + 0.016 * abs(n.x);
        c.rgb += max(lit * day - max(c.r, max(c.g, c.b)), 0.0) * saturate(c.a) * float3(0.97, 1.0, 1.04); // (what has a colour of its own keeps it)
    }
    if (i.mp.w > 15.5 && body < 0.5 && i.k0.x > 0.0) {
        // The pillars GT4 has in black among the windows (cut out, or printed on the glass; a car with a cabin of ours): lined as the cabin is,
        // in its light. Not what lies flat ahead of the windscreen, the wipers, nor low and far ahead, a bonnet's vent, nor what is well outside, a mirror or a wing
        const float3 from = i.mp.xyz - i.k1.xyz;
        const float most = max(c.r, max(c.g, c.b)), dark = smoothstep(0.15, 0.11, most) * smoothstep(0.045, 0.03, most - min(c.r, min(c.g, c.b))); // (black to a neutral dark grey)
        float3 n = normalize(i.k1.w > 0.5 && dot(i.mn.xyz, i.mn.xyz) > 0.01 ? i.mn.xyz : cross(ddx(i.mp.xyz), ddy(i.mp.xyz)) + 1e-12);
        if (dot(n, from) > 0.0) n = -n;
        n.xz *= i.k2.x;
        const float solid = i.k2.w > 0.5 ? smoothstep(0.30, 0.55, liveryAlpha) : 1.0;
        const float at = from.z * i.k2.x, side = max(smoothstep(0.22, 0.38, abs(n.x)), smoothstep(0.50, 0.55, abs(i.mp.x)) * smoothstep(0.60, 0.45, abs(n.y))) * smoothstep(-1.45, -1.30, at); // (a wiper does not face sideways)
        const float is = solid * dark * max(side, smoothstep(-0.45, -0.25, at)) * smoothstep(0.97, 0.90, abs(n.y)) * smoothstep(1.9, 1.7, at) * smoothstep(0.86, 0.82, abs(i.mp.x)) * max(smoothstep(-0.16, -0.08, from.y), smoothstep(-1.0, -0.8, at));
        c.rgb = lerp(c.rgb, saturate(i.k0.xyz * (0.28 + saturate(dot(n, float3(0.18, 0.80, -0.57))) + 0.413 * saturate(dot(n, float3(-0.25, 0.35, 0.90))))), is);
    }
    if (body > 0.5) {
        uint cls = uint(body + 0.5) - 1u;
        // (shine: the texture's alpha, how much of GT4's reflection runs over it; 2 a sticker's sheet, whose alpha is its shape)
        float shine = cls == 0u ? liveryAlpha : 0.0;
        if (cls == 5u) cls = liveryAlpha > 0.98 ? 0u : 2u; // (a body part drawn with the windows: paint where it is solid)
        else if (cls == 6u) cls = 0u, shine = 2.0;         // (a sticker on the paint: the livery goes over it)
        else if (cls == 7u) cls = 0u;                      // (paint whose black is something else's: it stays)
        float3 lc = c.rgb, sheen;
        float cover, gloss;
        // (metallic paint: the directions; without the mesh's normal, the triangle's own)
        const float3 dx = ddx(i.mp.xyz), dy = ddy(i.mp.xyz);
        g_mDx = dx, g_mDy = dy;
        g_mP = i.mp.xyz, g_mPixel = max(length(dx), length(dy));
        g_mV = normalize(i.k1.xyz - i.mp.xyz);
        const bool normals = i.k1.w > 0.5 && dot(i.mn.xyz, i.mn.xyz) > 0.01;
        g_mN = normalize(normals ? i.mn.xyz : cross(dx, dy) + 1e-12);
        if (!normals && dot(g_mN, g_mV) < 0.0) g_mN = -g_mN;
        const float scratched = floor(i.k2.w * 0.5 + 0.01); // (0 none, 1 + whose: scratches.h)
        g_mL = i.k2.w - 2.0 * scratched > 0.5 ? i.k2.xyz : float3(0.0, 1.0, 0.0);
        // With scratches alone there may be no tiles behind the decal table. Skip both
        // the decal count and the class tint flag. A livery number of zero is valid.
        uint2 header = 0;
        [branch] if (i.k0.w >= 0.0) header = meshes.Load2(kLivery);
        bool any = i.k0.w >= 0.0;
        [branch] if (scratched > 0.5) {
            const float worn = ScratchesAt(i.mp.xyz, i.k0, normalize(cross(dx, dy) + 1e-12), cls == 3u ? 0u : cls, uint(scratched + 0.5) - 1u);
            any = any || worn >= 0.01;
        }
        cover = 0.0, gloss = 1.0, sheen = 1.0;
        [branch] if (any && cls == 3u && i.k0.w < 0.0) { // (the reflection of a body with scratches alone: as much less of it as they cover on the whole, not line by line)
            const float much = saturate(pow(g_sWorn.x, 0.75));
            cover = much * 0.5, gloss = 1.0 - 0.45 * much;
        } else if (any)
            LiveryApply(i.mp.xyz, i.k0, header.x, cls, uint(scratched + 0.5), i.c.rgb, i.mn.w, liveryTex, shine, lc, cover, gloss, sheen);
        if (cls == 3u)
            // GT4's reflection layer: less of it over matte vinyl and paint, and not in the colour of the paint under them
            // (GT4 tints some cars' reflections: teal ones turned orange paint yellow)
            c.rgb = lerp(c.rgb, dot(c.rgb, float3(0.299, 0.587, 0.114)) * sheen, cover) * gloss;
        else {
            c.rgb = lc;
            if (cls == 2u) c.a = max(c.a, cover); // (a sticker on glass is not see-through)
        }
        if (header.y != 0u) // GT4_LIVERY_CLASSES=1: what each shape is taken for, tinted (badges magenta)
            c.rgb = lerp(c.rgb, cls == 0u ? float3(0.1, 0.9, 0.1) : cls == 1u ? float3(0.9, 0.1, 0.1) : cls == 2u ? float3(0.1, 0.3, 1.0) : cls == 4u ? float3(1.0, 0.1, 1.0) : float3(1.0, 0.9, 0.1), 0.6);
    }
#endif
    // fog (PRIM.FGE), on the GS's bytes: ((C - FOGCOL) * F >> 8) + FOGCOL, FOGCOL in m7.z
    if (i.f >= 0.0) {
        const uint fc = uint(m7.z);
        const float3 fog = float3(fc & 255u, (fc >> 8) & 255u, (fc >> 16) & 255u);
        const float F = floor(saturate(i.f) * 255.0 + 0.5);
        c.rgb = (floor((floor(c.rgb * 255.0 + 0.5) - fog) * F / 256.0) + fog) / 255.0;
    }
    // Clear-coat paint (PaintCoat; m8.x its strength): GT4 adds a car's reflection (its environment map times the
    // body's alpha) at one strength across the body. A coat's reflection follows Fresnel: a few percent face on,
    // nearly a mirror at a grazing angle. The surface's direction from this pixel's depth (the plane of its 2x2
    // quad), the reflection weighted by Schlick's Fresnel, with a lacquer's contrast (dark reflections deeper,
    // the sky's brighter).
    // (m8.x < 0: GT4_PAINT_SPLIT, only the left half: before and after in one picture)
    if (IS_COAT) {
        const float w = m8.y / max(i.p.z, 1e-9);
        const float2 gs = i.p.xy / m3.xy;
        const float2 ndc = float2(gs.x / m9.z * 2.0 - 1.0, 1.0 - gs.y / m9.w * 2.0);
        const float3 P = float3((ndc.x - m9.x) / m8.z * w, (ndc.y - m9.y) / m8.w * w, w);
        float3 N = cross(ddx(P), ddy(P));
        const float3 V = normalize(-P);
        N = dot(N, N) > 1e-12 ? normalize(N) : V;
        const float cv = abs(dot(N, V));
        const float fres = pow(1.0 - cv, 5.0);
        float3 coat = pow(saturate(c.rgb), 1.35) * 1.45 * lerp(0.9, 2.6, fres);
        if (m10.w > 0.5) {
            // the sun in the coat: a tight highlight (Blinn-Phong, its half vector), stronger at grazing angles
            const float3 H = normalize(m10.xyz + V);
            const float nh = saturate(dot(N, H));
            coat += float3(1.0, 0.96, 0.88) * (pow(nh, 90.0) * 2.5 + pow(nh, 12.0) * 0.12) * (0.6 + fres) * step(0.0, dot(N, m10.xyz));
        }
        c.rgb = lerp(c.rgb, coat, saturate(abs(m8.x)));
    }
#ifndef PLAIN
    // SCANMSK (m10.w -2: even lines not drawn, -3: odd): by lines of the target, not of the GS, so that the shrinking to
    // half the height that follows (the wheel blur) takes one of each at any scale
    if (m10.w < -1.5 && (uint(i.p.y) & 1u) == (m10.w < -2.5 ? 1u : 0u)) discard;
#endif
    // alpha test: pad.x = TEST.ATST, pad.y = TEST.AREF; mode.z = 1 draws the failing pixels instead
    float a8 = floor(min(ga, 255.0) + 0.5);
    bool ok = true;
    if (pad.x < 0.5)      ok = false;
    else if (pad.x < 1.5) ok = true;
    else if (pad.x < 2.5) ok = a8 < pad.y;
    else if (pad.x < 3.5) ok = a8 <= pad.y;
    else if (pad.x < 4.5) ok = a8 == pad.y;
    else if (pad.x < 5.5) ok = a8 >= pad.y;
    else if (pad.x < 6.5) ok = a8 > pad.y;
    else                  ok = a8 != pad.y;
#ifdef LIVERY
    if (insideCut >= 0.0) ok = insideCut >= 0.57; // (over half: a tint drawn as a chequerboard, the Lupos, is glass)
#endif
#ifndef NOTEST // (known to pass: without the discard the GPU drops hidden pixels, and writes depth, before shading)
    if (ok == (mode.z > 0.5)) discard;
#endif
    PO o;
    o.c = c;
    if (OWN_BLEND) { // BlendFloors: the GS blend on bytes, the target's colour from its copy (dstc)
        const uint code = uint(m7.w) - 1u, sel = code & 255u;
        const bool cd = (sel & 3u) == 1u || ((sel >> 2) & 3u) == 1u || ((sel >> 6) & 3u) == 1u || (((sel >> 4) & 3u) == 1u && !(code & 256u));
        const float4 dst = cd ? DST_AT(i.p.xy) : float4(0, 0, 0, 0); // (BlendFromCs: no copy bound)
        const float3 Cs = floor(o.c.rgb * 255.0 + 0.5), Cd = floor(dst.rgb * 255.0 + 0.5);
        const float As = clamp(floor(af * 128.0 + 0.5), 0.0, 255.0), Ad = (code & 256u) ? 128.0 : floor(dst.a * 128.0 + 0.5);
        const float3 A = (sel & 3u) == 0u ? Cs : (sel & 3u) == 1u ? Cd : float3(0, 0, 0);
        const float3 B = ((sel >> 2) & 3u) == 0u ? Cs : ((sel >> 2) & 3u) == 1u ? Cd : float3(0, 0, 0);
        const float C = ((sel >> 4) & 3u) == 0u ? As : ((sel >> 4) & 3u) == 1u ? Ad : float((code >> 9) & 255u);
        const float3 D = ((sel >> 6) & 3u) == 0u ? Cs : ((sel >> 6) & 3u) == 1u ? Cd : float3(0, 0, 0);
        o.c.rgb = clamp(floor((A - B) * C / 128.0) + D, 0.0, 255.0) / 255.0;
        if (code >> 17) { // FoldDarken: this pass as the blend unit rounds it (Cs Ad + Cd), then the one after it, the target
                          // times FIX, floored (its alpha in m2.x)
            o.c.rgb = min(floor(Cs * dst.a + Cd + 0.5), 255.0) / 255.0;
            o.c.rgb = floor(floor(o.c.rgb * 255.0 + 0.5) * float((code >> 9) & 255u) / 128.0) / 255.0;
            o.c.a = min(m2.x / 128.0, 1.0), af = m2.x / 128.0;
#if !defined(PLAIN) || (defined(GLARE) && defined(CURVED))
            if (IS_CURVED && m2.z > 0.5) {
            // FoldScene: what would have been the scene then, through the copy into the display buffer (MODULATE by its
            // colour, m2.z), the curves below after it
            const uint by = uint(m2.z);
            o.c.rgb = min(floor(floor(o.c.rgb * 255.0 + 0.5) * float3(by & 255u, (by >> 8) & 255u, by >> 16) / 128.0), 255.0) / 255.0;
            }
#endif
        }
    }

    if (m7.w < -0.5) { // the blend unit's Cs C + Cd (1 - C), floored as the GS's ((Cs - Cd) C >> 7) + Cd
        // (C: As, or FIX -(m7.w + 2)/128). The blend rounds to nearest; Cs pulled down by just under half a
        // level over C makes that the floor. (A copy of the target would do it exactly, but these runs'
        // triangles overlap: tyre marks, clouds, smoke.)
        const float C = m7.w > -1.5 ? saturate(o.c.a) : min((-m7.w - 2.0) / 128.0, 1.0);
        if (C > 0.0 && C < 1.0)
            o.c.rgb = saturate(o.c.rgb - (127.0 / 256.0) / (255.0 * C));
    }
    if (IS_CURVED) { // each channel through its curve (t1: 256 colours), on the byte the target would have held
        const uint3 k = uint3(floor(saturate(o.c.rgb) * 255.0 + 0.5));
        o.c.rgb = float3(pal.Load(int3(k.r, 0, 0)).r, pal.Load(int3(k.g, 0, 0)).g, pal.Load(int3(k.b, 0, 0)).b);
    }
    o.a = clamp(floor(af * 128.0 + 0.5), 0.0, 255.0) / 255.0;
    return o;
#endif
}
struct BV { float4 p : POSITION; float4 c : COLOR; float4 t : TEXCOORD; };
// A grown Z buffer: the old one's depths (t0), pixel for pixel, by a triangle over the viewport
float4 depthvs(uint id : SV_VertexID) : SV_Position { float2 p = float2((id << 1) & 2, id & 2); return float4(p * float2(2, -2) + float2(-1, 1), 0, 1); }
float depthps(float4 p : SV_Position) : SV_Depth { return tex.Load(int3(p.xy, 0)).r; }
// (the same for another number of lines: RescaleDepth)
float depthscaleps(float4 p : SV_Position, float2 uv : TEXCOORD) : SV_Depth { return tex.SampleLevel(samp, uv, 0).r; }
// A Z buffer read as a texture of its own Z format, drawn into the Z buffer at FBP (ZCopy): the source
// depth (t0) at the sample the UVs point at (m6.xy the texture target's GS size, m3.xy its samples per
// GS pixel), point sampled as the copies are
float zcopyps(P i) : SV_Depth {
    uint w, h;
    tex.GetDimensions(w, h);
    int2 p = int2(floor(i.t.xy / i.t.z * m6.xy * m10.xy)); // (m10.xy: the depths' own samples a GS pixel; their buffer may be taller than the target)
    return tex.Load(int3(clamp(p, int2(0, 0), int2(w, h) - 1), 0)).r;
}
// A readback's GS pixels: each one's first texel (m0.xy the scale, m0.zw the rectangle's corner),
// as FinishReadbacks took them from a copy at the render scale
float4 pickps(float4 p : SV_Position) : SV_Target { return tex.Load(int3(int2(floor(p.xy) * m0.xy + m0.zw + 0.01), 0)); }
// A target drawn again with another number of lines (RescaleTarget): its colours and its alpha bytes
Texture2D<float4> tex1b : register(t1);
struct Two { float4 c : SV_Target0; float a : SV_Target1; };
struct RV { float4 p : SV_Position; float2 uv : TEXCOORD; };
RV rescalevs(uint id : SV_VertexID) { RV o; o.uv = float2((id << 1) & 2, id & 2); o.p = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1); return o; }
Two rescaleps(RV i) { Two o; o.c = tex.SampleLevel(sampL, i.uv, 0); o.a = tex1b.SampleLevel(sampL, i.uv, 0).r; return o; }

// MSAA (MsSeed): a target's colours and alpha bytes into every sample of its multisampled copy
Two msseedps(RV i) { Two o; o.c = tex.Load(int3(i.p.xy, 0)); o.a = tex1b.Load(int3(i.p.xy, 0)).r; return o; }
#ifdef MSDEPTH
// (MsDepthResolve) the nearest of a pixel's sample depths: GS depth grows towards the viewer
Texture2DMS<float> msz : register(t0);
float msdepthps(float4 p : SV_Position) : SV_Depth {
    uint w, h, n;
    msz.GetDimensions(w, h, n);
    float d = 0.0;
    for (uint k = 0; k < n; k++) d = max(d, msz.Load(int2(p.xy), k));
    return d;
}
#endif
// A run of sprites that takes a target's pixels as they are, each to its own place (plainCopy): the colours and the alpha bytes
// (m10.xy: 0, or where a target of another number of samples has them, over its size)
Two copyps(float4 p : SV_Position) {
    Two o;
    [branch] if (m10.x > 0.0) { const float2 uv = p.xy * m10.xy; o.c = tex.SampleLevel(samp, uv, 0); o.a = abi.SampleLevel(samp, uv, 0).r; }
    else { o.c = tex.Load(int3(p.xy, 0)); o.a = abi.Load(int3(p.xy, 0)).r; }
    return o;
}
// A target through the colour curves (CurvePass): t0 what it holds, t1 the 256 colours; m0: the rectangle, in its pixels
float4 curvesps(float4 p : SV_Position) : SV_Target {
    float4 c = tex.Load(int3(p.xy, 0));
    if (p.x > m0.x && p.y > m0.y && p.x < m0.z && p.y < m0.w) {
        const uint3 k = uint3(floor(c.rgb * 255.0 + 0.5));
        c.rgb = float3(pal.Load(int3(k.r, 0, 0)).r, pal.Load(int3(k.g, 0, 0)).g, pal.Load(int3(k.b, 0, 0)).b);
    }
    return c;
}
// Untextured shader-blended sprites (BlendFloors, e.g. GT4's Cd * 0x7F >> 7 darken pass over the whole scene):
// exact same byte arithmetic as ps's OWN_BLEND without the rest of the general shader.
PO darkenps(P i) {
    PO o;
    precise float3 stepped = floor(i.c.rgb * 255.0 + 0.01) / 255.0;
    const float af = i.c.a;
    const uint code = uint(m7.w) - 1u, sel = code & 255u;
    const bool cd = (sel & 3u) == 1u || ((sel >> 2) & 3u) == 1u || ((sel >> 6) & 3u) == 1u || (((sel >> 4) & 3u) == 1u && !(code & 256u));
    const float4 dst = cd ? DST_AT(i.p.xy) : float4(0, 0, 0, 0);
    const float3 Cs = floor(stepped * 255.0 + 0.5), Cd = floor(dst.rgb * 255.0 + 0.5);
    const float As = clamp(floor(af * 128.0 + 0.5), 0.0, 255.0), Ad = (code & 256u) ? 128.0 : floor(dst.a * 128.0 + 0.5);
    const float3 A = (sel & 3u) == 0u ? Cs : (sel & 3u) == 1u ? Cd : float3(0, 0, 0);
    const float3 B = ((sel >> 2) & 3u) == 0u ? Cs : ((sel >> 2) & 3u) == 1u ? Cd : float3(0, 0, 0);
    const float C = ((sel >> 4) & 3u) == 0u ? As : ((sel >> 4) & 3u) == 1u ? Ad : float((code >> 9) & 255u);
    const float3 D = ((sel >> 6) & 3u) == 0u ? Cs : ((sel >> 6) & 3u) == 1u ? Cd : float3(0, 0, 0);
    o.c = float4(clamp(floor((A - B) * C / 128.0) + D, 0.0, 255.0) / 255.0, i.c.a);
    o.a = clamp(floor(af * 128.0 + 0.5), 0.0, 255.0) / 255.0;
    return o;
}
P blitvs(BV i) { P o; o.p = i.p; o.c = i.c; o.t = i.t; return o; }
// The shown rectangle (c: u0, v0, u1, v1) into the window. Point sampling at an uneven ratio drops
// or doubles rows; this blends only across texel edges (sharp bilinear) when it magnifies, and
// averages the samples under each window pixel when it minifies.
float4 blitps(P i) : SV_Target {
    if (i.t.w < 0.5)
        return float4(tex.Sample(samp, i.t.xy).rgb, 1.0);
    float w, h;
    tex.GetDimensions(w, h);
    float2 dim = float2(w, h), p = i.t.xy * dim;
    float2 per = float2(abs(ddx(p.x)), abs(ddy(p.y))); // texels per window pixel
    float2 lo = i.c.xy * dim + 0.5, hi = i.c.zw * dim - 0.5;
    if (per.x <= 1.0 && per.y <= 1.0) {
        float2 k = 1.0 / max(per, 1e-4), c = frac(p) - 0.5, r = 0.5 - 0.5 / k;
        float2 q = floor(p) + (c - clamp(c, -r, r)) * k + 0.5;
        return float4(tex.SampleLevel(sampL, clamp(q, lo, hi) / dim, 0).rgb, 1.0);
    }
    int2 n = int2(clamp(ceil(per - 0.01), 1.0, 4.0));
    float3 acc = 0;
    for (int y = 0; y < n.y; y++)
        for (int x = 0; x < n.x; x++)
            acc += tex.SampleLevel(sampL, clamp(p + ((float2(x, y) + 0.5) / float2(n) - 0.5) * per, lo, hi) / dim, 0).rgb;
    return float4(acc / float(n.x * n.y), 1.0);
}
// UI upscale (UpscaledFor): a decoded texture (t0, m1.xy texels) drawn m0.x times larger, once. Mitchell-Netravali
// over the 4 x 4 texels around (smooth, little ringing), held within the 2 x 2 the GS's bilinear reads. Where a
// texel's 3 x 3 neighbourhood spans a wide range (a glyph's or a shape's edge) the edge is narrowed to about two
// new pixels: one value drives it (alpha where alpha changes most, else luma), and every channel moves by the same
// share of its own range, so colours stay together (channels snapped on their own left specks inside strokes).
// The ranges are interpolated between texels, so outlines follow the art's curves rather than the texel grid;
// gradients (narrow ranges) keep the smooth curve. Straight alpha, as the GS filters. m0.y: tint the result
// (GT4_UI_UPSCALE_TINT, to see what is upscaled).
float4 UpTexel(int2 p) { return tex.Load(int3(clamp(p, int2(0, 0), int2(m1.xy) - 1), 0)); }
float Mitchell(float x) {
    x = abs(x);
    return x < 1.0 ? (7.0 * x * x * x - 12.0 * x * x + 16.0 / 3.0) / 6.0
         : x < 2.0 ? (-7.0 / 3.0 * x * x * x + 12.0 * x * x - 20.0 * x + 32.0 / 3.0) / 6.0 : 0.0;
}
float4 MitchellW(float t) { return float4(Mitchell(t + 1.0), Mitchell(t), Mitchell(1.0 - t), Mitchell(2.0 - t)); }
float Luma(float4 v) { return dot(v.rgb, float3(0.299, 0.587, 0.114)); }
float4 upscaleps(float4 p : SV_Position) : SV_Target {
    const float S = m0.x;
    float2 f = p.xy / S - 0.5;
    int2 i0 = int2(floor(f));
    float2 t = f - float2(i0);
    float4 q[4][4];
    [unroll] for (int y = 0; y < 4; y++)
        [unroll] for (int x = 0; x < 4; x++)
            q[y][x] = UpTexel(i0 + int2(x - 1, y - 1));
    float4 wx = MitchellW(t.x), wy = MitchellW(t.y);
    float4 c = 0;
    [unroll] for (int r = 0; r < 4; r++)
        c += (q[r][0] * wx.x + q[r][1] * wx.y + q[r][2] * wx.z + q[r][3] * wx.w) * wy[r];
    c = clamp(c, min(min(q[1][1], q[1][2]), min(q[2][1], q[2][2])), max(max(q[1][1], q[1][2]), max(q[2][1], q[2][2])));
    float4 mn[2][2], mx[2][2];
    [unroll] for (int cy = 0; cy < 2; cy++)
        [unroll] for (int cx = 0; cx < 2; cx++) {
            float4 a = q[cy][cx], b = q[cy][cx];
            [unroll] for (int dy = 0; dy < 3; dy++)
                [unroll] for (int dx = 0; dx < 3; dx++)
                    a = min(a, q[cy + dy][cx + dx]), b = max(b, q[cy + dy][cx + dx]);
            mn[cy][cx] = a, mx[cy][cx] = b;
        }
    float4 lo = lerp(lerp(mn[0][0], mn[0][1], t.x), lerp(mn[1][0], mn[1][1], t.x), t.y);
    float4 hi = lerp(lerp(mx[0][0], mx[0][1], t.x), lerp(mx[1][0], mx[1][1], t.x), t.y);
    float4 span = hi - lo;
    const float sl = Luma(hi) - Luma(lo);
    const bool byAlpha = span.a >= abs(sl);
    const float ds = byAlpha ? span.a : abs(sl), dc = byAlpha ? c.a - lo.a : Luma(c) - Luma(lo);
    const float u = saturate(dc / max(ds, 1e-4));
    float ts = saturate((u - 0.5) * (S * 0.55) + 0.5);
    ts = ts * ts * (3.0 - 2.0 * ts);
    c = saturate(c + span * ((ts - u) * saturate((ds - 0.12) / 0.25)));
    if (m0.y > 0.5)
        c.rgb = lerp(c.rgb, float3(1.0, 0.0, 1.0), 0.4);
    return c;
}
