// The course's real shadows (castshadow.h)
#include "list_thread.h"
#include "castshadow.h"

#include <d3dcompiler.h>
#include <windows.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "hal/rygar/weather.h"
#include "log.h"
#include "presenter.h"

using Microsoft::WRL::ComPtr;

namespace
{
using hal::rygar::Casters;
constexpr float kHalf[castshadow::kMaps] = { 34, 120, 460, 200, 2200 }; // metres from a map's middle to its edge (along u)
// (the sky's, too, goes on until the road is a few lines of the picture: past its edge all counts as open, and at 70 m a road in the shade
// was seen to grow dark ahead of the car)
constexpr float kShift[castshadow::kMaps] = { 14, 48, 130, 0, 0 }; // metres pushed ahead of the camera along its look direction
constexpr float kDepth[castshadow::kMaps] = { 1200, 1200, 1200, 1200, 8000 }; // metres from its nearest place to its farthest (DepthOf in the shader)
constexpr float kTurned[castshadow::kMaps] = { .0003f, .0008f, .002f, 9, .003f }; // how far the sun goes before one is drawn again (radians)
constexpr float kAlphaCut = .45f; // LeafPS alpha clip threshold
constexpr UINT kSkyBoundsSide = 32; // 32x32 blocks for SKY cascade (SkySeen wide radius up to +-32 texels at 2048, +-16 at 1024)
const char kShader[] = R"(
cbuffer C : register(b0) { float4 rows[3]; };
Texture2DArray<float> pictures : register(t0);
SamplerState wrap : register(s0);
struct Out { float4 pos : SV_Position; float2 uv : TEXCOORD0; nointerpolation uint picture : TEXCOORD1; };
float4 Place(float3 p)
{
    const float4 q = float4(p, 1);
    return float4(dot(rows[0], q) * 2 - 1, 1 - dot(rows[1], q) * 2, dot(rows[2], q), 1);
}
float4 SolidVS(float3 p : POSITION) : SV_Position { return Place(p); }
Out LeafVS(float3 p : POSITION, float2 uv : TEXCOORD0, uint picture : TEXCOORD1)
{
    Out o;
    o.pos = Place(p), o.uv = uv, o.picture = picture;
    return o;
}
void LeafPS(Out i) { clip(pictures.Sample(wrap, float3(i.uv, i.picture)) - .45); }

// Exact (min, max) depth pyramid: 8x8 -> mid (256 or 128), then 8x8 or 4x4 -> bounds (32x32)
// Reduce1PS reads pictures (t0 = g.maps); Reduce2PS reads midMap (t1 = g.mid)
Texture2DArray<float2> midMap : register(t1);
float4 FullVS(uint id : SV_VertexID) : SV_Position
{
    const float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}
float2 Reduce1PS(float4 sv : SV_Position) : SV_Target
{
    const int slice = int(rows[0].x);
    const int2 base = int2(sv.xy) * 8;
    float lo = 1.0, hi = 0.0;
    [unroll] for (int y = 0; y < 8; y++)
        [unroll] for (int x = 0; x < 8; x++)
        {
            const float d = pictures.Load(int4(base + int2(x, y), slice, 0));
            lo = min(lo, d), hi = max(hi, d);
        }
    return float2(lo, hi);
}
float2 Reduce2PS(float4 sv : SV_Position) : SV_Target
{
    const int slice = int(rows[0].x), stepN = int(rows[0].y);
    const int2 base = int2(sv.xy) * stepN;
    float lo = 1.0, hi = 0.0;
    [loop] for (int y = 0; y < stepN; y++)
        [loop] for (int x = 0; x < stepN; x++)
        {
            const float2 m = midMap.Load(int4(base + int2(x, y), slice, 0));
            lo = min(lo, m.x), hi = max(hi, m.y);
        }
    return float2(lo, hi);
}
)";
struct Shadows
{
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> solid, leaf, reduce1, reduce2;
    ComPtr<ID3D12DescriptorHeap> dsvs, srvs, rtvs;
    ComPtr<ID3D12Resource> maps, mid, bounds, corners, pictures, staging;
    UINT side = 0, dsvStep = 0, rtvStep = 0, srvStep = 0;
    uint32_t course = 0;
    float roadSpanY = 40, casterSpanY = 60; // vertical elevation spans of the course (metres), for tight low-sun v extents
    bool has = false; // the course's corners are there
    UINT64 leavesAt = 0;
    struct Done // what a map was last drawn for
    {
        bool drawn = false;
        float middle[3]{}, sun[3]{};
        float texelU = 0, texelV = 0;
        castshadow::Map map;
    } done[castshadow::kMaps];
};
Shadows g;

void Barrier(ID3D12GraphicsCommandList* list, ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to, UINT part = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES)
{
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition = { r, part, from, to };
    list->ResourceBarrier(1, &b);
}
ComPtr<ID3D12Resource> Buffer(ID3D12Device* device, UINT64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_STATES state)
{
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = heap;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = size, rd.Height = 1, rd.DepthOrArraySize = 1, rd.MipLevels = 1, rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> r;
    device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, state, nullptr, IID_PPV_ARGS(&r));
    PresenterName(r, L"a buffer of the shadow maps");
    return r;
}
bool MapsFor(ID3D12Device* device, UINT side)
{
    if (g.maps && g.mid && g.bounds && g.side == side)
        return true;
    for (ComPtr<ID3D12Resource>* old : { std::addressof(g.maps), std::addressof(g.mid), std::addressof(g.bounds) })
        if (*old)
            PresenterRetire(old->Detach());
    for (auto& d : g.done)
        d.drawn = false;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = side, rd.Height = side, rd.DepthOrArraySize = castshadow::kMaps, rd.MipLevels = 1, rd.SampleDesc.Count = 1, rd.Format = DXGI_FORMAT_R32_TYPELESS;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = DXGI_FORMAT_D32_FLOAT, clear.DepthStencil.Depth = 1;
    if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear, IID_PPV_ARGS(&g.maps))))
        return g.maps.Reset(), false;
    PresenterName(g.maps, L"the shadow maps");
    D3D12_RESOURCE_DESC bd{};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    bd.Width = side / 8, bd.Height = side / 8, bd.DepthOrArraySize = castshadow::kMaps, bd.MipLevels = 1, bd.SampleDesc.Count = 1, bd.Format = DXGI_FORMAT_R32G32_FLOAT;
    bd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    D3D12_CLEAR_VALUE bclear{};
    bclear.Format = DXGI_FORMAT_R32G32_FLOAT, bclear.Color[0] = 1.0f, bclear.Color[1] = 0.0f;
    if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &bclear, IID_PPV_ARGS(&g.mid))))
        return g.mid.Reset(), false;
    PresenterName(g.mid, L"the shadow maps mid bounds");
    // Bounds texture: side/16 (128x128 at 2048, 64x64 at 1024) with mips down to 32x32 (SKY uses the 32x32 mip; sun cascades use mip 0: 16x16 texels/block -> +-8 texels >= 7.5 max PCF)
    const UINT boundsSide = side / 16, boundsMips = boundsSide == 128 ? 3 : 2;
    bd.Width = boundsSide, bd.Height = boundsSide, bd.MipLevels = UINT16(boundsMips);
    if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &bclear, IID_PPV_ARGS(&g.bounds))))
        return g.bounds.Reset(), false;
    PresenterName(g.bounds, L"the shadow maps bounds");
    D3D12_CPU_DESCRIPTOR_HANDLE to = g.dsvs->GetCPUDescriptorHandleForHeapStart();
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g.rtvs->GetCPUDescriptorHandleForHeapStart();
    host::list_thread::Drain();
    for (UINT k = 0; k < castshadow::kMaps; k++, to.ptr += g.dsvStep)
    {
        D3D12_DEPTH_STENCIL_VIEW_DESC vd{};
        vd.Format = DXGI_FORMAT_D32_FLOAT, vd.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2DARRAY;
        vd.Texture2DArray.FirstArraySlice = k, vd.Texture2DArray.ArraySize = 1;
        device->CreateDepthStencilView(g.maps.Get(), &vd, to);
        D3D12_RENDER_TARGET_VIEW_DESC rv{};
        rv.Format = DXGI_FORMAT_R32G32_FLOAT, rv.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2DARRAY;
        rv.Texture2DArray.FirstArraySlice = k, rv.Texture2DArray.ArraySize = 1;
        device->CreateRenderTargetView(g.mid.Get(), &rv, { rtv.ptr + SIZE_T(k) * g.rtvStep });
        rv.Texture2DArray.MipSlice = k == castshadow::kSky ? boundsMips - 1 : 0;
        device->CreateRenderTargetView(g.bounds.Get(), &rv, { rtv.ptr + SIZE_T(castshadow::kMaps + k) * g.rtvStep });
    }
    // SRV slots 8 and 9: g.maps (R32_FLOAT) and g.mid (R32G32_FLOAT) for the reduction passes
    D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY, sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture2DArray.MipLevels = 1, sd.Texture2DArray.ArraySize = castshadow::kMaps;
    D3D12_CPU_DESCRIPTOR_HANDLE srvAt = g.srvs->GetCPUDescriptorHandleForHeapStart();
    sd.Format = DXGI_FORMAT_R32_FLOAT;
    device->CreateShaderResourceView(g.maps.Get(), &sd, { srvAt.ptr + SIZE_T(8) * g.srvStep });
    sd.Format = DXGI_FORMAT_R32G32_FLOAT;
    device->CreateShaderResourceView(g.mid.Get(), &sd, { srvAt.ptr + SIZE_T(9) * g.srvStep });
    g.side = side;
    return true;
}
constexpr UINT kSide = Casters::kSide, kLevels = 7; // 64 .. 1
// Fraction of bilinearly sampled sub-texels passing clip(alpha - kAlphaCut) when alpha is scaled by `scale`.
float AlphaCoverage(const uint8_t* img, UINT side, float scale)
{
    const auto at = [&](UINT x, UINT y) { return std::min(float(img[size_t(y % side) * side + (x % side)]) * (scale / 255.0f), 1.0f); };
    UINT pass = 0;
    for (UINT y = 0; y < side; y++)
        for (UINT x = 0; x < side; x++)
        {
            const float c00 = at(x, y), c10 = at(x + 1, y), c01 = at(x, y + 1), c11 = at(x + 1, y + 1);
            for (int sy = 0; sy < 2; sy++)
            {
                const float fy = sy ? .75f : .25f, a = c00 + (c01 - c00) * fy, b = c10 + (c11 - c10) * fy;
                pass += (a + (b - a) * .25f) >= kAlphaCut;
                pass += (a + (b - a) * .75f) >= kAlphaCut;
            }
        }
    return float(pass) / float(side * side * 4);
}
// Scale factor that keeps mip `m`'s alpha-test coverage matching mip 0 (prevents trees & fences from disappearing in coarse cascades).
float AlphaScale(const uint8_t* img, UINT side, float target)
{
    if (target <= .002f || target >= .998f)
        return 1.0f;
    float lo = .25f, hi = 8.0f;
    for (int i = 0; i < 10; i++)
    {
        const float mid = (lo + hi) * .5f;
        if (AlphaCoverage(img, side, mid) < target)
            lo = mid;
        else
            hi = mid;
    }
    const float e1 = std::fabs(AlphaCoverage(img, side, 1.0f) - target);
    const float eLo = std::fabs(AlphaCoverage(img, side, lo) - target);
    const float eHi = std::fabs(AlphaCoverage(img, side, hi) - target);
    return e1 <= eLo && e1 <= eHi ? 1.0f : (eLo <= eHi ? lo : hi);
}
// The course's corners and its leaves' pictures, once a course
void CourseFor(ID3D12Device* device, ID3D12GraphicsCommandList* list, const hal::rygar::CourseGround& ground)
{
    if (g.course == ground.serial)
        return;
    g.course = ground.serial, g.has = false;
    for (auto& d : g.done)
        d.drawn = false;
    for (ComPtr<ID3D12Resource>* old : { std::addressof(g.corners), std::addressof(g.pictures), std::addressof(g.staging) })
        if (*old)
            PresenterRetire(old->Detach());
    const Casters& c = ground.casters;
    const UINT64 solid = c.solid.size() * sizeof c.solid[0], leaves = c.leaves.size() * sizeof(Casters::Leaf);
    if (!(solid + leaves))
        return;
    // Vertical span of the course's road and casters (constant for the whole race, so low-sun v extents stay rock-steady).
    {
        float rLo = 1e9f, rHi = -1e9f, cLo = 1e9f, cHi = -1e9f;
        for (size_t i = 1; i < ground.vertices.size(); i += 3)
            rLo = std::min(rLo, ground.vertices[i]), rHi = std::max(rHi, ground.vertices[i]);
        for (const Casters::Piece& p : c.solidPieces)
            if (!p.far_) // (what stands beyond the course gets no shadow itself)
                cLo = std::min(cLo, p.low[1]), cHi = std::max(cHi, p.high[1]);
        for (const Casters::Piece& p : c.leafPieces)
            if (!p.far_)
                cLo = std::min(cLo, p.low[1]), cHi = std::max(cHi, p.high[1]);
        g.roadSpanY = rLo < rHi ? std::clamp(rHi - rLo, 0.0f, 300.0f) : 40.0f;
        g.casterSpanY = cLo < cHi ? std::clamp(cHi - cLo, 0.0f, 300.0f) : 60.0f;
    }
    // each picture smaller and smaller, preserving alpha-test coverage so trees & fences keep their shadows in coarse cascades
    const UINT count = std::max(c.pictureCount, 1u);
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = kSide, rd.Height = kSide, rd.DepthOrArraySize = UINT16(count), rd.MipLevels = kLevels, rd.SampleDesc.Count = 1, rd.Format = DXGI_FORMAT_R8_UNORM;
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> parts(size_t(count) * kLevels);
    UINT64 all = 0;
    const UINT64 picturesAt = (solid + leaves + 511) & ~511ull;
    device->GetCopyableFootprints(&rd, 0, UINT(parts.size()), picturesAt, parts.data(), nullptr, nullptr, &all);
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    g.corners = Buffer(device, solid + leaves, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
    g.staging = Buffer(device, picturesAt + all, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    uint8_t* to = nullptr;
    const D3D12_RANGE none{ 0, 0 };
    if (!g.corners || !g.staging || FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&g.pictures))) || FAILED(g.staging->Map(0, &none, reinterpret_cast<void**>(&to))))
        return;
    memcpy(to, c.solid.data(), solid), memcpy(to + solid, c.leaves.data(), leaves);
    std::vector<uint8_t> scaled(size_t(kSide) * kSide);
    for (UINT k = 0; k < count; k++)
    {
        std::vector<uint8_t> level(size_t(kSide) * kSide, 255);
        if (k < c.pictureCount)
            memcpy(level.data(), &c.pictures[size_t(k) * kSide * kSide], level.size());
        const float target = AlphaCoverage(level.data(), kSide, 1.0f);
        for (UINT m = 0, side = kSide; m < kLevels; m++, side /= 2)
        {
            const float scale = m == 0 ? 1.0f : AlphaScale(level.data(), side, target);
            const uint8_t* src = level.data();
            if (scale != 1.0f)
            {
                for (UINT i = 0; i < side * side; i++)
                    scaled[i] = uint8_t(std::min(std::lround(float(level[i]) * scale), 255l));
                src = scaled.data();
            }
            const auto& f = parts[size_t(k) * kLevels + m];
            for (UINT y = 0; y < side; y++)
                memcpy(to + f.Offset + size_t(y) * f.Footprint.RowPitch, &src[size_t(y) * side], side);
            for (UINT y = 0; y < side / 2; y++)
                for (UINT x = 0; x < side / 2; x++)
                    level[size_t(y) * (side / 2) + x] = uint8_t((level[size_t(y) * 2 * side + x * 2] + level[size_t(y) * 2 * side + x * 2 + 1] + level[(size_t(y) * 2 + 1) * side + x * 2] + level[(size_t(y) * 2 + 1) * side + x * 2 + 1]) / 4);
        }
    }
    g.staging->Unmap(0, nullptr);
    Barrier(list, g.corners.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyBufferRegion(g.corners.Get(), 0, g.staging.Get(), 0, solid + leaves);
    Barrier(list, g.corners.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    for (UINT i = 0; i < parts.size(); i++)
    {
        D3D12_TEXTURE_COPY_LOCATION dst{ g.pictures.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {} }, src{ g.staging.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, {} };
        dst.SubresourceIndex = i, src.PlacedFootprint = parts[i];
        list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    }
    Barrier(list, g.pictures.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY, sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING, sd.Format = DXGI_FORMAT_R8_UNORM;
    sd.Texture2DArray.MipLevels = kLevels, sd.Texture2DArray.ArraySize = count;
    // (one place in the heap a course, by turns: the last course's may still be drawn with)
    static UINT turn = 0;
    turn = (turn + 1) % 8;
    D3D12_CPU_DESCRIPTOR_HANDLE at = g.srvs->GetCPUDescriptorHandleForHeapStart();
    at.ptr += SIZE_T(turn) * device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    device->CreateShaderResourceView(g.pictures.Get(), &sd, at);
    g.leavesAt = solid | UINT64(turn) << 56;
    g.has = true;
}
float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void DrawOne(ID3D12Device* device, ID3D12GraphicsCommandList* list, const Casters& c, int k, const float centre[3], const float L[3])
{
    // the map's own axes: across, down, and away from the sun
    const float flat = std::sqrt(L[0] * L[0] + L[2] * L[2]);
    float across[3] = { 1, 0, 0 };
    if (flat > 1e-3f)
        across[0] = L[2] / flat, across[2] = -L[0] / flat;
    const float* const u = across;
    const float v[3] = { L[1] * u[2] - L[2] * u[1], L[2] * u[0] - L[0] * u[2], L[0] * u[1] - L[1] * u[0] };
    const float halfU = kHalf[k];
    // At low sun angles, v is nearly vertical: fit halfV to the actual vertical projection of ground + height
    // instead of +/-halfU of empty sky/underground (3-4x sharper vertical texels at sunrise, same cost).
    float halfV = halfU;
    if (k != castshadow::kSky)
    {
        const float rise = k == castshadow::kWide ? g.casterSpanY + 60 : k == castshadow::kNear - 1 ? std::min(g.casterSpanY + 20.0f, 140.0f) : std::min(g.roadSpanY + 30.0f, halfU * .25f + 35.0f);
        halfV = std::clamp(halfU * std::max(L[1], 0.0f) + rise * flat, std::min(halfU, 26.0f), halfU);
    }
    const float texelU = 2 * halfU / float(g.side), texelV = 2 * halfV / float(g.side);
    // (its middle goes from texel to texel, so that nothing crawls as the camera drives)
    const float mu = std::round(Dot(centre, u) / texelU) * texelU, mv = std::round(Dot(centre, v) / texelV) * texelV, ml = Dot(centre, L);
    castshadow::Map& m = g.done[k].map;
    for (int a = 0; a < 3; a++)
        m.rows[0][a] = u[a] / (2 * halfU), m.rows[1][a] = v[a] / (2 * halfV), m.rows[2][a] = -L[a] / kDepth[k];
    m.rows[0][3] = .5f - mu / (2 * halfU), m.rows[1][3] = .5f - mv / (2 * halfV), m.rows[2][3] = .5f + ml / kDepth[k];
    g.done[k].drawn = true, g.done[k].texelU = texelU, g.done[k].texelV = texelV;
    memcpy(g.done[k].middle, centre, 12), memcpy(g.done[k].sun, L, 12);

    D3D12_CPU_DESCRIPTOR_HANDLE dsv = g.dsvs->GetCPUDescriptorHandleForHeapStart();
    dsv.ptr += SIZE_T(k) * g.dsvStep;
    Barrier(list, g.maps.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE, UINT(k));
    list->OMSetRenderTargets(0, nullptr, FALSE, &dsv);
    list->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1, 0, 0, nullptr);
    const D3D12_VIEWPORT vp{ 0, 0, float(g.side), float(g.side), 0, 1 };
    const D3D12_RECT rect{ 0, 0, LONG(g.side), LONG(g.side) };
    list->RSSetViewports(1, &vp), list->RSSetScissorRects(1, &rect);
    list->SetGraphicsRootSignature(g.root.Get());
    list->SetGraphicsRoot32BitConstants(0, 12, m.rows, 0);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    const auto inside = [&](const Casters::Piece& p) { // its box in the map
        for (int axisIdx = 0; axisIdx < 2; axisIdx++)
        {
            const float* axis = axisIdx == 0 ? u : v;
            const float lim = axisIdx == 0 ? halfU : halfV;
            const float mid0 = axisIdx == 0 ? mu : mv;
            float mid = 0, reach = 0;
            for (int a = 0; a < 3; a++)
                mid += axis[a] * (p.low[a] + p.high[a]) * .5f, reach += std::fabs(axis[a]) * (p.high[a] - p.low[a]) * .5f;
            if (std::fabs(mid - mid0) > lim + reach)
                return false;
        }
        return true;
    };
    const UINT64 leavesAt = g.leavesAt & 0xFFFFFFFFFFFFFFull, base = g.corners->GetGPUVirtualAddress();
    const auto draw = [&](const std::vector<Casters::Piece>& pieces) {
        for (size_t i = 0; i < pieces.size();) // (neighbours that both are in it in one go)
        {
            if (!inside(pieces[i]))
            {
                i++;
                continue;
            }
            const uint32_t first = pieces[i].first;
            uint32_t count = 0;
            for (; i < pieces.size() && inside(pieces[i]); i++)
                count += pieces[i].count;
            list->DrawInstanced(count, 1, first, 0);
        }
    };
    if (!c.solid.empty())
    {
        const D3D12_VERTEX_BUFFER_VIEW vb{ base, UINT(leavesAt), sizeof c.solid[0] };
        list->SetPipelineState(g.solid.Get()), list->IASetVertexBuffers(0, 1, &vb);
        draw(c.solidPieces);
    }
    if (!c.leaves.empty())
    {
        ID3D12DescriptorHeap* heaps[] = { g.srvs.Get() };
        list->SetDescriptorHeaps(1, heaps);
        D3D12_GPU_DESCRIPTOR_HANDLE at = g.srvs->GetGPUDescriptorHandleForHeapStart();
        at.ptr += (g.leavesAt >> 56) * device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        list->SetGraphicsRootDescriptorTable(1, at);
        const D3D12_VERTEX_BUFFER_VIEW vb{ base + leavesAt, UINT(c.leaves.size() * sizeof(Casters::Leaf)), sizeof(Casters::Leaf) };
        list->SetPipelineState(g.leaf.Get()), list->IASetVertexBuffers(0, 1, &vb);
        draw(c.leafPieces);
    }
    Barrier(list, g.maps.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, UINT(k));
    // Build exact (min, max) depth bounds for slice k (only runs when cascade k updates):
    // Sun cascades (0,1,2,4) -> mip 0 at side/16 (128x128 or 64x64, exact 16x16 texels/block); SKY (3) -> 32x32 mip.
    if (g.reduce1 && g.reduce2 && g.mid && g.bounds)
    {
        ID3D12DescriptorHeap* heaps[] = { g.srvs.Get() };
        list->SetDescriptorHeaps(1, heaps);
        list->SetGraphicsRootSignature(g.root.Get());
        const UINT midSide = g.side / 8, boundsSide = g.side / 16, boundsMips = boundsSide == 128 ? 3 : 2;
        const bool isSky = k == castshadow::kSky;
        const UINT outSide = isSky ? kSkyBoundsSide : boundsSide;
        const UINT outSub = (isSky ? boundsMips - 1 : 0) + UINT(k) * boundsMips;
        const float rc[12] = { float(k), float(midSide / outSide) };
        list->SetGraphicsRoot32BitConstants(0, 12, rc, 0);
        // Pass 1: maps[k] -> mid[k] (8x8 reduction)
        Barrier(list, g.mid.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, UINT(k));
        D3D12_CPU_DESCRIPTOR_HANDLE rtv1 = g.rtvs->GetCPUDescriptorHandleForHeapStart();
        rtv1.ptr += SIZE_T(k) * g.rtvStep;
        list->OMSetRenderTargets(1, &rtv1, FALSE, nullptr);
        const D3D12_VIEWPORT vp1{ 0, 0, float(midSide), float(midSide), 0, 1 };
        const D3D12_RECT rect1{ 0, 0, LONG(midSide), LONG(midSide) };
        list->RSSetViewports(1, &vp1), list->RSSetScissorRects(1, &rect1);
        D3D12_GPU_DESCRIPTOR_HANDLE srv1 = g.srvs->GetGPUDescriptorHandleForHeapStart();
        srv1.ptr += UINT64(8) * g.srvStep;
        list->SetGraphicsRootDescriptorTable(1, srv1);
        list->SetPipelineState(g.reduce1.Get());
        list->DrawInstanced(3, 1, 0, 0);
        Barrier(list, g.mid.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, UINT(k));
        // Pass 2: mid[k] -> bounds[k, mip] (2x2 for sun cascades, 8x8 or 4x4 for SKY)
        Barrier(list, g.bounds.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET, outSub);
        D3D12_CPU_DESCRIPTOR_HANDLE rtv2 = g.rtvs->GetCPUDescriptorHandleForHeapStart();
        rtv2.ptr += SIZE_T(castshadow::kMaps + k) * g.rtvStep;
        list->OMSetRenderTargets(1, &rtv2, FALSE, nullptr);
        const D3D12_VIEWPORT vp2{ 0, 0, float(outSide), float(outSide), 0, 1 };
        const D3D12_RECT rect2{ 0, 0, LONG(outSide), LONG(outSide) };
        list->RSSetViewports(1, &vp2), list->RSSetScissorRects(1, &rect2);
        D3D12_GPU_DESCRIPTOR_HANDLE srv2 = g.srvs->GetGPUDescriptorHandleForHeapStart();
        srv2.ptr += UINT64(8) * g.srvStep;
        list->SetGraphicsRootDescriptorTable(1, srv2);
        list->SetPipelineState(g.reduce2.Get());
        list->DrawInstanced(3, 1, 0, 0);
        Barrier(list, g.bounds.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, outSub);
    }
}
}

bool castshadow::Make(ID3D12Device* device)
{
    if (g.leaf)
        return true;
    ComPtr<ID3DBlob> solidVs, leafVs, leafPs, fullVs, red1Ps, red2Ps, err, sig;
    const auto compile = [&](const char* entry, const char* target, ComPtr<ID3DBlob>& out) {
        if (SUCCEEDED(D3DCompile(kShader, sizeof kShader - 1, "castshadow", nullptr, nullptr, entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &out, &err)))
            return true;
        Log("castshadow: shader %s: %s", entry, err ? static_cast<const char*>(err->GetBufferPointer()) : "?");
        return false;
    };
    if (!compile("SolidVS", "vs_5_0", solidVs) || !compile("LeafVS", "vs_5_0", leafVs) || !compile("LeafPS", "ps_5_0", leafPs) ||
        !compile("FullVS", "vs_5_0", fullVs) || !compile("Reduce1PS", "ps_5_0", red1Ps) || !compile("Reduce2PS", "ps_5_0", red2Ps))
        return false;
    const D3D12_DESCRIPTOR_RANGE range{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 2, 0, 0, 0 };
    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants = { 0, 0, 12 };
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable = { 1, &range };
    D3D12_STATIC_SAMPLER_DESC wrap{};
    wrap.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    wrap.AddressU = wrap.AddressV = wrap.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    wrap.MaxLOD = D3D12_FLOAT32_MAX, wrap.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    const D3D12_ROOT_SIGNATURE_DESC rd{ 2, params, 1, &wrap, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
    if (FAILED(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err)) || FAILED(device->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&g.root))))
        return Log("castshadow: root signature failed"), false;
    const D3D12_INPUT_ELEMENT_DESC elements[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 1, DXGI_FORMAT_R32_UINT, 0, 20, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };
    const auto pipeline = [&](ID3DBlob* vs, ID3DBlob* ps, UINT inputs, ComPtr<ID3D12PipelineState>& out) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
        pd.pRootSignature = g.root.Get();
        pd.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
        if (ps)
            pd.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
        pd.InputLayout = { elements, inputs };
        pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        pd.RasterizerState.SlopeScaledDepthBias = 1.2f; // (DepthClipEnable off: what is nearer to the sun than the map begins counts too)
        pd.RasterizerState.DepthBiasClamp = .0008f;     // (cap runaway depth push on grazing vertical walls in coarse cascades)
        pd.DepthStencilState.DepthEnable = TRUE, pd.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL, pd.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
        pd.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        pd.SampleMask = ~0u, pd.SampleDesc.Count = 1;
        return SUCCEEDED(device->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&out)));
    };
    const auto reducePso = [&](ID3DBlob* ps, ComPtr<ID3D12PipelineState>& out) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
        pd.pRootSignature = g.root.Get();
        pd.VS = { fullVs->GetBufferPointer(), fullVs->GetBufferSize() };
        pd.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
        pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        pd.NumRenderTargets = 1, pd.RTVFormats[0] = DXGI_FORMAT_R32G32_FLOAT;
        pd.SampleMask = ~0u, pd.SampleDesc.Count = 1;
        return SUCCEEDED(device->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&out)));
    };
    const D3D12_DESCRIPTOR_HEAP_DESC dh{ D3D12_DESCRIPTOR_HEAP_TYPE_DSV, castshadow::kMaps, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 },
        sh{ D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 10, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 },
        rh{ D3D12_DESCRIPTOR_HEAP_TYPE_RTV, castshadow::kMaps * 2, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 };
    g.dsvStep = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
    g.rtvStep = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    g.srvStep = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    if (!pipeline(solidVs.Get(), nullptr, 1, g.solid) || FAILED(device->CreateDescriptorHeap(&dh, IID_PPV_ARGS(&g.dsvs))) ||
        FAILED(device->CreateDescriptorHeap(&sh, IID_PPV_ARGS(&g.srvs))) || FAILED(device->CreateDescriptorHeap(&rh, IID_PPV_ARGS(&g.rtvs))) ||
        !pipeline(leafVs.Get(), leafPs.Get(), 3, g.leaf) || !reducePso(red1Ps.Get(), g.reduce1) || !reducePso(red2Ps.Get(), g.reduce2))
        return Log("castshadow: pipelines failed"), false;
    return true;
}

ID3D12Resource* castshadow::Texture() { return g.maps.Get(); }
ID3D12Resource* castshadow::Bounds() { return g.bounds.Get(); }

bool castshadow::Draw(ID3D12Device* device, ID3D12GraphicsCommandList* list, const hal::rygar::CourseGround& ground, const float centre[3], const float forward[3], bool reuse, const float sun[3], bool sunny, int quality, Maps& out)
{
    out.any = false;
    if (!g.leaf || !MapsFor(device, quality > 0 ? 2048 : 1024))
        return false;
    CourseFor(device, list, ground);
    if (!g.has)
        return false;
    static constexpr float kUp[3] = { 0, 1, 0 };
    float fwd[2]{};
    if (forward)
        if (const float l = std::hypot(forward[0], forward[2]); l > 1e-3f)
            fwd[0] = forward[0] / l, fwd[1] = forward[2] / l;
    for (int k = 0; k < kMaps; k++)
    {
        const bool sky = k == kSky;
        const float* L = sky ? kUp : sun;
        const float target[3] = { centre[0] + fwd[0] * kShift[k], centre[1], centre[2] + fwd[1] * kShift[k] };
        const Shadows::Done& d = g.done[k];
        const float x = target[0] - d.middle[0], y = target[1] - d.middle[1], z = target[2] - d.middle[2];
        const float cx = d.sun[1] * L[2] - d.sun[2] * L[1], cy = d.sun[2] * L[0] - d.sun[0] * L[2], cz = d.sun[0] * L[1] - d.sun[1] * L[0];
        const float dist = std::sqrt(x * x + y * y + z * z);
        const bool moved = dist > kHalf[k] * (reuse ? .85f : .12f), turned = std::sqrt(cx * cx + cy * cy + cz * cz) > kTurned[k];
        if (!d.drawn || ((sky || sunny) && (moved || turned)))
            DrawOne(device, list, ground.casters, k, target, L);
        out.map[k] = g.done[k].map, out.texel[k] = g.done[k].texelU, out.texelV[k] = g.done[k].texelV;
    }
    out.any = true;
    return true;
}
