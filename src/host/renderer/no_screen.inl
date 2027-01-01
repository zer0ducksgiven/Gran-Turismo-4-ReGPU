// GT4_NO_SCREEN=1 (test runs): a swap chain of plain textures, shown nowhere. Windows makes no real one where there is no
// desktop, as in a run over SSH. Included by presenter.cpp, inside its namespace.
struct NoScreen final : IDXGISwapChain3
{
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12Resource> buffers[DXGI_MAX_SWAP_CHAIN_BUFFERS];
    DXGI_SWAP_CHAIN_DESC1 desc{};
    std::atomic<ULONG> refs{ 1 };
    std::atomic<UINT> presented{ 0 };

    HRESULT Make()
    {
        const D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        rd.Width = desc.Width, rd.Height = desc.Height, rd.DepthOrArraySize = rd.MipLevels = 1;
        rd.Format = desc.Format, rd.SampleDesc.Count = 1, rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        for (UINT i = 0; i < desc.BufferCount; i++)
            if (const HRESULT hr = device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PRESENT, nullptr, IID_PPV_ARGS(buffers[i].ReleaseAndGetAddressOf())); FAILED(hr))
                return hr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override
    {
        if (id != __uuidof(IUnknown) && id != __uuidof(IDXGISwapChain) && id != __uuidof(IDXGISwapChain1) && id != __uuidof(IDXGISwapChain2) && id != __uuidof(IDXGISwapChain3))
            return *out = nullptr, E_NOINTERFACE;
        AddRef(), *out = static_cast<IDXGISwapChain3*>(this);
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { const ULONG n = --refs; if (!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE Present(UINT, UINT) override { presented++; return device->GetDeviceRemovedReason() == S_OK ? S_OK : DXGI_ERROR_DEVICE_REMOVED; }
    HRESULT STDMETHODCALLTYPE Present1(UINT a, UINT b, const DXGI_PRESENT_PARAMETERS*) override { return Present(a, b); }
    HRESULT STDMETHODCALLTYPE GetBuffer(UINT i, REFIID id, void** out) override { return buffers[i].Get()->QueryInterface(id, out); }
    HRESULT STDMETHODCALLTYPE ResizeBuffers(UINT, UINT w, UINT h, DXGI_FORMAT f, UINT) override { desc.Width = w, desc.Height = h, desc.Format = f; return Make(); }
    UINT STDMETHODCALLTYPE GetCurrentBackBufferIndex() override { return presented % desc.BufferCount; }
#define NO_(name, ...) HRESULT STDMETHODCALLTYPE name(__VA_ARGS__) override { return E_NOTIMPL; }
    NO_(SetPrivateData, REFGUID, UINT, const void*) NO_(SetPrivateDataInterface, REFGUID, const IUnknown*) NO_(GetPrivateData, REFGUID, UINT*, void*)
    NO_(GetParent, REFIID, void**) NO_(GetDevice, REFIID, void**) NO_(SetFullscreenState, BOOL, IDXGIOutput*) NO_(GetFullscreenState, BOOL*, IDXGIOutput**)
    NO_(GetDesc, DXGI_SWAP_CHAIN_DESC*) NO_(ResizeTarget, const DXGI_MODE_DESC*) NO_(GetContainingOutput, IDXGIOutput**) NO_(GetFrameStatistics, DXGI_FRAME_STATISTICS*)
    NO_(GetLastPresentCount, UINT*) NO_(GetDesc1, DXGI_SWAP_CHAIN_DESC1*) NO_(GetFullscreenDesc, DXGI_SWAP_CHAIN_FULLSCREEN_DESC*) NO_(GetHwnd, HWND*)
    NO_(GetCoreWindow, REFIID, void**) NO_(GetRestrictToOutput, IDXGIOutput**) NO_(SetBackgroundColor, const DXGI_RGBA*) NO_(GetBackgroundColor, DXGI_RGBA*)
    NO_(SetRotation, DXGI_MODE_ROTATION) NO_(GetRotation, DXGI_MODE_ROTATION*) NO_(SetSourceSize, UINT, UINT) NO_(GetSourceSize, UINT*, UINT*)
    NO_(SetMaximumFrameLatency, UINT) NO_(GetMaximumFrameLatency, UINT*) NO_(SetMatrixTransform, const DXGI_MATRIX_3X2_F*) NO_(GetMatrixTransform, DXGI_MATRIX_3X2_F*)
    NO_(CheckColorSpaceSupport, DXGI_COLOR_SPACE_TYPE, UINT*) NO_(SetColorSpace1, DXGI_COLOR_SPACE_TYPE) NO_(ResizeBuffers1, UINT, UINT, UINT, DXGI_FORMAT, UINT, const UINT*, IUnknown* const*)
#undef NO_
    HANDLE STDMETHODCALLTYPE GetFrameLatencyWaitableObject() override { return nullptr; }
    BOOL STDMETHODCALLTYPE IsTemporaryMonoSupported() override { return FALSE; }
};
