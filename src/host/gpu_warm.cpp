// The GPU kept awake in high frame rate menus (GpuKeepWarm, from the renderer's menu frames and from page changes).
//
// A menu standing still is next to no work: within 2 or 3 s the driver has the GPU's clocks at a tenth (an RTX 4070: 2500
// MHz to 210) and takes it seconds to raise them again. The first pictures of whatever was done next, a list scrolled or
// a page opened, took it 10 to 20 ms each instead of 2: they came late, unevenly, at a third of the rate. So while the
// menus are in use (something pressed or pointed at in the last minute), a thread here gives the GPU small pieces of
// work, on a compute queue of its own and only when it has no picture in hand. How long a piece takes says how fast the GPU
// is now: as many as make it, with the pictures' own work, two fifths busy while it is fast (its clocks then fall
// slowly if at all), nearly always busy when it is not, until it is again. (By how busy it was alone it settled at a
// fifth of its clocks, busy enough.) Every other piece copies memory about: the memory has a clock of its own, which
// fell from 10500 MHz to 810 all the same. Nothing reads what they work out.
// Not on battery, nor with graphics that share the processor's memory and power (they would only take from the game).
// GT4_GPU_WARM=0: off; =n: n hundredths busy. GT4_GPU_WARM_AS=battery or shared: as on such a PC (tests).
#include "gs_renderer.h"
#include "hal/gs.h"
#include "log.h"
#include "precise_sleep.h"
#include "presenter.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <thread>
#include <windows.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace
{
const char kShader[] = R"(
RWByteAddressBuffer o : register(u0);
cbuffer C : register(b0) { uint n; };
[numthreads(64, 1, 1)] void main(uint3 id : SV_DispatchThreadID)
{
    float4 v = float4(id.x, id.x * 3, 1, 2);
    for (uint i = 0; i < n; i++)
        v = frac(v.yzwx * 1.3717 + v * v.wxyz + 0.1234);
    if (v.x == 9.0) // (never: the loop is not for the compiler to leave out)
        o.Store(0, asuint(v.y));
}
)";

std::atomic<int64_t> g_until{ 0 }; // steady_clock ns
std::atomic<uint32_t> g_calls{ 0 };
std::atomic<int64_t> g_touched{ -60'000'000'000 };
int64_t Now() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

constexpr uint64_t kCopy = 16ull << 20;
void Warm()
{
    SetThreadDescription(GetCurrentThread(), L"gpu warm");
    ID3D12Device* const d = RenderDevice();
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> alloc;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> pso;
    ComPtr<ID3D12Resource> out, from, to;
    ComPtr<ID3D12Fence> fence;
    ComPtr<ID3DBlob> cs, rs, err;
    D3D12_COMMAND_QUEUE_DESC qd{ D3D12_COMMAND_LIST_TYPE_COMPUTE };
    D3D12_ROOT_PARAMETER p[2]{};
    p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
    p[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    p[1].Constants.Num32BitValues = 1;
    const D3D12_ROOT_SIGNATURE_DESC rd{ 2, p, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_NONE };
    const D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
    D3D12_RESOURCE_DESC bd{};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bd.Width = 256, bd.Height = bd.DepthOrArraySize = bd.MipLevels = 1, bd.SampleDesc.Count = 1;
    bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR, bd.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};
    bool ok = d && SUCCEEDED(D3DCompile(kShader, sizeof kShader - 1, "gpuwarm", nullptr, nullptr, "main", "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL1, 0, &cs, &err)) &&
              SUCCEEDED(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &rs, &err)) &&
              SUCCEEDED(d->CreateRootSignature(0, rs->GetBufferPointer(), rs->GetBufferSize(), IID_PPV_ARGS(&root)));
    if (ok)
    {
        pd.pRootSignature = root.Get(), pd.CS = { cs->GetBufferPointer(), cs->GetBufferSize() };
        ok = SUCCEEDED(d->CreateComputePipelineState(&pd, IID_PPV_ARGS(&pso))) && SUCCEEDED(d->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue))) &&
             SUCCEEDED(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_COMPUTE, IID_PPV_ARGS(&alloc))) &&
             SUCCEEDED(d->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_COMPUTE, alloc.Get(), pso.Get(), IID_PPV_ARGS(&list))) &&
             SUCCEEDED(d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&out))) &&
             SUCCEEDED(d->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
        bd.Width = kCopy, bd.Flags = D3D12_RESOURCE_FLAG_NONE;
        ok = ok && SUCCEEDED(d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&from))) &&
             SUCCEEDED(d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&to)));
    }
    if (!ok)
    {
        Log("gpu warm: not made (page changes may start slowly)");
        return;
    }
    list->Close();
    const HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    uint64_t v = 0;
    uint32_t loops = 256, copied = 1u << 20; // (the next pieces' sizes; copied in bytes)
    bool copies = false;                     // the next piece is of the memory's
    const double share = std::clamp(getenv("GT4_GPU_WARM") ? atof(getenv("GT4_GPU_WARM")) / 100 : 0.4, 0.01, 1.0);
    const auto pictures = [] { uint64_t us = 0, n = 0; PresenterGpuBusy(us, n); return double(us) * 1e-3; };
    double busy = 0, seenMs = pictures(); // (the GPU's work in ms, less what it should have had: about the last 100 ms')
    int64_t last = Now(), woke = last, tried = 0;
    struct Speed { double now = 0, best = 0; } speed[2]; // what a ms gets done, of the pieces of each kind
    bool slow = true;
    int64_t pushed = last; // (since when it is kept busy)
    for (;;)
    {
        const uint32_t seen = g_calls.load(std::memory_order_acquire);
        if (Now() >= g_until.load(std::memory_order_relaxed))
        {
            g_calls.wait(seen, std::memory_order_acquire);
            loops = 256, copied = 1u << 20; // (sized for full clocks, the first piece at idle ones would hold the pictures up)
            busy = 0, seenMs = pictures(), last = woke = Now();
            speed[0].now = speed[1].now = 0, slow = true, pushed = woke;
            continue;
        }
        const double ms = pictures();
        const int64_t now = Now();
        busy = std::clamp(busy + ms - seenMs - double(now - last) * 1e-6 * (slow ? std::max(share, 0.85) : share), -20.0, 20.0);
        seenMs = ms, last = now;
        // (one every 30 ms whatever else: its speed is to be known)
        if ((busy >= 0 && now - tried < 30'000'000) || PresenterGpuPending() > 0)
        {
            PreciseSleepUntil(std::chrono::steady_clock::now() + std::chrono::microseconds(500));
            continue;
        }
        if (FAILED(alloc->Reset()) || FAILED(list->Reset(alloc.Get(), pso.Get())))
            return;
        copies = !copies;
        if (copies)
            for (uint64_t left = copied; left; left -= std::min(left, kCopy))
                list->CopyBufferRegion(to.Get(), 0, from.Get(), 0, std::min(left, kCopy));
        else
        {
            list->SetComputeRootSignature(root.Get());
            list->SetComputeRootUnorderedAccessView(0, out->GetGPUVirtualAddress());
            list->SetComputeRoot32BitConstant(1, loops, 0);
            list->Dispatch(4096, 1, 1);
        }
        if (FAILED(list->Close()))
            return;
        ID3D12CommandList* const l[] = { list.Get() };
        const int64_t t0 = tried = Now();
        queue->ExecuteCommandLists(1, l);
        if (FAILED(queue->Signal(fence.Get(), ++v)) || FAILED(fence->SetEventOnCompletion(v, event)))
            return; // (the device is gone: the renderer says so)
        WaitForSingleObject(event, INFINITE);
        if (d->GetDeviceRemovedReason() != S_OK)
            return;
        // (1 ms a piece at whatever clocks it has now)
        const double took = double(Now() - t0) * 1e-6;
        busy += took;
        Speed& s = speed[copies];
        const double done = (copies ? double(copied) : double(loops)) / std::max(took, 0.05);
        s.now = s.now > 0 ? s.now + (done - s.now) * 0.3 : done;
        s.best = std::max(s.best, s.now);
        const bool was = slow;
        // (once slow, a quarter of a second of it at least and until the memory is well up too: at a middling clock of the
        // memory's it was slow and not slow by turns, every few ms, and the clocks never came up)
        slow = Now() - woke < 200'000'000 || (slow && Now() - pushed < 250'000'000) || speed[0].now < speed[0].best * (slow ? 0.8 : 0.6) ||
               speed[1].now < speed[1].best * (slow ? 0.55 : 0.3);
        if (slow && !was)
            pushed = Now();
        // (3 s of it for nothing, on battery or too hot: this is as fast as it goes)
        if (slow && was && Now() - pushed > 3'000'000'000)
            speed[0].best = speed[0].now, speed[1].best = speed[1].now, slow = false;
        if (static const bool log = getenv("GT4_GPU_WARM_LOG") != nullptr; log && was != slow)
            Log("gpu warm: %s: %.0f%% of its best speed, its memory %.0f%%", slow ? "slow" : "fast", 100 * speed[0].now / std::max(speed[0].best, 1e-9), 100 * speed[1].now / std::max(speed[1].best, 1e-9));
        const double more = std::min(4.0, std::max(0.25, 1.0 / std::max(took, 0.05)));
        if (copies)
            copied = uint32_t(std::clamp(copied * more, 65536.0, 1024.0 * (1u << 20))) & ~0xFFFFu;
        else
            loops = uint32_t(std::clamp(loops * more, 16.0, 20000.0));
    }
}
}

namespace
{
// a card with its own memory, on mains power (looked at every 2 s: a laptop is unplugged at any time)
bool WorthIt()
{
    static const char* const as = getenv("GT4_GPU_WARM_AS");
    static const bool shared = [] {
        D3D12_FEATURE_DATA_ARCHITECTURE a{};
        const bool is = (as && !strcmp(as, "shared")) || (SUCCEEDED(RenderDevice()->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE, &a, sizeof a)) && a.UMA);
        if (is)
            Log("gpu warm: off, the graphics share the processor's memory");
        return is;
    }();
    if (shared)
        return false;
    static std::atomic<int64_t> looked{ -60'000'000'000 };
    static std::atomic<bool> battery{ false };
    if (const int64_t now = Now(); now - looked.load(std::memory_order_relaxed) > 2'000'000'000)
    {
        looked.store(now, std::memory_order_relaxed);
        SYSTEM_POWER_STATUS s{};
        const bool on = (as && !strcmp(as, "battery")) || (GetSystemPowerStatus(&s) && s.ACLineStatus == 0);
        if (battery.exchange(on, std::memory_order_relaxed) != on)
            Log("gpu warm: %s", on ? "off, on battery" : "on again, on mains power");
    }
    return !battery.load(std::memory_order_relaxed);
}
}

// something pressed or pointed at (any thread)
void GpuWarmTouched() { g_touched.store(Now(), std::memory_order_relaxed); }

// a menu's frame, any thread
void GpuKeepWarm()
{
    // Only extra menu pictures need the shorter frame budget. MenuPictures already accounts for
    // the display and FPS caps, and can change while the game is running. Keep explicit overrides.
    static const char* const overrideShare = getenv("GT4_GPU_WARM");
    const bool off = overrideShare ? !atoi(overrideShare) : hal::MenuPictures() <= 1;
    if (off || !RenderDevice() || !PresenterInFront() || Now() - g_touched.load(std::memory_order_relaxed) > 60'000'000'000 || !WorthIt())
        return;
    static const bool started = (std::thread(Warm).detach(), true);
    (void)started;
    g_until.store(Now() + 50'000'000, std::memory_order_relaxed); // (three frames: the next call's)
    g_calls.fetch_add(1, std::memory_order_release);
    g_calls.notify_one();
}
