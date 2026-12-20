// The Mac's picture side of presenter.h: the GS renderer draws each frame into a back buffer of the
// window's size through the D3D12 stand-in (d3d12_sdl.cpp), and EndFrame puts it in the window. The
// window itself, its events and input are sdl_host.cpp's. Frame timing, GPU timestamps and the hang
// notes the Windows presenter keeps are not here (their functions answer "none").
#include <SDL3/SDL.h>
#include <cstdlib>
#include <wrl/client.h>
#include "host/log.h"
#include "host/presenter.h"
#include "platform/macos/d3d12_sdl.h"

using Microsoft::WRL::ComPtr;

namespace
{
ComPtr<ID3D12CommandAllocator> g_alloc;
ComPtr<ID3D12GraphicsCommandList> g_list;
ComPtr<ID3D12Fence> g_fence;
ComPtr<ID3D12DescriptorHeap> g_rtvHeap;
ComPtr<ID3D12Resource> g_back;
uint32_t g_backW = 0, g_backH = 0;
uint64_t g_fenceValue = 0;
bool g_hold = false;
bool g_started = false;
}
char g_phasePicture[512]; // (GT4_HITCH's, presenter.cpp: unused here)
namespace
{

bool Started()
{
    if (g_started)
        return g_alloc != nullptr;
    g_started = true;
    if (!gpu_shim::Start(static_cast<SDL_Window*>(PresenterWindow()), getenv("GT4_GPU_DEBUG") != nullptr))
        return false;
    ID3D12Device* d = gpu_shim::Device();
    D3D12_DESCRIPTOR_HEAP_DESC hd{};
    hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV, hd.NumDescriptors = 1;
    if (FAILED(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_alloc))) ||
        FAILED(d->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_alloc.Get(), nullptr, IID_PPV_ARGS(&g_list))) ||
        FAILED(d->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence))) || FAILED(d->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&g_rtvHeap))))
    {
        g_alloc.Reset();
        return false;
    }
    g_list->Close();
    return true;
}
}

ID3D12Device* RenderDevice() { return Started() ? gpu_shim::Device() : nullptr; }
ID3D12CommandQueue* RenderQueue() { return Started() ? gpu_shim::Queue() : nullptr; }

ID3D12GraphicsCommandList* PresenterBeginFrame(D3D12_CPU_DESCRIPTOR_HANDLE& rtv)
{
    if (!Started())
        return nullptr;
    SDL_Window* w = static_cast<SDL_Window*>(PresenterWindow());
    if (w && (SDL_GetWindowFlags(w) & SDL_WINDOW_MINIMIZED))
    {
        SDL_Delay(16);
        return nullptr;
    }
    uint32_t ow, oh;
    PresenterOutputSize(ow, oh);
    ow = ow ? ow : 640, oh = oh ? oh : 448;
    if (!g_back || ow != g_backW || oh != g_backH)
    {
        PresenterWaitIdle();
        g_back.Attach(gpu_shim::MakeTexture(ow, oh, DXGI_FORMAT_R8G8B8A8_UNORM, true));
        g_backW = ow, g_backH = oh;
        gpu_shim::SetView(g_rtvHeap->GetCPUDescriptorHandleForHeapStart(), g_back.Get());
    }
    g_list->Reset(g_alloc.Get(), nullptr);
    rtv = g_rtvHeap->GetCPUDescriptorHandleForHeapStart();
    const float black[4] = { 0, 0, 0, 1 };
    g_list->ClearRenderTargetView(rtv, black, 0, nullptr);
    g_list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    return g_list.Get();
}

void PresenterEndFrame()
{
    g_list->Close();
    ID3D12CommandList* lists[] = { g_list.Get() };
    gpu_shim::Queue()->ExecuteCommandLists(1, lists);
    if (!g_hold)
        gpu_shim::Present(static_cast<SDL_Window*>(PresenterWindow()), g_back.Get());
    g_hold = false;
    gpu_shim::Queue()->Signal(g_fence.Get(), ++g_fenceValue);
}

void PresenterHoldPresent() { g_hold = true; }
void PresenterWaitIdle()
{
    if (g_fence)
        PresenterWaitFence(g_fenceValue);
    gpu_shim::WaitIdle();
}
uint64_t PresenterLastFence() { return g_fenceValue; }
void PresenterWaitFence(uint64_t value)
{
    if (g_fence && g_fence->GetCompletedValue() < value)
        g_fence->SetEventOnCompletion(value, nullptr);
}
bool PresenterFenceDone(uint64_t value) { return !g_fence || g_fence->GetCompletedValue() >= value; }
ID3D12Resource* PresenterBackBuffer() { return g_back.Get(); }
D3D12_CPU_DESCRIPTOR_HANDLE PresenterBackBufferRtv() { return g_rtvHeap->GetCPUDescriptorHandleForHeapStart(); }

void PresenterDraw(ID3D12GraphicsCommandList* list, int, uint32_t vertices, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)
{
    list->DrawInstanced(vertices, 1, 0, 0);
}
void PresenterOp(int) {}
void PresenterOpDone() {}
int64_t PresenterPacedNs() { return 0; }
bool PresenterGpuStats(double& meanMs, double& maxMs, double& waitMs, unsigned& pictures)
{
    meanMs = maxMs = waitMs = 0, pictures = 0;
    return false;
}
void PresenterGpuMark(uint32_t) {}
void PresenterGpuSectionsLog() {}
void PhaseMark(const char*) {}
void PresenterPaceLog() {}
bool PresenterFrameLogOn() { return false; }
void PresenterFrameLog(const FrameLogLine&) {}
bool PresenterKeepPicture() { return false; }
double PresenterLastGpuMs() { return 0.0; }
bool PresenterTakeCapture() { return false; }
bool PresenterMouseToast() { return false; }
void PresenterLogVideoMemory() {}
unsigned long long PresenterVideoMemoryBudget() { return 0; }
[[noreturn]] void PresenterGpuFailure(const char* what, long hr)
{
    Log("presenter: %s failed (0x%08lx)", what, hr);
    LogFlush();
    abort();
}
