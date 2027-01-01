// The sun in the cabin the eye is in: where it comes through the windows it lights the 3D cabin's parts, and the roof, the
// pillars, the wheel and the driver's arms throw their shadows. The cabin's own parts are drawn once a picture as seen from
// the sun (a depth map, laid in the mesh buffer's last megabytes so that the shapes' shader can read it with nothing more
// bound: gs.hlsl's SUNNY). Included by native_geometry.inl. The settings' cockpit_sun (GT4_CABIN_SUN=0: off, tests).
constexpr uint32_t kSunSide = 1024, kSunBytes = kSunSide * kSunSide * 4;
constexpr uint32_t kMeshesEnd = native::kMeshRing + uint32_t(livery::kBytes) + dash::kBytes, kSunAt = (kMeshesEnd + 511) & ~511u;

// The map, drawn; `to` changes the mesh buffer's state
template <class To>
void DrawSun(ID3D12GraphicsCommandList* list, D3D12_RESOURCE_STATES read, To&& to)
{
    if (g_sunDraws.empty())
        return;
    static ComPtr<ID3D12RootSignature> root;
    static ComPtr<ID3D12PipelineState> pso;
    static ComPtr<ID3D12Resource> map;
    static ComPtr<ID3D12DescriptorHeap> heap;
    static bool tried = false;
    if (!tried)
    {
        tried = true;
        D3D12_ROOT_PARAMETER p[2]{};
        p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, p[0].Constants = { 0, 0, 13 }, p[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
        p[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV, p[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
        const D3D12_ROOT_SIGNATURE_DESC rs{ 2, p, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_NONE };
        ComPtr<ID3DBlob> blob, err, vs;
        static const char kSource[] = "cbuffer C : register(b0) { float4 r0, r1, r2; uint mesh; };\n"
                                      "ByteAddressBuffer meshes : register(t0);\n"
                                      "float4 main(uint id : SV_VertexID) : SV_Position {\n"
                                      "    const float4 p = float4(asfloat(meshes.Load3(mesh + id * 40)), 1.0);\n"
                                      "    return float4(dot(r0, p) * 2.0 - 1.0, 1.0 - dot(r1, p) * 2.0, dot(r2, p), 1.0);\n"
                                      "}\n";
        if (!Check(D3D12SerializeRootSignature(&rs, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err), "the cabin sun's root signature") ||
            !Check(g_r.device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root)), "the cabin sun's root signature") ||
            !Check(D3DCompile(kSource, sizeof kSource - 1, "sun", nullptr, nullptr, "main", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vs, &err), "the cabin sun's shader"))
            return;
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature = root.Get();
        d.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
        d.SampleMask = ~0u;
        d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID, d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        d.RasterizerState.DepthBias = 0, d.RasterizerState.SlopeScaledDepthBias = 1.5f, d.RasterizerState.DepthBiasClamp = 0.01f;
        d.DepthStencilState.DepthEnable = TRUE, d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL, d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
        d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        d.DSVFormat = DXGI_FORMAT_D32_FLOAT, d.SampleDesc.Count = 1;
        D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D, rd.Width = rd.Height = kSunSide, rd.DepthOrArraySize = rd.MipLevels = 1;
        rd.Format = DXGI_FORMAT_D32_FLOAT, rd.SampleDesc.Count = 1, rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
        D3D12_CLEAR_VALUE cv{};
        cv.Format = DXGI_FORMAT_D32_FLOAT, cv.DepthStencil.Depth = 1;
        const D3D12_DESCRIPTOR_HEAP_DESC hd{ D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1 };
        if (!Check(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_SOURCE, &cv, IID_PPV_ARGS(&map)), "the cabin sun's map") ||
            !Check(g_r.device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&heap)), "the cabin sun's heap") ||
            !Check(g_r.device->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&pso)), "the cabin sun's pipeline"))
        {
            pso.Reset();
            return;
        }
        host::list_thread::Drain(), g_r.device->CreateDepthStencilView(map.Get(), nullptr, heap->GetCPUDescriptorHandleForHeapStart());
    }
    if (!pso)
        return;
    const auto turn = [&](D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) {
        D3D12_RESOURCE_BARRIER x{};
        x.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION, x.Transition = { map.Get(), 0, a, b };
        NoteBarrier(), Noted(list, __LINE__)->ResourceBarrier(1, &x);
    };
    to(read);
    turn(D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    const D3D12_CPU_DESCRIPTOR_HANDLE dsv = heap->GetCPUDescriptorHandleForHeapStart();
    list->OMSetRenderTargets(0, nullptr, FALSE, &dsv);
    const D3D12_VIEWPORT vp{ 0, 0, float(kSunSide), float(kSunSide), 0, 1 };
    const D3D12_RECT rect{ 0, 0, LONG(kSunSide), LONG(kSunSide) };
    list->RSSetViewports(1, &vp), list->RSSetScissorRects(1, &rect);
    list->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1, 0, 0, nullptr);
    list->SetPipelineState(pso.Get());
    list->SetGraphicsRootSignature(root.Get());
    list->SetGraphicsRootShaderResourceView(1, g_meshRing->GetGPUVirtualAddress());
    const D3D12_INDEX_BUFFER_VIEW ibv{ g_meshRing->GetGPUVirtualAddress(), kMeshesEnd, DXGI_FORMAT_R16_UINT };
    list->IASetIndexBuffer(&ibv);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    for (const SunDraw& d : g_sunDraws)
    {
        list->SetGraphicsRoot32BitConstants(0, 12, d.at, 0);
        list->SetGraphicsRoot32BitConstants(0, 1, &d.mesh, 12);
        Noted(list, __LINE__)->DrawIndexedInstanced(d.indices, 1, d.index, 0, 0);
    }
    turn(D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_COPY_SOURCE);
    to(D3D12_RESOURCE_STATE_COPY_DEST);
    D3D12_TEXTURE_COPY_LOCATION src{ map.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX }, dst{ g_meshRing.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
    MeshRoom(kSunAt, kSunBytes);
    dst.PlacedFootprint.Offset = kSunAt;
    dst.PlacedFootprint.Footprint = { DXGI_FORMAT_R32_FLOAT, kSunSide, kSunSide, 1, kSunSide * 4 };
    Noted(list, __LINE__)->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    g_cnt.worked = true;
}
