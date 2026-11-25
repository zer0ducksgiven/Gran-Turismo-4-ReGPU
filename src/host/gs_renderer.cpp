// GS renderer, first version (docs/ARCHITECTURE.md, "Graphics"; structure after ReGPU's
// renderer.cpp: PSO cache, upload ring per frame, render targets per guest frame buffer).
//
// Each frame's primitives (src/hal/gs.cpp) are drawn on the GPU into a render target per GS
// frame buffer (FRAME.FBP), at render_scale times the GS's own resolution. The buffer the CRT
// shows (DISPFB2.FBP) is then drawn into the window's picture rectangle. Covered so far:
// triangles, strips, fans and sprites; flat and Gouraud colour; PSMCT32/24 textures decoded from
// the GS local memory (modulate/decal); alpha blending (Cs-Cd)*As+Cd; the alpha test with its
// failure modes; a Z buffer per ZBUF.ZBP. Not yet: other blend equations, other texture formats, CLUTs, frame buffer feedback, lines and points.
#include <set>
#include <string>
#include "gs_renderer.h"
#include "hal/kernel.h"

#include <d3d12.h>
#include <d3dcompiler.h>
#include <windows.h>
#include <wrl/client.h>

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include "hal/gs.h"
#include "hal/gs_mem.h"
#include "log.h"
#include "png.h"
#include "precise_sleep.h"
#include "presenter.h"
#include "settings.h"

using Microsoft::WRL::ComPtr;

namespace
{
constexpr UINT kTargetW = 1024, kTargetH = 1024; // GS pixels covered by a frame buffer target
constexpr UINT kMaxVertices = 1 << 20;
constexpr UINT kFrames = 3;
constexpr UINT kSrvs = 4096; // shader-visible descriptors: targets and cached textures
constexpr UINT kConsts = 36; // the shader's cbuffer C, in 32-bit values

struct Vertex
{
    float x, y, z, w; // pixels, w = 1
    float r, g, b, a; // 0..1 (GS 0x80 = 1.0 for modulate, so colours go up to ~2)
    float u, v, q;    // texture coordinates (normalised, divided by q in the shader)
    float textured;
};

const char* kShader = R"(
cbuffer C : register(b0) { float2 scale; float2 pad; float4 mode; float4 m0; float4 m1; float4 m2; float4 m3; float4 m4; float4 m5; float4 m6; };
Texture2D tex : register(t0);
Texture2D pal : register(t1);
Texture2D abi : register(t2); // the alpha bytes (0..255) of the index target and the CLUT target
Texture2D abc : register(t3);
Texture2D dstc : register(t4); // TEST.DATE: the target as it was before the draw (its alpha bit 7)
SamplerState samp : register(s0);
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
float4 MemTexel(uint x, uint y) {
    uint idx;
    if (m0.y > 0.5 && m2.w > 0.5) {
        uint tbw = max(uint(m1.z), 1u);
        uint w = uint(m2.x) + ((y >> 5) * tbw + (x >> 6)) * 2048 + kB32[((y >> 3) & 3) * 8 + ((x >> 3) & 7)] * 64 + kC32[(y & 7) * 8 + (x & 7)];
        uint2 p = WordPixel(w, uint(m1.w));
        idx = min(uint(abi.Load(int3(p.x * uint(m3.x), p.y * uint(m3.y), 0)).r * 255.0 + 0.5), 255u);
    } else if (m0.y > 0.5) {
        uint tbw = uint(m1.z), ppr = tbw >= 2 ? tbw / 2 : 1;
        uint a = uint(m2.x) * 4 + (((y >> 6) * ppr + (x >> 7)) * 2048 + kB32[((y >> 4) & 3) * 8 + ((x >> 4) & 7)] * 64) * 4 + kC8[(y & 15) * 16 + (x & 15)];
        uint2 p = WordPixel(a >> 2, uint(m1.w));
        float4 c = tex.Load(int3(p.x * uint(m3.x), p.y * uint(m3.y), 0));
        uint lane = a & 3;
        float v = lane == 0 ? c.r * 255.0 : lane == 1 ? c.g * 255.0 : lane == 2 ? c.b * 255.0 : abi.Load(int3(p.x * uint(m3.x), p.y * uint(m3.y), 0)).r * 255.0;
        idx = min(uint(v + 0.5), 255u);
    } else
        idx = min(uint(tex.Load(int3(x, y, 0)).r * 255.0 + 0.5), 255u);
    if (m0.z > 0.5) { // CSM1: entry i at (j & 15, j >> 4) of a 16x16 32-bit block group, bits 3 and 4 of i swapped
        uint j = (idx & 0xE7) | ((idx & 8) << 1) | ((idx & 16) >> 1), cx = j & 15, cy = j >> 4;
        uint2 p = WordPixel(uint(m2.y) + kB32[((cy >> 3) & 3) * 8 + ((cx >> 3) & 7)] * 64 + kC32[(cy & 7) * 8 + (cx & 7)], uint(m2.z));
        int3 l = int3(p.x * uint(m3.x), p.y * uint(m3.y), 0);
        return float4(pal.Load(l).rgb, abc.Load(l).r * (255.0 / 128.0)); // alpha 0x80 = 1.0, up to 0xFF
    }
    float4 e = pal.Load(int3(idx, 0, 0)); // the colours as they are (hal::MemTexture): alpha 0x80 = 1.0 here
    return float4(e.rgb, e.a * (255.0 / 128.0));
}
// One texel of the texture at integer texel coordinates, CLAMP (m3.z, m4) applied
float4 Texel(int2 tc) {
    uint tw = uint(m1.x), th = uint(m1.y);
    uint x = GsWrap(tc.x, tw, uint(m3.z) & 3, uint(m4.x), uint(m4.y)), y = GsWrap(tc.y, th, uint(m3.z) >> 2, uint(m4.z), uint(m4.w));
    return m0.x > 0.5 ? MemTexel(x, y) : tex.Load(int3(x, y, 0));
}
// One GS texel of a render target bound whole: CLAMP within TW x TH, read at the GS pixel's first
// target sample (m3.xy target samples per GS pixel)
float4 FbTexel(int2 tc) {
    uint x = GsWrap(tc.x, uint(m1.x), uint(m3.z) & 3, uint(m4.x), uint(m4.y)), y = GsWrap(tc.y, uint(m1.y), uint(m3.z) >> 2, uint(m4.z), uint(m4.w));
    return tex.Load(int3(x * uint(m3.x), y * uint(m3.y), 0));
}
// The GS's texture filter (TEX1, m5: MMAG linear, MMIN linear, LCM, K; m0.w: L): LOD from Q
// (LCM 0) or K alone (LCM 1); LOD <= 0 magnifies (MMAG), else minifies (MMIN). Bilinear takes
// the four texels around uv - half a texel, weighted in the 1/16ths UVs carry.
float4 Sampled(float2 uv, float q) {
    float lod = m5.z > 0.5 ? m5.w : log2(1.0 / max(abs(q), 1e-30)) * exp2(m0.w) + m5.w;
    bool bilinear = lod <= 0.0 ? m5.x > 0.5 : m5.y > 0.5;
    if (m6.z > 0.5) { // a render target bound whole (m6.xy: its GS size, the UVs' unit)
        if (!bilinear)
            return tex.Sample(samp, uv); // at the target's own scale: an upscaled copy keeps its detail
        float2 f = uv * m6.xy - 0.5;
        float2 i0 = floor(f + 1.0 / 64.0);
        float2 w = floor((f - i0) * 16.0 + 1.0 / 64.0) / 16.0;
        int2 a = int2(i0);
        return lerp(lerp(FbTexel(a), FbTexel(a + int2(1, 0)), w.x), lerp(FbTexel(a + int2(0, 1)), FbTexel(a + int2(1, 1)), w.x), w.y);
    }
    float2 size = m1.xy;
    if (!bilinear)
        return Texel(int2(floor(uv * size + 1.0 / 64.0))); // GS UVs are exact fixed point: a texel edge must not round down
    float2 f = uv * size - 0.5;
    float2 i0 = floor(f + 1.0 / 64.0);
    float2 w = floor((f - i0) * 16.0 + 1.0 / 64.0) / 16.0;
    int2 a = int2(i0);
    return lerp(lerp(Texel(a), Texel(a + int2(1, 0)), w.x), lerp(Texel(a + int2(0, 1)), Texel(a + int2(1, 1)), w.x), w.y);
}
struct V { float4 p : POSITION; float4 c : COLOR; float4 t : TEXCOORD; };
struct P { float4 p : SV_Position; float4 c : COLOR; float4 t : TEXCOORD; };
P vs(V i) { P o; o.p = float4(i.p.x * scale.x - 1.0, 1.0 - i.p.y * scale.y, i.p.z, 1.0); o.c = i.c; o.t = i.t; return o; }
struct PO { float4 c : SV_Target0; float a : SV_Target1; };
// SV_Target1: the alpha byte as the GS writes it (Target::ab), beside the target's own alpha (0x80 = 1.0 at most)
PO ps(P i) {
    // TEST.DATE (m6.w: 1 + DATM): only pixels whose alpha bit 7 is DATM are drawn. The target holds
    // alpha 0x80 as 1.0 and nothing above it, so bit 7 is set exactly where it is 1.0.
    if (m6.w > 0.5 && (dstc.Load(int3(i.p.xy, 0)).a > 254.5 / 255.0) != (m6.w > 1.5)) discard;
    float4 c = i.c;
    float ga = c.a * 128.0; // alpha in GS units (0x80 = 1.0), for the alpha test
    float af = c.a;
    if (i.t.w > 0.5) {
        float2 uv = i.t.xy / i.t.z;
        // GS addressing samples at the GS pixel's own position: with more than one target row per
        // GS line, a target row's centre is a fraction of a line off it, which a minifying
        // sprite (the colour-LUT tiles read every 4th row) turns into the wrong texel
        float2 duvx = ddx(uv), duvy = ddy(uv);
        if (m0.x > 0.5) {
            // both target rows of a GS line take the line's own sample point: its centre, where the
            // geometry (moved by the field offset m3.w) puts it
            float2 p0 = floor(i.p.xy / m3.xy) * m3.xy + 0.5; // the GS line's first target row
            float2 g = float2(p0.x / m3.x - 0.5, p0.y / m3.y - 0.5 - m3.w);
            float2 dh = (floor(g + 0.5 - 1.0 / 64.0) - g) * m3.xy + (p0 - i.p.xy);
            if (m3.x > 1.5) uv += duvx * dh.x;
            uv += duvy * dh.y;
        }
        float4 t = Sampled(uv, i.t.z);
        if (mode.w > 0.5) t.a = mode.w - 1.0;
        // GS texture functions (TEX0.TFX), alpha from the texture only with TEX0.TCC (mode.y)
        float3 rgb; float a;
        // colours: vertex 0x80 is 0.5 here, so x2 makes it 1.0; alphas (texture and vertex) are
        // already 0x80 = 1.0
        if (mode.x < 0.5)      { rgb = t.rgb * c.rgb * 2.0;       a = t.a * c.a; }       // MODULATE
        else if (mode.x < 1.5) { rgb = t.rgb;                     a = t.a; }             // DECAL
        else if (mode.x < 2.5) { rgb = t.rgb * c.rgb * 2.0 + c.a * (128.0 / 255.0); a = t.a + c.a; } // HIGHLIGHT
        else                   { rgb = t.rgb * c.rgb * 2.0 + c.a * (128.0 / 255.0); a = t.a; } // HIGHLIGHT2
        if (mode.y > 0.5) {
            if (mode.x < 0.5)      ga = t.a * 128.0 * c.a;
            else if (mode.x < 2.5 && mode.x > 1.5) ga = t.a * 128.0 + c.a * 128.0;
            else                   ga = t.a * 128.0;
        }
        af = mode.y > 0.5 ? a : c.a;
        c = float4(saturate(rgb), mode.y > 0.5 ? saturate(a) : c.a);
    }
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
    if (ok == (mode.z > 0.5)) discard;
    PO o;
    o.c = c;
    o.a = clamp(floor(af * 128.0 + 0.5), 0.0, 255.0) / 255.0;
    return o;
}
struct BV { float4 p : POSITION; float4 c : COLOR; float4 t : TEXCOORD; };
P blitvs(BV i) { P o; o.p = i.p; o.c = i.c; o.t = i.t; return o; }
float4 blitps(P i) : SV_Target { return float4(tex.Sample(samp, i.t.xy).rgb, 1.0); }
)";

struct Target
{
    ComPtr<ID3D12Resource> tex;
    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT rtv = 0, srv = 0;
    uint64_t lastUse = 0;
    // The alpha bytes as written (0..255; tex holds alpha 0x80 as 1.0, so no more than that), a second
    // render target of every draw (the GS writes alpha unblended). What reads alpha as data uses
    // these: 8-bit views of the target's words (PSMT8, PSMT8H) and CLUTs drawn into it. GT4's
    // camera-cut snapshot keeps the old picture's R, G and B in its buffers' alpha bytes this way.
    ComPtr<ID3D12Resource> ab;
    D3D12_RESOURCE_STATES abState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT abRtv = 0, abSrv = 0;
};

struct Depth
{
    ComPtr<ID3D12Resource> tex;
    UINT dsv = 0;
};

struct Texture
{
    ComPtr<ID3D12Resource> tex;
    UINT srv = 0;
    uint64_t hash = 0;
    uint64_t lastUse = 0;
};

struct Renderer
{
    bool ready = false;
    ID3D12Device* device = nullptr;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> psoBlit;
    std::map<uint32_t, ComPtr<ID3D12PipelineState>> pso; // by blend equation, ZTST, Z write, channel mask: made when first used
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
    ComPtr<ID3DBlob> vsCode, psCode;
    ComPtr<ID3D12DescriptorHeap> rtvHeap, srvHeap, dsvHeap;
    UINT dsvStride = 0, nextDsv = 0;
    std::map<uint32_t, Depth> depths;             // by ZBP
    UINT rtvStride = 0, srvStride = 0;
    UINT nextRtv = 0, nextSrv = 1; // srv 0: a 1x1 white texture
    std::vector<UINT> freeSrv;     // slots of retired textures (AllocSrv)
    ComPtr<ID3D12Resource> white;
    ComPtr<ID3D12Resource> abSink; // RT1 of draws that write no alpha (their target's alpha bytes may be read)
    UINT abSinkRtv = 0;
    Target selfCopy; // a target as it was before a draw that reads it (SelfCopy)
    ComPtr<ID3D12Resource> vb[kFrames];
    Vertex* vbMapped[kFrames] = {};
    std::vector<ComPtr<ID3D12Resource>> uploads[kFrames]; // texture upload buffers kept until the frame retires
    UINT frame = 0;
    uint64_t number = 0;
    std::map<uint32_t, Target> targets;           // by FBP
    std::unordered_map<uint64_t, Texture> textures; // by TEX0 bits that select the texture
    // local -> host readbacks of targets (hal::GsReadbackRects): copied at a frame's end, handed to
    // the GS back end when that frame's slot comes round again (its GPU work is then done)
    struct Readback
    {
        ComPtr<ID3D12Resource> buf;
        hal::GsReadbackRect r{};
        UINT pitch = 0, s = 1, sy = 1;
        bool pending = false;
    };
    std::vector<Readback> readbacks[kFrames];
    std::vector<uint32_t> drawn; // the FBPs drawn this frame
} g_r;

bool Check(HRESULT hr, const char* what)
{
    if (FAILED(hr))
    {
        Log("gs renderer: %s failed (%08lX)", what, hr);
        return false;
    }
    return true;
}

D3D12_CPU_DESCRIPTOR_HANDLE Rtv(UINT i)
{
    auto h = g_r.rtvHeap->GetCPUDescriptorHandleForHeapStart();
    h.ptr += SIZE_T(i) * g_r.rtvStride;
    return h;
}
D3D12_CPU_DESCRIPTOR_HANDLE SrvCpu(UINT i)
{
    auto h = g_r.srvHeap->GetCPUDescriptorHandleForHeapStart();
    h.ptr += SIZE_T(i) * g_r.srvStride;
    return h;
}
D3D12_GPU_DESCRIPTOR_HANDLE SrvGpu(UINT i)
{
    auto h = g_r.srvHeap->GetGPUDescriptorHandleForHeapStart();
    h.ptr += UINT64(i) * g_r.srvStride;
    return h;
}

ComPtr<ID3D12Resource> Buffer(UINT64 size, D3D12_HEAP_TYPE heap)
{
    D3D12_HEAP_PROPERTIES hp{ heap };
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = size;
    rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> r;
    g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&r));
    return r;
}

ComPtr<ID3D12Resource> Texture2D(UINT w, UINT h, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, const D3D12_CLEAR_VALUE* clear,
                                 DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM)
{
    D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = w;
    rd.Height = h;
    rd.DepthOrArraySize = rd.MipLevels = 1;
    rd.Format = format;
    rd.SampleDesc.Count = 1;
    rd.Flags = flags;
    ComPtr<ID3D12Resource> r;
    g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, state, clear, IID_PPV_ARGS(&r));
    return r;
}

void MakeSrv(ID3D12Resource* res, UINT slot, DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM)
{
    D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = format;
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture2D.MipLevels = 1;
    g_r.device->CreateShaderResourceView(res, &sd, SrvCpu(slot));
}

ComPtr<ID3DBlob> Compile(const char* entry, const char* target)
{
    ComPtr<ID3DBlob> code, errors;
    if (FAILED(D3DCompile(kShader, strlen(kShader), "gs", nullptr, nullptr, entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors)))
    {
        Log("gs renderer: shader %s: %s", entry, errors ? static_cast<const char*>(errors->GetBufferPointer()) : "?");
        return nullptr;
    }
    return code;
}

UINT Scale();
UINT ScaleY();

bool Init()
{
    g_r.device = RenderDevice();
    if (!g_r.device)
        return false;
    D3D12_DESCRIPTOR_RANGE range{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0 }, range1{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 1, 0, 0 },
                           range2{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 2, 0, 0 }, range3{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 3, 0, 0 },
                           range4{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 4, 0, 0 };
    D3D12_ROOT_PARAMETER params[6]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.Num32BitValues = kConsts;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &range;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    params[2] = params[1];
    params[2].DescriptorTable.pDescriptorRanges = &range1;
    params[3] = params[1]; // t2, t3: the alpha bytes of the index and CLUT targets (Target::ab)
    params[3].DescriptorTable.pDescriptorRanges = &range2;
    params[4] = params[1];
    params[4].DescriptorTable.pDescriptorRanges = &range3;
    params[5] = params[1]; // t4: TEST.DATE's copy of the target
    params[5].DescriptorTable.pDescriptorRanges = &range4;
    D3D12_STATIC_SAMPLER_DESC samp{};
    samp.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    samp.AddressU = samp.AddressV = samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    samp.MaxLOD = D3D12_FLOAT32_MAX;
    D3D12_ROOT_SIGNATURE_DESC rs{ 6, params, 1, &samp, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
    ComPtr<ID3DBlob> blob, err;
    if (!Check(D3D12SerializeRootSignature(&rs, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err), "root signature") ||
        !Check(g_r.device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&g_r.root)), "CreateRootSignature"))
        return false;

    auto vs = Compile("vs", "vs_5_0"), ps = Compile("ps", "ps_5_0"), bvs = Compile("blitvs", "vs_5_0"), bps = Compile("blitps", "ps_5_0");
    if (!vs || !ps || !bvs || !bps)
        return false;
    static const D3D12_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
    pd.pRootSignature = g_r.root.Get();
    pd.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
    pd.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
    pd.InputLayout = { layout, 3 };
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pd.RasterizerState.DepthClipEnable = FALSE;
    pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pd.SampleMask = UINT_MAX;
    pd.NumRenderTargets = 1;
    pd.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pd.SampleDesc.Count = 1;
    g_r.vsCode = vs;
    g_r.psCode = ps;
    g_r.pd = pd;
    g_r.pd.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    g_r.pd.NumRenderTargets = 2; // the target, its alpha bytes (Target::ab)
    g_r.pd.RTVFormats[1] = DXGI_FORMAT_R8_UNORM;
    g_r.pd.BlendState.IndependentBlendEnable = TRUE;
    pd.VS = { bvs->GetBufferPointer(), bvs->GetBufferSize() };
    pd.PS = { bps->GetBufferPointer(), bps->GetBufferSize() };
    if (!Check(g_r.device->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&g_r.psoBlit)), "blit PSO"))
        return false;

    D3D12_DESCRIPTOR_HEAP_DESC hd{ D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1024 }; // two per frame buffer target (64 overflowed in a race load: 64 distinct FBPs, then a null write in the driver)
    g_r.device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&g_r.rtvHeap));
    hd = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, kSrvs, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE };
    g_r.device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&g_r.srvHeap));
    hd = { D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 256 };
    g_r.device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&g_r.dsvHeap));
    g_r.dsvStride = g_r.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
    g_r.rtvStride = g_r.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    g_r.srvStride = g_r.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    for (UINT i = 0; i < kFrames; i++)
    {
        g_r.vb[i] = Buffer(sizeof(Vertex) * kMaxVertices, D3D12_HEAP_TYPE_UPLOAD);
        g_r.vb[i]->Map(0, nullptr, reinterpret_cast<void**>(&g_r.vbMapped[i]));
    }
    g_r.white = Texture2D(1, 1, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COMMON, nullptr);
    MakeSrv(g_r.white.Get(), 0);
    const D3D12_CLEAR_VALUE zero8{ DXGI_FORMAT_R8_UNORM, { 0, 0, 0, 0 } };
    g_r.abSink = Texture2D(kTargetW * Scale(), kTargetH * ScaleY(), D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET, &zero8, DXGI_FORMAT_R8_UNORM);
    g_r.abSinkRtv = g_r.nextRtv++;
    g_r.device->CreateRenderTargetView(g_r.abSink.Get(), nullptr, Rtv(g_r.abSinkRtv));
    g_r.ready = true;
    Log("gs renderer: up (render targets %ux%u GS pixels at scale %.2f)", kTargetW, kTargetH, GetSettings().renderScale);
    return true;
}

UINT Scale() { return std::max(1u, UINT(GetSettings().renderScale + 0.5f)); }
// Vertically the targets hold two rows per GS line. GT4 draws 224-line fields (interlaced field
// mode), each a complete picture of the scene; drawn at twice the line count they are full
// progressive frames, so nothing has to be woven from alternate fields.
UINT ScaleY() { return Scale() * 2; }

// Retired textures' resources are released on a thread of their own: thousands of them at once
// took the renderer ~450 ms, which held the game past its VBLANKs.
void ReleaseLater(std::vector<ComPtr<ID3D12Resource>>&& dead)
{
    static std::mutex m;
    static std::condition_variable cv;
    static std::vector<ComPtr<ID3D12Resource>> pile;
    static const bool started = [] {
        std::thread([] {
            for (;;)
            {
                std::vector<ComPtr<ID3D12Resource>> mine;
                {
                    std::unique_lock lock(m);
                    cv.wait(lock, [] { return !pile.empty(); });
                    mine.swap(pile);
                }
                mine.clear();
            }
        }).detach();
        return true;
    }();
    (void)started;
    {
        std::lock_guard lock(m);
        for (auto& r : dead)
            pile.push_back(std::move(r));
    }
    cv.notify_one();
}

// A descriptor slot. When the heap is full, textures no frame in flight can still read are
// retired (their slots were handed out again by a plain wrap before, which overwrote live
// textures' and targets' views: a long-cached CLUT then read some other texture).
UINT AllocSrv()
{
    if (g_r.freeSrv.empty() && g_r.nextSrv < kSrvs)
        return g_r.nextSrv++;
    if (g_r.freeSrv.empty())
    {
        std::vector<ComPtr<ID3D12Resource>> dead;
        for (auto it = g_r.textures.begin(); it != g_r.textures.end();)
            if (it->second.lastUse + kFrames < g_r.number)
            {
                g_r.freeSrv.push_back(it->second.srv);
                dead.push_back(std::move(it->second.tex));
                it = g_r.textures.erase(it);
            }
            else
                ++it;
        ReleaseLater(std::move(dead));
        Log("gs renderer: descriptor heap full, %zu textures retired, %zu kept", g_r.freeSrv.size(), g_r.textures.size());
        if (g_r.freeSrv.empty())
            Fatal("gs renderer: out of texture descriptors (%zu textures in use)", g_r.textures.size());
    }
    const UINT srv = g_r.freeSrv.back();
    g_r.freeSrv.pop_back();
    return srv;
}

Target& TargetFor(uint32_t fbp, ID3D12GraphicsCommandList* list)
{
    auto it = g_r.targets.find(fbp);
    if (it != g_r.targets.end())
        return it->second;
    Target t;
    const float black[4] = { 0, 0, 0, 1 };
    D3D12_CLEAR_VALUE cv{ DXGI_FORMAT_R8G8B8A8_UNORM, { 0, 0, 0, 1 } };
    t.tex = Texture2D(kTargetW * Scale(), kTargetH * ScaleY(), D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET, &cv);
    t.rtv = g_r.nextRtv++;
    t.srv = AllocSrv();
    g_r.device->CreateRenderTargetView(t.tex.Get(), nullptr, Rtv(t.rtv));
    MakeSrv(t.tex.Get(), t.srv);
    list->ClearRenderTargetView(Rtv(t.rtv), black, 0, nullptr);
    const D3D12_CLEAR_VALUE zero8{ DXGI_FORMAT_R8_UNORM, { 0, 0, 0, 0 } };
    const float none[4] = { 0, 0, 0, 0 };
    t.ab = Texture2D(kTargetW * Scale(), kTargetH * ScaleY(), D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET, &zero8, DXGI_FORMAT_R8_UNORM);
    t.abRtv = g_r.nextRtv++;
    t.abSrv = AllocSrv();
    g_r.device->CreateRenderTargetView(t.ab.Get(), nullptr, Rtv(t.abRtv));
    MakeSrv(t.ab.Get(), t.abSrv, DXGI_FORMAT_R8_UNORM);
    list->ClearRenderTargetView(Rtv(t.abRtv), none, 0, nullptr);
    Log("gs renderer: new frame buffer target for FBP %u", fbp);
    return g_r.targets.emplace(fbp, std::move(t)).first->second;
}

D3D12_CPU_DESCRIPTOR_HANDLE Dsv(UINT i)
{
    auto h = g_r.dsvHeap->GetCPUDescriptorHandleForHeapStart();
    h.ptr += SIZE_T(i) * g_r.dsvStride;
    return h;
}

// The Z buffer at ZBUF.ZBP, the size of a frame buffer target. GS depth grows towards the viewer
// (tests are GEQUAL / GREATER), so it starts at 0.
Depth& DepthFor(uint32_t zbp, ID3D12GraphicsCommandList* list)
{
    auto it = g_r.depths.find(zbp);
    if (it != g_r.depths.end())
        return it->second;
    Depth d;
    D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = kTargetW * Scale();
    rd.Height = kTargetH * ScaleY();
    rd.DepthOrArraySize = rd.MipLevels = 1;
    rd.Format = DXGI_FORMAT_D32_FLOAT;
    rd.SampleDesc.Count = 1;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE cv{};
    cv.Format = DXGI_FORMAT_D32_FLOAT;
    g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_DEPTH_WRITE, &cv, IID_PPV_ARGS(&d.tex));
    d.dsv = g_r.nextDsv++;
    g_r.device->CreateDepthStencilView(d.tex.Get(), nullptr, Dsv(d.dsv));
    list->ClearDepthStencilView(Dsv(d.dsv), D3D12_CLEAR_FLAG_DEPTH, 0.0f, 0, 0, nullptr);
    Log("gs renderer: new Z buffer for ZBP %u", zbp);
    return g_r.depths.emplace(zbp, std::move(d)).first->second;
}

// The pipeline for a blend equation / depth test / write combination.
// blend: 0 none, else 0x100 | ALPHA's A, B, C, D (two bits each) | 0x200 when the frame buffer keeps
// no alpha (PSMCT24: Ad reads as 0x80). The GS computes (A - B) * C + D with A, B, D one of Cs, Cd, 0
// and C one of As, Ad, FIX (the blend factor); alpha is written unblended.
// ztst: TEST.ZTST 1 always, 2 gequal, 3 greater. mask: the channels written, as D3D12_COLOR_WRITE_ENABLE (R 1, G 2, B 4, A 8).
ID3D12PipelineState* PsoFor(unsigned blend, unsigned ztst, bool zwrite, unsigned mask)
{
    ComPtr<ID3D12PipelineState>& pso = g_r.pso[blend | ztst << 12 | unsigned(zwrite) << 14 | mask << 15];
    if (pso)
        return pso.Get();
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd = g_r.pd;
    pd.VS = { g_r.vsCode->GetBufferPointer(), g_r.vsCode->GetBufferSize() };
    pd.PS = { g_r.psCode->GetBufferPointer(), g_r.psCode->GetBufferSize() };
    auto& bt = pd.BlendState.RenderTarget[0];
    bt.RenderTargetWriteMask = UINT8(mask & D3D12_COLOR_WRITE_ENABLE_ALL);
    pd.BlendState.RenderTarget[1].RenderTargetWriteMask = UINT8((mask & 8) ? D3D12_COLOR_WRITE_ENABLE_RED : 0);
    bt.BlendEnable = blend != 0;
    if (blend)
    {
        const unsigned A = blend & 3, B = (blend >> 2) & 3, C = (blend >> 4) & 3, D = (blend >> 6) & 3;
        const bool noAd = (blend & 0x200) != 0;
        const D3D12_BLEND c = C == 0 ? D3D12_BLEND_SRC_ALPHA : C == 1 ? (noAd ? D3D12_BLEND_ONE : D3D12_BLEND_DEST_ALPHA) : D3D12_BLEND_BLEND_FACTOR;
        const D3D12_BLEND ic = C == 0 ? D3D12_BLEND_INV_SRC_ALPHA : C == 1 ? (noAd ? D3D12_BLEND_ZERO : D3D12_BLEND_INV_DEST_ALPHA) : D3D12_BLEND_INV_BLEND_FACTOR;
        const D3D12_BLEND one = D3D12_BLEND_ONE, zero = D3D12_BLEND_ZERO;
        D3D12_BLEND src = one, dst = zero;
        D3D12_BLEND_OP op = D3D12_BLEND_OP_ADD;
        const unsigned a = std::min(A, 2u), b = std::min(B, 2u), d = std::min(D, 2u); // 0 Cs, 1 Cd, 2 zero
        if (a == b)                 { src = d == 0 ? one : zero; dst = d == 1 ? one : zero; }
        else if (a == 0 && b == 1)  { if (d == 0) src = one, dst = c, op = D3D12_BLEND_OP_SUBTRACT;      // Cs (1 + C) - Cd C, nearly
                                      else if (d == 1) src = c, dst = ic;                                // the usual: Cs C + Cd (1 - C)
                                      else src = c, dst = c, op = D3D12_BLEND_OP_SUBTRACT; }
        else if (a == 0 && b == 2)  { if (d == 0) src = one, dst = zero;                                 // Cs (1 + C), nearly
                                      else if (d == 1) src = c, dst = one;                               // additive
                                      else src = c, dst = zero; }
        else if (a == 1 && b == 0)  { if (d == 0) src = ic, dst = c;
                                      else if (d == 1) src = c, dst = one, op = D3D12_BLEND_OP_REV_SUBTRACT; // Cd (1 + C) - Cs C, nearly
                                      else src = c, dst = c, op = D3D12_BLEND_OP_REV_SUBTRACT; }
        else if (a == 1 && b == 2)  { if (d == 0) src = one, dst = c;
                                      else if (d == 1) src = zero, dst = one;                            // Cd (1 + C), nearly
                                      else src = zero, dst = c; }
        else if (a == 2 && b == 0)  { if (d == 0) src = ic, dst = zero;
                                      else if (d == 1) src = c, dst = one, op = D3D12_BLEND_OP_REV_SUBTRACT; // subtractive
                                      else src = zero, dst = zero; }
        else                        { if (d == 0) src = one, dst = c, op = D3D12_BLEND_OP_SUBTRACT;      // a == 2, b == 1
                                      else if (d == 1) src = zero, dst = ic;
                                      else src = zero, dst = zero; }
        bt.SrcBlend = src;
        bt.DestBlend = dst;
        bt.BlendOp = op;
        bt.SrcBlendAlpha = D3D12_BLEND_ONE;
        bt.DestBlendAlpha = D3D12_BLEND_ZERO;
        bt.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    }
    pd.DepthStencilState.DepthEnable = ztst != 1 || zwrite;
    pd.DepthStencilState.DepthFunc = ztst == 2 ? D3D12_COMPARISON_FUNC_GREATER_EQUAL : ztst == 3 ? D3D12_COMPARISON_FUNC_GREATER : D3D12_COMPARISON_FUNC_ALWAYS;
    pd.DepthStencilState.DepthWriteMask = zwrite ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
    Check(g_r.device->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&pso)), "primitive PSO");
    return pso.Get();
}

void Transition(ID3D12GraphicsCommandList* list, Target& t, D3D12_RESOURCE_STATES to)
{
    if (t.state == to)
        return;
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = t.tex.Get();
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = t.state;
    b.Transition.StateAfter = to;
    list->ResourceBarrier(1, &b);
    t.state = to;
}

void AbTransition(ID3D12GraphicsCommandList* list, Target& t, D3D12_RESOURCE_STATES to)
{
    if (t.abState == to)
        return;
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = t.ab.Get();
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = t.abState;
    b.Transition.StateAfter = to;
    list->ResourceBarrier(1, &b);
    t.abState = to;
}

// A draw whose texture is the frame buffer it draws into (GT4's car thumbnails: the picture drawn
// onto itself half a texel over, filtered, and alpha passes reading their own alpha) reads a copy
// made just before it; a resource cannot be read and written by one draw. Its ab plane is not
// copied: what reads alpha bytes as data reads them from the target itself.
Target& SelfCopy(Target& t, ID3D12GraphicsCommandList* list)
{
    Target& c = g_r.selfCopy;
    const D3D12_RESOURCE_DESC want = t.tex->GetDesc();
    if (!c.tex || c.tex->GetDesc().Width != want.Width || c.tex->GetDesc().Height != want.Height)
    {
        if (c.tex)
            g_r.uploads[g_r.frame].push_back(c.tex); // kept until the frames in flight are done with it
        c.tex = Texture2D(UINT(want.Width), want.Height, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
        c.state = D3D12_RESOURCE_STATE_COPY_DEST;
        if (!c.srv)
            c.srv = AllocSrv();
        MakeSrv(c.tex.Get(), c.srv);
    }
    Transition(list, t, D3D12_RESOURCE_STATE_COPY_SOURCE);
    Transition(list, c, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyResource(c.tex.Get(), t.tex.Get());
    Transition(list, t, D3D12_RESOURCE_STATE_RENDER_TARGET);
    return c;
}

// A texture for TEX0, decoded from local memory: 32/24/16-bit colour, and 8/4-bit indices through the CLUT.
UINT TextureFor(const hal::GsTexture& tx, ID3D12GraphicsCommandList* list)
{
    // keyed by content: one frame can hold several snapshots of the same TEX0 (glyph caches)
    const uint32_t tw = tx.w, th = tx.h;
    const std::vector<uint32_t>& pixels = tx.pixels;
    const uint64_t hash = tx.hash, key = tx.hash;
    auto it = g_r.textures.find(key);
    if (it != g_r.textures.end() && it->second.hash == hash)
    {
        it->second.lastUse = g_r.number;
        return it->second.srv;
    }
    Texture& t = g_r.textures[key];
    t.hash = hash;
    t.lastUse = g_r.number;
    t.tex = Texture2D(tw, th, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
    if (!t.srv)
        t.srv = AllocSrv();
    MakeSrv(t.tex.Get(), t.srv);
    const UINT pitch = (tw * 4 + 255) & ~255u;
    auto up = Buffer(UINT64(pitch) * th, D3D12_HEAP_TYPE_UPLOAD);
    uint8_t* p;
    up->Map(0, nullptr, reinterpret_cast<void**>(&p));
    for (uint32_t y = 0; y < th; y++)
        memcpy(p + size_t(y) * pitch, &pixels[size_t(y) * tw], tw * 4);
    up->Unmap(0, nullptr);
    D3D12_TEXTURE_COPY_LOCATION dst{ t.tex.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
    D3D12_TEXTURE_COPY_LOCATION src{ up.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
    src.PlacedFootprint.Footprint = { DXGI_FORMAT_R8G8B8A8_UNORM, tw, th, 1, pitch };
    list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = t.tex.Get();
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    list->ResourceBarrier(1, &b);
    g_r.uploads[g_r.frame].push_back(up);
    return t.srv;
}

Vertex MakeVertex(const hal::GsVertex& v, bool textured, bool fst, uint32_t tw, uint32_t th, bool gouraud, const hal::GsVertex& flat, float dy)
{
    const hal::GsVertex& c = gouraud ? v : flat;
    Vertex o{};
    const float s = float(Scale());
    // GS pixel centres sit on integer coordinates, D3D's on halves
    o.x = (v.x + 0.5f) * s;
    o.y = (v.y + 0.5f + dy) * float(ScaleY());
    o.w = 1;
    o.r = float(c.rgba & 0xFF) / 255.0f;
    o.g = float((c.rgba >> 8) & 0xFF) / 255.0f;
    o.b = float((c.rgba >> 16) & 0xFF) / 255.0f;
    o.a = std::min(1.0f, float(c.rgba >> 24) / 128.0f);
    if (textured)
    {
        if (fst) // UV in texels
        {
            o.u = v.s / float(tw);
            o.v = v.t / float(th);
            o.q = 1;
        }
        else
        {
            o.u = v.s;
            o.v = v.t;
            o.q = v.q != 0 ? v.q : 1.0f;
        }
        o.textured = 1;
    }
    else
        o.q = 1;
    return o;
}
}

// The readback rectangles in targets drawn this frame: copied out of the target (one sample per GS
// pixel is used later), into a readback buffer of this frame's slot
void StartReadbacks(ID3D12GraphicsCommandList* list)
{
    const UINT s = Scale(), sy = ScaleY();
    for (const hal::GsReadbackRect& r : hal::GsReadbackRects())
    {
        if ((r.psm != 0 && r.psm != 1 && r.psm != 2 && r.psm != 0x0A) || r.w == 0 || r.h == 0 || r.x + r.w > kTargetW || r.y + r.h > kTargetH ||
            std::find(g_r.drawn.begin(), g_r.drawn.end(), r.bp) == g_r.drawn.end())
            continue;
        auto it = g_r.targets.find(r.bp);
        if (it == g_r.targets.end())
            continue;
        auto& slot = g_r.readbacks[g_r.frame];
        auto rb = std::find_if(slot.begin(), slot.end(), [&](const Renderer::Readback& b) { return b.r == r; });
        if (rb == slot.end())
        {
            slot.emplace_back();
            rb = slot.end() - 1;
            rb->r = r;
        }
        const UINT w = r.w * s, h = r.h * sy, pitch = (w * 4 + 255) & ~255u;
        if (!rb->buf || rb->pitch != pitch || rb->s != s || rb->sy != sy)
        {
            D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_READBACK };
            D3D12_RESOURCE_DESC rd{};
            rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            rd.Width = UINT64(pitch) * h;
            rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1;
            rd.SampleDesc.Count = 1;
            rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            rb->buf.Reset();
            g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&rb->buf));
            rb->pitch = pitch, rb->s = s, rb->sy = sy;
        }
        if (!rb->buf)
            continue;
        Target& t = it->second;
        Transition(list, t, D3D12_RESOURCE_STATE_COPY_SOURCE);
        D3D12_TEXTURE_COPY_LOCATION dst{ rb->buf.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT }, src{ t.tex.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
        dst.PlacedFootprint.Footprint = { DXGI_FORMAT_R8G8B8A8_UNORM, w, h, 1, pitch };
        src.SubresourceIndex = 0;
        const D3D12_BOX box{ r.x * s, r.y * sy, 0, r.x * s + w, r.y * sy + h, 1 };
        list->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
        Transition(list, t, D3D12_RESOURCE_STATE_RENDER_TARGET);
        rb->pending = true;
    }
}

// This slot's readbacks, from kFrames frames ago: to GS pixels (the target holds alpha 0x80 as
// 1.0, so alpha comes back as 0..0x80) for the GS back end
void FinishReadbacks()
{
    for (Renderer::Readback& rb : g_r.readbacks[g_r.frame])
    {
        if (!rb.pending)
            continue;
        rb.pending = false;
        void* m = nullptr;
        const D3D12_RANGE range{ 0, SIZE_T(rb.pitch) * rb.r.h * rb.sy };
        if (FAILED(rb.buf->Map(0, &range, &m)))
            continue;
        std::vector<uint32_t> px(size_t(rb.r.w) * rb.r.h);
        for (uint32_t y = 0; y < rb.r.h; y++)
            for (uint32_t x = 0; x < rb.r.w; x++)
            {
                const uint8_t* c = static_cast<const uint8_t*>(m) + size_t(y * rb.sy) * rb.pitch + size_t(x * rb.s) * 4;
                const uint32_t a = (uint32_t(c[3]) * 128 + 127) / 255;
                px[size_t(y) * rb.r.w + x] = (rb.r.psm == 2 || rb.r.psm == 0x0A) // PSMCT16(S): 5:5:5:1
                    ? uint32_t(c[0] >> 3) | uint32_t(c[1] >> 3) << 5 | uint32_t(c[2] >> 3) << 10 | uint32_t(a >= 0x80) << 15
                    : uint32_t(c[0]) | uint32_t(c[1]) << 8 | uint32_t(c[2]) << 16 | a << 24;
            }
        const D3D12_RANGE none{ 0, 0 };
        rb.buf->Unmap(0, &none);
        hal::GsReadbackDrawn(rb.r, std::move(px));
    }
}

// A frame the GS back end closed early for a readback of what it drew (hal::GsFrame::sync): its
// readbacks are handed over now, not kFrames frames later
// GT4_SHOT_SEQ's copies: each mapped once the GPU is past its frame, then written on a thread
struct SeqShot
{
    ComPtr<ID3D12Resource> rb;
    uint64_t fence;
    UINT w, h, pitch;
    int index;
    double when;
    unsigned frame;
};
struct
{
    std::vector<SeqShot> pending;
    std::mutex m;
    std::condition_variable cv;
    std::vector<std::pair<SeqShot, std::vector<uint8_t>>> ready;
    bool started = false;
} g_seq;
void SeqCollect()
{
    if (g_seq.pending.empty())
        return;
    for (SeqShot& s : g_seq.pending)
        if (!s.fence)
            s.fence = PresenterLastFence();
    for (size_t k = 0; k < g_seq.pending.size();)
    {
        SeqShot& s = g_seq.pending[k];
        if (!PresenterFenceDone(s.fence))
        {
            k++;
            continue;
        }
        std::vector<uint8_t> rgba(size_t(s.w) * s.h * 4);
        void* m = nullptr;
        const D3D12_RANGE range{ 0, SIZE_T(s.pitch) * s.h };
        if (SUCCEEDED(s.rb->Map(0, &range, &m)))
        {
            for (UINT y = 0; y < s.h; y++)
                memcpy(&rgba[size_t(y) * s.w * 4], static_cast<uint8_t*>(m) + size_t(y) * s.pitch, size_t(s.w) * 4);
            s.rb->Unmap(0, nullptr);
            for (size_t i = 3; i < rgba.size(); i += 4)
                rgba[i] = 255;
        }
        s.rb.Reset();
        {
            std::lock_guard lock(g_seq.m);
            g_seq.ready.emplace_back(std::move(s), std::move(rgba));
            if (!g_seq.started)
            {
                g_seq.started = true;
                std::thread([] {
                    for (;;)
                    {
                        std::unique_lock lock(g_seq.m);
                        g_seq.cv.wait(lock, [] { return !g_seq.ready.empty(); });
                        auto job = std::move(g_seq.ready.front());
                        g_seq.ready.erase(g_seq.ready.begin());
                        lock.unlock();
                        char name[64];
                        snprintf(name, sizeof name, "seq_%03d.png", job.first.index);
                        const bool ok = WritePng(name, job.first.w, job.first.h, job.second);
                        Log("gs renderer: wrote %s%s, frame %u at %.4f s", name, ok ? "" : " FAILED", job.first.frame, job.first.when);
                    }
                }).detach();
            }
        }
        g_seq.cv.notify_one();
        g_seq.pending.erase(g_seq.pending.begin() + k);
    }
}

void SyncReadbacksDone(const hal::GsFrame& f)
{
    if (!f.sync)
        return;
    PresenterWaitIdle();
    FinishReadbacks();
    hal::GsSyncDone(f.sync);
}


void GsRendererFrame()
{
    if (!g_r.ready && !Init())
        return;
    hal::GsFrame f;
    struct Recycle { hal::GsFrame& f; ~Recycle() { hal::GsRecycle(f); } } recycle{ f };
    const bool have = hal::GsTakeFrame(f);
    // the high frame rate loop's half-frame picture comes in early: it is shown at its time
    if (have && f.presentAt)
    {
        const auto at = std::chrono::steady_clock::time_point(std::chrono::nanoseconds(f.presentAt));
        const auto now = std::chrono::steady_clock::now();
        if (at > now && at - now < std::chrono::milliseconds(20))
            PreciseSleepUntil(at, 300);
    }
    // The window is presented at the monitor's rate, the game finishes frames at the PS2's: with
    // no new frame, the picture shown last stays up.
    static uint64_t lastPmode, lastSmode2, lastDispFb, lastDisplay;
    if (have)
        lastPmode = f.pmode, lastSmode2 = f.smode2, lastDispFb = f.displayFb, lastDisplay = f.display;
    if (!have)
        f.pmode = lastPmode, f.smode2 = lastSmode2, f.displayFb = lastDispFb, f.display = lastDisplay;
    D3D12_CPU_DESCRIPTOR_HANDLE back;
    ID3D12GraphicsCommandList* list = PresenterBeginFrame(back);
    if (!list)
    {
        if (have && f.sync)
            hal::GsSyncDone(f.sync); // nothing drawn (minimised): the readback goes on without it
        return;
    }
    g_r.frame = (g_r.frame + 1) % kFrames;
    g_r.uploads[g_r.frame].clear();
    g_r.number++;
    FinishReadbacks();
    g_r.drawn.clear();
    ID3D12DescriptorHeap* heaps[] = { g_r.srvHeap.Get() };
    list->SetDescriptorHeaps(1, heaps);
    list->SetGraphicsRootSignature(g_r.root.Get());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    Vertex* vb = g_r.vbMapped[g_r.frame];
    UINT used = 0;
    const UINT s = Scale(), sy = ScaleY();
    // GT4_INTERP_STATS=1: how many primitives have a partner in the previous frame by VU1 batch
    // identity (GsPrim::batch, vtx), and how far they moved (frame interpolation study)
    static const bool interpStats = getenv("GT4_INTERP_STATS") != nullptr;
    if (have && interpStats)
    {
        // fixed tables in the image, cleared by generation: a heap churn of maps per frame ran the
        // 32-bit address space out of big blocks at the car thumbnails (bad_alloc elsewhere)
        struct Pos { uint64_t key; float x, y; uint32_t gen; uint32_t pad; };
        struct Bat { uint64_t key; uint32_t vtx; uint32_t gen; };
        constexpr uint32_t kPos = 1u << 19, kBat = 1u << 16;
        static Pos pos[2][kPos];
        static Bat bat[2][kBat];
        static uint32_t gen = 0; // tables[gen & 1] are the current frame, stamped gen + 1
        static float moves[100000];
        static uint32_t nMoves = 0;
        static uint64_t tot = 0, vu1 = 0, paired = 0, frames = 0, batchKnown = 0, batchKnownSame = 0;
        Pos* cp = pos[gen & 1]; Pos* pp = pos[(gen + 1) & 1];
        Bat* cb = bat[gen & 1]; Bat* pb = bat[(gen + 1) & 1];
        const uint32_t cg = gen + 1, pg = gen; // pg 0 never matches: the tables start at gen 0
        const auto slot = [](uint64_t k, uint32_t mask) { return uint32_t((k * 0x9E3779B97F4A7C15ull) >> 40) & mask; };
        const auto batFind = [&](Bat* t, uint32_t g, uint64_t k, bool add) -> Bat* {
            for (uint32_t i = slot(k, kBat - 1), n = 0; n < kBat; i = (i + 1) & (kBat - 1), n++)
            {
                if (t[i].gen != g) { if (!add) return nullptr; t[i] = { k, 0, g }; return &t[i]; }
                if (t[i].key == k) return &t[i];
            }
            return nullptr;
        };
        const auto posFind = [&](Pos* t, uint32_t g, uint64_t k, bool add) -> Pos* {
            for (uint32_t i = slot(k, kPos - 1), n = 0; n < 64; i = (i + 1) & (kPos - 1), n++)
            {
                if (t[i].gen != g) { if (!add) return nullptr; t[i] = { k, 0, 0, g, 0 }; return &t[i]; }
                if (t[i].key == k) return &t[i];
            }
            return nullptr;
        };
        for (const hal::GsPrim& p : f.prims)
            if (p.batch)
                if (Bat* b = batFind(cb, cg, p.batch, true))
                    b->vtx = std::max(b->vtx, p.vtx);
        for (const hal::GsPrim& p : f.prims)
        {
            tot++;
            if (!p.batch)
                continue;
            vu1++;
            const uint64_t k = p.batch ^ (uint64_t(p.vtx) * 0xC2B2AE3D27D4EB4Full);
            const hal::GsVertex& v = p.v[p.count - 1];
            if (Pos* c = posFind(cp, cg, k, true))
                c->x = v.x, c->y = v.y;
            if (const Pos* o = pg ? posFind(pp, pg, k, false) : nullptr)
            {
                paired++;
                if (const float d = std::hypot(v.x - o->x, v.y - o->y); std::isfinite(d) && nMoves < 100000)
                    moves[nMoves++] = d;
            }
            else if (const Bat* b = pg ? batFind(pb, pg, p.batch, false) : nullptr)
            {
                const Bat* c = batFind(cb, cg, p.batch, false);
                batchKnown++, batchKnownSame += c && b->vtx == c->vtx;
            }
        }
        gen++;
        if (++frames == 300)
        {
            std::sort(moves, moves + nMoves);
            const auto q = [&](double fr) { return nMoves ? moves[size_t(fr * (nMoves - 1))] : 0.0f; };
            Log("interpstats: %llu prims/frame, %.1f%% from VU1 batches, %.1f%% of those paired; unpaired in a known batch %.1f%% (same vertex total %.1f%%); moved px median %.1f p90 %.1f p99 %.1f",
                (unsigned long long)(tot / frames), 100.0 * vu1 / tot, vu1 ? 100.0 * paired / vu1 : 0.0, vu1 ? 100.0 * batchKnown / vu1 : 0.0,
                vu1 ? 100.0 * batchKnownSame / vu1 : 0.0, q(0.5), q(0.9), q(0.99));
            tot = vu1 = paired = frames = batchKnown = batchKnownSame = 0;
            nMoves = 0;
        }
    }
    if (have)
    {
        // runs of primitives with the same target, texture and blend become one draw
        size_t i = 0;
        // GT4_PRIMLOG=t: the draw runs of the first frames t seconds in go to the log (GT4_PRIMLOG_FRAMES
        // of them, 4 by default); seconds of the frame clock under GT4_INPUT_CLOCK=frames, as the pad script
        static double dumpAt = getenv("GT4_PRIMLOG") ? atof(getenv("GT4_PRIMLOG")) : -1;
        static const ULONGLONG dumpStart = GetTickCount64();
        static const bool frameClock = getenv("GT4_INPUT_CLOCK") && !strcmp(getenv("GT4_INPUT_CLOCK"), "frames");
        const double nowSec = frameClock ? hal::FrameSeconds() : (GetTickCount64() - dumpStart) / 1000.0;
        const bool dumpRuns = dumpAt >= 0 && nowSec >= dumpAt && !f.prims.empty();
        if (dumpRuns)
        {
            static int frames = getenv("GT4_PRIMLOG_FRAMES") ? atoi(getenv("GT4_PRIMLOG_FRAMES")) : 4;
            if (--frames == 0)
                dumpAt = -1;
            Log("primlog: frame %u (%.2f s), %u prims, dispfb %llX", unsigned(g_r.number), nowSec, unsigned(f.prims.size()), (unsigned long long)f.displayFb);
        }
        while (i < f.prims.size())
        {
            const hal::GsPrim& p0 = f.prims[i];
            const uint32_t fbp = uint32_t(p0.frame & 0x1FF) * 32; // FBP in 2048-word units -> blocks of 64 words... kept as an id
            Target& t = TargetFor(fbp, list);
            Transition(list, t, D3D12_RESOURCE_STATE_RENDER_TARGET);
            if (std::find(g_r.drawn.begin(), g_r.drawn.end(), fbp) == g_r.drawn.end())
                g_r.drawn.push_back(fbp);
            const bool textured = (p0.prim >> 4) & 1;
            const bool blend = (p0.prim >> 6) & 1;
            // frame buffer feedback: the texture is a target drawn earlier, or a copy of this one (a target spans
            // kTargetW x kTargetH GS pixels, not TW x TH, so the coordinates are rescaled)
            // TEST.DATE reads the target's alpha bit 7 from a copy too (GT4's car thumbnails: the
            // pixels of alpha 0x80 and up set to 0x80; without the test the whole picture was)
            const bool date = (p0.test >> 14) & 1, selfTex = textured && p0.fbTex >= 0 && uint32_t(p0.fbTex) == fbp;
            Target* dc = date || selfTex ? &SelfCopy(t, list) : nullptr;
            Target* fb = textured && p0.fbTex >= 0 ? (selfTex ? dc : &TargetFor(uint32_t(p0.fbTex), list)) : nullptr;
            if (dc)
                Transition(list, *dc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            if (fb)
                Transition(list, *fb, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            // an 8-bit texture read through GS addressing (hal::GsPrim::Mem): t0 the indices (a target, or
            // the raw indices), t1 the CLUT (a target, or its colours)
            const bool mem = textured && p0.Mem();
            Target* mi = mem && p0.memIdxFbp >= 0 ? &TargetFor(uint32_t(p0.memIdxFbp), list) : nullptr;
            Target* mc = mem && p0.memClutFbp >= 0 ? &TargetFor(uint32_t(p0.memClutFbp), list) : nullptr;
            // PSMT8H: the indices are the alpha bytes alone (the index target may be the one drawn into,
            // when the draw writes no alpha)
            const bool idxAlpha = mem && ((p0.tex0 >> 20) & 0x3F) == 0x1B;
            if (mi && !idxAlpha)
                Transition(list, *mi, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            if (mi)
                AbTransition(list, *mi, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            if (mc)
                Transition(list, *mc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE), AbTransition(list, *mc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            const UINT srv = mem ? (mi ? (idxAlpha ? 0 : mi->srv) : TextureFor(*f.textures[p0.memIdx], list))
                           : fb ? fb->srv : textured && p0.tex >= 0 ? TextureFor(*f.textures[p0.tex], list) : 0;
            const UINT srv1 = mem ? (mc ? mc->srv : TextureFor(*f.textures[p0.memPal], list)) : 0;
            const uint32_t tfx = uint32_t((p0.tex0 >> 35) & 3);
            // TEST: the alpha test and what a failing pixel still writes, the depth test; ZBUF: the Z buffer
            const uint64_t test = p0.test;
            const unsigned atst = (test & 1) ? unsigned((test >> 1) & 7) : 1, aref = unsigned((test >> 4) & 0xFF), afail = unsigned((test >> 12) & 3);
            const bool zte = (test >> 16) & 1;
            const unsigned ztst = zte ? unsigned((test >> 17) & 3) : 1;
            const bool zwrite = zte && !((p0.zbuf >> 32) & 1);
            const unsigned zpsm = unsigned((p0.zbuf >> 24) & 0xF);
            const float zmax = zpsm == 0 ? 4294967296.0f : zpsm == 1 ? 16777216.0f : 65536.0f;
            const UINT first = used;
            size_t j = i;
            // the last 6 vertices are the present quad's (a merged frame filled the buffer to the end and
            // the quad was written past it)
            for (; j < f.prims.size() && used + 12 <= kMaxVertices; j++)
            {
                const hal::GsPrim& p = f.prims[j];
                if (p.frame != p0.frame || ((p.prim >> 4) & 1) != textured || ((p.prim >> 6) & 1) != blend || (blend && p.alpha != p0.alpha) || (textured && (p.tex0 != p0.tex0 || p.tex != p0.tex || p.fbTex != p0.fbTex || p.memIdxFbp != p0.memIdxFbp ||
                                  p.memClutFbp != p0.memClutFbp || p.clamp != p0.clamp || p.tex1 != p0.tex1 || p.memIdx != p0.memIdx || p.memPal != p0.memPal)) ||
                    p.test != p0.test || p.zbuf != p0.zbuf)
                    break;
                const bool fst = (p.prim >> 8) & 1;
                const bool gouraud = (p.prim >> 3) & 1;
                const uint32_t tw = 1u << ((p.tex0 >> 26) & 0xF), th = 1u << ((p.tex0 >> 30) & 0xF);
                const hal::GsVertex& last = p.v[p.count - 1];
                const float su = fb ? float(tw) / float(kTargetW) : 1.0f, sv = fb ? float(th) / float(kTargetH) : 1.0f;
                // Interlaced field mode: the game moves XYOFFSET.OFY a quarter line up or down on
                // alternate fields, so that the two fields sample the scene half a frame line
                // apart. Every field is shown full height here, where that offset would make the
                // picture shake, so it is taken out again.
                const float dy = (f.smode2 & 3) == 3 ? (float((p.xyoffset >> 32) & 0xF) - 8.0f) / 16.0f : 0.0f;
                // A full-height picture drawn one texel row per field line is itself a field of an
                // interlaced frame (the movies): its rows belong half a line lower on the lower
                // field, which a display does by placing the field there. Offsetting the geometry
                // does not move such rows on the GS, so the cancelled offset is not enough here.
                float dyp = dy;
                if (textured && dy != 0.0f && p.count >= 2)
                {
                    int lo = 0, hi = 0;
                    for (int k = 1; k < int(p.count) && k < 3; k++)
                    {
                        if (p.v[k].y < p.v[lo].y) lo = k;
                        if (p.v[k].y > p.v[hi].y) hi = k;
                    }
                    const float lines = p.v[hi].y - p.v[lo].y;
                    const float q = fst || p.v[hi].q == 0.0f ? 1.0f : p.v[hi].q;
                    const float rows = std::fabs(p.v[hi].t - p.v[lo].t) * (fst ? 1.0f : float(th) / q);
                    if (lines >= 200.0f && std::fabs(rows - lines) < 0.02f * lines)
                        dyp = dy + (dy > 0.0f ? 0.5f : 0.0f);
                }
                if (p.type == 6) // sprite: two corners
                {
                    hal::GsVertex a = p.v[0], b = p.v[1];
                    hal::GsVertex c1 = a, c2 = a;
                    c1.x = b.x; c1.s = b.s;
                    c2.y = b.y; c2.t = b.t;
                    const hal::GsVertex quad[6] = { a, c1, b, a, b, c2 };
                    for (const auto& v : quad)
                    {
                        // vb is write-combined upload memory: build the vertex here, store it once
                        Vertex o = MakeVertex(v, textured, fst, tw, th, false, last, dyp);
                        o.u *= su, o.v *= sv;
                        o.z = float(b.z) / zmax; // a sprite is flat, at its second corner's depth
                        vb[used++] = o;
                    }
                }
                else if (p.type >= 3 && p.type <= 5)
                {
                    for (int k = 0; k < 3; k++)
                    {
                        Vertex o = MakeVertex(p.v[k], textured, fst, tw, th, gouraud, last, dyp);
                        o.u *= su, o.v *= sv;
                        o.z = float(p.v[k].z) / zmax;
                        vb[used++] = o;
                    }
                }
            }
            if (dumpRuns) // GT4_PRIMLOG
            {
                float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
                for (size_t k = i; k < j; k++)
                    for (int n = 0; n < f.prims[k].count; n++)
                    {
                        const hal::GsVertex& v = f.prims[k].v[n];
                        x0 = std::min(x0, v.x), y0 = std::min(y0, v.y), x1 = std::max(x1, v.x), y1 = std::max(y1, v.y);
                    }
                // GT4_PRIMLOG_MINAREA=n: only runs whose box covers n GS pixels or more (full-screen passes)
                static const float minArea = getenv("GT4_PRIMLOG_MINAREA") ? float(atof(getenv("GT4_PRIMLOG_MINAREA"))) : 0.0f;
                if ((x1 - x0) * (y1 - y0) >= minArea) {
                Log("primlog: %4u prims type %d fbp %u fbw %u fpsm %X mask %08X zbp %u zpsm %X zmsk %u | tme %d tbp %u tbw %u psm %X tw %u th %u tex %d fb %d tcc %d tfx %d rgba %08X | abe %d alpha %llX test %llX | box %.0f,%.0f-%.0f,%.0f",
                    unsigned(j - i), p0.type, unsigned(p0.frame & 0x1FF) * 32, unsigned((p0.frame >> 16) & 0x3F), unsigned((p0.frame >> 24) & 0x3F),
                    unsigned(p0.frame >> 32), unsigned(p0.zbuf & 0x1FF) * 32, unsigned((p0.zbuf >> 24) & 0xF), unsigned((p0.zbuf >> 32) & 1), int(textured), unsigned(p0.tex0 & 0x3FFF), unsigned((p0.tex0 >> 14) & 0x3F),
                    unsigned((p0.tex0 >> 20) & 0x3F), 1u << ((p0.tex0 >> 26) & 0xF), 1u << ((p0.tex0 >> 30) & 0xF), p0.tex, p0.fbTex, int((p0.tex0 >> 34) & 1), int(tfx), p0.v[0].rgba, int(blend),
                    (unsigned long long)p0.alpha, (unsigned long long)p0.test, x0, y0, x1, y1);
                static const bool texPng = getenv("GT4_PRIMLOG_TEX") != nullptr; // GT4_PRIMLOG_TEX=1: also its texture as primtex_<frame>_<tex>.png
                if (texPng && textured && p0.tex >= 0 && f.textures[p0.tex])
                {
                    const hal::GsTexture& tx = *f.textures[p0.tex];
                    char nm[64];
                    snprintf(nm, sizeof nm, "primtex_%u_%d.png", unsigned(g_r.number), p0.tex);
                    std::vector<uint8_t> px(tx.pixels.size() * 4);
                    memcpy(px.data(), tx.pixels.data(), px.size());
                    WritePng(nm, tx.w, tx.h, px);
                }
                if (mem)
                    Log("primlog:      mem: indices %s %d (fbw %u), clut %s %d (fbw %u)", mi ? "target" : "local", mi ? p0.memIdxFbp : p0.memIdx, p0.memIdxFbw,
                        mc ? "target" : "local", mc ? p0.memClutFbp : p0.memPal, p0.memClutFbw);
                Log("primlog:      xyoff %llX v0 %.3f,%.3f z %X st %.5f,%.5f,%.3f v1 %.3f,%.3f z %X st %.5f,%.5f", (unsigned long long)p0.xyoffset, p0.v[0].x, p0.v[0].y, p0.v[0].z, p0.v[0].s, p0.v[0].t, p0.v[0].q,
                    p0.v[1].x, p0.v[1].y, p0.v[1].z, p0.v[1].s, p0.v[1].t);
                Log("primlog:      tex0 cbp %X cpsm %X csm %d csa %d cld %d | tex1 %llX | clamp %llX | texa %llX | colclamp %d pabe %d fba %d dthe %d fogcol %06X",
                    unsigned((p0.tex0 >> 37) & 0x3FFF), unsigned((p0.tex0 >> 51) & 0xF), int((p0.tex0 >> 55) & 1), int((p0.tex0 >> 56) & 0x1F), int((p0.tex0 >> 61) & 7),
                    (unsigned long long)p0.tex1, (unsigned long long)p0.clamp, (unsigned long long)p0.texa, int(p0.colclamp & 1), int(p0.pabe & 1), int(p0.fba & 1), int(p0.dthe & 1),
                    unsigned(p0.fogcol & 0xFFFFFF));
                }
            }
            if (ztst == 0) // depth test NEVER: nothing is drawn
                used = first;
            if (used > first)
            {
                // RT1: the target's alpha bytes when the draw writes alpha, else a sink
                const bool writesAlpha = (p0.frame >> 56) != 0xFF && ((p0.frame >> 24) & 0xF) != 1;
                if (writesAlpha)
                    AbTransition(list, t, D3D12_RESOURCE_STATE_RENDER_TARGET);
                const D3D12_CPU_DESCRIPTOR_HANDLE rtvs[2] = { Rtv(t.rtv), Rtv(writesAlpha ? t.abRtv : g_r.abSinkRtv) },
                                                  dsv = Dsv(DepthFor(uint32_t(p0.zbuf & 0x1FF), list).dsv);
                list->OMSetRenderTargets(2, rtvs, FALSE, &dsv);
                const D3D12_VIEWPORT vp{ 0, 0, float(kTargetW * s), float(kTargetH * sy), 0, 1 };
                const uint64_t sc = p0.scissor;
                const D3D12_RECT rect{ LONG((sc & 0x7FF) * s), LONG(((sc >> 32) & 0x7FF) * sy), LONG((((sc >> 16) & 0x7FF) + 1) * s),
                                       LONG((((sc >> 48) & 0x7FF) + 1) * sy) };
                list->RSSetViewports(1, &vp);
                list->RSSetScissorRects(1, &rect);
                list->SetGraphicsRootDescriptorTable(1, SrvGpu(srv));
                list->SetGraphicsRootDescriptorTable(2, SrvGpu(srv1));
                list->SetGraphicsRootDescriptorTable(3, SrvGpu(mi ? mi->abSrv : 0));
                list->SetGraphicsRootDescriptorTable(4, SrvGpu(mc ? mc->abSrv : 0));
                list->SetGraphicsRootDescriptorTable(5, SrvGpu(date ? dc->srv : 0));
                D3D12_VERTEX_BUFFER_VIEW vbv{ g_r.vb[g_r.frame]->GetGPUVirtualAddress() + UINT64(first) * sizeof(Vertex), (used - first) * UINT(sizeof(Vertex)),
                                              sizeof(Vertex) };
                list->IASetVertexBuffers(0, 1, &vbv);
                // the pixels that pass the alpha test, then those that fail it with what TEST.AFAIL
                // leaves them: nothing (KEEP), colour only (FB_ONLY, RGB_ONLY) or depth only (ZB_ONLY)
                for (int failing = 0; failing < 2; failing++)
                {
                    bool zw = zwrite, colour = true;
                    if (!failing && atst == 0)
                        continue;
                    if (failing)
                    {
                        if (atst == 1 || afail == 0 || (afail == 2 && !zwrite))
                            continue;
                        if (afail == 2)
                            colour = false;
                        else
                            zw = false;
                    }
                    // FRAME.FBMSK, per channel: a channel wholly masked is not written (partial masks within a
                    // channel are not kept)
                    const uint32_t fbmsk = uint32_t(p0.frame >> 32);
                    const bool noAlpha = ((p0.frame >> 24) & 0xF) == 1; // PSMCT24: no alpha channel
                    unsigned mask = 0;
                    for (int c = 0; colour && c < 4; c++)
                        if (((fbmsk >> (c * 8)) & 0xFF) != 0xFF && !(c == 3 && noAlpha))
                            mask |= 1u << c;
                    const unsigned eq = blend && colour ? 0x100 | unsigned(p0.alpha & 0xFF) | (noAlpha ? 0x200 : 0) : 0;
                    const float fix = float((p0.alpha >> 32) & 0xFF) / 128.0f;
                    const float factor[4] = { std::min(fix, 1.0f), std::min(fix, 1.0f), std::min(fix, 1.0f), std::min(fix, 1.0f) };
                    list->OMSetBlendFactor(factor);
                    list->SetPipelineState(PsoFor(eq, ztst, zw, mask));
                    const uint32_t tbp = uint32_t(p0.tex0 & 0x3FFF), cbp = uint32_t((p0.tex0 >> 37) & 0x3FFF);
                    const float consts[kConsts] = { 2.0f / float(kTargetW * s), 2.0f / float(kTargetH * sy), float(atst), float(aref),
                                              float(tfx), float((p0.tex0 >> 34) & 1), float(failing),
                                              fb && ((p0.tex0 >> 20) & 0x3F) == 1 ? 1.0f + float(p0.texa & 0xFF) / 128.0f : 0.0f, // PSMCT24: alpha is TEXA.TA0
                                              // m0..m3: MemTexel
                                              mem ? 1.0f : 0.0f, mi ? 1.0f : 0.0f, mc ? 1.0f : 0.0f, float((p0.tex1 >> 19) & 3), // TEX1.L
                                              float(1u << std::min<uint32_t>(10, uint32_t((p0.tex0 >> 26) & 0xF))), float(1u << std::min<uint32_t>(10, uint32_t((p0.tex0 >> 30) & 0xF))),
                                              float((p0.tex0 >> 14) & 0x3F), float(p0.memIdxFbw),
                                              mi ? float((tbp - uint32_t(p0.memIdxFbp)) * 64) : 0.0f, mc ? float((cbp - uint32_t(p0.memClutFbp)) * 64) : 0.0f, float(p0.memClutFbw), idxAlpha ? 1.0f : 0.0f,
                                              float(s), float(sy), float(p0.clamp & 15), (f.smode2 & 3) == 3 ? (float((p0.xyoffset >> 32) & 0xF) - 8.0f) / 16.0f : 0.0f,
                                              float((p0.clamp >> 4) & 0x3FF), float((p0.clamp >> 14) & 0x3FF), float((p0.clamp >> 24) & 0x3FF), float((p0.clamp >> 34) & 0x3FF),
                                              // m5: TEX1 MMAG linear, MMIN linear (LINEAR, LINEAR_MIPMAP_*: the base level filtered), LCM, K (signed 7.4)
                                              float((p0.tex1 >> 5) & 1), (((p0.tex1 >> 6) & 7) == 1 || ((p0.tex1 >> 6) & 7) >= 4) ? 1.0f : 0.0f,
                                              float(p0.tex1 & 1), float(int32_t(uint32_t(p0.tex1 >> 32) << 20) >> 20) / 16.0f,
                                              // m6: a render target bound whole: its GS size (the UVs' unit), on; TEST.DATE (1 + DATM)
                                              float(kTargetW), float(kTargetH), fb ? 1.0f : 0.0f, date ? 1.0f + float((p0.test >> 15) & 1) : 0.0f };
                    list->SetGraphicsRoot32BitConstants(0, kConsts, consts, 0);
                    list->DrawInstanced(used - first, 1, 0, 0);
                }
            }
            i = std::max(j, i + 1);
        }
    }

    if (have)
        StartReadbacks(list);

    // the displayed buffer into the window's picture rectangle
    const uint64_t dispfb = f.displayFb, display = f.display;
    const uint32_t fbp = uint32_t(dispfb & 0x1FF) * 32;
    auto it = g_r.targets.find(fbp);
    if (it != g_r.targets.end() && display != 0) // DISPLAY not set: nothing is shown (black)
    {
        Target& t = it->second;
        Transition(list, t, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        uint32_t ow, oh, px, py, pw, ph;
        PresenterOutputSize(ow, oh);
        GetSettings().PictureRect(ow, oh, px, py, pw, ph);
        // DISPLAY: DW/DH are in video clock units / lines; the frame buffer picture is magnified
        const uint32_t magh = uint32_t((display >> 23) & 0xF) + 1, magv = uint32_t((display >> 27) & 3) + 1;
        uint32_t dw = uint32_t((display >> 32) & 0xFFF) + 1, dh = uint32_t((display >> 44) & 0x7FF) + 1;
        float srcW = dw ? float(dw) / float(magh) : 640.0f, srcH = dh ? float(dh) / float(magv) : 448.0f;
        if (srcW < 64 || srcW > 1024)
            srcW = 640;
        // interlaced field mode (INT and FFMD): each field shows every other line, so the buffer
        // holds half of DH
        if ((f.smode2 & 3) == 3)
            srcH *= 0.5f;
        if (srcH < 64 || srcH > 1024)
            srcH = 448;
        const float x0 = float((dispfb >> 32) & 0x7FF), y0 = float((dispfb >> 43) & 0x7FF);
        const float u0 = x0 / kTargetW, v0 = y0 / kTargetH, u1 = (x0 + srcW) / kTargetW, v1 = (y0 + srcH) / kTargetH;
        Vertex* q = vb + used;
        const float L = 2.0f * px / ow - 1, R = 2.0f * (px + pw) / ow - 1, T = 1 - 2.0f * py / oh, B = 1 - 2.0f * (py + ph) / oh;
        const Vertex corners[6] = { { L, T, 0, 1, 1, 1, 1, 1, u0, v0, 1, 1 }, { R, T, 0, 1, 1, 1, 1, 1, u1, v0, 1, 1 }, { R, B, 0, 1, 1, 1, 1, 1, u1, v1, 1, 1 },
                                    { L, T, 0, 1, 1, 1, 1, 1, u0, v0, 1, 1 }, { R, B, 0, 1, 1, 1, 1, 1, u1, v1, 1, 1 }, { L, B, 0, 1, 1, 1, 1, 1, u0, v1, 1, 1 } };
        memcpy(q, corners, sizeof(corners));
        list->OMSetRenderTargets(1, &back, FALSE, nullptr);
        const D3D12_VIEWPORT vp{ 0, 0, float(ow), float(oh), 0, 1 };
        const D3D12_RECT rect{ 0, 0, LONG(ow), LONG(oh) };
        list->RSSetViewports(1, &vp);
        list->RSSetScissorRects(1, &rect);
        list->SetPipelineState(g_r.psoBlit.Get());
        list->SetGraphicsRootDescriptorTable(1, SrvGpu(t.srv));
        list->SetGraphicsRootDescriptorTable(2, SrvGpu(0));
        list->SetGraphicsRootDescriptorTable(3, SrvGpu(0));
        list->SetGraphicsRootDescriptorTable(4, SrvGpu(0));
        list->SetGraphicsRootDescriptorTable(5, SrvGpu(0));
        D3D12_VERTEX_BUFFER_VIEW vbv{ g_r.vb[g_r.frame]->GetGPUVirtualAddress() + UINT64(used) * sizeof(Vertex), 6 * sizeof(Vertex), sizeof(Vertex) };
        list->IASetVertexBuffers(0, 1, &vbv);
        list->DrawInstanced(6, 1, 0, 0);
        // GT4_SHOT=t1,t2,...: at those seconds after the first frame, copy the shown picture to a
        // readback buffer and write it to frame_<t>.png in the working directory (a test aid that
        // never touches the desktop)
        static std::vector<double> shots = [] {
            std::vector<double> v;
            if (const char* e = getenv("GT4_SHOT"))
                for (const char* c = e; *c;)
                {
                    v.push_back(atof(c));
                    while (*c && *c != ',') c++;
                    if (*c) c++;
                }
            return v;
        }();
        const double now = hal::GameSeconds(); // game time, as GT4_INPUT
        if (!shots.empty() && now >= shots.front())
        {
            const double when = shots.front();
            shots.erase(shots.begin());
            // GT4_SHOT_PAD=n: also capture n target rows/columns past the shown picture
            static const UINT pad = getenv("GT4_SHOT_PAD") ? UINT(atoi(getenv("GT4_SHOT_PAD"))) : 0;
            // GT4_SHOT_WIN=1: capture the window's back buffer (what is presented) instead of the target
            static const bool win = getenv("GT4_SHOT_WIN") != nullptr;
            const UINT sc = Scale(), w = win ? ow : (UINT(srcW) + pad) * sc, h = win ? oh : (UINT(srcH) + pad) * sy;
            const UINT pitch = (w * 4 + 255) & ~255u;
            D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_READBACK };
            D3D12_RESOURCE_DESC rd{};
            rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            rd.Width = UINT64(pitch) * h;
            rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1;
            rd.SampleDesc.Count = 1;
            rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            ComPtr<ID3D12Resource> rb;
            if (SUCCEEDED(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&rb))))
            {
                // GT4_SHOT_FBP=<fbp in blocks>: capture that render target instead of the shown one
                Target* tt = &t;
                if (const char* e = getenv("GT4_SHOT_FBP"))
                    if (auto f2 = g_r.targets.find(uint32_t(atoi(e))); f2 != g_r.targets.end())
                        tt = &f2->second, Transition(list, *tt, D3D12_RESOURCE_STATE_RENDER_TARGET);
                ID3D12Resource* from = win ? PresenterBackBuffer() : tt->tex.Get();
                D3D12_RESOURCE_BARRIER bb{};
                bb.Transition.pResource = from;
                bb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                bb.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
                bb.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
                if (win)
                    list->ResourceBarrier(1, &bb);
                else
                    Transition(list, *tt, D3D12_RESOURCE_STATE_COPY_SOURCE);
                D3D12_TEXTURE_COPY_LOCATION dst{ rb.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT }, src{ from, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
                dst.PlacedFootprint.Footprint = { DXGI_FORMAT_R8G8B8A8_UNORM, w, h, 1, pitch };
                src.SubresourceIndex = 0;
                const D3D12_BOX box{ win ? 0 : UINT(x0) * sc, win ? 0 : UINT(y0) * sy, 0, (win ? 0 : UINT(x0) * sc) + w, (win ? 0 : UINT(y0) * sy) + h, 1 };
                list->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
                if (win)
                {
                    std::swap(bb.Transition.StateBefore, bb.Transition.StateAfter);
                    list->ResourceBarrier(1, &bb);
                }
                Transition(list, *tt, D3D12_RESOURCE_STATE_RENDER_TARGET);
                Transition(list, t, D3D12_RESOURCE_STATE_RENDER_TARGET);
                PresenterEndFrame();
                PresenterWaitIdle();
                SyncReadbacksDone(f);
                std::vector<uint8_t> rgba(size_t(w) * h * 4);
                void* m = nullptr;
                const D3D12_RANGE range{ 0, SIZE_T(rd.Width) };
                if (SUCCEEDED(rb->Map(0, &range, &m)))
                {
                    for (UINT y = 0; y < h; y++)
                        memcpy(&rgba[size_t(y) * w * 4], static_cast<uint8_t*>(m) + size_t(y) * pitch, size_t(w) * 4);
                    rb->Unmap(0, nullptr);
                    // GT4_SHOT_ALPHA=1: the alpha channel as grey (white: GS alpha 0x80) instead of the colours
                    static const bool shotAlpha = getenv("GT4_SHOT_ALPHA") != nullptr;
                    for (size_t i = 3; i < rgba.size(); i += 4)
                    {
                        if (shotAlpha)
                            rgba[i - 3] = rgba[i - 2] = rgba[i - 1] = rgba[i];
                        rgba[i] = 255;
                    }
                    char name[64];
                    snprintf(name, sizeof name, "frame_%g.png", when);
                    Log("gs renderer: wrote %s (%ux%u)%s frame %u dispfb %llX prims %u, frame clock %.2f s", name, w, h, WritePng(name, w, h, rgba) ? "" : " FAILED", unsigned(g_r.number), (unsigned long long)dispfb, unsigned(f.prims.size()), hal::FrameSeconds());
                    // GT4_SHOT_RAM=1: also write EE RAM from 0x600000 (the first mapped byte) to ram_<t>.bin, to set
                    // beside a PCSX2 state's eeMemory.bin (tools/pcsx2_drive.py --ram)
                    if (getenv("GT4_SHOT_RAM"))
                    {
                        snprintf(name, sizeof name, "ram_%g.bin", when);
                        if (FILE* fp = fopen(name, "wb"))
                        {
                            fwrite(reinterpret_cast<const void*>(uintptr_t(0x600000)), 1, (32u << 20) - 0x600000, fp);
                            fclose(fp);
                        }
                    }
                }
                return;
            }
        }
        // GT4_SHOT_SEQ=t,n: from t seconds on, each of the next n shown pictures to seq_<k>.png,
        // copied out and written while the game runs on (a test aid for the pictures between two
        // VBLANKs, which GT4_SHOT's wait would make it miss)
        static double seqFrom = 0;
        static int seqLeft = [] {
            const char* e = getenv("GT4_SHOT_SEQ");
            if (!e)
                return 0;
            seqFrom = atof(e);
            const char* c = strchr(e, ',');
            return c ? std::min(atoi(c + 1), 400) : 120;
        }();
        if (seqLeft > 0 && now >= seqFrom)
        {
            const UINT sc = Scale(), w = UINT(srcW) * sc, h = UINT(srcH) * sy;
            const UINT pitch = (w * 4 + 255) & ~255u;
            D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_READBACK };
            D3D12_RESOURCE_DESC rd{};
            rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            rd.Width = UINT64(pitch) * h;
            rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1;
            rd.SampleDesc.Count = 1;
            rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            ComPtr<ID3D12Resource> rb;
            if (SUCCEEDED(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&rb))))
            {
                Transition(list, t, D3D12_RESOURCE_STATE_COPY_SOURCE);
                D3D12_TEXTURE_COPY_LOCATION dst{ rb.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT }, src{ t.tex.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
                dst.PlacedFootprint.Footprint = { DXGI_FORMAT_R8G8B8A8_UNORM, w, h, 1, pitch };
                src.SubresourceIndex = 0;
                const D3D12_BOX box{ UINT(x0) * sc, UINT(y0) * sy, 0, UINT(x0) * sc + w, UINT(y0) * sy + h, 1 };
                list->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
                static int seqIndex = 0;
                g_seq.pending.push_back({ std::move(rb), 0, w, h, pitch, seqIndex++, now, unsigned(g_r.number) });
                seqLeft--;
            }
        }
        Transition(list, t, D3D12_RESOURCE_STATE_RENDER_TARGET);
    }
    PresenterEndFrame();
    SeqCollect();
    SyncReadbacksDone(f);
}

