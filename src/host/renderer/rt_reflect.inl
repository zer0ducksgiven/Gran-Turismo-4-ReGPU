// Included in gs_renderer.cpp after native_geometry.inl.
// Ray-traced reflections on the cars (gt4.ini rt_reflections; rt_reflect.hlsl). GT4 adds a car's reflection over its paint from a small
// picture of what is around it (shape_math.inl's lights 6 and 9). Where a ray from the paint finds something, that is drawn instead; where it
// finds nothing GT4's picture stays, and how much a part reflects is GT4's own either way.
// The scene is GT4's: each native shape's mesh is a small structure of its own, kept as long as the shape is drawn, and a picture has
// one list of where they all are. The course's shapes have one matrix, the camera's: theirs are kept for a while after GT4 stops
// drawing them, so that what is behind the camera is there to be reflected.
#if GT4_MACOS
bool RtReflectOn() { return false; }
void RtReflectScene(const hal::GsFrame&, ID3D12GraphicsCommandList*, const std::function<UINT(int32_t)>&, const std::function<void()>&, int) {}
bool RtShadowHides(uint32_t) { return false; }
bool RtShadowDraw(ID3D12GraphicsCommandList*, Target&, Depth&, uint32_t) { return false; }
UINT RtReflectFor(const hal::GsFrame&, const hal::GsPrim&) { return 0; }
#else
#include "../rt_reflect_ps.h"
#include "../rt_reflect_vs.h"
#include "../rt_shade_ps.h"
namespace rtr
{
constexpr uint32_t kMostInstances = 4096, kMostBuilds = 192; // (new meshes a picture)
constexpr UINT64 kBlock = 16ull << 20;
constexpr float kFarCar = 80.0f; // metres
// A buffer given out in parts
struct Block
{
    ComPtr<ID3D12Resource> buf;
    D3D12_GPU_VIRTUAL_ADDRESS at = 0;
    std::map<UINT64, UINT64> room; // from, bytes
    UINT64 held = 0;
};
struct Part { int block = -1; UINT64 off = 0, bytes = 0; };
struct Pool
{
    std::vector<Block> blocks;
    D3D12_RESOURCE_STATES state;
    D3D12_RESOURCE_FLAGS flags;
    size_t most;
    std::vector<std::pair<uint64_t, Part>> gone; // and the picture that last had it
    bool Take(UINT64 bytes, Part& p)
    {
        bytes = (bytes + 255) & ~255ull;
        for (size_t b = 0; b < blocks.size(); b++)
            for (auto it = blocks[b].room.begin(); it != blocks[b].room.end(); ++it)
                if (it->second >= bytes)
                {
                    p = { int(b), it->first, bytes };
                    const UINT64 left = it->second - bytes;
                    blocks[b].room.erase(it);
                    if (left)
                        blocks[b].room[p.off + bytes] = left;
                    blocks[b].held += bytes;
                    return true;
                }
        if (blocks.size() >= most || bytes > kBlock)
            return false;
        D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, rd.Width = kBlock, rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1, rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR, rd.Flags = flags;
        Block b;
        if (FAILED(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, state, nullptr, IID_PPV_ARGS(&b.buf))))
            return false;
        PresenterName(b.buf, L"the ray tracing scene");
        b.at = b.buf->GetGPUVirtualAddress(), b.room[0] = kBlock;
        blocks.push_back(std::move(b));
        return Take(bytes, p);
    }
    void Give(const Part& p, uint64_t now) { if (p.block >= 0) gone.push_back({ now, p }); }
    void Reclaim(uint64_t now)
    {
        size_t left = 0;
        for (auto& [when, p] : gone)
        {
            if (when + kFrames + 1 >= now)
            {
                gone[left++] = { when, p };
                continue;
            }
            auto& room = blocks[size_t(p.block)].room;
            blocks[size_t(p.block)].held -= p.bytes;
            auto it = room.emplace(p.off, p.bytes).first;
            if (const auto after = std::next(it); after != room.end() && it->first + it->second == after->first)
                it->second += after->second, room.erase(after);
            if (it != room.begin())
                if (const auto before = std::prev(it); before->first + before->second == it->first)
                    before->second += it->second, room.erase(it);
        }
        gone.resize(left);
    }
    D3D12_GPU_VIRTUAL_ADDRESS At(const Part& p) const { return blocks[size_t(p.block)].at + p.off; }
};
Pool g_structures{ {}, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, 12, {} };
Pool g_meshes{ {}, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_FLAG_NONE, 1, {} };
uint64_t g_now = 0;
struct Mesh
{
    Part structure, data;
    uint32_t vertices = 0, triangles = 0;
    float lo[3]{}, hi[3]{}; // its box, in its own units
    ~Mesh() { g_structures.Give(structure, g_now), g_meshes.Give(data, g_now); }
};
struct Rec { uint32_t vertices, indices, tex, flags, light, group, aref, pad; };
struct Kept // a shape of the course
{
    std::shared_ptr<Mesh> mesh;
    uint64_t texture = 0; // its hash (Renderer::textures); 0 none
    Rec rec{};
    bool solid = true;
    int64_t seen = 0;
    float at[3][4]; // its own space into the world: that of the picture the first of them was in
};
struct Place { std::shared_ptr<Mesh> mesh; uint32_t written = 0; uint64_t hash = 0, lastUse = 0; };
struct View // a camera's picture of this frame
{
    uint32_t fbp, from = 0, to = 0; // (from, to: its shapes)
    float vp[4];
    ComPtr<ID3D12Resource> tex;
    UINT srv = 0, rtv = ~0u, w = 0, h = 0;
    bool on = false;
    // the cars' sun shadows on the course, drawn once (RtShadowDraw) in place of GT4's own: what that needs of the scene
    D3D12_RECT shadeBox{};
    float shade[16]{};
    D3D12_GPU_VIRTUAL_ADDRESS recs = 0;
    ComPtr<ID3D12Resource> top; // its scene
    UINT64 topSize = 0;
    bool shadeOn = false;
};
struct
{
    int ready = -1;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> pso, shadePso;
    std::vector<uint32_t> hidden; // the shapes of GT4's own sun shadows that the traced ones stand for, this picture
    std::unordered_map<uint64_t, Place> places; // by where in the mesh ring
    std::unordered_map<uint64_t, std::vector<Kept>> course; // by mesh, texture and how it is drawn
    std::vector<std::pair<uint64_t, Place*>> order; // the places in the order the shapes were drawn in last
    size_t kept = 0;
    ComPtr<ID3D12Resource> scratch;
    UINT64 scratchSize = 0;
    View views[4];
    int64_t lastWorld = 0;
    unsigned halves = 0; // pictures in a row that seemed cut in two
} g;

int64_t NowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

bool Init()
{
    if (g.ready >= 0)
        return g.ready == 1;
    g.ready = 0;
    ComPtr<ID3D12Device5> d5;
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 o5{};
    D3D12_FEATURE_DATA_D3D12_OPTIONS o{};
    D3D12_FEATURE_DATA_SHADER_MODEL sm{ D3D_SHADER_MODEL_6_5 };
    if (FAILED(g_r.device->QueryInterface(IID_PPV_ARGS(&d5))) || FAILED(g_r.device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &o5, sizeof o5)) || o5.RaytracingTier < D3D12_RAYTRACING_TIER_1_1 ||
        FAILED(g_r.device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &o, sizeof o)) || o.ResourceBindingTier < D3D12_RESOURCE_BINDING_TIER_3 ||
        FAILED(g_r.device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &sm, sizeof sm)) || sm.HighestShaderModel < D3D_SHADER_MODEL_6_5)
    {
        Log("ray tracing: this graphics card has none (DXR tier %d, shader model %X): GT4's own reflections", int(o5.RaytracingTier), unsigned(sm.HighestShaderModel));
        return false;
    }
    D3D12_DESCRIPTOR_RANGE all{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, UINT_MAX, 0, 1, 0 };
    D3D12_ROOT_PARAMETER params[6]{};
    for (D3D12_ROOT_PARAMETER& p : params)
        p.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, params[0].Constants = { 0, 0, 16 };
    for (UINT k = 1; k <= 4; k++)
        params[k].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV, params[k].Descriptor = { k, 0 };
    params[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, params[5].DescriptorTable = { 1, &all };
    D3D12_STATIC_SAMPLER_DESC s{};
    s.Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT, s.AddressU = s.AddressV = s.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP, s.MaxLOD = D3D12_FLOAT32_MAX;
    s.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    const D3D12_ROOT_SIGNATURE_DESC rd{ 6, params, 1, &s, D3D12_ROOT_SIGNATURE_FLAG_NONE };
    ComPtr<ID3DBlob> sig, err;
    if (FAILED(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err)) || FAILED(g_r.device->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&g.root))))
        return Log("ray tracing: no root signature: %s", err ? static_cast<const char*>(err->GetBufferPointer()) : "?"), false;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
    pd.pRootSignature = g.root.Get(), pd.VS = { kRtReflectVS, sizeof kRtReflectVS }, pd.PS = { kRtReflectPS, sizeof kRtReflectPS };
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pd.SampleMask = UINT_MAX, pd.NumRenderTargets = 1, pd.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM, pd.SampleDesc.Count = 1;
    if (const HRESULT hr = g_r.device->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&g.pso)); FAILED(hr))
        return Log("ray tracing: no pipeline (%08lX)", (unsigned long)hr), false;
    pd.PS = { kRtShadePS, sizeof kRtShadePS };
    D3D12_RENDER_TARGET_BLEND_DESC& bl = pd.BlendState.RenderTarget[0];
    bl.BlendEnable = TRUE, bl.SrcBlend = D3D12_BLEND_ZERO, bl.DestBlend = D3D12_BLEND_INV_SRC_ALPHA, bl.BlendOp = D3D12_BLEND_OP_ADD;
    bl.SrcBlendAlpha = D3D12_BLEND_ZERO, bl.DestBlendAlpha = D3D12_BLEND_ONE, bl.BlendOpAlpha = D3D12_BLEND_OP_ADD, bl.RenderTargetWriteMask = 7;
    if (const HRESULT hr = g_r.device->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&g.shadePso)); FAILED(hr))
        return Log("ray tracing: no shadow pipeline (%08lX)", (unsigned long)hr), false;
    g.ready = 1;
    Log("ray tracing: ready (DXR tier %d)", int(o5.RaytracingTier));
    return true;
}
bool Grow(ComPtr<ID3D12Resource>& r, UINT64& size, UINT64 need, D3D12_RESOURCE_STATES state)
{
    if (r && size >= need)
        return true;
    if (r)
        g_r.uploads[g_r.frame].push_back(std::move(r));
    size = (need + need / 2 + 65535) & ~65535ull;
    D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, rd.Width = size, rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1, rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR, rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    r.Reset();
    if (FAILED(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, state, nullptr, IID_PPV_ARGS(&r))))
        return size = 0, false;
    PresenterName(r, L"the ray tracing scene");
    return true;
}
// a b, and a's inverse (rigid but for one scale), of 3 x 4 matrices
template <class A, class B> void Times(const A a[3][4], const B b[3][4], double out[3][4])
{
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++)
            out[r][c] = double(a[r][0]) * b[0][c] + double(a[r][1]) * b[1][c] + double(a[r][2]) * b[2][c] + (c == 3 ? double(a[r][3]) : 0.0);
}
template <class A> bool Inverse(const A a[3][4], double out[3][4])
{
    const auto m = [&](int r, int c) { return double(a[r][c]); };
    const double det = m(0, 0) * (m(1, 1) * m(2, 2) - m(1, 2) * m(2, 1)) - m(0, 1) * (m(1, 0) * m(2, 2) - m(1, 2) * m(2, 0)) + m(0, 2) * (m(1, 0) * m(2, 1) - m(1, 1) * m(2, 0));
    if (!(std::fabs(det) > 1e-30))
        return false;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
        {
            const int r1 = (c + 1) % 3, r2 = (c + 2) % 3, c1 = (r + 1) % 3, c2 = (r + 2) % 3;
            out[r][c] = (m(r1, c1) * m(r2, c2) - m(r1, c2) * m(r2, c1)) / det;
        }
    for (int r = 0; r < 3; r++)
        out[r][3] = -(out[r][0] * m(0, 3) + out[r][1] * m(1, 3) + out[r][2] * m(2, 3));
    return true;
}
// (how far apart two such put the middle of a mesh, and 20 m from it)
template <class A, class B> double Apart(const A a[3][4], const B b[3][4], const float p[3], double unit)
{
    double most = 0;
    for (int k = 0; k < 4; k++)
    {
        const double q[3] = { p[0] + (k == 1 ? unit : 0), p[1] + (k == 2 ? unit : 0), p[2] + (k == 3 ? unit : 0) };
        double d = 0;
        for (int r = 0; r < 3; r++)
        {
            const double x = (a[r][0] - b[r][0]) * q[0] + (a[r][1] - b[r][1]) * q[1] + (a[r][2] - b[r][2]) * q[2] + (a[r][3] - b[r][3]);
            d += x * x;
        }
        most = std::max(most, d);
    }
    return std::sqrt(most);
}
inline uint64_t Mixed(uint64_t h, uint64_t v) { return h = (h ^ v) * 0x9E3779B97F4A7C15ull, h ^ h >> 32; }
uint64_t HashOf(const uint8_t* p, size_t n, uint64_t h)
{
    uint64_t v;
    for (; n >= 8; p += 8, n -= 8)
        memcpy(&v, p, 8), h = Mixed(h, v);
    v = 0, memcpy(&v, p, n);
    return Mixed(h, v ^ n << 56);
}
inline uint32_t Way(const float* n) // (10 bits each)
{
    uint32_t c = 0;
    for (int k = 0; k < 3; k++)
        c |= (uint32_t(int32_t(std::lround(std::clamp(n[k], -1.0f, 1.0f) * 511.0f))) & 1023u) << k * 10;
    return c;
}
// A mesh new to the scene: what its structure is built from and what a hit is coloured by, into the picture's upload memory
struct Build { std::shared_ptr<Mesh> mesh; D3D12_RAYTRACING_GEOMETRY_DESC geometry; UINT64 scratch; };
std::shared_ptr<Mesh> Make(ID3D12Device5* d5, const native::ShapeDraw& s, std::vector<Build>& builds, UINT64& scratch, std::vector<std::array<UINT64, 4>>& copies, std::vector<ID3D12Resource*>& from)
{
    const bool whole = s.pre >= 1 && s.pre <= 3, lit = (s.light >= 1 && s.light <= 4) || (s.light >= 11 && s.light <= 13), surface = s.light == 6 || s.light == 9;
    const uint32_t nv = s.verts, ni = s.indices / 3 * 3;
    const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + s.index;
    auto m = std::make_shared<Mesh>();
    uint8_t* at = nullptr;
    const auto [buf, off] = RingAlloc(UINT64(nv) * 12 + ni * 2 + 16 + UINT64(nv) * 12 + ni * 2 + 16, at);
    const UINT64 indexAt = UINT64(nv) * 12, dataAt = (indexAt + ni * 2 + 15) & ~15ull;
    float pos[128][3];
    for (int k = 0; k < 3; k++)
        m->lo[k] = 1e30f, m->hi[k] = -1e30f;
    for (uint32_t n = 0; n < nv; n++)
    {
        const uint8_t* v = g_meshMirror + s.mesh + n * native::kVertexBytes;
        int32_t iv[10];
        float fv[10], st[2], way[3];
        memcpy(iv, v, 40), memcpy(fv, v, 40);
        for (int k = 0; k < 3; k++)
        {
            pos[n][k] = whole ? float(iv[k]) : fv[k];
            if (!(std::fabs(pos[n][k]) < 1e9f)) // (a structure of what is no number is one the GPU may never leave)
                return nullptr;
            m->lo[k] = std::min(m->lo[k], pos[n][k]), m->hi[k] = std::max(m->hi[k], pos[n][k]);
        }
        st[0] = s.pre == 1 || s.pre == 2 ? float(iv[3]) / 4096.0f : fv[3], st[1] = s.pre == 1 || s.pre == 2 ? float(iv[4]) / 4096.0f : fv[4];
        uint32_t c = 0;
        if (surface)
            for (int k = 0; k < 3; k++)
                way[k] = s.pre == 3 ? float(iv[3 + k]) / 127.0f : fv[3 + k];
        else if (lit)
            for (int k = 0; k < 3; k++)
                way[k] = s.pre == 2 ? float(iv[6 + k]) / 127.0f : fv[6 + k];
        if (surface || lit)
            c = Way(way);
        else
            for (int k = 0; k < 4; k++)
                c |= uint32_t(std::clamp(iv[6 + k], 0, 255)) << k * 8;
        memcpy(at + dataAt + n * 12, st, 8), memcpy(at + dataAt + n * 12 + 8, &c, 4);
    }
    memcpy(at, pos, size_t(nv) * 12);
    for (uint32_t n = 0; n < ni; n++)
        if (ix[n] >= nv)
            return nullptr;
    memcpy(at + indexAt, ix, size_t(ni) * 2), memcpy(at + dataAt + UINT64(nv) * 12, ix, size_t(ni) * 2);
    m->vertices = nv, m->triangles = ni / 3;
    Build b{};
    b.geometry.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
    b.geometry.Triangles.VertexBuffer = { buf->GetGPUVirtualAddress() + off, 12 };
    b.geometry.Triangles.VertexCount = nv, b.geometry.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
    b.geometry.Triangles.IndexBuffer = buf->GetGPUVirtualAddress() + off + indexAt, b.geometry.Triangles.IndexCount = ni, b.geometry.Triangles.IndexFormat = DXGI_FORMAT_R16_UINT;
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS in{ D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE, 1, D3D12_ELEMENTS_LAYOUT_ARRAY };
    in.pGeometryDescs = &b.geometry;
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO pre{};
    d5->GetRaytracingAccelerationStructurePrebuildInfo(&in, &pre);
    if (!pre.ResultDataMaxSizeInBytes || !g_structures.Take(pre.ResultDataMaxSizeInBytes, m->structure) || !g_meshes.Take(UINT64(nv) * 12 + ni * 2, m->data))
        return nullptr;
    b.scratch = scratch, scratch += (pre.ScratchDataSizeInBytes + 255) & ~255ull;
    copies.push_back({ m->data.off, off + dataAt, UINT64(nv) * 12 + ((ni * 2 + 3) & ~3u), 0 }), from.push_back(buf);
    b.mesh = m;
    builds.push_back(std::move(b));
    return m;
}
}
bool RtReflectOn()
{
    static const int env = getenv("GT4_RT_REFLECTIONS") ? atoi(getenv("GT4_RT_REFLECTIONS")) : -1; // (2: every other second, a test; 3: the surfaces' directions)
    if (env == 2 && (int(hal::GameSeconds()) & 1))
        return false;
    return (env >= 0 ? env != 0 : GetSettings().rtReflections) && rtr::Init();
}
bool RtShadowsOn()
{
    static const int env = getenv("GT4_RT_CARSHADOWS") ? atoi(getenv("GT4_RT_CARSHADOWS")) : -1; // (2: every other second)
    if (env == 2 && (int(hal::GameSeconds()) & 1))
        return false;
    return (env >= 0 ? env != 0 : GetSettings().rtCarShadows) && rtr::Init();
}
// A shape of GT4's own sun shadow that is not to be drawn
bool RtShadowHides(uint32_t shape) { return !rtr::g.hidden.empty() && std::binary_search(rtr::g.hidden.begin(), rtr::g.hidden.end(), shape); }
// The cars' sun shadows onto the course, into the target bound here, z its Z buffer; once a picture. (The caller puts its state back)
bool RtShadowDraw(ID3D12GraphicsCommandList* list, Target& t, Depth& z, uint32_t shape)
{
    using namespace rtr;
    for (View& v : g.views)
        if (v.shadeOn && shape >= v.from && shape < v.to)
        {
            v.shadeOn = false;
            if (v.shadeBox.right <= v.shadeBox.left || v.shadeBox.bottom <= v.shadeBox.top)
                return false;
            const UINT srv = AllocSrv();
            MakeSrv(z.tex.Get(), srv, DXGI_FORMAT_R32_FLOAT);
            g_r.deadSrv[g_r.frame].push_back(srv);
            memcpy(&v.shade[15], &srv, 4);
            DepthBarrier(list, z.tex.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            PresenterGpuMark(9022u << 16);
            const D3D12_CPU_DESCRIPTOR_HANDLE rtv = Rtv(t.rtv);
            const D3D12_VIEWPORT vp{ 0, 0, float(v.w), float(v.h), 0, 1 };
            ID3D12DescriptorHeap* heaps[] = { g_r.srvHeap.Get() };
            list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
            list->RSSetViewports(1, &vp), list->RSSetScissorRects(1, &v.shadeBox);
            list->SetDescriptorHeaps(1, heaps);
            list->SetGraphicsRootSignature(g.root.Get()), list->SetPipelineState(g.shadePso.Get());
            list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            list->SetGraphicsRoot32BitConstants(0, 16, v.shade, 0);
            list->SetGraphicsRootShaderResourceView(1, v.recs), list->SetGraphicsRootShaderResourceView(4, v.top->GetGPUVirtualAddress());
            list->SetGraphicsRootDescriptorTable(5, g_r.srvGpuStart);
            list->DrawInstanced(3, 1, 0, 0), g_cnt.draws++;
            DepthBarrier(list, z.tex.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
            PresenterGpuMark(9023u << 16);
            return true;
        }
    return false;
}
// Where a draw of a car's reflection finds the traced one: a texture, or 0
UINT RtReflectFor(const hal::GsFrame& f, const hal::GsPrim& p)
{
    if (p.type != native::kPrimShape || (p.alpha & 0xFF) != 0x58)
        return 0;
    const native::ShapeDraw& s = f.shapes[p.shapeIndex];
    if (s.light != 6 && s.light != 9)
        return 0;
    for (const rtr::View& v : rtr::g.views)
        if (v.on && p.shapeIndex >= v.from && p.shapeIndex < v.to && v.fbp == p.Destination() && v.vp[0] == s.k[4][0] && v.vp[1] == s.k[4][1] && v.vp[2] == s.k[5][0] && v.vp[3] == s.k[5][1])
            return v.srv;
    return 0;
}
// Before anything of the picture is drawn (and before its shapes' culling is folded into their indices): the scene, and for each
// camera what its cars reflect. texSlot: a texture of the frame's; done: puts the renderer's own state back; view: of a triple screen
void RtReflectScene(const hal::GsFrame& f, ID3D12GraphicsCommandList* list, const std::function<UINT(int32_t)>& texSlot, const std::function<void()>& done, int view)
{
    using namespace rtr;
    for (View& v : g.views)
        v.on = v.shadeOn = false;
    g.hidden.clear();
    if (!g_meshMirror || f.shapes.empty())
        return;
    const bool mirrors = RtReflectOn();
    float sun[3];
    const bool shadows = RtShadowsOn() && SsLightSunGet(view, sun) && sun[1] > 0.02f;
    if (!mirrors && !shadows)
        return;
    const int64_t now = NowMs();
    g_now = g_r.number;
    g_structures.Reclaim(g_now), g_meshes.Reclaim(g_now);
    // the cameras: a buffer and a viewport with reflections on cars, and the course's matrix, which most of its shapes have
    struct Camera { uint32_t fbp; const float* vp; const hal::GsPrim* first; std::vector<std::pair<const float*, uint32_t>> matrices; uint32_t surfaces; float box[4]; uint32_t zbp, from, to; }; // (from, to: its shapes)
    static std::vector<Camera> cameras;
    cameras.clear();
    const auto cameraOf = [](const hal::GsPrim& p, const native::ShapeDraw& s) -> Camera* {
        for (Camera& c : cameras)
            if (p.shapeIndex >= c.from && p.shapeIndex < c.to && c.fbp == p.Destination() && c.vp[0] == s.k[4][0] && c.vp[1] == s.k[4][1] && c.vp[4] == s.k[5][0] && c.vp[5] == s.k[5][1])
                return &c;
        return nullptr;
    };
    const auto wanted = [](const hal::GsPrim& p) { return p.type == native::kPrimShape; };
    for (const hal::GsPrim& p : f.prims)
    {
        if (!wanted(p))
            continue;
        const native::ShapeDraw& s = f.shapes[p.shapeIndex];
        if (std::fabs(s.k[4][0]) < 150.0f || ((p.scissor >> 16) & 0x7FF) < 300)
            continue;
        Camera* c = cameraOf(p, s);
        // (a busy PC may have two of the game's pictures in one of ours, the second drawn over the first, with the other Z buffer, and
        // either may be the one shown. Taken for one, the cars and their shadows were those of both, and the shadows went under the second)
        const uint32_t zbp = uint32_t(p.zbuf & 0x1FF);
        if (c && s.light == 0 && s.pre == 1 && !((p.zbuf >> 32) & 1) && ((p.test >> 16) & 1))
        {
            if (c->zbp == ~0u)
                c->zbp = zbp;
            else if (c->zbp != zbp && cameras.size() < 8)
                c->to = p.shapeIndex, c = nullptr;
        }
        if (!c && cameras.size() < 8)
            cameras.push_back({ p.Destination(), s.k[4], &p, {}, 0, { 1e9f, 1e9f, -1e9f, -1e9f }, ~0u, p.shapeIndex, ~0u }), c = &cameras.back();
        if (!c)
            continue;
        if (s.light == 0 && s.pre == 1)
        {
            auto it = std::find_if(c->matrices.begin(), c->matrices.end(), [&](const auto& m) { return !memcmp(m.first, s.k, 64); });
            if (it != c->matrices.end())
                it->second++;
            else if (c->matrices.size() < 64)
                c->matrices.push_back({ s.k[0], 1 });
        }
        else if ((s.light == 6 || s.light == 9) && (p.alpha & 0xFF) == 0x58 && s.pre <= 3)
        {
            c->surfaces++;
            c->box[0] = std::min(c->box[0], s.box[0]), c->box[1] = std::min(c->box[1], s.box[1]), c->box[2] = std::max(c->box[2], s.box[2]), c->box[3] = std::max(c->box[3], s.box[3]);
        }
    }
    ComPtr<ID3D12Device5> d5;
    if (FAILED(g_r.device->QueryInterface(IID_PPV_ARGS(&d5))))
        return;
    size_t used = 0;
    for (Camera& c : cameras)
    {
        const size_t hid = g.hidden.size(); // (those after it are this one's)
        const auto best = std::max_element(c.matrices.begin(), c.matrices.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        if (!c.surfaces || best == c.matrices.end() || best->second < 8 || used == std::size(g.views))
            continue;
        const float* M = best->first;
        // the view: how wide (fx), and its slant, from the course's matrix; x right, y up, z ahead, in metres
        double ahead[3], u = 0, skew[2], wide[2];
        for (int k = 0; k < 3; k++)
            u += double(M[k * 4 + 3]) * M[k * 4 + 3];
        u = std::sqrt(u);
        if (!(u > 1e-9))
            continue;
        for (int k = 0; k < 3; k++)
            ahead[k] = M[k * 4 + 3] / u;
        for (int a = 0; a < 2; a++)
        {
            double d = 0, l = 0;
            for (int k = 0; k < 3; k++)
                d += M[k * 4 + a] * ahead[k], l += double(M[k * 4 + a]) * M[k * 4 + a];
            skew[a] = d / u, wide[a] = std::sqrt(std::max(l - d * d, 0.0)) / u;
        }
        if (!(wide[0] > 1e-6 && wide[1] > 1e-6))
            continue;
        const auto toView = [&](const float* k, float out[3][4]) { // (a shape's own space into the view)
            for (int r = 0; r < 4; r++)
            {
                out[0][r] = float((k[r * 4] - skew[0] * k[r * 4 + 3]) / wide[0]), out[1][r] = float((k[r * 4 + 1] - skew[1] * k[r * 4 + 3]) / wide[1]), out[2][r] = k[r * 4 + 3];
            }
        };
        float course[3][4];
        toView(M, course);
        static std::vector<D3D12_RAYTRACING_INSTANCE_DESC> instances;
        static std::vector<Rec> recs;
        static std::vector<float> lights;
        static std::vector<Build> builds;
        static std::vector<std::array<UINT64, 4>> copies;
        static std::vector<ID3D12Resource*> copyFrom;
        struct Car { float at[3]; const float* k; };
        static std::vector<Car> cars;
        instances.clear(), recs.clear(), lights.clear(), builds.clear(), copies.clear(), copyFrom.clear(), cars.clear();
        UINT64 scratch = 0;
        unsigned full = 0;
        size_t nth = 0;
        const auto meshOf = [&](const native::ShapeDraw& s) -> std::shared_ptr<Mesh> {
            if (!s.verts || s.verts > 128 || s.indices < 3)
                return nullptr;
            const uint64_t key = uint64_t(s.mesh) << 32 ^ uint64_t(s.index) << 8 ^ s.pre ^ uint64_t(s.light == 6 || s.light == 9 ? 1 : s.light && s.light != 7 ? 2 : 3) << 6;
            // (a picture draws much the same shapes in the same order as the last one)
            if (nth >= g.order.size())
                g.order.resize(nth + 256);
            std::pair<uint64_t, Place*>& was = g.order[nth++];
            if (!was.second || was.first != key)
                was = { key, &g.places[key] };
            Place& p = *was.second;
            p.lastUse = g_now;
            const uint32_t written = std::max(MeshWritten(s.mesh, s.verts * native::kVertexBytes), MeshWritten(s.index * 2, s.indices * 2));
            if (p.hash && p.written == written)
                return p.mesh;
            const uint64_t hash = HashOf(g_meshMirror + s.index * 2, s.indices * 2, HashOf(g_meshMirror + s.mesh, s.verts * native::kVertexBytes, s.indices)) | 1;
            if (p.hash != hash)
            {
                if (builds.size() >= kMostBuilds)
                    return full++, nullptr;
                p.mesh = Make(d5.Get(), s, builds, scratch, copies, copyFrom), p.hash = hash;
            }
            p.written = written;
            return p.mesh;
        };
        const auto add = [&](const Mesh& m, const float at[3][4], const Rec& r, UINT mask, bool solid) {
            if (instances.size() >= kMostInstances)
                return;
            D3D12_RAYTRACING_INSTANCE_DESC d{};
            memcpy(d.Transform, at, 48);
            d.InstanceID = r.group, d.InstanceMask = mask;
            d.Flags = D3D12_RAYTRACING_INSTANCE_FLAG_TRIANGLE_CULL_DISABLE | (solid ? D3D12_RAYTRACING_INSTANCE_FLAG_FORCE_OPAQUE : D3D12_RAYTRACING_INSTANCE_FLAG_FORCE_NON_OPAQUE);
            d.AccelerationStructure = g_structures.At(m.structure);
            Rec rec = r;
            rec.vertices = uint32_t(m.data.off), rec.indices = uint32_t(m.data.off) + m.vertices * 12;
            instances.push_back(d), recs.push_back(rec);
        };
        const auto middle = [](const Mesh& m, const float at[3][4], float out[3]) {
            for (int r = 0; r < 3; r++)
                out[r] = at[r][3] + at[r][0] * (m.lo[0] + m.hi[0]) * 0.5f + at[r][1] * (m.lo[1] + m.hi[1]) * 0.5f + at[r][2] * (m.lo[2] + m.hi[2]) * 0.5f;
        };
        // the cars: the matrices with lit or reflecting shapes, and, those within 3.5 m of a body's, their wheels and the like
        static std::vector<const float*> lone;
        lone.clear();
        for (const hal::GsPrim& p : f.prims)
            if (wanted(p))
            {
                const native::ShapeDraw& s = f.shapes[p.shapeIndex];
                const bool body = s.light == 6 || s.light == 9, lit = (s.light >= 1 && s.light <= 4) || (s.light >= 11 && s.light <= 13);
                if ((!body && !lit) || cameraOf(p, s) != &c || !memcmp(s.k, M, 64))
                    continue;
                if (!body)
                {
                    if (lone.empty() || memcmp(lone.back(), s.k, 64))
                        lone.push_back(s.k[0]);
                }
                else if (std::none_of(cars.begin(), cars.end(), [&](const Car& x) { return !memcmp(x.k, s.k, 64); }))
                {
                    float at[3][4];
                    toView(s.k[0], at);
                    cars.push_back({ { at[0][3], at[1][3], at[2][3] }, s.k[0] });
                }
            }
        // (a bit each of an instance's mask, so that a ray can leave its own car out: near ones have different ones)
        std::sort(cars.begin(), cars.end(), [](const Car& a, const Car& b) { return a.at[0] * a.at[0] + a.at[1] * a.at[1] + a.at[2] * a.at[2] < b.at[0] * b.at[0] + b.at[1] * b.at[1] + b.at[2] * b.at[2]; });
        const auto carOf = [&](const float* k, const float at[3][4]) -> UINT { // its bit; 0: no car's, 128 of one that reflects nothing
            float nearest = 3.5f * 3.5f;
            UINT bit = 0;
            for (size_t n = 0; n < cars.size(); n++)
            {
                if (!memcmp(k, cars[n].k, 64))
                    return 4u << n % 6;
                const float dx = at[0][3] - cars[n].at[0], dy = at[1][3] - cars[n].at[1], dz = at[2][3] - cars[n].at[2], d = dx * dx + dy * dy + dz * dz;
                if (d < nearest)
                    nearest = d, bit = 4u << n % 6;
            }
            if (!bit)
                for (const float* l : lone)
                    if (!memcmp(l, k, 64))
                        return 128;
            return bit;
        };
        // GT4's own shadows: each car begins with its sun's, as dark as the sun is there, then the patch under it, always the same
        struct Shadow { float at[3], dark; size_t from, to; unsigned pieces; }; // (from, to: GT4's, in g.hidden; pieces: of the car, in the scene)
        static std::vector<Shadow> shades;
        shades.clear();
        if (shadows)
        {
            static std::vector<const hal::GsPrim*> group;
            group.clear();
            const auto together = [](const native::ShapeDraw& a, const native::ShapeDraw& b) { // (each layer is flattened in its own way, a little over the other)
                return std::fabs(a.k[3][0] - b.k[3][0]) < 0.1f && std::fabs(a.k[3][1] - b.k[3][1]) < 0.1f && std::fabs(a.k[3][3] - b.k[3][3]) < 0.1f;
            };
            const auto shadeEnd = [&] {
                if (group.size() > 1)
                {
                    const float patch = f.shapes[group.back()->shapeIndex].k[7][3], much = f.shapes[group[0]->shapeIndex].k[7][3];
                    if (much != patch)
                    {
                        float at[3][4];
                        int most = 0;
                        const size_t had = g.hidden.size();
                        for (const hal::GsPrim* p : group)
                            if (const native::ShapeDraw& s = f.shapes[p->shapeIndex]; s.k[7][3] != patch)
                            {
                                g.hidden.push_back(p->shapeIndex);
                                for (uint32_t n = 0; n < s.verts; n++)
                                {
                                    int32_t a;
                                    memcpy(&a, g_meshMirror + s.mesh + n * native::kVertexBytes + 36, 4);
                                    most = std::max(most, a);
                                }
                            }
                        toView(f.shapes[group[0]->shapeIndex].k[0], at);
                        // (the way to GT4's light: where a height lands on the road beside where it is. The sun in the sky often stands lower)
                        float whole[3][4], to[3], l = 0;
                        toView(f.shapes[group.back()->shapeIndex].k[0], whole);
                        for (int a = 0; a < 3; a++)
                            to[a] = whole[a][1] - at[a][1], l += to[a] * to[a];
                        l = std::sqrt(l);
                        if (!(l > 1e-9f) || to[1] / l < 0.1f)
                        {
                            g.hidden.resize(had);
                            return group.clear();
                        }
                        if (shades.empty())
                            for (int a = 0; a < 3; a++)
                                sun[a] = to[a] / l;
                        shades.push_back({ { at[0][3], at[1][3], at[2][3] }, std::clamp(float(most) * much / 128.0f, 0.0f, 1.0f), had, g.hidden.size(), 0 });
                    }
                }
                group.clear();
            };
            for (const hal::GsPrim& p : f.prims)
            {
                if (!wanted(p))
                    continue;
                const native::ShapeDraw& s = f.shapes[p.shapeIndex];
                const bool is = s.light == 7 && s.pre == 1 && (p.alpha & 0xFF) == 0x44 && ((p.prim >> 6) & 1) && !((p.prim >> 4) & 1) && ((p.zbuf >> 32) & 1) && uint32_t(p.frame >> 32) == 0xFF000000u && cameraOf(p, s) == &c;
                if (!is || (!group.empty() && !together(f.shapes[group[0]->shapeIndex], s)))
                    shadeEnd();
                if (is)
                    group.push_back(&p);
            }
            shadeEnd();
        }
        const auto darkOf = [&](const float at[3][4]) -> uint32_t {
            float nearest = 3.5f * 3.5f, dark = 0;
            Shadow* of = nullptr;
            for (Shadow& s : shades)
            {
                const float dx = at[0][3] - s.at[0], dy = at[1][3] - s.at[1], dz = at[2][3] - s.at[2], d = dx * dx + dy * dy + dz * dz;
                if (d < nearest)
                    nearest = d, dark = s.dark, of = &s;
            }
            if (of)
                of->pieces++;
            return uint32_t(dark * 255.0f + 0.5f);
        };
        // where the course is in the view: by the shapes of it that were there before, whatever moves among them outvoted
        struct Still { const hal::GsPrim* p; std::shared_ptr<Mesh> mesh; float at[3][4]; Rec rec; bool solid; uint64_t key, texture; };
        static std::vector<Still> stills;
        stills.clear();
        double world[3][4], back[3][4];
        for (const hal::GsPrim& p : f.prims)
        {
            if (!wanted(p))
                continue;
            const native::ShapeDraw& s = f.shapes[p.shapeIndex];
            if (s.pre > 3 || s.pad || cameraOf(p, s) != &c)
                continue;
            const bool surface = (s.light == 6 || s.light == 9) && (p.alpha & 0xFF) == 0x58, lit = (s.light >= 1 && s.light <= 4) || (s.light >= 11 && s.light <= 13);
            const bool blend = (p.prim >> 6) & 1, textured = (p.prim >> 4) & 1, depth = !((p.zbuf >> 32) & 1) && ((p.test >> 16) & 1);
            const bool ofCourse = !memcmp(s.k, M, 64);
            if (!surface)
            {
                if (!(s.light == 0 || s.light == 7 || lit) || (blend && !depth) || (!depth && !ofCourse) || (textured && p.tex < 0))
                    continue;
                if (s.k[3][0] == 0 && s.k[3][1] == 0) // (the sky: it goes with the eye)
                    continue;
            }
            else if (ofCourse)
                continue;
            float at[3][4];
            toView(s.k[0], at);
            // (a car this far off is a few pixels: it keeps GT4's own, and a big grid costs little more than a small one)
            if (!ofCourse && at[0][3] * at[0][3] + at[1][3] * at[1][3] + at[2][3] * at[2][3] > kFarCar * kFarCar && carOf(s.k[0], at))
                continue;
            const std::shared_ptr<Mesh> m = meshOf(s);
            if (!m)
                continue;
            Rec r{};
            r.flags = s.light;
            // cut out by its alpha: a test that some of it fails, or blended
            const unsigned atst = p.test & 1 ? unsigned(p.test >> 1) & 7 : 1, aref = unsigned(p.test >> 4) & 255;
            const bool cut = (atst == 5 || atst == 6) && aref > 0;
            const bool solid = surface || !textured || !((p.tex0 >> 34) & 1) || (!cut && !blend);
            r.aref = std::max(cut ? aref + (atst == 6) : 1u, blend ? 64u : 1u);
            if (!surface && textured)
            {
                r.tex = texSlot(p.tex);
                const unsigned wms = unsigned(p.clamp & 3), wmt = unsigned(p.clamp >> 2) & 3;
                r.flags |= 64u | uint32_t((p.tex0 >> 34) & 1) << 7 | uint32_t((p.tex0 >> 35) & 3) << 8 | uint32_t(wms == 1) << 10 | uint32_t(wmt == 1) << 11;
            }
            if (!surface && (lit || s.light == 7))
            {
                r.light = uint32_t(lights.size() * 4);
                lights.insert(lights.end(), s.k[7], s.k[7] + 64);
            }
            const UINT bit = ofCourse ? 0 : carOf(s.k[0], at);
            if (surface)
            {
                r.group = bit;
                add(*m, at, r, 1, solid);
            }
            else if (!bit && s.light == 0)
                stills.push_back({ &p, m, {}, r, solid, Mixed(Mixed(uint64_t(reinterpret_cast<uintptr_t>(m.get())), textured ? f.textures[p.tex]->hash : 0), r.flags), textured ? f.textures[p.tex]->hash : 0 }), memcpy(stills.back().at, at, 48);
            else
                r.pad = ofCourse ? 0 : darkOf(at), add(*m, at, r, bit ? bit : 2, solid);
        }
        bool found = false;
        {
            static std::vector<std::array<std::array<double, 4>, 3>> votes;
            votes.clear();
            for (const Still& s : stills)
                if (const auto k = g.course.find(s.key); k != g.course.end() && k->second.size() == 1 && votes.size() < 48)
                {
                    double inverse[3][4];
                    std::array<std::array<double, 4>, 3> v;
                    if (Inverse(k->second[0].at, inverse))
                        Times(s.at, inverse, reinterpret_cast<double(*)[4]>(v[0].data())), votes.push_back(v);
                }
            size_t best = 0, most = 0;
            const float origin[3] = {};
            for (size_t a = 0; a < votes.size() && most * 2 <= votes.size(); a++)
            {
                size_t n = 0;
                for (size_t b = 0; b < votes.size(); b++)
                    n += Apart(reinterpret_cast<const double(*)[4]>(votes[a][0].data()), reinterpret_cast<const double(*)[4]>(votes[b][0].data()), origin, 20.0) < 0.1;
                if (n > most)
                    most = n, best = a;
            }
            if (most >= 3 && most * 3 >= votes.size())
                memcpy(world, votes[best].data(), sizeof world), found = true;
        }
        // (a picture may come in two halves when the PC is busy, one with hardly any of the course: no reason to forget it)
        const bool half = !found && g.kept > 64 && stills.size() < 48 && ++g.halves < 30;
        if (!half)
            g.halves = 0;
        if (!found && !half) // (another course, or the camera is somewhere else altogether: begun anew)
        {
            g.course.clear(), g.kept = 0;
            for (int a = 0; a < 3; a++)
                for (int b = 0; b < 4; b++)
                    world[a][b] = b < 3 ? double(course[a][b]) / u : double(course[a][b]);
        }
        if (!half && !Inverse(world, back))
        {
            g.hidden.resize(hid);
            continue;
        }
        for (const Still& s : stills)
        {
            add(*s.mesh, s.at, s.rec, 2, s.solid);
            if (half)
                continue;
            double at[3][4];
            Times(back, s.at, at);
            float mid[3], scale = 0;
            for (int k = 0; k < 3; k++)
                mid[k] = (s.mesh->lo[k] + s.mesh->hi[k]) * 0.5f, scale += s.at[k][0] * s.at[k][0];
            const double unit = 5.0 / std::max(std::sqrt(double(scale)), 1e-9); // (5 m)
            std::vector<Kept>& all = g.course[s.key];
            Kept* is = nullptr;
            double nearest = 3.0;
            for (Kept& k : all) // (the one it is, or, if it has moved a little, was)
                if (const double d = Apart(at, k.at, mid, unit); d < 0.05 || (d < nearest && k.seen != now))
                {
                    is = &k, nearest = d;
                    if (d < 0.05)
                        break;
                }
            if (!is)
            {
                if (g.kept >= 6000 || all.size() >= 64)
                    continue;
                all.push_back({}), is = &all.back(), g.kept++, nearest = 1;
            }
            if (nearest >= 0.05)
                for (int a = 0; a < 3; a++)
                    for (int b = 0; b < 4; b++)
                        is->at[a][b] = float(at[a][b]);
            is->mesh = s.mesh, is->texture = s.texture, is->rec = s.rec, is->solid = s.solid, is->seen = now;
        }
        // and what of the course was there a while ago
        constexpr int64_t kFor = 12000;
        constexpr float kReach = 160.0f;
        unsigned behind = 0;
        for (auto it = g.course.begin(); !half && it != g.course.end();)
        {
            auto& all = it->second;
            for (size_t n = 0; n < all.size();)
            {
                Kept& k = all[n];
                if (k.seen == now)
                {
                    n++;
                    continue;
                }
                double wide4[3][4];
                float at[3][4], here[3], size = 0;
                Times(world, k.at, wide4);
                for (int a = 0; a < 3; a++)
                {
                    float d = 0;
                    for (int b = 0; b < 4; b++)
                        at[a][b] = float(wide4[a][b]);
                    for (int b = 0; b < 3; b++)
                        d += std::fabs(at[a][b]) * (k.mesh->hi[b] - k.mesh->lo[b]) * 0.5f;
                    size += d * d;
                }
                middle(*k.mesh, at, here);
                const float away = std::sqrt(here[0] * here[0] + here[1] * here[1] + here[2] * here[2]) - std::sqrt(size);
                if (k.seen + kFor < now || away > kReach * 2)
                {
                    std::swap(k, all.back()), all.pop_back(), g.kept--;
                    continue;
                }
                bool there = away < kReach;
                if (there && k.texture)
                {
                    const auto t = g_r.textures.find(k.texture);
                    there = t != g_r.textures.end() && t->second.srv;
                    if (there)
                        k.rec.tex = t->second.srv, t->second.lastUse = g_r.number;
                }
                if (there)
                    add(*k.mesh, at, k.rec, 2, k.solid), behind++;
                n++;
            }
            it = all.empty() ? g.course.erase(it) : std::next(it);
        }
        if (instances.empty())
        {
            g.hidden.resize(hid);
            continue;
        }
        // what the GPU needs of it
        static uint64_t toldAt = 0;
        if (getenv("GT4_RT_LOG") && g_r.number >= toldAt)
        {
            toldAt = g_r.number + 300;
            UINT64 held = 0, has = 0;
            for (const Block& b : g_structures.blocks)
                held += b.held, has += kBlock;
            Log("ray tracing: %zu instances (%u of the course out of sight, %zu kept), %zu cars, %u surfaces, %zu new meshes (%u wait), %zu places, %.1f of %.0f MB of structures, %.1f MB of meshes, view %.3f %.3f skew %.3f %.3f, %zu shadows for %zu shapes, sun %.2f %.2f %.2f", instances.size(), behind, g.kept,
                cars.size(), c.surfaces, builds.size(), full, g.places.size(), double(held) / 1048576, double(has) / 1048576, g_meshes.blocks.empty() ? 0.0 : double(g_meshes.blocks[0].held) / 1048576, wide[0], wide[1], skew[0], skew[1], shades.size(), g.hidden.size(), shadows ? sun[0] : 0.0f, shadows ? sun[1] : 0.0f, shadows ? sun[2] : 0.0f);
        }
        PresenterGpuMark(9020u << 16);
        const UINT64 iBytes = instances.size() * sizeof(D3D12_RAYTRACING_INSTANCE_DESC), rBytes = recs.size() * sizeof(Rec), lBytes = std::max<UINT64>(lights.size() * 4, 256);
        uint8_t *iMem, *rMem;
        const auto [iBuf, iOff] = RingAlloc(iBytes, iMem);
        memcpy(iMem, instances.data(), iBytes);
        const UINT64 lAt = (rBytes + 255) & ~255ull;
        const auto [rBuf, rOff] = RingAlloc(lAt + lBytes, rMem);
        memcpy(rMem, recs.data(), rBytes), memcpy(rMem + lAt, lights.data(), lights.size() * 4);
        if (!copies.empty())
        {
            ID3D12Resource* to = g_meshes.blocks[0].buf.Get();
            DepthBarrier(list, to, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
            for (size_t k = 0; k < copies.size(); k++)
                Noted(list, __LINE__)->CopyBufferRegion(to, copies[k][0], copyFrom[k], copies[k][1], copies[k][2]);
            DepthBarrier(list, to, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        }
        View& v = g.views[used++];
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC td{};
        td.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL, td.Inputs.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD;
        td.Inputs.NumDescs = UINT(instances.size()), td.Inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY, td.Inputs.InstanceDescs = iBuf->GetGPUVirtualAddress() + iOff;
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO pre{};
        d5->GetRaytracingAccelerationStructurePrebuildInfo(&td.Inputs, &pre);
        if (!Grow(v.top, v.topSize, pre.ResultDataMaxSizeInBytes, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE) ||
            !Grow(g.scratch, g.scratchSize, std::max(scratch, pre.ScratchDataSizeInBytes), D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
            return g.hidden.resize(hid);
        // the picture's texture: a pixel of it is one of the target's
        Target& t = TargetFor(c.fbp, list);
        const hal::GsPrim& p0 = *c.first;
        const UINT w = UINT(std::lround((((p0.scissor >> 16) & 0x7FF) + 1) * t.sx)), h = UINT(std::lround((((p0.scissor >> 48) & 0x7FF) + 1) * t.sy));
        const float clear[4] = {};
        const bool again = v.w < w || v.h < h || v.w > w + 64 || v.h > h + 64;
        if (again)
            v.w = w, v.h = h;
        if (again && v.tex)
            g_r.uploads[g_r.frame].push_back(std::move(v.tex));
        if (mirrors && v.tex)
            DepthBarrier(list, v.tex.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
        else if (mirrors)
        {
            const D3D12_CLEAR_VALUE none{ DXGI_FORMAT_R8G8B8A8_UNORM, { 0, 0, 0, 0 } };
            v.tex = TargetTexture2D(w, h, &none, none.Format);
            if (!v.tex)
                return v.w = 0, g.hidden.resize(hid);
            if (v.rtv == ~0u)
                v.rtv = AllocRtv();
            v.srv = AllocSrv();
            host::list_thread::Drain(), g_r.device->CreateRenderTargetView(v.tex.Get(), nullptr, Rtv(v.rtv));
            MakeSrv(v.tex.Get(), v.srv);
            FirstUse(list, v.tex.Get());
        }
        const bool shade = !shades.empty() && !full; // (pieces of the cars still to come, after a cut: GT4's own for now)
        if (!shade)
            g.hidden.resize(hid);
        else // (a car that is not in the scene, the picture cut between it and its shadow: GT4's own)
            for (size_t n = shades.size(); n--;)
                if (!shades[n].pieces)
                    g.hidden.erase(g.hidden.begin() + shades[n].from, g.hidden.begin() + shades[n].to);
        D3D12_RESOURCE_BARRIER all{};
        all.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        list->ResourceBarrier(1, &all);
        for (const Build& b : builds)
        {
            D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC bd{};
            bd.DestAccelerationStructureData = g_structures.At(b.mesh->structure);
            bd.Inputs = { D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE, 1, D3D12_ELEMENTS_LAYOUT_ARRAY };
            bd.Inputs.pGeometryDescs = &b.geometry;
            bd.ScratchAccelerationStructureData = g.scratch->GetGPUVirtualAddress() + b.scratch;
            host::list_thread::BuildStructure(list, bd);
        }
        if (!builds.empty())
            list->ResourceBarrier(1, &all);
        td.DestAccelerationStructureData = v.top->GetGPUVirtualAddress(), td.ScratchAccelerationStructureData = g.scratch->GetGPUVirtualAddress();
        host::list_thread::BuildStructure(list, td);
        list->ResourceBarrier(1, &all);
        PresenterGpuMark(9021u << 16);
        // as BakeShape has it: the GS's place of a pixel's middle, and of that X / W
        const float ox = float(int32_t(p0.xyoffset & 0xFFFF)) / 16.0f, oy = float(int32_t((p0.xyoffset >> 32) & 0xFFFF)) / 16.0f, dy = (f.smode2 & 3) == 3 ? (float((p0.xyoffset >> 32) & 0xF) - 8.0f) / 16.0f : 0.0f;
        static const float debug = getenv("GT4_RT_REFLECTIONS") && atoi(getenv("GT4_RT_REFLECTIONS")) == 3 ? 1.0f : 0.0f;
        float consts[16] = { 1.0f / (t.sx * c.vp[0]), 1.0f / (t.sy * c.vp[1]), (ox - 0.5f - c.vp[4]) / c.vp[0], (oy - 0.5f - dy - c.vp[5]) / c.vp[1], float(1 / wide[0]), float(1 / wide[1]), float(skew[0]), float(skew[1]), kReach, debug, 0, 0, 0, 0, 0, 0 };
        const D3D12_VIEWPORT vp{ 0, 0, float(w), float(h), 0, 1 };
        const D3D12_RECT box{ std::clamp(LONG((c.box[0] - ox) * t.sx) - 2, 0L, LONG(w)), std::clamp(LONG((c.box[1] - oy) * t.sy) - 2, 0L, LONG(h)), std::clamp(LONG((c.box[2] - ox) * t.sx) + 4, 0L, LONG(w)),
                              std::clamp(LONG((c.box[3] - oy) * t.sy) + 4, 0L, LONG(h)) };
        list->RSSetViewports(1, &vp);
        ID3D12DescriptorHeap* heaps[] = { g_r.srvHeap.Get() };
        list->SetDescriptorHeaps(1, heaps);
        list->SetGraphicsRootSignature(g.root.Get());
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        list->SetGraphicsRoot32BitConstants(0, 16, consts, 0);
        list->SetGraphicsRootShaderResourceView(1, rBuf->GetGPUVirtualAddress() + rOff), list->SetGraphicsRootShaderResourceView(2, rBuf->GetGPUVirtualAddress() + rOff + lAt);
        list->SetGraphicsRootShaderResourceView(3, g_meshes.blocks[0].at), list->SetGraphicsRootShaderResourceView(4, v.top->GetGPUVirtualAddress());
        list->SetGraphicsRootDescriptorTable(5, g_r.srvGpuStart);
        const auto trace = [&](ID3D12Resource* tex, UINT view, ID3D12PipelineState* pso, const D3D12_RECT& in) {
            const D3D12_CPU_DESCRIPTOR_HANDLE rtv = Rtv(view);
            list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
            list->ClearRenderTargetView(rtv, clear, 0, nullptr);
            list->RSSetScissorRects(1, &in), list->SetPipelineState(pso);
            if (in.right > in.left && in.bottom > in.top)
                list->DrawInstanced(3, 1, 0, 0), g_cnt.draws++;
            DepthBarrier(list, tex, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        };
        if (mirrors)
            trace(v.tex.Get(), v.rtv, g.pso.Get(), box);
        if (shade)
        {
            // as much of the picture as the cars and their shadows take
            float lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f };
            const float away = std::min(2.0f / std::max(sun[1], 0.1f), 12.0f);
            for (const Shadow& x : shades)
                for (int end = 0; end < 2; end++)
                {
                    const float at[3] = { x.at[0] - sun[0] * away * float(end), x.at[1] - sun[1] * away * float(end), x.at[2] - sun[2] * away * float(end) }, size = 3.5f, z = at[2] - size;
                    if (at[2] + size < 0.1f)
                        continue;
                    if (z < 0.5f)
                    {
                        lo[0] = lo[1] = -1e9f, hi[0] = hi[1] = 1e9f;
                        continue;
                    }
                    for (int a = 0; a < 2; a++)
                        for (const float side : { at[a] - size, at[a] + size })
                            for (const float deep : { z, at[2] + size })
                            {
                                const float q = (float(skew[a]) + side * float(wide[a]) / deep - consts[2 + a]) / consts[a];
                                lo[a] = std::min(lo[a], q), hi[a] = std::max(hi[a], q);
                            }
                }
            v.shadeBox = { LONG(std::clamp(lo[0], 0.0f, float(w))), LONG(std::clamp(lo[1], 0.0f, float(h))), LONG(std::clamp(hi[0] + 1, 0.0f, float(w))), LONG(std::clamp(hi[1] + 1, 0.0f, float(h))) };
            // the Z buffer's depth: z = a w + b before it is divided by w, then the viewport's scale and offset
            double a = 0;
            for (int k = 0; k < 3; k++)
                a += double(M[k * 4 + 2]) * M[k * 4 + 3] / (u * u);
            const unsigned zpsm = unsigned(p0.zbuf >> 24) & 0xF;
            const double b = M[14] - a * M[15], most = zpsm == 0 ? 4294967296.0 : zpsm == 1 ? 16777216.0 : 65536.0;
            memcpy(v.shade, consts, sizeof v.shade);
            v.shade[10] = float(b * c.vp[2] / most), v.shade[11] = float((c.vp[6] + a * c.vp[2]) / most), v.shade[12] = sun[0], v.shade[13] = sun[1], v.shade[14] = sun[2];
            v.recs = rBuf->GetGPUVirtualAddress() + rOff;
            std::sort(g.hidden.begin(), g.hidden.end());
        }
        builds.clear();
        v.fbp = c.fbp, v.from = c.from, v.to = c.to, v.vp[0] = c.vp[0], v.vp[1] = c.vp[1], v.vp[2] = c.vp[4], v.vp[3] = c.vp[5], v.on = mirrors, v.shadeOn = shade;
        g.lastWorld = now;
        PresenterGpuMark(9023u << 16);
        done();
    }
    // a race left: what there was of it goes
    if (!used && g.lastWorld && now > g.lastWorld + 3000)
        g.course.clear(), g.kept = 0, g.places.clear(), g.order.clear(), g.lastWorld = 0;
    if (g_now % 64 == 0)
        g.order.clear();
    if (g_now % 64 == 0)
        for (auto it = g.places.begin(); it != g.places.end();)
            it = it->second.lastUse + 600 < g_now ? g.places.erase(it) : std::next(it);
}
#endif
