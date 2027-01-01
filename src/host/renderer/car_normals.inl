// Included in gs_renderer.cpp after native_geometry.inl.
// Which way the cars' surfaces face, for the light of the night (envlight.h). A picture's depths know a car's flat triangles alone, and in
// another car's beam each of them was lit by itself: a body of blocks, its light ending in steps. GT4's own light goes by the directions in
// the corners of its meshes, which are round: the cars' shapes are drawn once more, over the finished world, and leave those in a picture
// of their own (gs.hlsl, NORMALS). Their constants are the ones they were drawn with, on the GPU already.
namespace
{
struct CarShapes // a run of them
{
    size_t from, to; // primitives
    D3D12_RECT rect;
};
struct CarNormals
{
    ComPtr<ID3D12Resource> tex; // x right, y up, z ahead, each from -1..1; alpha 1 where there is one
    UINT rtv = ~0u, w = 0, h = 0;
    uint32_t tiles[18]{}; // conservative 32x18 bitmask of tiles touched by the drawn car shapes
    ComPtr<ID3D12PipelineState> pso[3][2]; // by culling, and a shape at a time (1)
    std::once_flag made;
} g_carNormals;
constexpr D3D12_RESOURCE_STATES kNormalsRead = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

bool CarNormalsReady()
{
    std::call_once(g_carNormals.made, [] {
        const ComPtr<ID3DBlob> ps = Compile("normalps:NATIVE,NORMALS", "ps_5_0");
        static const D3D12_INPUT_ELEMENT_DESC number = { "SHAPEID", 0, DXGI_FORMAT_R32_UINT, 1, 0, D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 };
        const bool one = !Ways().instanced;
        const ComPtr<ID3DBlob> vs = Compile(one ? "vsn:NATIVE,NORMALS" : "vsn:NATIVE,INSTANCED,NORMALS", "vs_5_0");
        if (!vs || !ps)
            return;
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd = g_r.pd;
        pd.VS = { vs->GetBufferPointer(), vs->GetBufferSize() }, pd.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
        pd.InputLayout = {};
        if (!one)
            pd.InputLayout = { &number, 1 };
        pd.NumRenderTargets = 1, pd.RTVFormats[0] = DXGI_FORMAT_R10G10B10A2_UNORM, pd.RTVFormats[1] = DXGI_FORMAT_UNKNOWN;
        pd.BlendState = {};
        pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        pd.DepthStencilState = {};
        pd.DepthStencilState.DepthEnable = TRUE, pd.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        for (const D3D12_CULL_MODE cull : { D3D12_CULL_MODE_NONE, D3D12_CULL_MODE_BACK, D3D12_CULL_MODE_FRONT }) // (as MakePso's)
        {
            pd.RasterizerState.CullMode = cull;
            Check(g_r.device->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&g_carNormals.pso[cull == D3D12_CULL_MODE_NONE ? 0 : cull == D3D12_CULL_MODE_BACK ? 1 : 2][one])), "car normals PSO");
        }
    });
    return g_carNormals.pso[0][!Ways().instanced] && g_carNormals.pso[1][!Ways().instanced] && g_carNormals.pso[2][!Ways().instanced];
}
// as: the target the world is in, z: its depths (writable, one sample a pixel); reach: metres past which no triangle is large enough to be
// seen by itself. Leaves its own targets, pipeline and rectangles. Null: there are none
ID3D12Resource* DrawCarNormals(ID3D12GraphicsCommandList* list, const hal::GsFrame& f, const std::vector<CarShapes>& runs, const Target& as, D3D12_CPU_DESCRIPTOR_HANDLE z, D3D12_GPU_VIRTUAL_ADDRESS shapeGpu, bool indirect, bool folded, float reach, UINT ew, UINT eh)
{
    struct Item { uint32_t shape, prim, run; };
    static std::vector<Item> found[3]; // by culling: shape, primitive, run
    size_t all = 0;
    for (auto& v : found)
        v.clear();
    for (size_t r = 0; r < runs.size(); r++)
        for (size_t k = runs[r].from; k < runs[r].to; k++)
        {
            const uint32_t at = f.prims[k].shapeIndex;
            const native::ShapeDraw& s = f.shapes[at];
            // (those whose corners have directions: shape_math.inl)
            if (!((s.light >= 1 && s.light <= 4) || (s.light >= 11 && s.light <= 13)) || s.pad || InsideOf(at) || (s.q > 0 && s.q * reach < 1))
                continue;
            found[folded ? 1 : std::min<unsigned>(s.cull, 2)].push_back({ at, uint32_t(k), uint32_t(r) }), all++;
        }
    const bool one = !Ways().instanced;
    if (!all || (!one && !indirect) || !CarNormalsReady())
        return nullptr;
    CarNormals& n = g_carNormals;
    const D3D12_RESOURCE_DESC want = as.tex->GetDesc();
    const D3D12_CLEAR_VALUE none{ DXGI_FORMAT_R10G10B10A2_UNORM, { 0, 0, 0, 0 } };
    if (!n.tex || n.w != UINT(want.Width) || n.h != want.Height)
    {
        if (n.tex)
            g_r.uploads[g_r.frame].push_back(std::move(n.tex));
        n.w = UINT(want.Width), n.h = want.Height;
        n.tex = TargetTexture2D(n.w, n.h, &none, none.Format);
        if (!n.tex)
            return nullptr;
        if (n.rtv == ~0u)
            n.rtv = AllocRtv();
        host::list_thread::Drain(), g_r.device->CreateRenderTargetView(n.tex.Get(), nullptr, Rtv(n.rtv));
        FirstUse(list, n.tex.Get());
        Log("gs renderer: the cars' own directions for the night's light, %ux%u", n.w, n.h);
    }
    else
        DepthBarrier(list, n.tex.Get(), kNormalsRead, D3D12_RESOURCE_STATE_RENDER_TARGET);
    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = Rtv(n.rtv);
    list->OMSetRenderTargets(1, &rtv, FALSE, &z);
    Noted(list, __LINE__)->ClearRenderTargetView(rtv, none.Color, 0, nullptr);
    const D3D12_VIEWPORT vp{ 0, 0, float(kTargetW * as.sx), float(kTargetH * as.sy), 0, 1 };
    list->RSSetViewports(1, &vp);
    // (so much nearer: with several samples a pixel its depth is the nearest one's, not its middle's)
    const float nearer = MsaaSamples() > 1 ? 1.006f : 1.002f;
    SetConsts(list, &nearer, 1, 0);
    uint8_t* mem = nullptr;
    ID3D12Resource* args = nullptr;
    UINT64 off = 0;
    if (!one)
        std::tie(args, off) = RingAlloc(all * sizeof(D3D12_DRAW_INDEXED_ARGUMENTS), mem);
    size_t used = 0;
    memset(n.tiles, 0, sizeof n.tiles);
    const float areaW = std::max(float(std::lround(ew * as.sx)), 1.0f), areaH = std::max(float(std::lround(eh * as.sy)), 1.0f);
    // Margin covers BakeShape's +0.5 + FieldDy (+-0.5) GS-pixel shift plus subpixel rounding at any scale/interlace
    const LONG padX = std::max<LONG>(2, LONG(std::ceil(as.sx * 1.5f))), padY = std::max<LONG>(2, LONG(std::ceil(as.sy * 1.5f)));
    for (unsigned cull = 0; cull < 3; cull++)
    {
        if (found[cull].empty())
            continue;
        list->SetPipelineState(n.pso[cull][one].Get());
        for (size_t k = 0; k < found[cull].size();)
        {
            const uint32_t run = found[cull][k].run;
            const D3D12_RECT& sc = runs[run].rect;
            list->RSSetScissorRects(1, &sc);
            const size_t first = used;
            for (; k < found[cull].size() && !memcmp(&runs[found[cull][k].run].rect, &sc, sizeof(D3D12_RECT)); k++)
            {
                const uint32_t at = found[cull][k].shape;
                const native::ShapeDraw& s = f.shapes[at];
                // Record conservative 32x18 screen-space tile coverage (matching envlight's TILES grid) for Round() early-out.
                // Use the primitive's box v[0..1] (already XYOFFSET-subtracted and widened by BlendShape on interpolated frames).
                const hal::GsPrim& pr = f.prims[found[cull][k].prim];
                const bool validBox = std::isfinite(pr.v[0].x) && std::isfinite(pr.v[0].y) && std::isfinite(pr.v[1].x) && std::isfinite(pr.v[1].y) && pr.v[1].x > pr.v[0].x && pr.v[1].y > pr.v[0].y;
                const LONG bx0 = validBox ? std::max<LONG>(sc.left, LONG(std::floor(pr.v[0].x * as.sx)) - padX) : sc.left;
                const LONG by0 = validBox ? std::max<LONG>(sc.top, LONG(std::floor(pr.v[0].y * as.sy)) - padY) : sc.top;
                const LONG bx1 = validBox ? std::min<LONG>(sc.right, LONG(std::ceil(pr.v[1].x * as.sx)) + padX) : sc.right;
                const LONG by1 = validBox ? std::min<LONG>(sc.bottom, LONG(std::ceil(pr.v[1].y * as.sy)) + padY) : sc.bottom;
                if (bx1 > bx0 && by1 > by0)
                {
                    const int tx0 = std::clamp(int(std::floor(float(bx0) / areaW * 32.0f)), 0, 31);
                    const int tx1 = std::clamp(int(std::floor(float(bx1) / areaW * 32.0f)), 0, 31);
                    const int ty0 = std::clamp(int(std::floor(float(by0) / areaH * 18.0f)), 0, 17);
                    const int ty1 = std::clamp(int(std::floor(float(by1) / areaH * 18.0f)), 0, 17);
                    const uint32_t rowMask = tx1 >= 31 ? (~0u << tx0) : (((1u << (tx1 + 1)) - 1u) & (~0u << tx0));
                    for (int ty = ty0; ty <= ty1; ty++)
                        n.tiles[ty] |= rowMask;
                }
                if (!one)
                {
                    const D3D12_DRAW_INDEXED_ARGUMENTS a{ s.indices, 1, s.index, 0, at };
                    memcpy(mem + used++ * sizeof a, &a, sizeof a);
                    continue;
                }
                list->SetGraphicsRootConstantBufferView(6, shapeGpu + UINT64(at) * kShapeBytes);
                Noted(list, __LINE__)->DrawIndexedInstanced(s.indices, 1, s.index, 0, 0), g_cnt.draws++;
            }
            if (!one)
                Noted(list, __LINE__)->ExecuteIndirect(g_shapeSig.Get(), UINT(used - first), args, off + first * sizeof(D3D12_DRAW_INDEXED_ARGUMENTS), nullptr, 0), g_cnt.draws++;
        }
    }
    DepthBarrier(list, n.tex.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, kNormalsRead);
    return n.tex.Get();
}
}
