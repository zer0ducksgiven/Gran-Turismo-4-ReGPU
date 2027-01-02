// The Mac's picture side of presenter.h: the GS renderer draws each frame into a back buffer of the
// window's size through the D3D12 stand-in (d3d12_sdl.cpp), and EndFrame puts it in the window. The
// window itself, its events and input are sdl_host.cpp's. Frame timing, GPU timestamps and the hang
// notes the Windows presenter keeps are not here (their functions answer "none").
#include <SDL3/SDL.h>
#include <cstdlib>
#include <chrono>
#include <cstdio>
#include <deque>
#include <dlfcn.h>
#include <map>
#include <time.h>
#include <mutex>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <wrl/client.h>
#include "host/log.h"
#include "host/presenter.h"
#include "hal/gs.h"
#include "hal/kernel.h"
#include "platform/macos/d3d12_sdl.h"

using Microsoft::WRL::ComPtr;

namespace
{
ComPtr<ID3D12CommandAllocator> g_alloc;
ComPtr<ID3D12GraphicsCommandList> g_list;
ComPtr<ID3D12Fence> g_fence;
ComPtr<ID3D12DescriptorHeap> g_rtvHeap;
ComPtr<ID3D12Resource> g_back;
ComPtr<ID3D12Resource> g_ring[3]; // g_back is g_ring[g_ringAt]
int g_ringAt = 0;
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

// Something the GPU may still use, in a list handed over or in the one being written: let go once the GPU has done them
// all (as in presenter.cpp). The drawing thread's.
static std::deque<std::pair<uint64_t, ComPtr<ID3D12Object>>> g_retired; // and the fence value after which each may go (0: not known yet)
void PresenterRetire(ID3D12Object* object)
{
    if (!object)
        return;
    g_retired.emplace_back();
    g_retired.back().second.Attach(object);
}
static void LetGoRetired() // (between two pictures: all that was retired was so before the last fence value given out)
{
    for (auto r = g_retired.rbegin(); r != g_retired.rend() && !r->first; ++r)
        r->first = g_fenceValue;
    const uint64_t done = g_retired.empty() ? 0 : g_fence->GetCompletedValue();
    while (!g_retired.empty() && g_retired.front().first <= done)
        g_retired.pop_front();
}

// GT4_PRESENTLOG=file.csv: every picture presented, as presenter.cpp writes it (tools/presentlog.py, tools/menumotion.py)
static struct { int kind = 2, pictures = 1; uint32_t prims = 0, merged = 0; double shows = 0; } g_nextIs;
void PresenterNext(int kind, int pictures, uint32_t prims, uint32_t merged, double shows) { g_nextIs = { kind, pictures, prims, merged, shows }; }
static void PresentLog()
{
    static FILE* const f = getenv("GT4_PRESENTLOG") ? fopen(getenv("GT4_PRESENTLOG"), "w") : nullptr;
    if (!f)
        return;
    const auto t = std::chrono::steady_clock::now();
    static const auto t0 = (setvbuf(f, nullptr, _IOFBF, 1 << 16), fputs("ms,game,kind,pictures,prims,merged,wait,shows\n", f), t);
    fprintf(f, "%.3f,%.2f,%d,%d,%u,%u,%.3f,%.3f\n", std::chrono::duration<double, std::milli>(t - t0).count(), hal::GameSeconds(), g_nextIs.kind, g_nextIs.pictures, g_nextIs.prims, g_nextIs.merged, 0.0,
            g_nextIs.shows > 0 ? (g_nextIs.shows - double(std::chrono::duration_cast<std::chrono::nanoseconds>(t0.time_since_epoch()).count())) / 1e6 : 0.0);
    static unsigned lines = 0;
    if (++lines % 256 == 0) // (a test run ends without closing it)
        fflush(f);
    g_nextIs.kind = 2;
}

ID3D12GraphicsCommandList* PresenterBeginFrame(D3D12_CPU_DESCRIPTOR_HANDLE& rtv)
{
    if (!Started())
        return nullptr;
    LetGoRetired();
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
        gpu_shim::DrainPresents();
        PresenterWaitIdle();
        for (auto& b : g_ring)
            b.Reset();
        g_back.Attach(gpu_shim::MakeTexture(ow, oh, DXGI_FORMAT_R8G8B8A8_UNORM, true));
        g_ring[0] = g_back, g_ringAt = 0;
        g_backW = ow, g_backH = oh;
        gpu_shim::SetView(g_rtvHeap->GetCPUDescriptorHandleForHeapStart(), g_back.Get());
    }
    // (the present thread draws from the back buffer itself: the next picture goes into another)
    if (const int k = gpu_shim::FreeBack(); k != g_ringAt && k >= 0)
    {
        if (!g_ring[k])
            g_ring[k].Attach(gpu_shim::MakeTexture(ow, oh, DXGI_FORMAT_R8G8B8A8_UNORM, true));
        if (g_ring[k])
            g_back = g_ring[k], g_ringAt = k, gpu_shim::SetView(g_rtvHeap->GetCPUDescriptorHandleForHeapStart(), g_back.Get());
    }
    g_list->Reset(g_alloc.Get(), nullptr);
    rtv = g_rtvHeap->GetCPUDescriptorHandleForHeapStart();
    const float black[4] = { 0, 0, 0, 1 };
    g_list->ClearRenderTargetView(rtv, black, 0, nullptr);
    g_list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    return g_list.Get();
}

static void FrameLogPresented(); // (GT4_FRAMELOG, below)

// presents in the last half second (any thread): whether the renderer keeps up with the game's 60 (gs.cpp's merges)
static std::mutex g_paceLock;
static std::deque<std::chrono::steady_clock::time_point> g_presentTimes;
static void NotePresentTime()
{
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard lk(g_paceLock);
    g_presentTimes.push_back(now);
    while (!g_presentTimes.empty() && now - g_presentTimes.front() > std::chrono::milliseconds(500))
        g_presentTimes.pop_front();
}
bool PresenterKeepingUp()
{
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard lk(g_paceLock);
    unsigned n = 0;
    for (auto it = g_presentTimes.rbegin(); it != g_presentTimes.rend() && now - *it <= std::chrono::milliseconds(500); ++it)
        n++;
    return n >= 28; // 56 a second or more
}

static void NoteGpuPicture(uint64_t value); // (below)
void PresenterEndFrame()
{
    g_list->Close();
    ID3D12CommandList* lists[] = { g_list.Get() };
    gpu_shim::Queue()->ExecuteCommandLists(1, lists);
    // (a hidden window has no screen to give drawables: its pictures are made and read back, never shown)
    static const bool hidden = SDL_GetWindowFlags(static_cast<SDL_Window*>(PresenterWindow())) & SDL_WINDOW_HIDDEN;
    if (hidden && !g_hold)
        NotePresentTime();
    const bool shown = !g_hold && !hidden && gpu_shim::Present(static_cast<SDL_Window*>(PresenterWindow()), g_back.Get(), gpu_shim::FreeBack() >= 0 ? g_ringAt : -1);
    if (shown)
        NotePresentTime(), PresentLog();
    if (shown && PresenterFrameLogOn())
        FrameLogPresented();
    g_hold = false;
    gpu_shim::Queue()->Signal(g_fence.Get(), ++g_fenceValue);
    NoteGpuPicture(g_fenceValue);
}

// The GPU's load, as presenter.cpp reports it on Windows (gs.cpp, gif.cpp): pictures sent it has not finished (the race
// loop waits while 4 are on their way, 3 when the GPU is the limit), and its busy time (the in-between plan's budget).
// They were 0 here, and with the present thread nothing else held the game back: uncapped races queued pictures on the
// GPU for up to a second (1 s behind on screen; frames repeated and skipped). A thread waits for each picture's fence.
std::atomic<uint64_t> g_signalled{ 0 }, g_gpuBusyUs{ 0 }, g_gpuShown{ 0 };
std::mutex g_gpuM;
std::condition_variable g_gpuCv;
std::atomic<int64_t> g_world{ 0 }; // the VBLANK time of the picture being drawn (0: none)
struct GpuItem { uint64_t value; int64_t sent, world; uint64_t racePic; };
std::deque<GpuItem> g_gpuQ; // fence value, when sent, the picture's VBLANK (ns), an uncapped race's picture's number (0: none)
uint64_t g_racePicNext = 0; // (the drawing thread's)
void PresenterRacePic(uint64_t n) { g_racePicNext = n; }
std::atomic<double> g_readyLagMs{ 0.0 }; // VBLANK to the GPU done with the picture (a running average)
static int64_t NowNs() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void GpuThread()
{
    int64_t lastDone = 0;
    for (;;)
    {
        GpuItem it;
        {
            std::unique_lock lk(g_gpuM);
            g_gpuCv.wait(lk, [] { return !g_gpuQ.empty(); });
            it = g_gpuQ.front();
            g_gpuQ.pop_front();
        }
        if (g_fence->GetCompletedValue() < it.value)
            g_fence->SetEventOnCompletion(it.value, nullptr);
        const int64_t done = NowNs();
        if (it.racePic) // (its time on the way: hal/gs.cpp gt4_race_free_t)
            hal::RacePicShown(it.racePic, it.sent, done);
        const int64_t from = std::max(it.sent, lastDone);
        if (it.world > 0 && done > it.world && done - it.world < 1'000'000'000)
        {
            const double ms = double(done - it.world) / 1e6, was = g_readyLagMs.load(std::memory_order_relaxed);
            g_readyLagMs.store(was == 0.0 ? ms : was * 0.95 + ms * 0.05, std::memory_order_relaxed);
        }
        if (done > from)
            g_gpuBusyUs.fetch_add(uint64_t(done - from) / 1000, std::memory_order_relaxed);
        g_gpuShown.fetch_add(1, std::memory_order_relaxed);
        lastDone = done;
    }
}
static void NoteGpuPicture(uint64_t value)
{
    static std::once_flag started;
    std::call_once(started, [] { std::thread(GpuThread).detach(); });
    g_signalled.store(value, std::memory_order_release);
    {
        std::lock_guard lk(g_gpuM);
        if (g_gpuQ.size() < 64)
            g_gpuQ.push_back({ value, NowNs(), g_world.exchange(0, std::memory_order_relaxed), g_racePicNext });
    }
    g_racePicNext = 0;
    g_gpuCv.notify_one();
}
double RecentReadyLagMs() { return g_readyLagMs.load(std::memory_order_relaxed); }
unsigned PresenterGpuPending()
{
    const uint64_t s = g_signalled.load(std::memory_order_acquire);
    static const bool off = getenv("GT4_MAC_GPU_REPORTS") && atoi(getenv("GT4_MAC_GPU_REPORTS")) == 0;
    if (!s || !g_fence || off)
        return 0;
    const uint64_t done = g_fence->GetCompletedValue();
    return s > done ? unsigned(std::min<uint64_t>(s - done, 16)) : 0u;
}
// the last present's fence value, and whether the GPU is through with one (any thread: gt4_race_step_wait)
uint64_t PresenterGpuSent() { return g_signalled.load(std::memory_order_acquire); }
uint64_t PresenterDoneFence() { return g_fence ? g_fence->GetCompletedValue() : 0; }
double PresenterGpuFrameMs() { return 0; } // (not known: the count of steps drawn together is the pacing's own)
bool PresenterGpuReached(uint64_t fence) { return !fence || !g_fence || g_fence->GetCompletedValue() >= fence; }
bool PresenterGpuBound() { return PresenterGpuPending() >= 2; }
void PresenterGpuBusy(uint64_t& us, uint64_t& pictures)
{
    static const bool off = getenv("GT4_MAC_GPU_REPORTS") && atoi(getenv("GT4_MAC_GPU_REPORTS")) == 0; // GT4_MAC_GPU_REPORTS=0: all 0, as before
    us = off ? 0 : g_gpuBusyUs.load(std::memory_order_relaxed), pictures = off ? 0 : g_gpuShown.load(std::memory_order_relaxed);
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
void PresenterFenceWait(ID3D12Fence* fence, uint64_t value, const char*) // (SetEventOnCompletion without an event waits)
{
    if (fence->GetCompletedValue() < value)
        fence->SetEventOnCompletion(value, nullptr);
}
bool PresenterFenceDone(uint64_t value) { return !g_fence || g_fence->GetCompletedValue() >= value; }
ID3D12Resource* PresenterBackBuffer() { return g_back.Get(); }
D3D12_CPU_DESCRIPTOR_HANDLE PresenterBackBufferRtv() { return g_rtvHeap->GetCPUDescriptorHandleForHeapStart(); }

void PresenterDraw(ID3D12GraphicsCommandList* list, int, uint32_t vertices, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)
{
    list->DrawInstanced(vertices, 1, 0, 0);
}
bool g_presenterOps = false; // (GT4_HITCH's notes: Windows only)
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
// GT4_FRAMELOG=file: each picture's line as on Windows (tools/framelog.py), gpuend = when its present's GPU work was
// seen done (a thread looks every 0.25 ms), gpustart = when it was sent
namespace
{
struct FlogItem { FrameLogLine line; int64_t present = 0; void* token = nullptr; uint64_t seq = 0; };
std::mutex g_flogM;
std::deque<FlogItem> g_flogQ;
FrameLogLine g_flogNext;
bool g_flogHave = false;
int64_t SteadyNs() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void FlogThread()
{
    FILE* f = fopen(getenv("GT4_FRAMELOG"), "w");
    if (!f)
        return;
    fprintf(f, "n,first,merged,prims,start,end,world,closed,taken,present,gpustart,gpuend,wait\n");
    int64_t base = 0;
    for (unsigned k = 0;; k++)
    {
        FlogItem it;
        {
            std::lock_guard lock(g_flogM);
            if (g_flogQ.empty() || !gpu_shim::PresentDone(g_flogQ.front().token))
                it.token = reinterpret_cast<void*>(1);
            else
                it = g_flogQ.front(), g_flogQ.pop_front();
        }
        if (it.token == reinterpret_cast<void*>(1))
        {
            std::this_thread::sleep_for(std::chrono::microseconds(250));
            if (k % 4000 == 0)
                fflush(f);
            continue;
        }
        const int64_t done = SteadyNs();
        // when it was on the screen: an SDL built with the GT4 test hook (SDL_GT4_Presented) says; else 0
        double shownMs = 0;
        using PresentedFn = int (*)(int, uint64_t*, double*, int);
        static const PresentedFn presented = reinterpret_cast<PresentedFn>(dlsym(RTLD_DEFAULT, "SDL_GT4_Presented"));
        static bool told = false;
        if (!told)
            told = true, Log("framelog: SDL presented-time hook %s", presented ? "found" : "not found (plain SDL)");
        if (presented)
        {
            static std::map<uint64_t, double> seen;
            static int read = 0;
            int64_t as = gpu_shim::ShownAs(it.seq);
            for (int tries = 0; tries < 400 && as == -2; tries++)
                std::this_thread::sleep_for(std::chrono::microseconds(250)), as = gpu_shim::ShownAs(it.seq);
            const uint64_t id = uint64_t(as);
            for (int tries = 0; tries < 400 && as >= 0 && !seen.count(id); tries++)
            {
                uint64_t ids[64];
                double t[64];
                const int n = presented(read, ids, t, 64);
                for (int i = 0; i < n; i++)
                    seen[ids[i]] = t[i];
                read += n;
                if (!n)
                    std::this_thread::sleep_for(std::chrono::microseconds(250));
            }
            if (auto s = seen.find(id); s != seen.end() && s->second > 0)
            {
                const int64_t off = SteadyNs() - int64_t(clock_gettime_nsec_np(CLOCK_UPTIME_RAW));
                shownMs = (double(int64_t(s->second * 1e9) + off) - double(base ? base : it.line.start)) * 1e-6;
            }
            while (as >= 0 && !seen.empty() && seen.begin()->first + 256 < id)
                seen.erase(seen.begin());
        }
        if (!base)
            base = it.line.start;
        const auto ms = [&](int64_t ns) { return double(ns - base) * 1e-6; };
        fprintf(f, "%llu,%u,%u,%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n", (unsigned long long)it.line.n, it.line.first, it.line.merged, it.line.prims, ms(it.line.start), ms(it.line.end),
                ms(it.line.world), ms(it.line.closed), ms(it.line.taken), ms(it.present), ms(it.present), ms(done), shownMs);
    }
}
}
bool ScreenLockOn(); // (sdl_host.cpp)
// (on for the screen lock too: each picture's VBLANK time, g_world below; the file only with GT4_FRAMELOG)
bool PresenterFrameLogOn()
{
    static const bool on = getenv("GT4_FRAMELOG") != nullptr || ScreenLockOn();
    return on;
}
static const bool g_flogFile = getenv("GT4_FRAMELOG") != nullptr;
void PresenterFrameLog(const FrameLogLine& line) { g_flogNext = line, g_flogHave = g_flogFile, g_world.store(line.world, std::memory_order_relaxed); }
static void FrameLogPresented()
{
    if (!g_flogHave)
        return;
    g_flogHave = false;
    static std::once_flag started;
    std::call_once(started, [] { std::thread(FlogThread).detach(); });
    FlogItem it{ g_flogNext, SteadyNs(), gpu_shim::LastPresentToken(), gpu_shim::PresentsMade() - 1 };
    if (!it.token)
        return;
    std::lock_guard lock(g_flogM);
    if (g_flogQ.size() < 64)
        g_flogQ.push_back(it);
    else
        while (!gpu_shim::PresentDone(it.token)) // (the thread behind: not kept)
            std::this_thread::yield();
}
bool PresenterInFront() { return true; } // (only gpu_warm.cpp asks, which the Mac has not)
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
