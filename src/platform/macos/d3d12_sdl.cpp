// The Mac's D3D12 stand-in (include/d3d12.h), carried out on SDL3 GPU, which draws with Metal. The
// GS renderer (src/host/gs_renderer.cpp) is written for D3D12 and builds here unchanged: this file
// gives it the part of D3D12 it uses.
//
// How it works:
// - A command list only records. ExecuteCommandLists replays the record into one SDL command buffer:
//   draws go into render passes (a new pass whenever the bound targets change), copies into copy passes.
// - Upload-heap memory is the CPU's. What a list reads from it (vertices, indices, copies' sources) is
//   copied into one transfer buffer when the list is executed (D3D12's rule: the CPU must not change it
//   until the GPU is done, so it is the same then as when the GPU would read it), then uploaded.
// - Constant buffer views are SDL uniform pushes, read from the CPU's copy at replay: an upload heap's
//   memory, or the shadow kept of a default-heap buffer that constant views point into.
// - Root signatures, descriptor heaps, views and barriers are bookkeeping: SDL tracks resource use itself.
// - D3DCompile is glslang (HLSL to SPIR-V) then SPIRV-Cross (to Metal shading language), the result's
//   resources renumbered the way SDL3 GPU binds them.
#include "d3d12.h"
#include "d3dcompiler.h"
#include <SDL3/SDL.h>
#include <glslang/Include/glslang_c_interface.h>
#include <glslang/Public/resource_limits_c.h>
#include <spirv_cross/spirv_cross_c.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <condition_variable>
#include <deque>
#include <thread>
#include <tuple>
#include <cmath>
#include <chrono>
#include <regex>
#include <string>
#include <unordered_map>
#include <vector>
#include "host/log.h"
// the Objective-C runtime, declared here: its headers' BOOL clashes with the Windows shim's
extern "C" void* objc_getClass(const char*);
extern "C" void* sel_registerName(const char*);
extern "C" void objc_msgSend(void);
bool ScreenLockOn(); // (sdl_host.cpp)
bool FullscreenOrGoing(); // (sdl_host.cpp)
bool RaceRunning(); // (hal/iop_pad.cpp)
#include "host/settings.h"
#include "host/ab_test.h"
#include "hal/kernel.h"
#include "platform/macos/d3d12_sdl.h"

// GT4_SDL_PERF=1: every 5 s, where the frames' time went on the CPU side of this stand-in and what it asked of the GPU
namespace perf
{
struct Counts
{
    std::atomic<uint64_t> copiesHeld{ 0 }, copiesSaved{ 0 }, gpuNs{ 0 }, verts{ 0 }, pipeSwitches{ 0 }, partnered{ 0 }, loadMB{ 0 }, storeMB{ 0 }, wasteDepth{ 0 }, wasteColor{ 0 }, passesNoDepth{ 0 };
    std::atomic<uint64_t> pipes{ 0 }, pipeNs{ 0 }, shaders{ 0 }, shaderNs{ 0 }, texMade{ 0 }, texNs{ 0 };
    std::atomic<uint64_t> lists{ 0 }, draws{ 0 }, kept{ 0 }, clearsFolded{ 0 }, passes{ 0 }, copyPasses{ 0 }, splits{ 0 }, stages{ 0 }, stageBytes{ 0 }, presents{ 0 };
    std::atomic<uint64_t> idleNs{ 0 }, recordNs{ 0 }, beginNs{ 0 }, endNs{ 0 }, drawNs{ 0 }, copyNs{ 0 }, replayNs{ 0 }, fenceWaitNs{ 0 }, acquireNs{ 0 }, submitNs{ 0 }, stageNs{ 0 };
};
inline Counts& C() { static Counts c; return c; }
// GT4_SDL_PASSLOG=n: log every pass and copy of the n-th present's lists (GT4_SDL_PASSLOG_N: of that many presents from it)
inline std::atomic<uint64_t> g_frame{ 0 };
inline bool PassLog()
{
    static const long n = getenv("GT4_SDL_PASSLOG_N") ? std::max(1L, atol(getenv("GT4_SDL_PASSLOG_N"))) : 1;
    // GT4_SDL_PASSLOG=t s (with an s): from the first present t seconds after the first one
    static const char* e = getenv("GT4_SDL_PASSLOG");
    static const bool secs = e && strchr(e, 's');
    static std::atomic<long> at{ e && !secs ? atol(e) : -1 };
    const uint64_t f = g_frame.load();
    if (secs && at.load() < 0)
    {
        static const auto t0 = std::chrono::steady_clock::now();
        if (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() >= atof(e))
            at = long(f) + 1;
        return false;
    }
    const long a = at.load();
    return a >= 0 && f >= uint64_t(a) && f < uint64_t(a + n);
}
inline bool On() { static const bool on = getenv("GT4_SDL_PERF") != nullptr; return on; }
inline uint64_t Now() { return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
struct Timer
{
    std::atomic<uint64_t>& to; uint64_t t0;
    explicit Timer(std::atomic<uint64_t>& t) : to(t), t0(On() ? Now() : 0) {}
    ~Timer() { if (t0) to += Now() - t0; }
};
// the render thread's frame: the last present's end, then the first command recorded after it
inline std::atomic<uint64_t> g_presentEnd{ 0 }, g_firstCmd{ 0 };
inline void FirstCmd()
{
    if (!On() || g_firstCmd.load(std::memory_order_relaxed))
        return;
    const uint64_t t = Now();
    g_firstCmd.store(t, std::memory_order_relaxed);
    if (const uint64_t e = g_presentEnd.load(std::memory_order_relaxed))
        C().idleNs += t - e;
}
// gaps between presents: the worst and how many were long, per Tick; a gap over 100 ms is logged when it happens
struct Gaps { uint64_t last = 0, worst = 0; unsigned over25 = 0, over50 = 0, n = 0; double sum2 = 0, sum = 0; };
inline Gaps& G() { static Gaps g; return g; }
inline void Gap()
{
    if (!On()) return;
    Gaps& g = G();
    const uint64_t now = Now();
    if (g.last)
    {
        const uint64_t d = now - g.last;
        g.worst = std::max(g.worst, d), g.n++, g.sum += double(d), g.sum2 += double(d) * double(d);
        g.over25 += d > 25000000ull, g.over50 += d > 50000000ull;
        // (what the drawing thread did in a gap over 25 ms, the first 200; the rest of it is none of these)
        static uint64_t was[12];
        static unsigned told = 0;
        Counts& c = C();
        const uint64_t cpuNow = clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID);
        static uint64_t cpuWas = cpuNow;
        const double cpu = double(cpuNow - cpuWas) / 1e6;
        cpuWas = cpuNow;
        const uint64_t is[12] = { c.idleNs, c.recordNs, c.replayNs, c.stageNs, c.submitNs, c.fenceWaitNs, c.acquireNs, c.texNs, c.texMade, c.pipeNs, c.lists, c.draws };
        if (d > 25000000ull && told < 200)
        {
            double v[12];
            for (int i = 0; i < 12; i++)
                v[i] = is[i] >= was[i] ? double(is[i] - was[i]) : double(is[i]); // (Tick sets them to 0)
            told++;
            Log("sdl perf: a %.0f ms gap between pictures (%.1f on the processor): waiting for a picture %.1f, recording %.1f, replay %.1f (staging %.1f), submit %.1f, fences %.1f, drawable %.1f; %.0f textures %.1f, pipelines %.1f; %.0f lists, %.0f draws",
                double(d) / 1e6, cpu, v[0] / 1e6, v[1] / 1e6, v[2] / 1e6, v[3] / 1e6, v[4] / 1e6, v[5] / 1e6, v[6] / 1e6, v[8], v[7] / 1e6, v[9] / 1e6, v[10], v[11]);
        }
        memcpy(was, is, sizeof was);
        // GT4_SDL_GAPLOG=t: every gap from t seconds on, 300 of them in lines of 30
        static const double gapFrom = getenv("GT4_SDL_GAPLOG") ? atof(getenv("GT4_SDL_GAPLOG")) : -1;
        static uint64_t t0 = now;
        static unsigned logged = 0;
        static std::string line;
        if (gapFrom >= 0 && double(now - t0) / 1e9 >= gapFrom && logged < 300)
        {
            char b[16];
            snprintf(b, sizeof b, " %.1f", double(d) / 1e6);
            line += b;
            if (++logged % 30 == 0)
                Log("sdl gaps:%s", line.c_str()), line.clear();
        }
    }
    g.last = now;
}
inline void Tick()
{
    if (!On()) return;
    static uint64_t last = Now();
    const uint64_t now = Now();
    if (now - last < 5000000000ull) return;
    const double sec = double(now - last) / 1e9, n = double(std::max<uint64_t>(C().presents.load(), 1));
    last = now;
    Counts& c = C();
    Log("sdl perf: %.1f presents/s; a present: %.1f lists, %.0f draws, %.1f render passes (%.1f kept open past a sink, %.1f clears folded in) (%.1f split by copies), %.1f copy passes, "
        "%.1f stagings (%.0f KB); ms a present: replay %.2f (staging %.2f), submit %.2f, fence waits %.2f, swapchain %.2f",
        c.presents / sec, c.lists / n, c.draws / n, c.passes / n, c.kept / n, c.clearsFolded / n, c.splits / n, c.copyPasses / n, c.stages / n, c.stageBytes / n / 1024.0,
        c.replayNs / n / 1e6, c.stageNs / n / 1e6, c.submitNs / n / 1e6, c.fenceWaitNs / n / 1e6, c.acquireNs / n / 1e6);
    Log("sdl perf: ms a present in the replay: pass begins %.2f, pass ends %.2f, draws %.2f, copies %.2f; before it: waiting for a picture %.2f, recording %.2f",
        c.beginNs / n / 1e6, c.endNs / n / 1e6, c.drawNs / n / 1e6, c.copyNs / n / 1e6, c.idleNs / n / 1e6, c.recordNs / n / 1e6);
    if (c.copiesHeld)
        Log("sdl perf: %.1f target copies a present held back, %.1f of them never made (the draws read the target itself)", c.copiesHeld / n, c.copiesSaved / n);
    c.copiesHeld = 0, c.copiesSaved = 0;
    if (c.gpuNs)
        Log("sdl perf: GPU %.2f ms a present", c.gpuNs / n / 1e6);
    Log("sdl perf: %.0f vertices, %.0f pipeline switches, %.1f passes opened with a partner target a present", c.verts / n, c.pipeSwitches / n, c.partnered / n);
    Log("sdl perf: pass attachments %.0f MB loaded, %.0f MB stored a present", c.loadMB / n / 1048576.0, c.storeMB / n / 1048576.0);
    Log("sdl perf: %.1f passes a present with a depth no draw used (%.0f MB), %.0f MB of second targets no draw wrote", c.passesNoDepth / n, c.wasteDepth / n / 1048576.0, c.wasteColor / n / 1048576.0);
    c.gpuNs = 0, c.verts = 0, c.pipeSwitches = 0, c.partnered = 0, c.loadMB = 0, c.storeMB = 0, c.wasteDepth = 0, c.wasteColor = 0, c.passesNoDepth = 0;
    if (c.pipes || c.shaders || c.texMade)
        Log("sdl perf: made %llu pipeline variants (%.0f ms), %llu shaders (%.0f ms), %llu textures (%.0f ms)", (unsigned long long)c.pipes.load(), c.pipeNs / 1e6,
            (unsigned long long)c.shaders.load(), c.shaderNs / 1e6, (unsigned long long)c.texMade.load(), c.texNs / 1e6);
    for (auto* a : { &c.pipes, &c.pipeNs, &c.shaders, &c.shaderNs, &c.texMade, &c.texNs })
        a->store(0);
    if (Gaps& g = G(); g.n)
    {
        const double mean = g.sum / g.n, sd = std::sqrt(std::max(0.0, g.sum2 / g.n - mean * mean));
        Log("sdl perf: picture gaps: mean %.1f ms, spread %.1f ms, worst %.1f ms, %u over 25 ms, %u over 50 ms", mean / 1e6, sd / 1e6, double(g.worst) / 1e6, g.over25, g.over50);
        const uint64_t keep = g.last;
        g = Gaps{}, g.last = keep;
    }
    for (auto* a : { &c.lists, &c.draws, &c.kept, &c.clearsFolded, &c.passes, &c.copyPasses, &c.splits, &c.stages, &c.stageBytes, &c.presents, &c.replayNs, &c.idleNs, &c.recordNs, &c.beginNs, &c.endNs, &c.drawNs, &c.copyNs, &c.fenceWaitNs, &c.acquireNs, &c.submitNs, &c.stageNs })
        a->store(0);
}
}

namespace
{
SDL_GPUDevice* g_dev = nullptr;
std::mutex g_devMutex; // (device calls from several threads: pipeline making, uploads)

void Warn(const char* what)
{
    static std::mutex m;
    static std::map<std::string, int> told;
    std::lock_guard lock(m);
    if (told[what]++ < 3)
        Log("d3d12 on sdl: %s", what);
}

// ---- COM plumbing ----

template <class I> struct Com : I
{
    std::atomic<ULONG> refs{ 1 };
    std::vector<std::pair<GUID, IUnknown*>> priv;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override
    {
        if (id == I::kIid || id == IUnknown::kIid)
        {
            *out = static_cast<I*>(this);
            this->AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG n = --refs;
        if (n == 0)
            delete this;
        return n;
    }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data)
    {
        for (auto& [g, u] : priv)
            if (g == id)
            {
                if (!data)
                    return *size = sizeof(IUnknown*), S_OK;
                if (*size < sizeof(IUnknown*))
                    return E_INVALIDARG;
                u->AddRef();
                memcpy(data, &u, sizeof u);
                return *size = sizeof(IUnknown*), S_OK;
            }
        return *size = 0, DXGI_ERROR_NOT_FOUND;
    }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value)
    {
        IUnknown* v = const_cast<IUnknown*>(value);
        if (v)
            v->AddRef();
        for (auto& [g, u] : priv)
            if (g == id)
            {
                if (u)
                    u->Release();
                u = v;
                return S_OK;
            }
        priv.push_back({ id, v });
        return S_OK;
    }
    virtual ~Com()
    {
        for (auto& [g, u] : priv)
            if (u)
                u->Release();
    }
};

template <class T, class I> HRESULT Give(T* obj, REFIID id, void** out)
{
    if (!out)
        return obj->Release(), S_OK;
    const HRESULT hr = obj->QueryInterface(id, out);
    obj->Release();
    return hr;
}

struct Blob final : Com<ID3DBlob>
{
    std::vector<uint8_t> bytes;
    void* GetBufferPointer() override { return bytes.data(); }
    SIZE_T GetBufferSize() override { return bytes.size(); }
};
Blob* MakeBlob(const void* p, size_t n)
{
    Blob* b = new Blob;
    b->bytes.assign(static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + n);
    return b;
}

// ---- formats ----

SDL_GPUTextureFormat TexFormat(DXGI_FORMAT f, bool depth)
{
    switch (f)
    {
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_TYPELESS: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_TYPELESS: return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    case DXGI_FORMAT_R8_UNORM: case DXGI_FORMAT_R8_TYPELESS: return SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    case DXGI_FORMAT_R8G8_UNORM: return SDL_GPU_TEXTUREFORMAT_R8G8_UNORM;
    case DXGI_FORMAT_R16_UNORM: return SDL_GPU_TEXTUREFORMAT_R16_UNORM;
    case DXGI_FORMAT_R16_UINT: return SDL_GPU_TEXTUREFORMAT_R16_UINT;
    case DXGI_FORMAT_R32_UINT: return SDL_GPU_TEXTUREFORMAT_R32_UINT;
    case DXGI_FORMAT_R32_FLOAT: return SDL_GPU_TEXTUREFORMAT_R32_FLOAT;
    case DXGI_FORMAT_R32_TYPELESS: return depth ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT : SDL_GPU_TEXTUREFORMAT_R32_FLOAT;
    case DXGI_FORMAT_D32_FLOAT: return SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    case DXGI_FORMAT_R16G16B16A16_FLOAT: return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    case DXGI_FORMAT_R32G32B32A32_FLOAT: return SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
    case DXGI_FORMAT_R10G10B10A2_UNORM: return SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM;
    case DXGI_FORMAT_R16G16_FLOAT: return SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT;
    case DXGI_FORMAT_R32G32_FLOAT: return SDL_GPU_TEXTUREFORMAT_R32G32_FLOAT;
    default: return SDL_GPU_TEXTUREFORMAT_INVALID;
    }
}

UINT FormatBytes(DXGI_FORMAT f)
{
    switch (f)
    {
    case DXGI_FORMAT_R8_UNORM: case DXGI_FORMAT_R8_TYPELESS: case DXGI_FORMAT_R8_UINT: return 1;
    case DXGI_FORMAT_R8G8_UNORM: case DXGI_FORMAT_R16_UNORM: case DXGI_FORMAT_R16_UINT: case DXGI_FORMAT_R16_FLOAT: return 2;
    case DXGI_FORMAT_R16G16B16A16_FLOAT: case DXGI_FORMAT_R32G32_FLOAT: return 8;
    case DXGI_FORMAT_R32G32B32A32_FLOAT: return 16;
    default: return 4;
    }
}

SDL_GPUVertexElementFormat VertexFormat(DXGI_FORMAT f)
{
    switch (f)
    {
    case DXGI_FORMAT_R32G32B32A32_FLOAT: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
    case DXGI_FORMAT_R32G32B32_FLOAT: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    case DXGI_FORMAT_R32G32_FLOAT: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    case DXGI_FORMAT_R32_FLOAT: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT;
    case DXGI_FORMAT_R32_UINT: return SDL_GPU_VERTEXELEMENTFORMAT_UINT;
    case DXGI_FORMAT_R32G32_UINT: return SDL_GPU_VERTEXELEMENTFORMAT_UINT2;
    case DXGI_FORMAT_R32G32B32A32_UINT: return SDL_GPU_VERTEXELEMENTFORMAT_UINT4;
    case DXGI_FORMAT_R8G8B8A8_UNORM: return SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
    case DXGI_FORMAT_R8G8B8A8_UINT: return SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4;
    case DXGI_FORMAT_R16G16_FLOAT: return SDL_GPU_VERTEXELEMENTFORMAT_HALF2;
    case DXGI_FORMAT_R16G16B16A16_FLOAT: return SDL_GPU_VERTEXELEMENTFORMAT_HALF4;
    default: return SDL_GPU_VERTEXELEMENTFORMAT_INVALID;
    }
}

SDL_GPUBlendFactor BlendFactor(D3D12_BLEND b)
{
    switch (b)
    {
    case D3D12_BLEND_ZERO: return SDL_GPU_BLENDFACTOR_ZERO;
    case D3D12_BLEND_ONE: return SDL_GPU_BLENDFACTOR_ONE;
    case D3D12_BLEND_SRC_COLOR: return SDL_GPU_BLENDFACTOR_SRC_COLOR;
    case D3D12_BLEND_INV_SRC_COLOR: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    case D3D12_BLEND_SRC_ALPHA: return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    case D3D12_BLEND_INV_SRC_ALPHA: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    case D3D12_BLEND_DEST_ALPHA: return SDL_GPU_BLENDFACTOR_DST_ALPHA;
    case D3D12_BLEND_INV_DEST_ALPHA: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
    case D3D12_BLEND_DEST_COLOR: return SDL_GPU_BLENDFACTOR_DST_COLOR;
    case D3D12_BLEND_INV_DEST_COLOR: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
    case D3D12_BLEND_SRC_ALPHA_SAT: return SDL_GPU_BLENDFACTOR_SRC_ALPHA_SATURATE;
    case D3D12_BLEND_BLEND_FACTOR: return SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
    case D3D12_BLEND_INV_BLEND_FACTOR: return SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR;
    default: return SDL_GPU_BLENDFACTOR_ONE;
    }
}

SDL_GPUBlendOp BlendOp(D3D12_BLEND_OP o)
{
    switch (o)
    {
    case D3D12_BLEND_OP_SUBTRACT: return SDL_GPU_BLENDOP_SUBTRACT;
    case D3D12_BLEND_OP_REV_SUBTRACT: return SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
    case D3D12_BLEND_OP_MIN: return SDL_GPU_BLENDOP_MIN;
    case D3D12_BLEND_OP_MAX: return SDL_GPU_BLENDOP_MAX;
    default: return SDL_GPU_BLENDOP_ADD;
    }
}

SDL_GPUCompareOp CompareOp(D3D12_COMPARISON_FUNC f) { return f >= 1 && f <= 8 ? SDL_GPUCompareOp(f) : SDL_GPU_COMPAREOP_ALWAYS; }

// ---- resources ----

// The texture last drawn into as each colour target's partner (slot 1 with it as slot 0). A pass opened for a draw that
// writes nothing to slot 1 binds that partner there instead of the draw's own (a sink): the next draw that does write
// it then keeps the pass. Released textures leave the table (ForgetPartner).
struct Partner { SDL_GPUTexture* tex; UINT mip; SDL_GPUTextureFormat fmt; UINT w, h; };
std::mutex g_partnerM;
std::unordered_map<SDL_GPUTexture*, Partner> g_partner;
void ForgetPartner(SDL_GPUTexture* t)
{
    std::lock_guard lock(g_partnerM);
    g_partner.erase(t);
    for (auto it = g_partner.begin(); it != g_partner.end();)
        it = it->second.tex == t ? g_partner.erase(it) : std::next(it);
}

struct Resource;
std::mutex g_resMutex;
std::vector<Resource*> g_byId(1, nullptr); // buffers by id: a buffer's GPU address is id << 40 | offset
std::vector<uint32_t> g_freeIds;
constexpr int kVaShift = 40;

namespace zeroing { void Drop(Resource* r); }
struct Resource final : Com<ID3D12Resource>
{
    D3D12_RESOURCE_DESC desc{};
    D3D12_HEAP_TYPE heap = D3D12_HEAP_TYPE_DEFAULT;
    uint32_t id = 0;
    // buffers
    uint8_t* cpu = nullptr;              // an upload heap's memory (the renderer writes it)
    std::vector<uint8_t> shadow;         // a default-heap buffer's bytes as the CPU knows them (constant views read them)
    bool wantShadow = false;
    SDL_GPUBuffer* buf = nullptr;        // the GPU's copy (an upload heap's too, for vertices and indices)
    SDL_GPUTransferBuffer* down = nullptr; // a readback heap
    int mapped = 0;
    uint8_t* downMap = nullptr;
    // textures
    SDL_GPUTexture* tex = nullptr;
    SDL_GPUTextureFormat fmt = SDL_GPU_TEXTUREFORMAT_INVALID;
    bool external = false; // (a texture SDL owns: not released here)
    bool toZero = false;   // (its first clear is still to come: zeroing)

    HRESULT Map(UINT, const D3D12_RANGE*, void** data) override
    {
        if (heap == D3D12_HEAP_TYPE_UPLOAD && cpu)
            return data ? (*data = cpu, S_OK) : S_OK;
        if (heap == D3D12_HEAP_TYPE_READBACK && down)
        {
            if (!mapped++)
                downMap = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(g_dev, down, false));
            if (!downMap)
                return mapped--, E_FAIL;
            return data ? (*data = downMap, S_OK) : S_OK;
        }
        return E_INVALIDARG;
    }
    void Unmap(UINT, const D3D12_RANGE*) override
    {
        if (heap == D3D12_HEAP_TYPE_READBACK && down && mapped > 0 && !--mapped)
            SDL_UnmapGPUTransferBuffer(g_dev, down), downMap = nullptr;
    }
    D3D12_RESOURCE_DESC GetDesc() override { return desc; }
    D3D12_GPU_VIRTUAL_ADDRESS GetGPUVirtualAddress() override { return D3D12_GPU_VIRTUAL_ADDRESS(id) << kVaShift; }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }
    ~Resource() override
    {
        if (id)
        {
            std::lock_guard lock(g_resMutex);
            g_byId[id] = nullptr;
            g_freeIds.push_back(id);
        }
        if (buf)
            SDL_ReleaseGPUBuffer(g_dev, buf);
        if (down)
        {
            if (mapped)
                SDL_UnmapGPUTransferBuffer(g_dev, down);
            SDL_ReleaseGPUTransferBuffer(g_dev, down);
        }
        if (toZero)
            zeroing::Drop(this);
        if (tex && !external)
            ForgetPartner(tex), SDL_ReleaseGPUTexture(g_dev, tex);
        free(cpu);
    }
    bool IsBuffer() const { return desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER; }
};

// New drawing surfaces wait here for their first clear, and get it together before the next lists run (nothing reads or draws
// them sooner). Each had a command buffer of its own, submitted by itself: a race's first pictures make some 120 at once, and
// that was 12-24 ms of them. GT4_SDL_ZERO_EACH=1: as it was.
namespace zeroing
{
std::mutex g_m;
std::vector<Resource*> g_wait;
void Clear(SDL_GPUCommandBuffer* cb, Resource* r)
{
    const bool depth = (r->desc.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL) != 0;
    const UINT layers = std::max<UINT>(r->desc.DepthOrArraySize, 1), mips = std::max<UINT>(r->desc.MipLevels, 1);
    for (UINT layer = 0; layer < layers; layer++)
        for (UINT mip = 0; mip < mips; mip++)
        {
            SDL_GPUColorTargetInfo ct{};
            SDL_GPUDepthStencilTargetInfo dt{};
            SDL_GPURenderPass* rp = nullptr;
            if (depth)
            {
                // (SDL clears depth targets of mip 0, layer 0 only)
                if (mip || layer)
                    continue;
                dt.texture = r->tex, dt.clear_depth = 0.0f, dt.load_op = SDL_GPU_LOADOP_CLEAR, dt.store_op = SDL_GPU_STOREOP_STORE;
                dt.stencil_load_op = SDL_GPU_LOADOP_CLEAR, dt.stencil_store_op = SDL_GPU_STOREOP_STORE;
                rp = SDL_BeginGPURenderPass(cb, nullptr, 0, &dt);
            }
            else
            {
                ct.texture = r->tex, ct.mip_level = mip, ct.layer_or_depth_plane = layer;
                ct.load_op = SDL_GPU_LOADOP_CLEAR, ct.store_op = SDL_GPU_STOREOP_STORE;
                rp = SDL_BeginGPURenderPass(cb, &ct, 1, nullptr);
            }
            if (rp)
                SDL_EndGPURenderPass(rp);
        }
}
void Add(Resource* r)
{
    static const bool each = getenv("GT4_SDL_ZERO_EACH") != nullptr;
    if (each)
    {
        if (SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g_dev))
            Clear(cb, r), SDL_SubmitGPUCommandBuffer(cb);
        return;
    }
    std::lock_guard lock(g_m);
    r->toZero = true;
    g_wait.push_back(r);
}
void Drop(Resource* r)
{
    std::lock_guard lock(g_m);
    g_wait.erase(std::remove(g_wait.begin(), g_wait.end(), r), g_wait.end());
}
// before any list runs
void Flush()
{
    std::lock_guard lock(g_m);
    if (g_wait.empty())
        return;
    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g_dev);
    if (!cb)
        return; // (they wait for the next)
    for (Resource* r : g_wait)
        Clear(cb, r), r->toZero = false;
    g_wait.clear();
    SDL_SubmitGPUCommandBuffer(cb);
}
}

// the buffer and offset at a GPU address
Resource* AtVa(D3D12_GPU_VIRTUAL_ADDRESS va, uint64_t& off)
{
    const uint32_t id = uint32_t(va >> kVaShift);
    off = va & ((uint64_t(1) << kVaShift) - 1);
    std::lock_guard lock(g_resMutex);
    return id < g_byId.size() ? g_byId[id] : nullptr;
}

// the CPU's copy of a buffer's bytes at an address (constant views), null when there is none
const uint8_t* CpuAt(D3D12_GPU_VIRTUAL_ADDRESS va, size_t bytes)
{
    uint64_t off;
    Resource* r = AtVa(va, off);
    if (!r || off + bytes > r->desc.Width)
        return nullptr;
    if (r->cpu)
        return r->cpu + off;
    if (!r->shadow.empty())
        return r->shadow.data() + off;
    return nullptr;
}

struct Heap final : Com<ID3D12Heap>
{
    D3D12_HEAP_DESC desc{};
    D3D12_HEAP_DESC GetDesc() override { return desc; }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }
};

// ---- descriptors ----

struct View
{
    Resource* res = nullptr; // (not held: D3D12's views do not keep their resource either)
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    UINT mip = 0;
    uint64_t at = 0, bytes = 0; // a buffer's: the part of it the view shows
    UINT layer = 0;     // a depth view's slice of a texture array
    bool array = false; // a shader's view of an array
};

struct DescriptorHeap final : Com<ID3D12DescriptorHeap>
{
    D3D12_DESCRIPTOR_HEAP_DESC desc{};
    std::vector<View> views;
    D3D12_DESCRIPTOR_HEAP_DESC GetDesc() override { return desc; }
    D3D12_CPU_DESCRIPTOR_HANDLE GetCPUDescriptorHandleForHeapStart() override { return { SIZE_T(views.data()) }; }
    D3D12_GPU_DESCRIPTOR_HANDLE GetGPUDescriptorHandleForHeapStart() override { return { UINT64(views.data()) }; }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }
};
View* ViewAt(SIZE_T ptr) { return reinterpret_cast<View*>(ptr); }
// A target's view as it is now, for a list's command: D3D12 reads these descriptors as the command is recorded, and the
// renderer makes a target that grows anew in the same slot at once. Read at the replay, what was drawn before the target
// grew went into the grown one, then under the copy of the old one, empty (the camera cut at a race's start: the old
// picture's green lost in its top lines, a pink picture). The same view is the same address, so the replay can compare them.
SIZE_T ViewNow(SIZE_T ptr)
{
    if (!ptr)
        return 0;
    const View v = *ViewAt(ptr);
    static std::mutex m;
    static std::map<std::tuple<Resource*, int, UINT, uint64_t, uint64_t, UINT>, View> kept; // (a map's nodes stay where they are)
    std::lock_guard lock(m);
    return SIZE_T(&kept.try_emplace({ v.res, int(v.format), v.mip, v.at, v.bytes, v.layer }, v).first->second);
}

// ---- root signatures (the blob D3D12SerializeRootSignature makes is the description itself) ----

struct RootParam
{
    D3D12_ROOT_PARAMETER_TYPE type;
    UINT reg;        // b or t register (a table: its first range's)
    D3D12_SHADER_VISIBILITY vis;
    struct Range { UINT reg, count, at; } ranges[4]; // a table's shader resource views: t registers, and where in the table they are
    UINT nRanges;
};
struct RootSig final : Com<ID3D12RootSignature>
{
    std::vector<RootParam> params;
    SDL_GPUSampler* samplers[16]{}; // static samplers by register
    ~RootSig() override
    {
        for (SDL_GPUSampler* s : samplers)
            if (s)
                SDL_ReleaseGPUSampler(g_dev, s);
    }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }
};

struct SerialParam { uint32_t type, reg, vis; RootParam::Range ranges[4]; uint32_t nRanges; };
struct SerialSampler { D3D12_STATIC_SAMPLER_DESC d; };

SDL_GPUSampler* MakeSampler(const D3D12_STATIC_SAMPLER_DESC& d)
{
    SDL_GPUSamplerCreateInfo si{};
    const unsigned f = unsigned(d.Filter);
    const bool aniso = d.Filter == D3D12_FILTER_ANISOTROPIC;
    si.min_filter = aniso || (f & 0x10) ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
    si.mag_filter = aniso || (f & 0x4) ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
    si.mipmap_mode = aniso || (f & 0x1) ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    const auto mode = [](D3D12_TEXTURE_ADDRESS_MODE m) {
        return m == D3D12_TEXTURE_ADDRESS_MODE_WRAP ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT
             : m == D3D12_TEXTURE_ADDRESS_MODE_MIRROR ? SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    };
    si.address_mode_u = mode(d.AddressU), si.address_mode_v = mode(d.AddressV), si.address_mode_w = mode(d.AddressW);
    si.mip_lod_bias = d.MipLODBias;
    si.enable_anisotropy = aniso && d.MaxAnisotropy > 1;
    si.max_anisotropy = float(std::max<UINT>(d.MaxAnisotropy, 1));
    si.min_lod = d.MinLOD;
    si.max_lod = std::min(d.MaxLOD, 1000.0f);
    si.enable_compare = (f & 0x180) == 0x80; // (D3D12_FILTER_COMPARISON_...)
    if (si.enable_compare)
        si.compare_op = CompareOp(d.ComparisonFunc);
    return SDL_CreateGPUSampler(g_dev, &si);
}

// ---- shaders ----

// a compiled shader (D3DCompile's blob): this header, the entry point's name, then the Metal source
struct ShaderHeader
{
    char magic[4];            // "GMSL"
    uint32_t stage;           // 0 vertex, 1 fragment
    uint32_t samplers;        // sampler slots (texture and sampler n in slot n)
    uint32_t nUniform, uniformReg[4], uniformSize[4]; // uniform slots: their b registers, their sizes
    uint32_t nStorage, storageReg[8];                 // storage buffer slots: their t registers
    uint32_t texReg[16];      // the sampler slots' t registers (n in slot n, unless a register is past the 16th)
    uint64_t what;            // the source's name, the entry, the target and the macros: the same shader after an edit too (ahead)
    uint32_t entryLen, srcLen;
    uint32_t fetchLen[2]; // after the source: the same shader reading render target 0 / 1 where it draws for dstc (DSTC_FETCH), or none
};

struct Shader
{
    ShaderHeader h{};
    SDL_GPUShader* gpu = nullptr;
    std::string entry, fetchSrc[2]; // (the DSTC_FETCH variants' Metal source, built when first wanted)
    SDL_GPUShader* fetch[2]{};
    bool fetchTried[2]{};
    std::mutex fetchMutex;
    SDL_GPUShader* Fetch(int k);
};

// GT4_SDL_COLD=word (tests): every Metal entry point gets the word on its name, so macOS's own shader cache has none of
// them, as on a Mac that never ran the game (a new word each run)
void Cold(std::string& src, std::string& entry)
{
    static const char* word = getenv("GT4_SDL_COLD");
    if (!word || !*word)
        return;
    const auto part = [](char c) { return isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    for (size_t at = 0; (at = src.find(entry, at)) != std::string::npos;)
    {
        const size_t end = at + entry.size();
        if ((at && part(src[at - 1])) || (end < src.size() && part(src[end])))
            at = end;
        else
            src.insert(end, word), at = end + strlen(word);
    }
    entry += word;
}

std::mutex g_shaderMutex;
std::unordered_map<uint64_t, std::shared_ptr<Shader>> g_shaders; // by the blob's hash

uint64_t Hash(const void* p, size_t n)
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (size_t i = 0; i < n; i++)
        h = (h ^ static_cast<const uint8_t*>(p)[i]) * 0x100000001B3ull;
    return h;
}
// (SDL has Metal's own message in its log only: the text is left beside the program, for a compiler to be asked)
void Failed(const std::string& name, const std::string& text)
{
    Log("d3d12 on sdl: shader %s did not build: %s (its text: failed_%s.metal)", name.c_str(), SDL_GetError(), name.c_str());
    if (FILE* t = fopen(("failed_" + name + ".metal").c_str(), "wb"))
        fwrite(text.data(), 1, text.size(), t), fclose(t);
}


std::shared_ptr<Shader> ShaderFor(const D3D12_SHADER_BYTECODE& code)
{
    if (!code.pShaderBytecode || code.BytecodeLength < sizeof(ShaderHeader))
        return nullptr;
    const uint64_t key = Hash(code.pShaderBytecode, code.BytecodeLength);
    {
        std::lock_guard lock(g_shaderMutex);
        if (auto i = g_shaders.find(key); i != g_shaders.end())
            return i->second;
    }
    auto s = std::make_shared<Shader>();
    memcpy(&s->h, code.pShaderBytecode, sizeof s->h);
    if (memcmp(s->h.magic, "GMS5", 4) || sizeof s->h + s->h.entryLen + s->h.srcLen + s->h.fetchLen[0] + s->h.fetchLen[1] > code.BytecodeLength)
        return Warn("a shader that is not one of D3DCompile's"), nullptr;
    const char* entry = static_cast<const char*>(code.pShaderBytecode) + sizeof s->h;
    std::string name(entry, s->h.entryLen), text(entry + s->h.entryLen, s->h.srcLen);
    s->entry = name;
    {
        const char* f = entry + s->h.entryLen + s->h.srcLen;
        for (int k = 0; k < 2; f += s->h.fetchLen[k], k++)
            s->fetchSrc[k].assign(f, s->h.fetchLen[k]);
    }
    Cold(text, name);
    SDL_GPUShaderCreateInfo ci{};
    ci.code = reinterpret_cast<const Uint8*>(text.data());
    ci.code_size = text.size();
    ci.entrypoint = name.c_str();
    ci.format = SDL_GPU_SHADERFORMAT_MSL;
    ci.stage = s->h.stage ? SDL_GPU_SHADERSTAGE_FRAGMENT : SDL_GPU_SHADERSTAGE_VERTEX;
    ci.num_samplers = s->h.samplers;
    ci.num_storage_buffers = s->h.nStorage;
    ci.num_uniform_buffers = s->h.nUniform;
    const uint64_t t0 = perf::On() ? perf::Now() : 0;
    s->gpu = SDL_CreateGPUShader(g_dev, &ci);
    if (t0)
    {
        const uint64_t d = perf::Now() - t0;
        perf::C().shaders++, perf::C().shaderNs += d;
        if (d > 5000000ull)
            Log("sdl perf: shader %s took %.1f ms to build", name.c_str(), double(d) / 1e6);
    }
    if (!s->gpu)
    {
        Failed(name, text);
        return nullptr;
    }
    std::lock_guard lock(g_shaderMutex);
    return g_shaders.emplace(key, s).first->second;
}

SDL_GPUShader* Shader::Fetch(int k)
{
    std::lock_guard lock(fetchMutex); // (its own: one being built held up every other shader's lookup)
    if (fetchTried[k])
        return fetch[k];
    fetchTried[k] = true;
    if (fetchSrc[k].empty())
        return nullptr;
    std::string name = entry;
    Cold(fetchSrc[k], name);
    SDL_GPUShaderCreateInfo ci{};
    ci.code = reinterpret_cast<const Uint8*>(fetchSrc[k].data());
    ci.code_size = fetchSrc[k].size();
    ci.entrypoint = name.c_str();
    ci.format = SDL_GPU_SHADERFORMAT_MSL;
    ci.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    ci.num_samplers = h.samplers, ci.num_storage_buffers = h.nStorage, ci.num_uniform_buffers = h.nUniform;
    fetch[k] = SDL_CreateGPUShader(g_dev, &ci);
    if (!fetch[k])
        Failed(entry + "_target" + std::to_string(k), fetchSrc[k]);
    return fetch[k];
}

// ---- pipelines ----

struct PipelineKey
{
    uint32_t strides[2];
    SDL_GPUPrimitiveType prim;
    uint32_t colors;
    SDL_GPUTextureFormat color[4];
    SDL_GPUTextureFormat depth;
    uint32_t fetch; // 0, or 1 + the render target the pixel shader reads where it draws (Shader::Fetch)
    bool operator==(const PipelineKey& o) const { return !memcmp(this, &o, sizeof *this); }
};

// Pipelines ahead of the draws that want them. D3D12 makes a pipeline whole when the renderer asks; Metal's also depends on
// the targets' formats and more (PipelineKey), known only at the draw, so each was compiled there: tens of ms on a Mac that
// has not run the game (macOS keeps its own cache of them, but not for ever). So each one drawn with is written down, by
// what its shaders and states are, in gt4_pipelines.cache beside the game, and the next start makes them all behind the
// precompile screen; pipeline_seed.inl has those of our test runs, for the first start (tools/macos/pipeline_seed.py).
// GT4_SDL_AHEAD=0: none ahead (A/B).
struct Pso;
namespace ahead
{
struct Record { uint64_t id; PipelineKey key; };
static_assert(sizeof(PipelineKey) == 40 && sizeof(Record) == 48);
constexpr uint64_t kClear = 1, kLayoutClear = 2; // (ids of the clears' pipelines; else a Pso's)
constexpr uint32_t kMagic = 0x31504C47, kEnums = SDL_MAJOR_VERSION; // 'GLP1'
const Record kSeed[] = {
#include "pipeline_seed.inl"
    {} };
std::mutex m;
std::condition_variable wake;
std::unordered_map<uint64_t, std::vector<PipelineKey>> known;
bool dirty = false;
uint64_t newAt = 0;                               // SDL_GetTicksNS of the last one written down
std::deque<std::pair<Pso*, Record>> jobs;         // to make (the Pso held for it)
std::atomic<int> left{ 0 };
std::atomic<unsigned> made{ 0 }, late{ 0 };       // ahead; and by a draw
std::atomic<uint64_t> lateNs{ 0 };

bool On()
{
    static const bool on = !getenv("GT4_SDL_AHEAD") || atoi(getenv("GT4_SDL_AHEAD")) != 0;
    return on;
}
std::string Path()
{
    if (const char* e = getenv("GT4_PIPELINE_CACHE_FILE"))
        return e;
    const char* base = SDL_GetBasePath();
    return std::string(base ? base : "./") + "gt4_pipelines.cache";
}
bool Add(const Record& r) // (m held)
{
    auto& v = known[r.id];
    for (const PipelineKey& k : v)
        if (k == r.key)
            return false;
    v.push_back(r.key);
    return true;
}
// one a draw had to make (ns: how long it waited)
void Drawn(const Record& r, uint64_t ns)
{
    late++, lateNs += ns;
    std::lock_guard lock(m);
    if (Add(r))
        dirty = true, newAt = SDL_GetTicksNS();
}
void Start(); // the list, the threads, the clears
void Queue(Pso* p);
void Save(bool now);
}

struct Pso final : Com<ID3D12PipelineState>
{
    uint64_t id = 0; // what it is: its shaders and states, the same in the next run (ahead)
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};
    std::vector<D3D12_INPUT_ELEMENT_DESC> layout;
    std::shared_ptr<Shader> vs, ps;
    std::mutex m;
    std::condition_variable built;
    struct Made { PipelineKey first; SDL_GPUGraphicsPipeline* second; bool building; };
    std::deque<Made> made;
    void Name()
    {
        const auto add = [&](uint64_t v) { id = (id ^ v) * 0x100000001B3ull, id ^= id >> 29; };
        const auto addF = [&](float f) { uint32_t u; memcpy(&u, &f, 4), add(u); };
        id = 0xCBF29CE484222325ull;
        add(vs ? vs->h.what : 0), add(ps ? ps->h.what : 0), add(desc.NumRenderTargets), add(desc.BlendState.IndependentBlendEnable != 0);
        for (UINT i = 0; i < (desc.BlendState.IndependentBlendEnable ? std::min<UINT>(desc.NumRenderTargets, 8) : 1u); i++)
        {
            const D3D12_RENDER_TARGET_BLEND_DESC& b = desc.BlendState.RenderTarget[i];
            add(b.BlendEnable != 0), add(b.SrcBlend), add(b.DestBlend), add(b.BlendOp), add(b.SrcBlendAlpha), add(b.DestBlendAlpha), add(b.BlendOpAlpha), add(b.RenderTargetWriteMask);
        }
        const D3D12_RASTERIZER_DESC& r = desc.RasterizerState;
        add(r.FillMode), add(r.CullMode), add(r.FrontCounterClockwise != 0), add(r.DepthClipEnable != 0), add(uint32_t(r.DepthBias)), addF(r.SlopeScaledDepthBias), addF(r.DepthBiasClamp);
        const D3D12_DEPTH_STENCIL_DESC& d = desc.DepthStencilState;
        add(d.DepthEnable != 0), add(d.DepthWriteMask), add(d.DepthFunc);
        for (const D3D12_INPUT_ELEMENT_DESC& e : layout)
            add(e.Format), add(e.InputSlot), add(e.AlignedByteOffset);
        id |= 1ull << 63; // (never a clear's)
    }
    ~Pso() override
    {
        for (const Made& x : made)
            if (x.second)
                SDL_ReleaseGPUGraphicsPipeline(g_dev, x.second);
    }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }

    // (the lock is not held while one is built: a draw with another variant does not wait for it)
    SDL_GPUGraphicsPipeline* For(const PipelineKey& k, bool early = false)
    {
        Made* slot = nullptr; // (a deque: it stays where it is)
        {
            std::unique_lock lock(m);
            for (Made& x : made)
                if (x.first == k)
                {
                    if (early || !x.building)
                        return x.second;
                    const uint64_t t0 = SDL_GetTicksNS();
                    built.wait(lock, [&] { return !x.building; });
                    ahead::Drawn({ id, k }, SDL_GetTicksNS() - t0);
                    return x.second;
                }
            made.push_back({ k, nullptr, true });
            slot = &made.back();
        }
        const uint64_t t0 = SDL_GetTicksNS();
        SDL_GPUGraphicsPipeline* p = Build(k);
        {
            std::lock_guard lock(m);
            slot->second = p, slot->building = false;
        }
        built.notify_all();
        if (early)
            ahead::made++;
        else
            ahead::Drawn({ id, k }, SDL_GetTicksNS() - t0);
        return p;
    }
    SDL_GPUGraphicsPipeline* Build(const PipelineKey& k)
    {
        SDL_GPUShader* NothingPs();
        SDL_GPUGraphicsPipelineCreateInfo ci{};
        ci.vertex_shader = vs ? vs->gpu : nullptr;
        // (no pixel shader, a depths-only pass: SDL wants one, so one that writes nothing)
        ci.fragment_shader = ps ? (k.fetch ? ps->Fetch(int(k.fetch) - 1) : ps->gpu) : NothingPs();
        if (!ci.vertex_shader || !ci.fragment_shader)
            return nullptr;
        SDL_GPUVertexBufferDescription vb[2]{};
        SDL_GPUVertexAttribute at[16]{};
        UINT nAt = 0, slots = 0, next[2]{};
        for (size_t i = 0; i < layout.size() && nAt < 16; i++)
        {
            const D3D12_INPUT_ELEMENT_DESC& e = layout[i];
            const UINT slot = std::min<UINT>(e.InputSlot, 1);
            at[nAt].location = UINT(i);
            at[nAt].buffer_slot = slot;
            at[nAt].format = VertexFormat(e.Format);
            at[nAt].offset = e.AlignedByteOffset == 0xFFFFFFFFu ? next[slot] : e.AlignedByteOffset;
            next[slot] = at[nAt].offset + FormatBytes(e.Format);
            slots = std::max(slots, slot + 1);
            nAt++;
        }
        for (UINT s = 0; s < slots; s++)
            vb[s].slot = s, vb[s].pitch = k.strides[s] ? k.strides[s] : next[s], vb[s].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        ci.vertex_input_state.vertex_buffer_descriptions = vb;
        ci.vertex_input_state.num_vertex_buffers = slots;
        ci.vertex_input_state.vertex_attributes = at;
        ci.vertex_input_state.num_vertex_attributes = nAt;
        ci.primitive_type = k.prim;
        const D3D12_RASTERIZER_DESC& r = desc.RasterizerState;
        ci.rasterizer_state.fill_mode = r.FillMode == D3D12_FILL_MODE_WIREFRAME ? SDL_GPU_FILLMODE_LINE : SDL_GPU_FILLMODE_FILL;
        ci.rasterizer_state.cull_mode = r.CullMode == D3D12_CULL_MODE_FRONT ? SDL_GPU_CULLMODE_FRONT : r.CullMode == D3D12_CULL_MODE_BACK ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
        ci.rasterizer_state.front_face = r.FrontCounterClockwise ? SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE : SDL_GPU_FRONTFACE_CLOCKWISE;
        ci.rasterizer_state.enable_depth_clip = r.DepthClipEnable;
        if (r.DepthBias || r.SlopeScaledDepthBias != 0.0f)
        {
            ci.rasterizer_state.enable_depth_bias = true;
            ci.rasterizer_state.depth_bias_constant_factor = float(r.DepthBias);
            ci.rasterizer_state.depth_bias_slope_factor = r.SlopeScaledDepthBias;
            ci.rasterizer_state.depth_bias_clamp = r.DepthBiasClamp;
        }
        ci.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
        const D3D12_DEPTH_STENCIL_DESC& d = desc.DepthStencilState;
        if (k.depth != SDL_GPU_TEXTUREFORMAT_INVALID)
        {
            ci.depth_stencil_state.enable_depth_test = d.DepthEnable;
            ci.depth_stencil_state.enable_depth_write = d.DepthEnable && d.DepthWriteMask == D3D12_DEPTH_WRITE_MASK_ALL;
            ci.depth_stencil_state.compare_op = d.DepthEnable ? CompareOp(d.DepthFunc) : SDL_GPU_COMPAREOP_ALWAYS;
            static const bool noDepth = getenv("GT4_SDL_NODEPTH") != nullptr; // (a debugging aid: no depth test or write)
            if (noDepth)
                ci.depth_stencil_state.enable_depth_test = ci.depth_stencil_state.enable_depth_write = false;
        }
        SDL_GPUColorTargetDescription ct[4]{};
        for (UINT i = 0; i < k.colors; i++)
        {
            const D3D12_RENDER_TARGET_BLEND_DESC& b = desc.BlendState.RenderTarget[desc.BlendState.IndependentBlendEnable ? i : 0];
            ct[i].format = k.color[i];
            ct[i].blend_state.enable_blend = b.BlendEnable;
            ct[i].blend_state.src_color_blendfactor = BlendFactor(b.SrcBlend);
            ct[i].blend_state.dst_color_blendfactor = BlendFactor(b.DestBlend);
            ct[i].blend_state.color_blend_op = BlendOp(b.BlendOp);
            ct[i].blend_state.src_alpha_blendfactor = BlendFactor(b.SrcBlendAlpha);
            ct[i].blend_state.dst_alpha_blendfactor = BlendFactor(b.DestBlendAlpha);
            ct[i].blend_state.alpha_blend_op = BlendOp(b.BlendOpAlpha);
            // (a target the description has none for gets nothing written)
            ct[i].blend_state.color_write_mask = i < desc.NumRenderTargets ? SDL_GPUColorComponentFlags(b.RenderTargetWriteMask & 15) : 0;
            ct[i].blend_state.enable_color_write_mask = true;
        }
        ci.target_info.color_target_descriptions = ct;
        ci.target_info.num_color_targets = k.colors;
        ci.target_info.has_depth_stencil_target = k.depth != SDL_GPU_TEXTUREFORMAT_INVALID;
        ci.target_info.depth_stencil_format = k.depth;
        const uint64_t t0 = perf::On() ? perf::Now() : 0;
        SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(g_dev, &ci);
        if (t0)
        {
            const uint64_t d = perf::Now() - t0;
            perf::C().pipes++, perf::C().pipeNs += d;
        }
        if (!p)
            Log("d3d12 on sdl: a pipeline did not build: %s", SDL_GetError());
        return p;
    }
};

struct CommandSignature final : Com<ID3D12CommandSignature>
{
    D3D12_COMMAND_SIGNATURE_DESC desc{};
    std::vector<D3D12_INDIRECT_ARGUMENT_DESC> args;
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }
};

// ---- fences ----

struct Submitted
{
    SDL_GPUFence* fence = nullptr;
    ~Submitted()
    {
        if (fence)
            SDL_ReleaseGPUFence(g_dev, fence);
    }
};
std::shared_ptr<Submitted> g_lastSubmit; // the last command buffer sent
uint64_t g_presentsMade = 0; // (PresentsMade)
// GT4_FRAMELOG: which of the window's own pictures each present became (ShownAs): the present thread leaves out the ones a
// newer one overtook. -2: not sent yet, -1: left out.
std::atomic<int64_t> g_shownAs[1024];
std::atomic<int64_t> g_windowPictures{ 0 };
void NoteSent(uint64_t present, bool shown) { g_shownAs[present & 1023].store(shown ? g_windowPictures.fetch_add(1) : -1, std::memory_order_release); }
SDL_GPUTransferBuffer* g_stageBuf = nullptr; // the lists' uploads (Replayer::Stage)
uint64_t g_stageCap = 0;

struct Fence final : Com<ID3D12Fence>
{
    std::mutex m;
    UINT64 done = 0;
    std::deque<std::pair<UINT64, std::shared_ptr<Submitted>>> pending;
    // Retires the submits that are done (wait: and waits for those up to upTo). Waits without the lock: the thread that waits
    // for each picture (sdl_presenter.cpp GpuThread) held it for as long as the GPU drew, and the drawing thread and the
    // game's, asking only whether one was done, stood still until it was (GT4_SDL_FENCE_HOLD=1: as it was, a test).
    void Poll(bool wait, UINT64 upTo)
    {
        static const bool hold = getenv("GT4_SDL_FENCE_HOLD") && atoi(getenv("GT4_SDL_FENCE_HOLD")) != 0;
        std::unique_lock lock(m);
        while (!pending.empty())
        {
            const auto [v, s] = pending.front();
            if (s && s->fence && !SDL_QueryGPUFence(g_dev, s->fence))
            {
                if (!wait || v > upTo)
                    return;
                SDL_GPUFence* f = s->fence;
                perf::Timer t(perf::C().fenceWaitNs);
                if (hold)
                    SDL_WaitForGPUFences(g_dev, true, &f, 1);
                else
                {
                    lock.unlock();
                    SDL_WaitForGPUFences(g_dev, true, &f, 1);
                    lock.lock();
                    continue; // (another thread may have retired it meanwhile)
                }
            }
            done = std::max(done, v);
            pending.pop_front();
        }
    }
    UINT64 GetCompletedValue() override
    {
        Poll(false, 0);
        std::lock_guard lock(m);
        return done;
    }
    HRESULT SetEventOnCompletion(UINT64 value, HANDLE event) override
    {
        Poll(true, value);
        if (event)
            SetEvent(event);
        return S_OK;
    }
    HRESULT Signal(UINT64 value) override
    {
        std::lock_guard lock(m);
        done = std::max(done, value);
        return S_OK;
    }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }
};

struct Allocator final : Com<ID3D12CommandAllocator>
{
    HRESULT Reset() override { return S_OK; }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }
};

// ---- command lists: recorded, replayed by ExecuteCommandLists ----

enum class Op : uint8_t
{
    Draw, DrawIndexed, CopyBuffer, CopyTexture, CopyResource, Topology, Viewport, Scissor, BlendFactor, Pso, Root, Table,
    Cbv, Srv, Constants, Ib, Vb, Targets, ClearColor, ClearDepth, Indirect, Resolve
};

struct Cmd
{
    Op op;
    union
    {
        struct { UINT count, instances, first, firstInstance; INT base; } draw;
        struct { Resource *dst, *src; UINT64 dstOff, srcOff, bytes; } copyBuf;
        struct { UINT x, y, z; D3D12_TEXTURE_COPY_LOCATION dst, src; D3D12_BOX box; bool hasBox; } copyTex;
        struct { Resource *dst, *src; } copyRes;
        D3D12_PRIMITIVE_TOPOLOGY topology;
        D3D12_VIEWPORT viewport;
        D3D12_RECT scissor;
        float blend[4];
        Pso* pso;
        RootSig* root;
        struct { UINT param; UINT64 at; } bind; // a table's descriptor, a CBV's or SRV's address
        struct { UINT param, n, offset, at; } constants; // (at: index into the list's words)
        D3D12_INDEX_BUFFER_VIEW ib;
        struct { UINT slot; D3D12_VERTEX_BUFFER_VIEW view; } vb;
        struct { UINT n; SIZE_T rtv[4]; SIZE_T dsv; } targets;
        struct { SIZE_T view; float color[4]; float depth; UINT rects, at; } clear; // (at: index into the list's rects)
        struct { CommandSignature* sig; UINT most; Resource *args, *count; UINT64 argsOff, countOff; } indirect;
        struct { Resource *dst, *src; } resolve;
    };
};

struct CommandList;
void Replay(CommandList& l);

struct CommandList final : Com<ID3D12GraphicsCommandList>
{
    std::vector<Cmd> cmds;
    std::vector<D3D12_RECT> rects;
    std::vector<uint32_t> words;
    bool open = true;
    Cmd& Add(Op op)
    {
        perf::FirstCmd();
        cmds.emplace_back();
        Cmd& c = cmds.back();
        memset(&c, 0, sizeof c);
        c.op = op;
        return c;
    }
    unsigned abPicture = 0; // (ab_test.h: the picture it was recorded for)
    HRESULT Close() override { return abPicture = host::ab::picture, open = false, S_OK; }
    HRESULT Reset(ID3D12CommandAllocator*, ID3D12PipelineState* pso) override
    {
        cmds.clear(), rects.clear(), words.clear(), open = true;
        if (pso)
            SetPipelineState(pso);
        return S_OK;
    }
    void DrawInstanced(UINT vertices, UINT instances, UINT first, UINT firstInstance) override
    {
        Cmd& c = Add(Op::Draw);
        c.draw = { vertices, instances, first, firstInstance, 0 };
    }
    void DrawIndexedInstanced(UINT indices, UINT instances, UINT first, INT base, UINT firstInstance) override
    {
        Cmd& c = Add(Op::DrawIndexed);
        c.draw = { indices, instances, first, firstInstance, base };
    }
    void CopyBufferRegion(ID3D12Resource* dst, UINT64 dstOff, ID3D12Resource* src, UINT64 srcOff, UINT64 bytes) override
    {
        Cmd& c = Add(Op::CopyBuffer);
        c.copyBuf = { static_cast<Resource*>(dst), static_cast<Resource*>(src), dstOff, srcOff, bytes };
    }
    void CopyTextureRegion(const D3D12_TEXTURE_COPY_LOCATION* dst, UINT x, UINT y, UINT z, const D3D12_TEXTURE_COPY_LOCATION* src, const D3D12_BOX* box) override
    {
        Cmd& c = Add(Op::CopyTexture);
        c.copyTex.x = x, c.copyTex.y = y, c.copyTex.z = z, c.copyTex.dst = *dst, c.copyTex.src = *src;
        if (box)
            c.copyTex.box = *box, c.copyTex.hasBox = true;
    }
    void CopyResource(ID3D12Resource* dst, ID3D12Resource* src) override
    {
        Cmd& c = Add(Op::CopyResource);
        c.copyRes = { static_cast<Resource*>(dst), static_cast<Resource*>(src) };
    }
    void ResolveSubresource(ID3D12Resource* dst, UINT, ID3D12Resource* src, UINT, DXGI_FORMAT) override
    {
        Cmd& c = Add(Op::Resolve);
        c.resolve = { static_cast<Resource*>(dst), static_cast<Resource*>(src) };
    }
    void IASetPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY t) override { Add(Op::Topology).topology = t; }
    void RSSetViewports(UINT n, const D3D12_VIEWPORT* v) override
    {
        if (n)
            Add(Op::Viewport).viewport = v[0];
    }
    void RSSetScissorRects(UINT n, const D3D12_RECT* r) override
    {
        if (n)
            Add(Op::Scissor).scissor = r[0];
    }
    void OMSetBlendFactor(const FLOAT f[4]) override
    {
        Cmd& c = Add(Op::BlendFactor);
        for (int i = 0; i < 4; i++)
            c.blend[i] = f ? f[i] : 1.0f;
    }
    void SetPipelineState(ID3D12PipelineState* p) override { Add(Op::Pso).pso = static_cast<Pso*>(p); }
    void ResourceBarrier(UINT, const D3D12_RESOURCE_BARRIER*) override {}
    void SetDescriptorHeaps(UINT, ID3D12DescriptorHeap* const*) override {}
    void SetGraphicsRootSignature(ID3D12RootSignature* r) override { Add(Op::Root).root = static_cast<RootSig*>(r); }
    void SetGraphicsRootDescriptorTable(UINT param, D3D12_GPU_DESCRIPTOR_HANDLE t) override { Add(Op::Table).bind = { param, t.ptr }; }
    void SetGraphicsRoot32BitConstants(UINT param, UINT n, const void* data, UINT offset) override
    {
        Cmd& c = Add(Op::Constants);
        c.constants = { param, n, offset, UINT(words.size()) };
        words.insert(words.end(), static_cast<const uint32_t*>(data), static_cast<const uint32_t*>(data) + n);
    }
    void SetGraphicsRootConstantBufferView(UINT param, D3D12_GPU_VIRTUAL_ADDRESS va) override { Add(Op::Cbv).bind = { param, va }; }
    void SetGraphicsRootShaderResourceView(UINT param, D3D12_GPU_VIRTUAL_ADDRESS va) override { Add(Op::Srv).bind = { param, va }; }
    void IASetIndexBuffer(const D3D12_INDEX_BUFFER_VIEW* v) override
    {
        Cmd& c = Add(Op::Ib);
        if (v)
            c.ib = *v;
    }
    void IASetVertexBuffers(UINT first, UINT n, const D3D12_VERTEX_BUFFER_VIEW* v) override
    {
        for (UINT i = 0; i < n; i++)
        {
            Cmd& c = Add(Op::Vb);
            c.vb.slot = first + i;
            if (v)
                c.vb.view = v[i];
        }
    }
    void OMSetRenderTargets(UINT n, const D3D12_CPU_DESCRIPTOR_HANDLE* rtvs, BOOL single, const D3D12_CPU_DESCRIPTOR_HANDLE* dsv) override
    {
        Cmd& c = Add(Op::Targets);
        c.targets.n = std::min<UINT>(n, 4);
        for (UINT i = 0; i < c.targets.n; i++)
            c.targets.rtv[i] = ViewNow(single ? rtvs[0].ptr + i * sizeof(View) : rtvs[i].ptr);
        c.targets.dsv = dsv ? ViewNow(dsv->ptr) : 0;
    }
    void ClearDepthStencilView(D3D12_CPU_DESCRIPTOR_HANDLE dsv, D3D12_CLEAR_FLAGS flags, FLOAT depth, UINT8, UINT n, const D3D12_RECT* r) override
    {
        if (!(flags & D3D12_CLEAR_FLAG_DEPTH))
            return;
        Cmd& c = Add(Op::ClearDepth);
        c.clear.view = ViewNow(dsv.ptr), c.clear.depth = depth, c.clear.rects = n, c.clear.at = UINT(rects.size());
        rects.insert(rects.end(), r, r + n);
    }
    void ClearRenderTargetView(D3D12_CPU_DESCRIPTOR_HANDLE rtv, const FLOAT color[4], UINT n, const D3D12_RECT* r) override
    {
        Cmd& c = Add(Op::ClearColor);
        c.clear.view = ViewNow(rtv.ptr), c.clear.rects = n, c.clear.at = UINT(rects.size());
        memcpy(c.clear.color, color, 16);
        rects.insert(rects.end(), r, r + n);
    }
    void DiscardResource(ID3D12Resource*, const D3D12_DISCARD_REGION*) override {}
    void ExecuteIndirect(ID3D12CommandSignature* sig, UINT most, ID3D12Resource* args, UINT64 argsOff, ID3D12Resource* count, UINT64 countOff) override
    {
        Cmd& c = Add(Op::Indirect);
        c.indirect = { static_cast<CommandSignature*>(sig), most, static_cast<Resource*>(args), static_cast<Resource*>(count), argsOff, countOff };
    }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }
};

// ---- replay ----

// the white texture a slot with no view samples (D3D12 would read zeros; the renderer always binds what it reads)
SDL_GPUTexture* g_blank = nullptr;
SDL_GPUTexture* g_blankArray = nullptr; // (for a shader that reads an array: four layers)
SDL_GPUSampler* g_pointSampler = nullptr;
SDL_GPUGraphicsPipeline* g_clearPipes[2][64]{}; // rect clears: [depth?][format]
SDL_GPUShader *g_clearVs = nullptr, *g_clearPs = nullptr, *g_clearDepthPs = nullptr;

const char* const kClearMsl = R"(#include <metal_stdlib>
using namespace metal;
struct VOut { float4 p [[position]]; };
vertex VOut clearvs(uint id [[vertex_id]]) { VOut o; float2 u = float2((id << 1) & 2, id & 2); o.p = float4(u * float2(2, -2) + float2(-1, 1), 0, 1); return o; }
struct C { float4 c; };
fragment float4 clearps(VOut i [[stage_in]], constant C& k [[buffer(0)]]) { return k.c; }
struct C4 { float4 a [[color(0)]]; float4 b [[color(1)]]; float4 c [[color(2)]]; float4 d [[color(3)]]; };
fragment C4 clearps4(VOut i [[stage_in]], constant C& k [[buffer(0)]]) { C4 o; o.a = o.b = o.c = o.d = k.c; return o; }
struct D { float d [[depth(any)]]; };
fragment D cleardepthps(VOut i [[stage_in]], constant C& k [[buffer(0)]]) { D o; o.d = k.c.x; return o; }
fragment void nothingps() {}
)";

SDL_GPUShader* MakeMsl(const char* entry, bool fragment, UINT uniforms)
{
    std::string text = kClearMsl, name = entry;
    Cold(text, name);
    SDL_GPUShaderCreateInfo ci{};
    ci.code = reinterpret_cast<const Uint8*>(text.data());
    ci.code_size = text.size();
    ci.entrypoint = name.c_str();
    ci.format = SDL_GPU_SHADERFORMAT_MSL;
    ci.stage = fragment ? SDL_GPU_SHADERSTAGE_FRAGMENT : SDL_GPU_SHADERSTAGE_VERTEX;
    ci.num_uniform_buffers = uniforms;
    return SDL_CreateGPUShader(g_dev, &ci);
}

SDL_GPUShader* NothingPs()
{
    static SDL_GPUShader* s = MakeMsl("nothingps", true, 0);
    return s;
}

std::recursive_mutex g_clearMutex; // (made ahead on threads, and by the draws)
struct ClearTimer
{
    ahead::Record r;
    bool early;
    uint64_t t0 = SDL_GetTicksNS();
    ~ClearTimer() { early ? void(ahead::made++) : ahead::Drawn(r, SDL_GetTicksNS() - t0); }
};
SDL_GPUGraphicsPipeline* ClearPipe(SDL_GPUTextureFormat f, bool depth, bool early = false)
{
    std::lock_guard lock(g_clearMutex);
    SDL_GPUGraphicsPipeline*& p = g_clearPipes[depth][unsigned(f) & 63];
    if (p)
        return p;
    ahead::Record r{ ahead::kClear, {} };
    (depth ? r.key.depth : r.key.color[0]) = f;
    ClearTimer timer{ r, early };
    if (!g_clearVs)
        g_clearVs = MakeMsl("clearvs", false, 0), g_clearPs = MakeMsl("clearps", true, 1), g_clearDepthPs = MakeMsl("cleardepthps", true, 1);
    SDL_GPUGraphicsPipelineCreateInfo ci{};
    ci.vertex_shader = g_clearVs;
    ci.fragment_shader = depth ? g_clearDepthPs : g_clearPs;
    ci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    ci.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUColorTargetDescription ct{};
    if (depth)
    {
        ci.target_info.has_depth_stencil_target = true;
        ci.target_info.depth_stencil_format = f;
        ci.depth_stencil_state.enable_depth_test = true;
        ci.depth_stencil_state.enable_depth_write = true;
        ci.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_ALWAYS;
    }
    else
    {
        ct.format = f;
        ci.target_info.color_target_descriptions = &ct;
        ci.target_info.num_color_targets = 1;
    }
    p = SDL_CreateGPUGraphicsPipeline(g_dev, &ci);
    return p;
}

// A rect clear drawn inside a pass with other targets: the pass's layout, only `slot` written (-1: the depth).
// Float/normalised colour formats only (clearps4 writes float4 to every slot).
bool ClearFoldable(SDL_GPUTextureFormat f)
{
    switch (f)
    {
    case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM: case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM: case SDL_GPU_TEXTUREFORMAT_R8_UNORM:
    case SDL_GPU_TEXTUREFORMAT_R8G8_UNORM: case SDL_GPU_TEXTUREFORMAT_R16_UNORM: case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM:
    case SDL_GPU_TEXTUREFORMAT_R16_FLOAT: case SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT: case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT:
    case SDL_GPU_TEXTUREFORMAT_R32_FLOAT: case SDL_GPU_TEXTUREFORMAT_R32G32_FLOAT: case SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT:
    case SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM: case SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT:
        return true;
    default:
        return false;
    }
}
SDL_GPUGraphicsPipeline* LayoutClearPipe(const SDL_GPUTextureFormat* fmts, UINT n, SDL_GPUTextureFormat depthFmt, int slot, bool early = false)
{
    std::lock_guard lock(g_clearMutex);
    static std::map<std::vector<int>, SDL_GPUGraphicsPipeline*> pipes;
    std::vector<int> key{ int(n), int(depthFmt), slot };
    for (UINT i = 0; i < n; i++)
        key.push_back(int(fmts[i]));
    auto it = pipes.find(key);
    if (it != pipes.end())
        return it->second;
    ahead::Record r{ ahead::kLayoutClear, {} };
    r.key.colors = n, r.key.depth = depthFmt, r.key.fetch = uint32_t(slot + 1);
    for (UINT i = 0; i < n && i < 4; i++)
        r.key.color[i] = fmts[i];
    ClearTimer timer{ r, early };
    static SDL_GPUShader* ps4 = MakeMsl("clearps4", true, 1);
    if (!g_clearVs)
        g_clearVs = MakeMsl("clearvs", false, 0), g_clearPs = MakeMsl("clearps", true, 1), g_clearDepthPs = MakeMsl("cleardepthps", true, 1);
    SDL_GPUGraphicsPipelineCreateInfo ci{};
    ci.vertex_shader = g_clearVs;
    ci.fragment_shader = slot < 0 ? g_clearDepthPs : ps4;
    ci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    ci.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUColorTargetDescription ct[4]{};
    for (UINT i = 0; i < n; i++)
    {
        ct[i].format = fmts[i];
        ct[i].blend_state.enable_color_write_mask = true;
        ct[i].blend_state.color_write_mask = int(i) == slot ? SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A : 0;
    }
    ci.target_info.color_target_descriptions = ct;
    ci.target_info.num_color_targets = n;
    if (depthFmt != SDL_GPU_TEXTUREFORMAT_INVALID)
    {
        ci.target_info.has_depth_stencil_target = true;
        ci.target_info.depth_stencil_format = depthFmt;
        ci.depth_stencil_state.enable_depth_test = slot < 0;
        ci.depth_stencil_state.enable_depth_write = slot < 0;
        ci.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_ALWAYS;
    }
    SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(g_dev, &ci);
    if (!p)
        Log("d3d12 on sdl: rect clear pipeline: %s", SDL_GetError());
    pipes[key] = p;
    return p;
}

namespace ahead
{
void Work()
{
    for (;;)
    {
        std::pair<Pso*, Record> job;
        {
            std::unique_lock lock(m);
            wake.wait(lock, [] { return !jobs.empty(); });
            job = jobs.front(), jobs.pop_front();
        }
        const PipelineKey& k = job.second.key;
        if (job.first)
            job.first->For(k, true), job.first->Release();
        else if (job.second.id == kClear)
            ClearPipe(k.depth ? k.depth : k.color[0], k.depth != SDL_GPU_TEXTUREFORMAT_INVALID, true);
        else if (k.colors <= 4)
            LayoutClearPipe(k.color, k.colors, k.depth, int(k.fetch) - 1, true);
        left--;
    }
}
void Start()
{
    if (!On())
        return;
    std::lock_guard lock(m);
    for (const Record& r : kSeed)
        if (r.id)
            Add(r);
    size_t seeds = 0, all = 0;
    for (const auto& [id, v] : known)
        seeds += v.size();
    if (FILE* f = fopen(Path().c_str(), "rb"))
    {
        uint32_t head[4]{};
        std::vector<Record> r;
        if (fread(head, 4, 4, f) == 4 && head[0] == kMagic && head[1] == kEnums && head[2] < 65536)
        {
            r.resize(head[2]);
            if (fread(r.data(), sizeof(Record), r.size(), f) != r.size() || uint32_t(Hash(r.data(), r.size() * sizeof(Record))) != head[3])
                r.clear(), Log("d3d12 on sdl: the pipeline list is damaged; starting it again");
        }
        fclose(f);
        for (const Record& x : r)
            Add(x);
    }
    for (const auto& [id, v] : known)
        all += v.size();
    Log("d3d12 on sdl: %zu pipelines to make ahead (%zu of them the build's own list)", all, seeds);
    for (const uint64_t id : { kClear, kLayoutClear })
        for (const PipelineKey& k : known[id])
            jobs.push_back({ nullptr, { id, k } }), left++;
    for (unsigned t = 0; t < std::clamp(std::thread::hardware_concurrency() / 2, 2u, 6u); t++)
        std::thread(Work).detach();
    wake.notify_all();
}
// a pipeline state just made: the pipelines it was drawn with before, on the threads
void Queue(Pso* p)
{
    if (!On())
        return;
    std::lock_guard lock(m);
    const auto it = known.find(p->id);
    if (it == known.end())
        return;
    for (const PipelineKey& k : it->second)
        p->AddRef(), jobs.push_back({ p, { p->id, k } }), left++;
    wake.notify_all();
}
// (once none have come for 3 s; now: at the end)
void Save(bool now)
{
    std::vector<Record> r;
    {
        std::lock_guard lock(m);
        if (!dirty || (!now && SDL_GetTicksNS() - newAt < 3'000'000'000ull))
            return;
        dirty = false;
        for (const auto& [id, v] : known)
            for (const PipelineKey& k : v)
                r.push_back({ id, k });
    }
    const uint32_t head[4] = { kMagic, kEnums, uint32_t(r.size()), uint32_t(Hash(r.data(), r.size() * sizeof(Record))) };
    const std::string path = Path(), part = path + ".part";
    bool ok = false;
    if (FILE* f = fopen(part.c_str(), "wb"))
    {
        ok = fwrite(head, 4, 4, f) == 4 && fwrite(r.data(), sizeof(Record), r.size(), f) == r.size();
        ok = !fclose(f) && ok && !rename(part.c_str(), path.c_str());
    }
    Log("d3d12 on sdl: pipeline list %s (%zu; this run %u made ahead, %u by draws in %.0f ms)", ok ? "written" : "NOT written", r.size(), made.load(), late.load(), lateNs / 1e6);
}
}

struct Replayer
{
    CommandList& l;
    SDL_GPUCommandBuffer* cb = nullptr;
    SDL_GPURenderPass* pass = nullptr;
    SDL_GPUCopyPass* copy = nullptr;
    // the staged upload memory: what the list reads from upload heaps, copied when executed
    SDL_GPUTransferBuffer* stage = nullptr;
    struct Span { Resource* r; uint64_t from, to, at; }; // [from, to) of r's memory, at `at` in the stage
    std::vector<Span> spans;
    // state
    Pso* pso = nullptr;
    RootSig* root = nullptr;
    UINT64 tables[16]{}, cbv[16]{}, srv[16]{};
    std::vector<uint32_t> rootWords[16];
    D3D12_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    D3D12_VIEWPORT viewport{};
    D3D12_RECT scissor{};
    float blend[4]{ 1, 1, 1, 1 };
    D3D12_INDEX_BUFFER_VIEW ib{};
    D3D12_VERTEX_BUFFER_VIEW vb[2]{};
    UINT nTargets = 0;
    SIZE_T rtv[4]{}, dsv = 0;
    // the open render pass's targets
    struct PassTargets { SDL_GPUTexture* color[4]; UINT mip[4]; SDL_GPUTextureFormat fmt[4]; UINT n; SDL_GPUTexture* depth; UINT w, h; uint64_t layer; } open{}; // (layer: the depth's; 64 bits: compared as bytes, so no padding)
    SDL_GPUGraphicsPipeline* boundPipe = nullptr;
    // What the open pass has bound, so a draw binding the same again skips the call (each one makes SDL's Metal backend
    // set them on the encoder again at the next draw: about a third of a race picture's replay). GT4_SDL_REBIND=1: always.
    struct BoundNow
    {
        SDL_GPUTextureSamplerBinding tb[2][16];
        UINT nTb[2];
        SDL_GPUBuffer* sb[2][8];
        UINT nSb[2];
        SDL_GPUBufferBinding vb[2];
        UINT nVb;
        SDL_GPUBufferBinding ib;
        SDL_GPUIndexElementSize ibSize;
        bool hasIb;
    } bound{};
    static bool Rebind() { static const bool on = getenv("GT4_SDL_REBIND") != nullptr; return on; }
    // the last draw's pipeline (Pso::For locks and searches)
    Pso* lastPso = nullptr;
    PipelineKey lastKey{};
    SDL_GPUGraphicsPipeline* lastPipe = nullptr;
    bool dirtyView = true, dirtyBlend = true;
    UINT64 pushed[2][4]{}; // the constant addresses pushed per stage and slot (0: none yet)

    explicit Replayer(CommandList& list) : l(list) {}
    // a switch as ab_test.h has it, by the picture replayed
    bool Ab(int mode) const { return mode == 2 ? (l.abPicture >> 4) & 1 : mode != 0; }

    // the stage offset of r's bytes [from, to), which Stage put there
    uint64_t StagedAt(Resource* r, uint64_t from)
    {
        for (const Span& s : spans)
            if (s.r == r && from >= s.from && from < s.to)
                return s.at + (from - s.from);
        return ~0ull;
    }

    // Everything the list reads from upload heaps (and through them, the GPU copies of upload buffers) into one
    // transfer buffer, then the GPU copies filled from it.
    void Stage()
    {
        perf::Timer timer(perf::C().stageNs);
        std::vector<std::pair<Resource*, std::pair<uint64_t, uint64_t>>> want;
        const auto need = [&](Resource* r, uint64_t from, uint64_t bytes) {
            if (r && r->cpu && bytes && from < r->desc.Width)
                want.push_back({ r, { from, std::min<uint64_t>(from + bytes, r->desc.Width) } });
        };
        // the furthest constant address into a buffer: how much of it a shader resource view from it may read
        std::unordered_map<Resource*, uint64_t> furthest;
        for (const Cmd& c : l.cmds)
            if (c.op == Op::Cbv)
            {
                uint64_t off;
                if (Resource* r = AtVa(c.bind.at, off))
                    furthest[r] = std::max(furthest[r], off + 1024);
            }
        // The renderer binds the picture's whole vertex buffer once (52 MB) and draws from places in it: of a big view only
        // what the draws read (an indexed one: from its least index to its greatest), a small one whole. Indirect draws, and
        // indices the CPU cannot see, can be anywhere: all of it.
        constexpr uint64_t kBigView = 256 << 10;
        D3D12_VERTEX_BUFFER_VIEW big[2]{};
        D3D12_INDEX_BUFFER_VIEW ibv{};
        const Pso* drawn = nullptr;
        const RootSig* rs = nullptr;
        const auto reads = [&](int64_t first, uint64_t count) { // of the big views the pipeline has inputs from
            uint32_t slots = 0;
            if (drawn)
                for (const auto& e : drawn->layout)
                    slots |= 1u << (e.InputSlot & 31);
            uint64_t off;
            for (UINT i = 0; i < 2; i++)
            {
                const auto& v = big[i];
                const uint64_t at = uint64_t(std::max<int64_t>(first, 0)) * v.StrideInBytes;
                if ((slots >> i & 1) && at < v.SizeInBytes)
                    if (Resource* r = AtVa(v.BufferLocation, off))
                        need(r, off + at, std::min<uint64_t>(count * v.StrideInBytes, v.SizeInBytes - at));
            }
        };
        for (const Cmd& c : l.cmds)
        {
            uint64_t off;
            switch (c.op)
            {
            case Op::Vb:
                if (c.vb.slot < 2)
                    big[c.vb.slot] = {};
                if (c.vb.slot < 2 && c.vb.view.SizeInBytes > kBigView && c.vb.view.StrideInBytes)
                    big[c.vb.slot] = c.vb.view;
                else if (Resource* r = AtVa(c.vb.view.BufferLocation, off))
                    need(r, off, c.vb.view.SizeInBytes);
                break;
            case Op::Pso:
                drawn = c.pso;
                break;
            case Op::Root:
                rs = c.root;
                break;
            case Op::Table: // (its buffer views)
                if (rs && c.bind.param < rs->params.size() && c.bind.at)
                    for (UINT k = 0; k < rs->params[c.bind.param].nRanges; k++)
                        for (UINT i = 0; i < rs->params[c.bind.param].ranges[k].count; i++)
                            if (const View* v = ViewAt(SIZE_T(c.bind.at)) + rs->params[c.bind.param].ranges[k].at + i; v->bytes && v->res)
                                need(v->res, v->at, v->bytes);
                break;
            case Op::Draw:
                reads(c.draw.first, c.draw.count);
                break;
            case Op::DrawIndexed:
                if (big[0].SizeInBytes || big[1].SizeInBytes)
                {
                    const UINT size = ibv.Format == DXGI_FORMAT_R16_UINT ? 2 : 4;
                    Resource* const r = AtVa(ibv.BufferLocation, off);
                    if (!r || !r->cpu || !c.draw.count || (uint64_t(c.draw.first) + c.draw.count) * size > ibv.SizeInBytes)
                        reads(0, 0xFFFFFFFFu);
                    else
                    {
                        const uint8_t* const at = r->cpu + off + uint64_t(c.draw.first) * size;
                        uint32_t lo = ~0u, hi = 0;
                        for (UINT i = 0; i < c.draw.count; i++)
                        {
                            const uint32_t x = size == 2 ? reinterpret_cast<const uint16_t*>(at)[i] : reinterpret_cast<const uint32_t*>(at)[i];
                            lo = std::min(lo, x), hi = std::max(hi, x);
                        }
                        reads(int64_t(lo) + c.draw.base, uint64_t(hi) - lo + 1);
                    }
                }
                break;
            case Op::Indirect:
                reads(0, 0xFFFFFFFFu);
                break;
            case Op::Ib:
                ibv = c.ib;
                if (Resource* r = AtVa(c.ib.BufferLocation, off))
                    need(r, off, c.ib.SizeInBytes);
                break;
            case Op::Srv:
                if (Resource* r = AtVa(c.bind.at, off); r && r->cpu)
                {
                    const auto f = furthest.find(r);
                    need(r, off, f != furthest.end() && f->second > off ? f->second - off : r->desc.Width - off);
                }
                break;
            case Op::CopyBuffer:
                need(c.copyBuf.src, c.copyBuf.srcOff, c.copyBuf.bytes);
                break;
            case Op::CopyResource:
                if (c.copyRes.src && c.copyRes.src->IsBuffer())
                    need(c.copyRes.src, 0, c.copyRes.src->desc.Width);
                break;
            case Op::CopyTexture:
                if (c.copyTex.src.Type == D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT)
                {
                    const auto& fp = c.copyTex.src.PlacedFootprint;
                    need(static_cast<Resource*>(c.copyTex.src.pResource), fp.Offset, uint64_t(fp.Footprint.RowPitch) * fp.Footprint.Height * fp.Footprint.Depth);
                }
                break;
            default:
                break;
            }
        }
        if (want.empty())
            return;
        std::sort(want.begin(), want.end());
        for (const auto& [r, range] : want)
        {
            if (!spans.empty() && spans.back().r == r && range.first <= spans.back().to + 4096)
            {
                spans.back().to = std::max(spans.back().to, range.second);
                continue;
            }
            spans.push_back({ r, range.first, range.second, 0 });
        }
        uint64_t total = 0;
        for (Span& s : spans)
        {
            s.from &= ~uint64_t(15);
            total = (total + 15) & ~uint64_t(15);
            s.at = total;
            total += s.to - s.from;
        }
        perf::C().stages++, perf::C().stageBytes += total;
        // One transfer buffer for every list, mapped with cycling: SDL hands back one of its earlier copies the GPU is
        // done with (a new buffer each list cost an allocation in the driver every picture). Grown as needed.
        // (A copy queue's lists come from a thread of their own, the lettering's: a buffer each, let go after the submit.
        // Sharing this one, the drawing thread's could grow meanwhile, and both let the old one go: a crash as a race loaded.)
        if (ownStage)
        {
            const SDL_GPUTransferBufferCreateInfo ti{ SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, Uint32(std::min<uint64_t>(total, 0xFFFFFFF0u)), 0 };
            stage = SDL_CreateGPUTransferBuffer(g_dev, &ti);
        }
        else if (!g_stageBuf || total > g_stageCap)
        {
            if (g_stageBuf)
                SDL_ReleaseGPUTransferBuffer(g_dev, g_stageBuf), g_stageBuf = nullptr;
            g_stageCap = std::min<uint64_t>(std::max<uint64_t>(total + total / 2, 4u << 20), 0xFFFFFFF0u);
            SDL_GPUTransferBufferCreateInfo ti{};
            ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            ti.size = Uint32(g_stageCap);
            g_stageBuf = SDL_CreateGPUTransferBuffer(g_dev, &ti);
        }
        if (!ownStage)
            stage = g_stageBuf;
        uint8_t* map = stage ? static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(g_dev, stage, !ownStage)) : nullptr;
        if (!map)
        {
            Warn("no transfer buffer for a list's uploads");
            spans.clear();
            return;
        }
        for (const Span& s : spans)
            memcpy(map + s.at, s.r->cpu + s.from, s.to - s.from);
        SDL_UnmapGPUTransferBuffer(g_dev, stage);
        // the GPU copies of upload buffers read as vertices, indices or shader resources
        for (const Span& s : spans)
        {
            Resource* r = s.r;
            if (!r->buf)
                continue;
            SDL_GPUTransferBufferLocation from{ stage, Uint32(s.at) };
            SDL_GPUBufferRegion to{ r->buf, Uint32(s.from), Uint32(s.to - s.from) };
            SDL_UploadToGPUBuffer(Copy("stage"), &from, &to, false);
        }
    }

    SDL_GPUCopyPass* Copy(const char* why = "")
    {
        if (pass)
            ClosePass(), open = {}, splitOpen = true;
        if (!copy)
        {
            copy = SDL_BeginGPUCopyPass(cb), perf::C().copyPasses++;
            if (perf::PassLog())
                Log("passlog: copy pass (%s)", why);
        }
        return copy;
    }
    bool ownStage = false;  // (Stage)
    bool splitOpen = false; // a render pass was ended for a copy: the next one counts as split (same targets again)
    PassTargets lastWant{};
    void EndPasses()
    {
        if (pass)
            ClosePass(), open = {};
        if (copy)
            SDL_EndGPUCopyPass(copy), copy = nullptr;
    }
    // what the open pass's draws used of its targets (perf: the loads and stores no draw needed)
    bool passDepthUsed = false;
    UINT passWrote = 0, passDraws = 0;
    SDL_GPUTexture* passSampled[6]{};
    void ClosePass()
    {
        if (perf::PassLog())
            Log("passlog:   %u draws, wrote %x, depth %s, sampled %p %p %p %p %p %p", passDraws, passWrote, passDepthUsed ? "used" : "unused",
                (void*)passSampled[0], (void*)passSampled[1], (void*)passSampled[2], (void*)passSampled[3], (void*)passSampled[4], (void*)passSampled[5]);
        passDraws = 0, memset(passSampled, 0, sizeof passSampled);
        if (perf::On())
        {
            const uint64_t b = uint64_t(open.w) * open.h * 4;
            if (open.depth && !passDepthUsed)
                perf::C().wasteDepth += b;
            for (UINT i = 1; i < open.n; i++)
                if (!(passWrote >> i & 1))
                    perf::C().wasteColor += b;
            perf::C().passesNoDepth += open.depth && !passDepthUsed;
        }
        SDL_EndGPURenderPass(pass), pass = nullptr;
        passDepthUsed = false, passWrote = 0;
        // GT4_SDL_PASSTIME=1 (with GT4_SDL_PASSLOG): each pass of the logged present submitted and waited for, its GPU time logged
        static const bool passTime = getenv("GT4_SDL_PASSTIME") != nullptr;
        if (passTime && perf::PassLog() && !copy)
        {
            const uint64_t t0 = perf::Now();
            if (SDL_GPUFence* f = SDL_SubmitGPUCommandBufferAndAcquireFence(cb))
                SDL_WaitForGPUFences(g_dev, true, &f, 1), SDL_ReleaseGPUFence(g_dev, f);
            Log("passlog:   gpu %.3f ms", double(perf::Now() - t0) / 1e6);
            cb = SDL_AcquireGPUCommandBuffer(g_dev);
        }
    }

    // a render pass over the bound targets (or a clear's own target), opened again only when they change
    // keep: colour slots the draw never writes, which may stay as the open pass has them (KeepSlots)
    // noDepth: the draw neither tests nor writes depths, so the open pass's Z buffer may stay, whichever it is: the picture on
    // the screen drawn over the scene's copy named a Z buffer the copy had not, and each ended the pass of the other
    // (GT4_SDL_KEEP_NODEPTH=0: a new pass)
    bool Pass(const SIZE_T* colors, UINT n, SIZE_T depth, const SDL_FColor* clearColor = nullptr, const float* clearDepth = nullptr, UINT keep = 0, bool noDepth = false)
    {
        PassTargets want{};
        UINT sw[4]{}, sh[4]{};
        for (UINT i = 0; i < n; i++)
        {
            const View* v = ViewAt(colors[i]);
            if (!v || !v->res || !v->res->tex)
                return false;
            want.color[i] = v->res->tex, want.mip[i] = v->mip, want.fmt[i] = v->res->fmt;
            const UINT w = UINT(std::max<UINT64>(v->res->desc.Width >> v->mip, 1)), h = std::max<UINT>(v->res->desc.Height >> v->mip, 1);
            want.w = i ? std::min(want.w, w) : w, want.h = i ? std::min(want.h, h) : h;
            sw[i] = w, sh[i] = h;
        }
        want.n = n;
        if (depth)
        {
            const View* v = ViewAt(depth);
            if (v && v->res && v->res->tex)
            {
                want.depth = v->res->tex, want.layer = v->layer;
                const UINT w = UINT(v->res->desc.Width), h = v->res->desc.Height;
                want.w = n ? std::min(want.w, w) : w, want.h = n ? std::min(want.h, h) : h;
            }
        }
        if (!want.n && !want.depth)
            return false;
        if (noDepth && pass && want.n == open.n && want.depth != open.depth)
        {
            const long x1 = std::min<long>(scissor.right, long(want.w)), y1 = std::min<long>(scissor.bottom, long(want.h));
            bool same = !clearColor && !clearDepth && x1 <= long(open.w) && y1 <= long(open.h);
            for (UINT i = 0; i < n && same; i++)
                same = (want.color[i] == open.color[i] && want.mip[i] == open.mip[i]) ||
                       ((keep >> i & 1) && open.color[i] && open.fmt[i] == want.fmt[i] && !Samples(open.color[i]));
            if (same)
            {
                perf::C().kept++;
                return true;
            }
        }
        if (pass && keep && !clearColor && !clearDepth && want.n == open.n && want.depth == open.depth)
        {
            PassTargets kept = want;
            bool ok = true;
            for (UINT i = 0; i < n && ok; i++)
                if (kept.color[i] != open.color[i])
                {
                    if ((keep >> i & 1) && open.color[i] && open.fmt[i] == kept.fmt[i] && !Samples(open.color[i]))
                        kept.color[i] = open.color[i], kept.mip[i] = open.mip[i];
                    else
                        ok = false;
                }
            if (ok)
            {
                kept.w = open.w, kept.h = open.h;
                if (!memcmp(&kept, &open, sizeof kept))
                {
                    perf::C().kept++;
                    return true;
                }
            }
        }
        if (pass && !clearColor && !clearDepth && !memcmp(&want, &open, sizeof want))
            return true;
        static const bool partnerOn = !getenv("GT4_SDL_PARTNER") || atoi(getenv("GT4_SDL_PARTNER")) != 0;
        if (partnerOn && n >= 2 && !clearColor)
        {
            std::lock_guard lock(g_partnerM);
            if (keep & 2u)
            {
                auto it = g_partner.find(want.color[0]);
                if (it != g_partner.end() && it->second.tex != want.color[1] && it->second.fmt == want.fmt[1]
                    && it->second.w >= want.w && it->second.h >= want.h && !Samples(it->second.tex))
                    want.color[1] = it->second.tex, want.mip[1] = it->second.mip, perf::C().partnered++;
            }
            else
                g_partner[want.color[0]] = { want.color[1], want.mip[1], want.fmt[1], sw[1], sh[1] };
            if (pass && !clearDepth && !memcmp(&want, &open, sizeof want))
                return true;
        }
        {
            perf::Timer t(perf::C().endNs);
            if (pass)
                ClosePass();
            if (copy)
                SDL_EndGPUCopyPass(copy), copy = nullptr;
        }
        SDL_GPUTextureFormat wantDepthFmt = SDL_GPU_TEXTUREFORMAT_INVALID;
        if (want.depth)
            if (const View* v = ViewAt(depth))
                wantDepthFmt = v->res->fmt;
        bool rectsHere = false;
        {
            bool foldable = true;
            for (UINT i = 0; i < n; i++)
                foldable = foldable && ClearFoldable(want.fmt[i]);
            for (size_t k = 0; k < pendingClears.size(); k++)
            {
                const PendingClear& pc = pendingClears[k];
                if (pc.rects.empty())
                    continue;
                bool in = pc.depth && pc.tex == want.depth && pc.layer == want.layer;
                for (UINT i = 0; i < n && !in; i++)
                    in = !pc.depth && want.color[i] == pc.tex && want.mip[i] == pc.mip;
                if (!in)
                    continue;
                if (foldable && RectsFit(pc, want.w, want.h))
                    rectsHere = true;
                else
                {
                    FlushClears(pc.tex); // (this target's clears in order, in passes of their own)
                    k = size_t(-1);
                }
            }
        }
        SDL_GPUColorTargetInfo ct[4]{};
        for (UINT i = 0; i < n; i++)
        {
            ct[i].texture = want.color[i], ct[i].mip_level = want.mip[i];
            ct[i].load_op = clearColor ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
            if (clearColor)
                ct[i].clear_color = *clearColor;
            for (size_t k = 0; k < pendingClears.size(); k++)
                if (pendingClears[k].tex == want.color[i] && !pendingClears[k].depth && pendingClears[k].mip == want.mip[i] && pendingClears[k].rects.empty())
                {
                    ct[i].load_op = SDL_GPU_LOADOP_CLEAR, ct[i].clear_color = pendingClears[k].color;
                    pendingClears.erase(pendingClears.begin() + k);
                    perf::C().clearsFolded++;
                    break;
                }
            ct[i].store_op = SDL_GPU_STOREOP_STORE;
        }
        SDL_GPUDepthStencilTargetInfo dt{};
        if (want.depth)
        {
            dt.texture = want.depth, dt.layer = Uint8(want.layer);
            dt.load_op = clearDepth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
            dt.clear_depth = clearDepth ? *clearDepth : 0.0f;
            for (size_t k = 0; k < pendingClears.size(); k++)
                if (pendingClears[k].tex == want.depth && pendingClears[k].depth && pendingClears[k].layer == want.layer && pendingClears[k].rects.empty())
                {
                    dt.load_op = SDL_GPU_LOADOP_CLEAR, dt.clear_depth = pendingClears[k].value;
                    pendingClears.erase(pendingClears.begin() + k);
                    perf::C().clearsFolded++;
                    break;
                }
            dt.store_op = SDL_GPU_STOREOP_STORE;
            dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        }
        {
            perf::Timer t(perf::C().beginNs);
            pass = SDL_BeginGPURenderPass(cb, ct, n, want.depth ? &dt : nullptr);
        }
        perf::C().passes++;
        if (perf::On())
            for (UINT i = 0; i <= n; i++)
            {
                const bool isDepth = i == n;
                if (isDepth && !want.depth)
                    break;
                const uint64_t b = uint64_t(want.w) * want.h * 4;
                if ((isDepth ? dt.load_op : ct[i].load_op) == SDL_GPU_LOADOP_LOAD)
                    perf::C().loadMB += b;
                perf::C().storeMB += b;
            }
        if (perf::PassLog())
            Log("passlog: pass %u colors %p %p %ux%u mip %u %u, depth %p, clear %d%d, %s%s", n, (void*)want.color[0], (void*)want.color[1], want.w, want.h, want.mip[0], want.mip[1], (void*)want.depth,
                clearColor != nullptr, clearDepth != nullptr, splitOpen ? "after a copy" : "", !memcmp(&want, &lastWant, sizeof want) ? " same targets" : "");
        if (splitOpen && !memcmp(&want, &lastWant, sizeof want) && !clearColor && !clearDepth)
            perf::C().splits++;
        splitOpen = false, lastWant = want;
        open = want, openDepthFmt = wantDepthFmt;
        boundPipe = nullptr, dirtyView = dirtyBlend = true;
        bound = {}; // (a new encoder: nothing bound)
        memset(pushed, 0, sizeof pushed);
        if (pass && rectsHere)
            for (size_t k = 0; k < pendingClears.size();)
            {
                const PendingClear& pc = pendingClears[k];
                const int slot = pc.rects.empty() ? -2 : SlotOf(pc.tex, pc.mip, pc.depth, pc.layer);
                if (slot == -2)
                {
                    k++;
                    continue;
                }
                const float kc[4] = { pc.depth ? pc.value : pc.color.r, pc.color.g, pc.color.b, pc.color.a };
                DrawRectClear(pc.rects.data(), pc.rects.size(), slot, kc);
                pendingClears.erase(pendingClears.begin() + k);
            }
        return pass != nullptr;
    }

    SDL_GPUTextureFormat FormatOf(SIZE_T view)
    {
        const View* v = ViewAt(view);
        return v && v->res ? v->res->fmt : SDL_GPU_TEXTUREFORMAT_INVALID;
    }

    void ApplyView()
    {
        if (!dirtyView)
            return;
        dirtyView = false;
        SDL_GPUViewport vp{ viewport.TopLeftX, viewport.TopLeftY, viewport.Width, viewport.Height, viewport.MinDepth, viewport.MaxDepth };
        SDL_SetGPUViewport(pass, &vp);
        const long x0 = std::clamp<long>(scissor.left, 0, long(open.w)), y0 = std::clamp<long>(scissor.top, 0, long(open.h));
        const long x1 = std::clamp<long>(scissor.right, x0, long(open.w)), y1 = std::clamp<long>(scissor.bottom, y0, long(open.h));
        SDL_Rect r{ int(x0), int(y0), int(x1 - x0), int(y1 - y0) };
        SDL_SetGPUScissor(pass, &r);
    }

    bool ScissorEmpty() const
    {
        const long x0 = std::clamp<long>(scissor.left, 0, long(open.w)), y0 = std::clamp<long>(scissor.top, 0, long(open.h));
        const long x1 = std::clamp<long>(scissor.right, x0, long(open.w)), y1 = std::clamp<long>(scissor.bottom, y0, long(open.h));
        return x1 <= x0 || y1 <= y0;
    }

    // the root parameter a shader register is bound by
    int ParamFor(D3D12_ROOT_PARAMETER_TYPE type, UINT reg)
    {
        if (!root)
            return -1;
        for (size_t i = 0; i < root->params.size(); i++)
            if (root->params[i].type == type && root->params[i].reg == reg)
                return int(i);
        return -1;
    }

    // the view a table has for a t register, or null
    const View* ViewFor(UINT reg)
    {
        if (root)
            for (size_t i = 0; i < root->params.size() && i < 16; i++)
            {
                const RootParam& rp = root->params[i];
                if (rp.type != D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE)
                    continue;
                for (UINT k = 0; k < rp.nRanges; k++)
                    if (const auto& g = rp.ranges[k]; reg >= g.reg && reg - g.reg < g.count)
                        return tables[i] ? ViewAt(SIZE_T(tables[i])) + g.at + (reg - g.reg) : nullptr;
            }
        return nullptr;
    }
    // A storage buffer a shader reads as t<reg>: a root view's or a table's. off: where in it the view starts, bytes: its size
    Resource* StorageFor(UINT reg, uint64_t& off, uint64_t& bytes)
    {
        off = bytes = 0;
        if (const int p = ParamFor(D3D12_ROOT_PARAMETER_TYPE_SRV, reg); p >= 0)
        {
            Resource* r = srv[p] ? AtVa(srv[p], off) : nullptr;
            if (r)
                bytes = r->desc.Width - off;
            for (const Span& s : spans) // (an upload buffer's: no more than was staged is there)
                if (r && s.r == r && off >= s.from && off < s.to)
                    bytes = s.to - off;
            return r;
        }
        const View* v = ViewFor(reg);
        if (!v || !v->res || !v->res->buf || v->at >= v->res->desc.Width)
            return nullptr;
        return off = v->at, bytes = std::min<uint64_t>(v->bytes, v->res->desc.Width - v->at), v->res;
    }
    // SDL binds a storage buffer from its start only: a view that starts further in is copied to a buffer of its own, before
    // the pass the draw is in. Once a list for each (upload memory is staged at a list's start and stays), again when the
    // buffer was written since (CopyBuffer).
    struct Side { Resource* r; uint64_t off, bytes; UINT slot; };
    std::vector<Side> sides;
    static constexpr UINT kSides = 64;
    static inline SDL_GPUBuffer* sideBuf[kSides]{};
    static inline uint64_t sideCap[kSides]{};
    UINT sidesUsed = 0;
    SDL_GPUBuffer* SideFor(Resource* r, uint64_t off)
    {
        for (const Side& s : sides)
            if (s.r == r && s.off == off)
                return sideBuf[s.slot];
        return nullptr;
    }
    void MakeSides()
    {
        for (const Shader* sh : { pso->vs.get(), pso->ps.get() })
            for (UINT i = 0; sh && i < sh->h.nStorage; i++)
            {
                uint64_t off, bytes;
                Resource* r = StorageFor(sh->h.storageReg[i], off, bytes);
                if (!r || !r->buf || !off || SideFor(r, off))
                    continue;
                bytes = std::min<uint64_t>((bytes + 3) & ~3ull, r->desc.Width - off);
                if (!bytes || sidesUsed >= kSides)
                {
                    Warn("a buffer shader resource view not at its buffer's start (nothing read)");
                    continue;
                }
                const UINT k = sidesUsed++;
                if (sideCap[k] < bytes)
                {
                    if (sideBuf[k])
                        SDL_ReleaseGPUBuffer(g_dev, sideBuf[k]);
                    SDL_GPUBufferCreateInfo bi{};
                    bi.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
                    bi.size = Uint32(sideCap[k] = std::max<uint64_t>(bytes + bytes / 2, 16384) & ~3ull);
                    sideBuf[k] = SDL_CreateGPUBuffer(g_dev, &bi);
                    if (!sideBuf[k])
                    {
                        sideCap[k] = 0;
                        continue;
                    }
                }
                const SDL_GPUBufferLocation from{ r->buf, Uint32(off) }, to{ sideBuf[k], 0 };
                SDL_CopyGPUBufferToBuffer(Copy("side"), &from, &to, Uint32(bytes), true);
                sides.push_back({ r, off, bytes, k });
            }
    }

    SDL_GPUBuffer* GpuBuffer(UINT64 va, uint64_t& off)
    {
        Resource* r = AtVa(va, off);
        return r ? r->buf : nullptr;
    }

    void Bind(const Shader& s, int stage)
    {
        // uniforms: constant views (or root constants)
        for (UINT u = 0; u < s.h.nUniform; u++)
        {
            const UINT reg = s.h.uniformReg[u], size = s.h.uniformSize[u];
            const int p = ParamFor(D3D12_ROOT_PARAMETER_TYPE_CBV, reg);
            if (p >= 0)
            {
                if (pushed[stage][u] == cbv[p] && cbv[p])
                    continue;
                const uint8_t* data = cbv[p] ? CpuAt(cbv[p], size) : nullptr;
                std::vector<uint8_t> part;
                if (!data && cbv[p])
                {
                    // the shader's block may run past the buffer's end (a view near the end, the block declared
                    // larger than what is filled): what there is, then zeros
                    uint64_t off = 0;
                    Resource* r = AtVa(cbv[p], off);
                    const uint8_t* src = r ? (r->cpu ? r->cpu : !r->shadow.empty() ? r->shadow.data() : nullptr) : nullptr;
                    if (src && off < r->desc.Width)
                    {
                        part.assign(size, 0);
                        memcpy(part.data(), src + off, size_t(std::min<uint64_t>(size, r->desc.Width - off)));
                        data = part.data();
                    }
                    else
                    {
                        char m[200];
                        snprintf(m, sizeof m, "a constant buffer view the CPU has no copy of (%s, offset %llu of %llu, %u bytes, heap %d)",
                                 r ? "found" : "no resource", (unsigned long long)off, r ? (unsigned long long)r->desc.Width : 0ull, size,
                                 r ? int(r->heap) : -1);
                        Warn(m);
                    }
                }
                if (!data)
                    continue;
                stage ? SDL_PushGPUFragmentUniformData(cb, u, data, size) : SDL_PushGPUVertexUniformData(cb, u, data, size);
                pushed[stage][u] = cbv[p];
                continue;
            }
            const int k = ParamFor(D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, reg);
            if (k >= 0 && !rootWords[k].empty())
            {
                std::vector<uint8_t> data(size);
                memcpy(data.data(), rootWords[k].data(), std::min<size_t>(size, rootWords[k].size() * 4));
                stage ? SDL_PushGPUFragmentUniformData(cb, u, data.data(), size) : SDL_PushGPUVertexUniformData(cb, u, data.data(), size);
                pushed[stage][u] = 0;
            }
        }
        // storage buffers: shader resource views of buffers
        if (s.h.nStorage)
        {
            SDL_GPUBuffer* bufs[8]{};
            for (UINT i = 0; i < s.h.nStorage; i++)
            {
                uint64_t off, bytes;
                Resource* const r = StorageFor(s.h.storageReg[i], off, bytes);
                bufs[i] = !r ? nullptr : off ? SideFor(r, off) : r->buf;
                if (!bufs[i])
                    bufs[i] = Blank();
            }
            if (Rebind() || bound.nSb[stage] != s.h.nStorage || memcmp(bound.sb[stage], bufs, sizeof(SDL_GPUBuffer*) * s.h.nStorage))
            {
                stage ? SDL_BindGPUFragmentStorageBuffers(pass, 0, bufs, s.h.nStorage) : SDL_BindGPUVertexStorageBuffers(pass, 0, bufs, s.h.nStorage);
                memcpy(bound.sb[stage], bufs, sizeof(SDL_GPUBuffer*) * s.h.nStorage), bound.nSb[stage] = s.h.nStorage;
            }
        }
        // textures and samplers: slot n is the table at t<n> and the static sampler s<n>
        if (s.h.samplers)
        {
            SDL_GPUTextureSamplerBinding tb[16]{};
            const UINT n = std::min<UINT>(s.h.samplers, 16);
            for (UINT i = 0; i < n; i++)
            {
                const View* v = ViewFor(s.h.texReg[i]);
                tb[i].texture = v && v->res && v->res->tex ? v->res->tex : v && v->array ? g_blankArray : g_blank;
                tb[i].sampler = root && root->samplers[i] ? root->samplers[i] : g_pointSampler;
            }
            if (Rebind() || bound.nTb[stage] != n || memcmp(bound.tb[stage], tb, sizeof(SDL_GPUTextureSamplerBinding) * n))
            {
                stage ? SDL_BindGPUFragmentSamplers(pass, 0, tb, n) : SDL_BindGPUVertexSamplers(pass, 0, tb, n);
                memcpy(bound.tb[stage], tb, sizeof(SDL_GPUTextureSamplerBinding) * n), bound.nTb[stage] = n;
            }
            // GT4_SDL_BINDLOG=WxH: for pixel shaders whose t0 is a WxH texture, what each slot holds and b0's first values
            static const char* const bl = getenv("GT4_SDL_BINDLOG");
            static int told = 0;
            static const double blFrom = getenv("GT4_SDL_BINDLOG_FROM") ? atof(getenv("GT4_SDL_BINDLOG_FROM")) : 0.0; // (seconds in)
            static const auto blStart = std::chrono::steady_clock::now();
            if (bl && stage && told < 40 && std::chrono::duration<double>(std::chrono::steady_clock::now() - blStart).count() >= blFrom)
            {
                UINT bw = 0, bh = 0;
                sscanf(bl, "%ux%u", &bw, &bh);
                const int p0 = ParamFor(D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, 0);
                const View* v0 = p0 >= 0 && tables[p0] ? ViewAt(SIZE_T(tables[p0])) : nullptr;
                if (v0 && v0->res && v0->res->desc.Width == bw && v0->res->desc.Height == bh)
                {
                    told++;
                    std::string line = "bindlog:";
                    for (UINT i = 0; i < n; i++)
                    {
                        const int p = ParamFor(D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, i);
                        const View* v = p >= 0 && tables[p] ? ViewAt(SIZE_T(tables[p])) : nullptr;
                        char m[96];
                        snprintf(m, sizeof m, " t%u=%s%llux%u/f%d/id%u", i, v && v->res && v->res->tex ? "" : "blank:", v && v->res ? (unsigned long long)v->res->desc.Width : 0ull,
                                 v && v->res ? v->res->desc.Height : 0u, v ? int(v->format) : -1, v && v->res ? v->res->id : 0u);
                        line += m;
                    }
                    const int pc = ParamFor(D3D12_ROOT_PARAMETER_TYPE_CBV, 0);
                    if (const float* k = pc >= 0 && cbv[pc] ? reinterpret_cast<const float*>(CpuAt(cbv[pc], 160)) : nullptr)
                    {
                        line += " | b0";
                        for (int i = 0; i < 40; i++)
                        {
                            char m[24];
                            snprintf(m, sizeof m, "%s%g", i % 4 ? "," : " m:", k[i]);
                            line += m;
                        }
                    }
                    Log("%s", line.c_str());
                    // and t0's texels as the GPU holds them (as of the lists already submitted), once: gpudump_WxH.rgba
                    static bool dumped = false;
                    if (!dumped && v0->res->tex && v0->res->fmt == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)
                    {
                        dumped = true;
                        const Uint32 bytes = bw * bh * 4;
                        SDL_GPUTransferBufferCreateInfo ti{ SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes, 0 };
                        if (SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(g_dev, &ti))
                        {
                            SDL_GPUCommandBuffer* dcb = SDL_AcquireGPUCommandBuffer(g_dev);
                            SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(dcb);
                            SDL_GPUTextureRegion from{ v0->res->tex, 0, 0, 0, 0, 0, bw, bh, 1 };
                            SDL_GPUTextureTransferInfo to{ tb, 0, bw, bh };
                            SDL_DownloadFromGPUTexture(cp, &from, &to);
                            SDL_EndGPUCopyPass(cp);
                            if (SDL_GPUFence* f = SDL_SubmitGPUCommandBufferAndAcquireFence(dcb))
                            {
                                SDL_WaitForGPUFences(g_dev, true, &f, 1);
                                SDL_ReleaseGPUFence(g_dev, f);
                                if (const void* m = SDL_MapGPUTransferBuffer(g_dev, tb, false))
                                {
                                    char name[64];
                                    snprintf(name, sizeof name, "gpudump_%ux%u.rgba", bw, bh);
                                    if (FILE* df = fopen(name, "wb"))
                                        fwrite(m, 1, bytes, df), fclose(df);
                                    SDL_UnmapGPUTransferBuffer(g_dev, tb);
                                }
                            }
                            SDL_ReleaseGPUTransferBuffer(g_dev, tb);
                        }
                    }
                }
            }
        }
    }

    SDL_GPUBuffer* Blank()
    {
        static SDL_GPUBuffer* b = [] {
            SDL_GPUBufferCreateInfo bi{};
            bi.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
            bi.size = 256;
            return SDL_CreateGPUBuffer(g_dev, &bi);
        }();
        return b;
    }

    // Copies of a target the open pass draws into, held back (CopyTexture): the renderer copies the box a draw covers before
    // a draw that reads its target where it draws (TEST.DATE's alpha bytes, its own blend: dstc in gs.hlsl), and each copy
    // ended the pass, storing and reloading every target (the showroom: ~60 a picture, 12 fps at native scale). A draw that
    // reads one as dstc reads the target itself instead (Shader::Fetch, DSTC_FETCH); any other use makes it first.
    // GT4_SDL_FETCH=0: off.
    struct HeldCopy { SDL_GPUTexture* dst; SDL_GPUTexture* src; UINT slot; SDL_GPUTextureLocation from, to; Uint32 w, h; };
    std::vector<HeldCopy> heldCopies;
    std::vector<std::pair<SDL_GPUTexture*, std::pair<SDL_GPUTexture*, UINT>>> fetched; // copies read so: dst -> its target, slot
    static bool FetchOn() { static const bool on = !getenv("GT4_SDL_FETCH") || atoi(getenv("GT4_SDL_FETCH")) != 0; return on; }
    void MakeHeld(SDL_GPUTexture* only = nullptr, bool except = false)
    {
        for (size_t i = 0; i < heldCopies.size();)
        {
            const HeldCopy hc = heldCopies[i];
            if (only && (hc.dst == only) == except)
            {
                i++;
                continue;
            }
            heldCopies.erase(heldCopies.begin() + i);
            SDL_CopyGPUTextureToTexture(Copy("held"), &hc.from, &hc.to, hc.w, hc.h, 1, false);
        }
    }
    SDL_GPUTexture* DstcTexture() // the texture the pixel shader reads as dstc (t4)
    {
        if (!pso || !pso->ps || pso->ps->h.samplers <= 4)
            return nullptr;
        const View* v = ViewFor(4);
        return v && v->res ? v->res->tex : nullptr;
    }
    // the draw's DSTC_FETCH variant (1 + the target it reads), or 0: held copies it does not read so are made first
    uint32_t FetchFor(SDL_GPUTexture* d4)
    {
        for (const auto& [dst, sl] : fetched)
            if (dst == d4)
            {
                if (sl.second < open.n && open.color[sl.second] == sl.first && pso->ps->Fetch(int(sl.second)))
                    return 1 + sl.second;
                Warn("a copy read where the draw draws after its target was no longer drawn into");
                return 0;
            }
        for (size_t i = 0; i < heldCopies.size(); i++)
        {
            const HeldCopy& hc = heldCopies[i];
            if (hc.dst != d4 || hc.slot >= open.n || open.color[hc.slot] != hc.src || !pso->ps->Fetch(int(hc.slot)))
                continue;
            fetched.push_back({ hc.dst, { hc.src, hc.slot } });
            const uint32_t f = 1 + hc.slot;
            heldCopies.erase(heldCopies.begin() + i);
            perf::C().copiesSaved++;
            return f;
        }
        return 0;
    }

    // full clears not yet done (Clear): each the load of the next pass that has its target, or a pass of its own before
    // anything else reads or copies it. GT4_SDL_DEFER_CLEARS=0: a pass of its own at once, as before.
    struct PendingClear
    {
        SDL_GPUTexture* tex; UINT mip; bool depth; SDL_FColor color; float value;
        std::vector<D3D12_RECT> rects = {}; // a rect clear (drawn, not a load); empty: the whole target
        SDL_GPUTextureFormat fmt = SDL_GPU_TEXTUREFORMAT_INVALID;
        UINT w = 0, h = 0; // the target's size at mip
        UINT layer = 0;    // a depth's
    };
    SDL_GPUTextureFormat openDepthFmt = SDL_GPU_TEXTUREFORMAT_INVALID;
    // GT4_SDL_FOLD_RECTS=0: rect clears in a pass of their own each, as before (a whole target loaded and stored
    // to clear a rectangle of it: about a third of a native race picture's passes)
    static bool FoldRects() { static const bool on = !getenv("GT4_SDL_FOLD_RECTS") || atoi(getenv("GT4_SDL_FOLD_RECTS")) != 0; return on; }
    // the open pass's slot holding tex at mip (-1: the depth, -2: not in it)
    int SlotOf(SDL_GPUTexture* tex, UINT mip, bool depth, UINT layer) const
    {
        if (depth)
            return open.depth == tex && open.layer == layer ? -1 : -2;
        for (UINT i = 0; i < open.n; i++)
            if (open.color[i] == tex && open.mip[i] == mip)
                return int(i);
        return -2;
    }
    bool OpenFoldable() const
    {
        for (UINT i = 0; i < open.n; i++)
            if (!ClearFoldable(open.fmt[i]))
                return false;
        return true;
    }
    // a rect clear drawn in the open pass (slot from SlotOf); the next draw binds its own state again
    void DrawRectClear(const D3D12_RECT* rects, size_t nr, int slot, const float k[4])
    {
        SDL_GPUGraphicsPipeline* p = LayoutClearPipe(open.fmt, open.n, open.depth ? openDepthFmt : SDL_GPU_TEXTUREFORMAT_INVALID, slot);
        if (!p)
            return;
        SDL_BindGPUGraphicsPipeline(pass, p);
        SDL_GPUViewport vp{ 0, 0, float(open.w), float(open.h), 0, 1 };
        SDL_SetGPUViewport(pass, &vp);
        SDL_PushGPUFragmentUniformData(cb, 0, k, 16);
        for (size_t i = 0; i < nr; i++)
        {
            const D3D12_RECT& r = rects[i];
            const long x0 = std::clamp<long>(r.left, 0, long(open.w)), y0 = std::clamp<long>(r.top, 0, long(open.h));
            const long x1 = std::clamp<long>(r.right, x0, long(open.w)), y1 = std::clamp<long>(r.bottom, y0, long(open.h));
            if (x1 <= x0 || y1 <= y0)
                continue;
            SDL_Rect sr{ int(x0), int(y0), int(x1 - x0), int(y1 - y0) };
            SDL_SetGPUScissor(pass, &sr);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        }
        boundPipe = nullptr, dirtyView = true;
        pushed[1][0] = 0;
        perf::C().clearsFolded++;
    }
    // every rect lies inside the open pass's area (clamped to the target's own size first)
    static bool RectsFit(const PendingClear& pc, UINT w, UINT h)
    {
        for (const D3D12_RECT& r : pc.rects)
        {
            const long x1 = std::min<long>(r.right, long(pc.w)), y1 = std::min<long>(r.bottom, long(pc.h));
            if ((x1 > r.left && x1 > long(w)) || (y1 > r.top && y1 > long(h)))
                return false;
        }
        return true;
    }
    std::vector<PendingClear> pendingClears;
    static bool DeferClears() { static const bool on = !getenv("GT4_SDL_DEFER_CLEARS") || atoi(getenv("GT4_SDL_DEFER_CLEARS")) != 0; return on; }
    // t's pending clears (any, when t is null) done now, in passes of their own
    void FlushClears(SDL_GPUTexture* t = nullptr)
    {
        for (size_t i = 0; i < pendingClears.size();)
        {
            const PendingClear pc = pendingClears[i];
            if (t && pc.tex != t)
            {
                i++;
                continue;
            }
            pendingClears.erase(pendingClears.begin() + i);
            if (perf::PassLog())
                Log("passlog: clear-only pass, %s %p %ux%u, %zu rects%s", pc.depth ? "depth" : "colour", (void*)pc.tex, pc.w, pc.h, pc.rects.size(), pass ? ", a pass ended for it" : "");
            EndPasses();
            SDL_GPUColorTargetInfo ct{};
            SDL_GPUDepthStencilTargetInfo dt{};
            SDL_GPURenderPass* rp;
            if (!pc.rects.empty())
            {
                if (pc.depth)
                {
                    dt.texture = pc.tex, dt.layer = Uint8(pc.layer), dt.load_op = SDL_GPU_LOADOP_LOAD, dt.store_op = SDL_GPU_STOREOP_STORE;
                    dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
                    rp = SDL_BeginGPURenderPass(cb, nullptr, 0, &dt);
                }
                else
                {
                    ct.texture = pc.tex, ct.mip_level = pc.mip, ct.load_op = SDL_GPU_LOADOP_LOAD, ct.store_op = SDL_GPU_STOREOP_STORE;
                    rp = SDL_BeginGPURenderPass(cb, &ct, 1, nullptr);
                }
                perf::C().passes++;
                if (!rp)
                    continue;
                if (SDL_GPUGraphicsPipeline* p = ClearPipe(pc.fmt, pc.depth))
                {
                    SDL_BindGPUGraphicsPipeline(rp, p);
                    SDL_GPUViewport vp{ 0, 0, float(pc.w), float(pc.h), 0, 1 };
                    SDL_SetGPUViewport(rp, &vp);
                    const float k[4] = { pc.depth ? pc.value : pc.color.r, pc.color.g, pc.color.b, pc.color.a };
                    SDL_PushGPUFragmentUniformData(cb, 0, k, sizeof k);
                    for (const D3D12_RECT& r : pc.rects)
                    {
                        const long x0 = std::clamp<long>(r.left, 0, long(pc.w)), y0 = std::clamp<long>(r.top, 0, long(pc.h));
                        const long x1 = std::clamp<long>(r.right, x0, long(pc.w)), y1 = std::clamp<long>(r.bottom, y0, long(pc.h));
                        if (x1 <= x0 || y1 <= y0)
                            continue;
                        SDL_Rect sr{ int(x0), int(y0), int(x1 - x0), int(y1 - y0) };
                        SDL_SetGPUScissor(rp, &sr);
                        SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
                    }
                }
                SDL_EndGPURenderPass(rp);
                continue;
            }
            if (pc.depth)
            {
                dt.texture = pc.tex, dt.layer = Uint8(pc.layer), dt.clear_depth = pc.value, dt.load_op = SDL_GPU_LOADOP_CLEAR, dt.store_op = SDL_GPU_STOREOP_STORE;
                dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
                rp = SDL_BeginGPURenderPass(cb, nullptr, 0, &dt);
            }
            else
            {
                ct.texture = pc.tex, ct.mip_level = pc.mip, ct.clear_color = pc.color, ct.load_op = SDL_GPU_LOADOP_CLEAR, ct.store_op = SDL_GPU_STOREOP_STORE;
                rp = SDL_BeginGPURenderPass(cb, &ct, 1, nullptr);
            }
            perf::C().passes++;
            if (rp)
                SDL_EndGPURenderPass(rp);
        }
    }
    // the pending clears of the textures the draw samples, done before it
    void FlushSampledClears()
    {
        if (pendingClears.empty() || !pso)
            return;
        for (const Shader* sh : { pso->vs.get(), pso->ps.get() })
        {
            if (!sh)
                continue;
            for (UINT i = 0; i < std::min<UINT>(sh->h.samplers, 16); i++)
            {
                const View* v = ViewFor(sh->h.texReg[i]);
                if (v && v->res && v->res->tex)
                    FlushClears(v->res->tex);
            }
        }
    }

    // The colour slots (past the first) the draw never writes and does not sample as the open pass has them: those may keep
    // the open pass's texture rather than end the pass for a new one. The renderer binds a sink as RT1 of draws that write no
    // alpha (gs_renderer.cpp), so a race picture swapped RT1 between the sink and the alpha-byte target draw by draw: on
    // Apple's tiled GPUs each new pass stores and reloads every target (about 130 passes a picture). GT4_SDL_KEEP=0: off.
    UINT KeepSlots()
    {
        static const bool on = !getenv("GT4_SDL_KEEP") || atoi(getenv("GT4_SDL_KEEP")) != 0;
        if (!on || nTargets < 2 || !pso)
            return 0;
        const auto& bs = pso->desc.BlendState;
        UINT keep = 0;
        for (UINT i = 1; i < nTargets && i < 4; i++)
            if (!(bs.IndependentBlendEnable ? bs.RenderTarget[i] : bs.RenderTarget[0]).RenderTargetWriteMask)
                keep |= 1u << i;
        return keep;
    }
    // whether the bound shaders read t through a texture table
    bool Samples(SDL_GPUTexture* t)
    {
        for (const Shader* sh : { pso->vs.get(), pso->ps.get() })
        {
            if (!sh)
                continue;
            for (UINT i = 0; i < std::min<UINT>(sh->h.samplers, 16); i++)
            {
                const View* v = ViewFor(sh->h.texReg[i]);
                if (v && v->res && v->res->tex == t)
                    return true;
            }
        }
        return false;
    }

    // GT4_SDL_STATS=1: the draws a second, and why any were dropped (a debugging aid)
    struct DrawStats { uint64_t all, noPso, noPass, noScissor, noPipe, done; };
    static DrawStats& Stats() { static DrawStats d{}; return d; }
    static void StatsTick()
    {
        static const bool on = getenv("GT4_SDL_STATS") != nullptr;
        static auto last = std::chrono::steady_clock::now();
        if (!on || std::chrono::steady_clock::now() - last < std::chrono::seconds(5))
            return;
        last = std::chrono::steady_clock::now();
        DrawStats& d = Stats();
        Log("d3d12 on sdl: draws %llu: %llu done, no pipeline state %llu, no pass %llu, empty scissor %llu, no pipeline %llu",
            (unsigned long long)d.all, (unsigned long long)d.done, (unsigned long long)d.noPso, (unsigned long long)d.noPass,
            (unsigned long long)d.noScissor, (unsigned long long)d.noPipe);
        d = {};
    }
    void Draw(const Cmd& c, bool indexed)
    {
        DrawStats& st = Stats();
        st.all++;
        perf::C().draws++;
        StatsTick();
        if (!pso) { st.noPso++; return; }
        FlushSampledClears();
        MakeSides();
        // GT4_SDL_PASSSPLIT=n (with GT4_SDL_PASSLOG): a logged pass ends every n draws, to see which of them take its time
        static const uint32_t split = getenv("GT4_SDL_PASSSPLIT") ? uint32_t(atoi(getenv("GT4_SDL_PASSSPLIT"))) : 0;
        if (split && perf::PassLog() && passDraws >= split)
            EndPasses();
        SDL_GPUTexture* const d4 = heldCopies.empty() && fetched.empty() ? nullptr : DstcTexture();
        if (!heldCopies.empty())
            MakeHeld(d4, true); // (the held copies this draw does not read as dstc: made before it, as the renderer had them)
        static const int keepNoDepth = host::ab::Mode("GT4_SDL_KEEP_NODEPTH", true);
        const bool noDepth = !pso->desc.DepthStencilState.DepthEnable && !pso->desc.DepthStencilState.StencilEnable && Ab(keepNoDepth);
        if (!Pass(rtv, nTargets, dsv, nullptr, nullptr, KeepSlots(), noDepth)) { st.noPass++; return; }
        uint32_t fetch = 0;
        if (d4)
        {
            fetch = FetchFor(d4);
            if (!fetch && !heldCopies.empty())
            {
                MakeHeld(); // (made after all, then the pass again)
                if (!Pass(rtv, nTargets, dsv, nullptr, nullptr, KeepSlots(), noDepth)) { st.noPass++; return; }
            }
        }
        if (ScissorEmpty()) { st.noScissor++; return; }
        if (perf::PassLog() && getenv("GT4_SDL_DRAWLOG"))
            Log("passlog:   draw %u x%u, scissor %ld,%ld-%ld,%ld, viewport %.0fx%.0f, ps %s", c.draw.count, c.draw.instances, long(scissor.left), long(scissor.top), long(scissor.right), long(scissor.bottom),
                viewport.Width, viewport.Height, pso && pso->ps ? pso->ps->entry.c_str() : "-");
        PipelineKey k{};
        k.strides[0] = vb[0].StrideInBytes, k.strides[1] = vb[1].StrideInBytes;
        k.prim = topology == D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP ? SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP
               : topology == D3D_PRIMITIVE_TOPOLOGY_LINELIST ? SDL_GPU_PRIMITIVETYPE_LINELIST
               : topology == D3D_PRIMITIVE_TOPOLOGY_LINESTRIP ? SDL_GPU_PRIMITIVETYPE_LINESTRIP
               : topology == D3D_PRIMITIVE_TOPOLOGY_POINTLIST ? SDL_GPU_PRIMITIVETYPE_POINTLIST : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        k.colors = nTargets;
        for (UINT i = 0; i < nTargets; i++)
            k.color[i] = FormatOf(rtv[i]);
        k.depth = open.depth ? openDepthFmt : SDL_GPU_TEXTUREFORMAT_INVALID;
        k.fetch = fetch;
        if (fetch)
            for (UINT i = 0; i < nTargets && i < open.n; i++)
                k.color[i] = open.fmt[i]; // (the pass's own formats: a kept slot's)
        SDL_GPUGraphicsPipeline* p;
        if (pso == lastPso && k == lastKey && !Rebind())
            p = lastPipe;
        else
        {
            const uint64_t t0 = perf::On() ? perf::Now() : 0;
            p = pso->For(k), lastPso = pso, lastKey = k, lastPipe = p;
            if (t0 && perf::Now() - t0 > 5000000ull)
                Log("sdl perf: a draw waited %.1f ms for its pipeline", double(perf::Now() - t0) / 1e6);
        }
        if (!p) { st.noPipe++; return; }
        st.done++;
        {
            const auto& ds = pso->desc.DepthStencilState;
            passDepthUsed |= ds.DepthEnable || ds.StencilEnable;
            const auto& bs = pso->desc.BlendState;
            for (UINT i = 0; i < nTargets && i < 4; i++)
                if ((bs.IndependentBlendEnable ? bs.RenderTarget[i] : bs.RenderTarget[0]).RenderTargetWriteMask)
                    passWrote |= 1u << i;
            passDraws++;
            if (perf::PassLog())
                for (const Shader* sh : { pso->vs.get(), pso->ps.get() })
                    for (UINT i = 0; sh && i < std::min<UINT>(sh->h.samplers, 16); i++)
                    {
                        const int pp = ParamFor(D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, i);
                        const View* v = pp >= 0 && tables[pp] ? ViewAt(SIZE_T(tables[pp])) : nullptr;
                        if (!v || !v->res || !v->res->tex || !(v->res->desc.Flags & (D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET | D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL)))
                            continue;
                        for (int k = 0; k < 6; k++)
                        {
                            if (passSampled[k] == v->res->tex)
                                break;
                            if (!passSampled[k]) { passSampled[k] = v->res->tex; break; }
                        }
                    }
        }
        if (p != boundPipe)
            SDL_BindGPUGraphicsPipeline(pass, p), boundPipe = p, perf::C().pipeSwitches++;
        perf::C().verts += uint64_t(c.draw.count) * std::max<UINT>(c.draw.instances, 1);
        ApplyView();
        if (dirtyBlend)
            SDL_SetGPUBlendConstants(pass, SDL_FColor{ blend[0], blend[1], blend[2], blend[3] }), dirtyBlend = false;
        if (!pso->layout.empty())
        {
            SDL_GPUBufferBinding vbs[2]{};
            UINT n = 0;
            for (UINT i = 0; i < 2; i++)
            {
                uint64_t off;
                SDL_GPUBuffer* b = vb[i].BufferLocation ? GpuBuffer(vb[i].BufferLocation, off) : nullptr;
                if (!b)
                    break;
                vbs[i] = { b, Uint32(off) }, n = i + 1;
            }
            if (n)
                if (Rebind() || bound.nVb != n || memcmp(bound.vb, vbs, sizeof(SDL_GPUBufferBinding) * n))
                    SDL_BindGPUVertexBuffers(pass, 0, vbs, n), memcpy(bound.vb, vbs, sizeof(SDL_GPUBufferBinding) * n), bound.nVb = n;
        }
        if (pso->vs)
            Bind(*pso->vs, 0);
        if (pso->ps)
            Bind(*pso->ps, 1);
        if (indexed)
        {
            uint64_t off;
            SDL_GPUBuffer* b = GpuBuffer(ib.BufferLocation, off);
            if (!b)
                return;
            SDL_GPUBufferBinding ibb{ b, Uint32(off) };
            const SDL_GPUIndexElementSize isz = ib.Format == DXGI_FORMAT_R32_UINT ? SDL_GPU_INDEXELEMENTSIZE_32BIT : SDL_GPU_INDEXELEMENTSIZE_16BIT;
            if (Rebind() || !bound.hasIb || bound.ib.buffer != ibb.buffer || bound.ib.offset != ibb.offset || bound.ibSize != isz)
                SDL_BindGPUIndexBuffer(pass, &ibb, isz), bound.ib = ibb, bound.ibSize = isz, bound.hasIb = true;
            SDL_DrawGPUIndexedPrimitives(pass, c.draw.count, c.draw.instances, c.draw.first, c.draw.base, c.draw.firstInstance);
        }
        else
            SDL_DrawGPUPrimitives(pass, c.draw.count, c.draw.instances, c.draw.first, c.draw.firstInstance);
    }

    void Clear(const Cmd& c, bool depth)
    {
        MakeHeld();
        const View* v = ViewAt(c.clear.view);
        if (!v || !v->res || !v->res->tex)
            return;
        if (!c.clear.rects)
        {
            const SDL_FColor col{ c.clear.color[0], c.clear.color[1], c.clear.color[2], c.clear.color[3] };
            const SIZE_T view = c.clear.view;
            if (!DeferClears())
            {
                if (depth)
                    Pass(nullptr, 0, view, nullptr, &c.clear.depth);
                else
                    Pass(&view, 1, 0, &col);
                // (the pass is left open: if the next draw's targets are these it carries on in it)
                return;
            }
            // Left pending, to be the load of the next pass that has the target (Pass): a pass of its own stored the
            // cleared target and the next one loaded it again, a whole target's memory twice on Apple's tiled GPUs.
            // A pass open on it ends here (what was drawn before the clear is stored as it was).
            const UINT mip = depth ? 0 : v->mip;
            // Of a target the open pass has, with draws in it already: drawn there, over all of it (GT4_SDL_CLEAR_IN_PASS=0:
            // the pass ends, and its targets are stored and loaded for the clear)
            static const int inPass = host::ab::Mode("GT4_SDL_CLEAR_IN_PASS", true);
            if (pass && passDraws && Ab(inPass) && SlotOf(v->res->tex, mip, depth, v->layer) != -2 && OpenFoldable()
                && std::max<UINT64>(v->res->desc.Width >> mip, 1) <= open.w && std::max<UINT>(v->res->desc.Height >> mip, 1) <= open.h
                && std::none_of(pendingClears.begin(), pendingClears.end(), [&](const PendingClear& pc) { return pc.tex == v->res->tex; }))
            {
                const D3D12_RECT all{ 0, 0, LONG(open.w), LONG(open.h) };
                const float k[4] = { depth ? c.clear.depth : col.r, col.g, col.b, col.a };
                DrawRectClear(&all, 1, SlotOf(v->res->tex, mip, depth, v->layer), k);
                return;
            }
            // Colours, then alpha bytes, both cleared whole: the two are a target's pair, so a pass that writes no alpha bytes has
            // them all the same (Pass, g_partner) and their clear is its load, not a pass of its own amid the scene that reads them
            static const int pairs = host::ab::Mode("GT4_SDL_CLEAR_PAIRS", true);
            if (!depth && !pendingClears.empty() && Ab(pairs))
                if (const PendingClear& pc = pendingClears.back(); v->res->fmt == SDL_GPU_TEXTUREFORMAT_R8_UNORM && !pc.depth && pc.rects.empty() && !mip && !pc.mip && pc.tex != v->res->tex
                    && pc.w == UINT(v->res->desc.Width) && pc.h == v->res->desc.Height)
                {
                    std::lock_guard lock(g_partnerM);
                    g_partner[pc.tex] = { v->res->tex, 0, v->res->fmt, pc.w, pc.h };
                }
            if (pass)
            {
                bool in = depth ? open.depth == v->res->tex && open.layer == v->layer : false;
                for (UINT i = 0; i < open.n && !in; i++)
                    in = open.color[i] == v->res->tex && open.mip[i] == mip;
                if (in)
                    ClosePass(), open = {};
            }
            std::erase_if(pendingClears, [&](const PendingClear& pc) { return !pc.rects.empty() && pc.tex == v->res->tex && pc.mip == mip && pc.depth == depth && pc.layer == v->layer; });
            for (PendingClear& pc : pendingClears)
                if (pc.tex == v->res->tex && pc.mip == mip && pc.depth == depth && pc.layer == v->layer)
                {
                    pc.color = col, pc.value = c.clear.depth;
                    return;
                }
            pendingClears.push_back({ v->res->tex, mip, depth, col, c.clear.depth, {}, v->res->fmt, UINT(std::max<UINT64>(v->res->desc.Width >> mip, 1)), std::max<UINT>(v->res->desc.Height >> mip, 1), v->layer });
            return;
        }
        // rectangles: drawn in the open pass when it has the target, else left pending for the next pass that has it
        if (DeferClears() && FoldRects())
        {
            const UINT mip = depth ? 0 : v->mip;
            const float k[4] = { depth ? c.clear.depth : c.clear.color[0], c.clear.color[1], c.clear.color[2], c.clear.color[3] };
            const int slot = pass ? SlotOf(v->res->tex, mip, depth, v->layer) : -2;
            const bool queued = std::any_of(pendingClears.begin(), pendingClears.end(), [&](const PendingClear& pc) { return pc.tex == v->res->tex; });
            if (slot != -2 && !queued && OpenFoldable())
            {
                PendingClear probe{ v->res->tex, mip, depth, {}, 0.0f, std::vector<D3D12_RECT>(l.rects.begin() + c.clear.at, l.rects.begin() + c.clear.at + c.clear.rects),
                                    v->res->fmt, UINT(std::max<UINT64>(v->res->desc.Width >> mip, 1)), std::max<UINT>(v->res->desc.Height >> mip, 1), v->layer };
                if (RectsFit(probe, open.w, open.h))
                {
                    DrawRectClear(&l.rects[c.clear.at], c.clear.rects, slot, k);
                    return;
                }
            }
            if (slot != -2)
                ClosePass(), open = {}; // (what was drawn before the clear is stored as it was)
            const SDL_FColor col{ c.clear.color[0], c.clear.color[1], c.clear.color[2], c.clear.color[3] };
            pendingClears.push_back({ v->res->tex, mip, depth, col, c.clear.depth,
                                      std::vector<D3D12_RECT>(l.rects.begin() + c.clear.at, l.rects.begin() + c.clear.at + c.clear.rects),
                                      v->res->fmt, UINT(std::max<UINT64>(v->res->desc.Width >> mip, 1)), std::max<UINT>(v->res->desc.Height >> mip, 1), v->layer });
            return;
        }
        // rectangles: a pass over the view alone, a draw of the clear colour (or depth) scissored to each
        const SIZE_T view = c.clear.view;
        if (!(depth ? Pass(nullptr, 0, view) : Pass(&view, 1, 0)))
            return;
        SDL_GPUGraphicsPipeline* p = ClearPipe(v->res->fmt, depth);
        if (!p)
            return;
        SDL_BindGPUGraphicsPipeline(pass, p);
        boundPipe = nullptr, dirtyView = true;
        SDL_GPUViewport vp{ 0, 0, float(open.w), float(open.h), 0, 1 };
        SDL_SetGPUViewport(pass, &vp);
        const float k[4] = { depth ? c.clear.depth : c.clear.color[0], c.clear.color[1], c.clear.color[2], c.clear.color[3] };
        SDL_PushGPUFragmentUniformData(cb, 0, k, sizeof k);
        pushed[1][0] = 0;
        for (UINT i = 0; i < c.clear.rects; i++)
        {
            const D3D12_RECT& r = l.rects[c.clear.at + i];
            const long x0 = std::clamp<long>(r.left, 0, long(open.w)), y0 = std::clamp<long>(r.top, 0, long(open.h));
            const long x1 = std::clamp<long>(r.right, x0, long(open.w)), y1 = std::clamp<long>(r.bottom, y0, long(open.h));
            if (x1 <= x0 || y1 <= y0)
                continue;
            SDL_Rect sr{ int(x0), int(y0), int(x1 - x0), int(y1 - y0) };
            SDL_SetGPUScissor(pass, &sr);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        }
    }

    void CopyBuffer(Resource* dst, uint64_t dstOff, Resource* src, uint64_t srcOff, uint64_t bytes)
    {
        MakeHeld();
        if (!dst || !src || !bytes)
            return;
        // the CPU's shadow of the destination (constant views read it)
        if (dst->wantShadow && dst->shadow.size() >= dstOff + bytes)
        {
            const uint8_t* from = src->cpu ? src->cpu + srcOff : src->shadow.size() >= srcOff + bytes ? src->shadow.data() + srcOff : nullptr;
            if (from)
                memcpy(dst->shadow.data() + dstOff, from, bytes);
        }
        if (dst->heap == D3D12_HEAP_TYPE_READBACK)
        {
            if (!src->buf || !dst->down)
                return;
            SDL_GPUBufferRegion from{ src->buf, Uint32(srcOff), Uint32(bytes) };
            SDL_GPUTransferBufferLocation to{ dst->down, Uint32(dstOff) };
            SDL_DownloadFromGPUBuffer(Copy("buf down"), &from, &to);
            return;
        }
        if (!dst->buf)
            return;
        std::erase_if(sides, [&](const Side& s) { return s.r == dst; });
        if (src->cpu)
        {
            const uint64_t at = StagedAt(src, srcOff);
            if (at == ~0ull)
                return Warn("a buffer copy from memory that was not staged");
            SDL_GPUTransferBufferLocation from{ stage, Uint32(at) };
            SDL_GPUBufferRegion to{ dst->buf, Uint32(dstOff), Uint32(bytes) };
            SDL_UploadToGPUBuffer(Copy("buf up"), &from, &to, false);
            return;
        }
        if (!src->buf)
            return;
        SDL_GPUBufferLocation from{ src->buf, Uint32(srcOff) }, to{ dst->buf, Uint32(dstOff) };
        SDL_CopyGPUBufferToBuffer(Copy("buf copy"), &from, &to, Uint32(bytes), false);
    }

    void CopyTexture(const Cmd& c)
    {
        if (!heldCopies.empty() && !(c.copyTex.dst.Type == D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX && c.copyTex.src.Type == D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX))
            MakeHeld();
        if (!pendingClears.empty())
        {
            if (auto* r = static_cast<Resource*>(c.copyTex.dst.pResource); r && r->tex)
                FlushClears(r->tex);
            if (auto* r = static_cast<Resource*>(c.copyTex.src.pResource); r && r->tex)
                FlushClears(r->tex);
        }
        const auto& d = c.copyTex.dst;
        const auto& s = c.copyTex.src;
        Resource* dr = static_cast<Resource*>(d.pResource);
        Resource* sr = static_cast<Resource*>(s.pResource);
        if (!dr || !sr)
            return;
        if (d.Type == D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX && s.Type == D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT)
        {
            // an upload: from the stage
            if (!dr->tex)
                return;
            const auto& fp = s.PlacedFootprint;
            const UINT bpp = FormatBytes(fp.Footprint.Format);
            UINT x0 = 0, y0 = 0, w = fp.Footprint.Width, h = fp.Footprint.Height;
            if (c.copyTex.hasBox)
                x0 = c.copyTex.box.left, y0 = c.copyTex.box.top, w = c.copyTex.box.right - x0, h = c.copyTex.box.bottom - y0;
            const uint64_t at = StagedAt(sr, fp.Offset);
            if (at == ~0ull)
                return Warn("a texture upload from memory that was not staged");
            const UINT mips = std::max<UINT>(dr->desc.MipLevels, 1);
            const uint64_t first = at + uint64_t(y0) * fp.Footprint.RowPitch + uint64_t(x0) * bpp;
            // SDL's Metal copy takes rows as packed (the region's width), whatever pixels_per_row says: D3D's rows are
            // RowPitch apart (256-byte aligned), so a texture under 64 texels wide came out with every other row
            // empty (the Driving Options popup's striped boxes). Rows not packed go one at a time.
            if (uint64_t(w) * bpp == fp.Footprint.RowPitch || h == 1)
            {
                SDL_GPUTextureTransferInfo from{ stage, Uint32(first), fp.Footprint.RowPitch / bpp, fp.Footprint.Height };
                SDL_GPUTextureRegion to{ dr->tex, d.SubresourceIndex % mips, d.SubresourceIndex / mips, c.copyTex.x, c.copyTex.y, c.copyTex.z, w, h, 1 };
                SDL_UploadToGPUTexture(Copy("tex up"), &from, &to, false);
            }
            else
                for (UINT row = 0; row < h; row++)
                {
                    SDL_GPUTextureTransferInfo from{ stage, Uint32(first + uint64_t(row) * fp.Footprint.RowPitch), w, 1 };
                    SDL_GPUTextureRegion to{ dr->tex, d.SubresourceIndex % mips, d.SubresourceIndex / mips, c.copyTex.x, c.copyTex.y + row, c.copyTex.z, w, 1, 1 };
                    SDL_UploadToGPUTexture(Copy("tex up rows"), &from, &to, false);
                }
            return;
        }
        if (d.Type == D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT && s.Type == D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX)
        {
            // a readback, or a picture into a buffer the shaders read (a cabin's sun map, cabin_sun.inl)
            if (!sr->tex || (!dr->down && !dr->buf))
                return;
            const auto& fp = d.PlacedFootprint;
            const UINT bpp = FormatBytes(fp.Footprint.Format);
            const UINT mips = std::max<UINT>(sr->desc.MipLevels, 1);
            UINT x0 = 0, y0 = 0, w = fp.Footprint.Width, h = fp.Footprint.Height;
            if (c.copyTex.hasBox)
                x0 = c.copyTex.box.left, y0 = c.copyTex.box.top, w = c.copyTex.box.right - x0, h = c.copyTex.box.bottom - y0;
            const uint64_t first = fp.Offset + uint64_t(c.copyTex.y) * fp.Footprint.RowPitch + uint64_t(c.copyTex.x) * bpp;
            if (!dr->down)
            {
                // (SDL copies a texture to its transfer buffers alone: through one, on the GPU, in this list's order)
                const uint64_t bytes = uint64_t(w) * h * bpp;
                if (uint64_t(w) * bpp != fp.Footprint.RowPitch || first + bytes > dr->desc.Width)
                    return Warn("a texture copy into a buffer that is not of whole rows (skipped)");
                static SDL_GPUTransferBuffer* through = nullptr;
                static uint64_t room = 0;
                if (room < bytes)
                {
                    if (through)
                        SDL_ReleaseGPUTransferBuffer(g_dev, through); // (SDL keeps it until the GPU is done with it)
                    SDL_GPUTransferBufferCreateInfo ti{ SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, Uint32(bytes), 0 };
                    through = SDL_CreateGPUTransferBuffer(g_dev, &ti), room = through ? bytes : 0;
                }
                if (!through)
                    return Warn("no memory for a texture copy into a buffer");
                SDL_GPUTextureRegion from{ sr->tex, s.SubresourceIndex % mips, s.SubresourceIndex / mips, x0, y0, 0, w, h, 1 };
                SDL_GPUTextureTransferInfo to{ through, 0, w, h };
                SDL_DownloadFromGPUTexture(Copy("tex to buf"), &from, &to);
                SDL_GPUTransferBufferLocation back{ through, 0 };
                SDL_GPUBufferRegion into{ dr->buf, Uint32(first), Uint32(bytes) };
                SDL_UploadToGPUBuffer(Copy("tex to buf"), &back, &into, false);
                return;
            }
            // (rows packed as SDL's Metal copy has them, else one at a time: see the upload above)
            if (uint64_t(w) * bpp == fp.Footprint.RowPitch || h == 1)
            {
                SDL_GPUTextureRegion from{ sr->tex, s.SubresourceIndex % mips, s.SubresourceIndex / mips, x0, y0, 0, w, h, 1 };
                SDL_GPUTextureTransferInfo to{ dr->down, Uint32(first), fp.Footprint.RowPitch / bpp, fp.Footprint.Height };
                SDL_DownloadFromGPUTexture(Copy("tex down"), &from, &to);
            }
            else
                for (UINT row = 0; row < h; row++)
                {
                    SDL_GPUTextureRegion from{ sr->tex, s.SubresourceIndex % mips, s.SubresourceIndex / mips, x0, y0 + row, 0, w, 1, 1 };
                    SDL_GPUTextureTransferInfo to{ dr->down, Uint32(first + uint64_t(row) * fp.Footprint.RowPitch), w, 1 };
                    SDL_DownloadFromGPUTexture(Copy("tex down rows"), &from, &to);
                }
            return;
        }
        if (d.Type == D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX && s.Type == D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX)
        {
            if (!sr->tex || !dr->tex)
                return;
            const UINT smips = std::max<UINT>(sr->desc.MipLevels, 1), dmips = std::max<UINT>(dr->desc.MipLevels, 1);
            const UINT smip = s.SubresourceIndex % smips;
            UINT x0 = 0, y0 = 0, w = UINT(std::max<UINT64>(sr->desc.Width >> smip, 1)), h = std::max<UINT>(sr->desc.Height >> smip, 1);
            if (c.copyTex.hasBox)
                x0 = c.copyTex.box.left, y0 = c.copyTex.box.top, w = c.copyTex.box.right - x0, h = c.copyTex.box.bottom - y0;
            const UINT dmip = d.SubresourceIndex % dmips;
            const UINT dw = UINT(std::max<UINT64>(dr->desc.Width >> dmip, 1)), dh = std::max<UINT>(dr->desc.Height >> dmip, 1);
            w = std::min(w, dw > c.copyTex.x ? dw - c.copyTex.x : 0), h = std::min(h, dh > c.copyTex.y ? dh - c.copyTex.y : 0);
            if (!w || !h)
                return;
            if (sr->fmt != dr->fmt)
                return Warn("a texture copy between formats (skipped)");
            SDL_GPUTextureLocation from{ sr->tex, smip, s.SubresourceIndex / smips, x0, y0, 0 };
            SDL_GPUTextureLocation to{ dr->tex, dmip, d.SubresourceIndex / dmips, c.copyTex.x, c.copyTex.y, c.copyTex.z };
            std::erase_if(fetched, [&](const auto& f) { return f.first == dr->tex || f.first == sr->tex; });
            if (FetchOn() && pass && smip == 0 && dmip == 0 && x0 == c.copyTex.x && y0 == c.copyTex.y && !c.copyTex.z && sr->tex != dr->tex)
                for (UINT i = 0; i < open.n && i < 2; i++)
                    if (open.color[i] == sr->tex && open.mip[i] == 0)
                    {
                        std::erase_if(heldCopies, [&](const HeldCopy& hc) { return hc.dst == dr->tex && hc.from.x == x0 && hc.from.y == y0 && hc.w == w && hc.h == h; });
                        heldCopies.push_back({ dr->tex, sr->tex, i, from, to, w, h });
                        perf::C().copiesHeld++;
                        if (perf::PassLog())
                            Log("passlog: copy of target %u held", i);
                        return;
                    }
            MakeHeld();
            if (perf::PassLog())
                Log("passlog: copy %p (%llux%u) %u,%u %ux%u -> %p (%llux%u) %u,%u%s", (void*)sr->tex, (unsigned long long)sr->desc.Width, sr->desc.Height, x0, y0, w, h, (void*)dr->tex,
                    (unsigned long long)dr->desc.Width, dr->desc.Height, c.copyTex.x, c.copyTex.y, pass ? " (a pass open)" : "");
            SDL_CopyGPUTextureToTexture(Copy("tex copy"), &from, &to, w, h, 1, false);
            return;
        }
        Warn("a texture copy of a kind not handled");
    }

    void CopyWhole(Resource* dst, Resource* src)
    {
        MakeHeld();
        if (dst)
            std::erase_if(fetched, [&](const auto& f) { return f.first == dst->tex; });
        if (!pendingClears.empty())
        {
            if (dst && dst->tex)
                FlushClears(dst->tex);
            if (src && src->tex)
                FlushClears(src->tex);
        }
        if (!dst || !src)
            return;
        if (dst->IsBuffer())
            return CopyBuffer(dst, 0, src, 0, std::min(dst->desc.Width, src->desc.Width));
        if (!dst->tex || !src->tex)
            return;
        if (dst->fmt != src->fmt)
            return Warn("a resource copy between formats (skipped)");
        if (perf::PassLog())
            Log("passlog: whole copy %p %llux%u -> %p %llux%u fmt %d", (void*)src->tex, (unsigned long long)src->desc.Width, src->desc.Height, (void*)dst->tex,
                (unsigned long long)dst->desc.Width, dst->desc.Height, int(dst->desc.Format));
        const UINT mips = std::min<UINT>(std::max<UINT>(dst->desc.MipLevels, 1), std::max<UINT>(src->desc.MipLevels, 1));
        for (UINT m = 0; m < mips; m++)
        {
            SDL_GPUTextureLocation from{ src->tex, m, 0, 0, 0, 0 }, to{ dst->tex, m, 0, 0, 0, 0 };
            const UINT w = UINT(std::max<UINT64>(std::min(dst->desc.Width, src->desc.Width) >> m, 1)), h = std::max<UINT>(std::min(dst->desc.Height, src->desc.Height) >> m, 1);
            SDL_CopyGPUTextureToTexture(Copy("whole"), &from, &to, w, h, 1, false);
        }
    }

    void Indirect(const Cmd& c)
    {
        // read on the CPU: the arguments and the count are in upload memory, written before the list ran
        CommandSignature* sig = c.indirect.sig;
        if (!sig || !c.indirect.args || !c.indirect.args->cpu)
            return Warn("indirect draws whose arguments the CPU cannot read");
        UINT n = c.indirect.most;
        if (c.indirect.count)
        {
            if (!c.indirect.count->cpu)
                return Warn("an indirect draw count the CPU cannot read");
            uint32_t k;
            memcpy(&k, c.indirect.count->cpu + c.indirect.countOff, 4);
            n = std::min(n, k);
        }
        const uint8_t* at = c.indirect.args->cpu + c.indirect.argsOff;
        for (UINT i = 0; i < n; i++, at += sig->desc.ByteStride)
        {
            const uint8_t* a = at;
            for (const D3D12_INDIRECT_ARGUMENT_DESC& d : sig->args)
                switch (d.Type)
                {
                case D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT_BUFFER_VIEW:
                    memcpy(&cbv[d.ConstantBufferView.RootParameterIndex], a, 8), a += 8;
                    break;
                case D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED:
                {
                    D3D12_DRAW_INDEXED_ARGUMENTS da;
                    memcpy(&da, a, sizeof da), a += sizeof da;
                    Cmd dc{};
                    dc.op = Op::DrawIndexed;
                    dc.draw = { da.IndexCountPerInstance, da.InstanceCount, da.StartIndexLocation, da.StartInstanceLocation, da.BaseVertexLocation };
                    Draw(dc, true);
                    break;
                }
                case D3D12_INDIRECT_ARGUMENT_TYPE_DRAW:
                {
                    D3D12_DRAW_ARGUMENTS da;
                    memcpy(&da, a, sizeof da), a += sizeof da;
                    Cmd dc{};
                    dc.op = Op::Draw;
                    dc.draw = { da.VertexCountPerInstance, da.InstanceCount, da.StartVertexLocation, da.StartInstanceLocation, 0 };
                    Draw(dc, false);
                    break;
                }
                default:
                    return Warn("an indirect argument of a kind not handled");
                }
        }
    }

    void Run()
    {
        // constant views into default-heap buffers: those buffers keep a CPU shadow from now on (filled by the copies into them)
        for (const Cmd& c : l.cmds)
            if (c.op == Op::Cbv)
            {
                uint64_t off;
                if (Resource* r = AtVa(c.bind.at, off); r && !r->cpu && !r->wantShadow && r->desc.Width <= (64u << 20))
                    r->wantShadow = true, r->shadow.assign(size_t(r->desc.Width), 0);
            }
        cb = SDL_AcquireGPUCommandBuffer(g_dev);
        if (!cb)
            return Warn("no command buffer");
        Stage();
        for (const Cmd& c : l.cmds)
            switch (c.op)
            {
            case Op::Draw: { perf::Timer t(perf::C().drawNs); Draw(c, false); } break;
            case Op::DrawIndexed: { perf::Timer t(perf::C().drawNs); Draw(c, true); } break;
            case Op::CopyBuffer: { perf::Timer t(perf::C().copyNs); CopyBuffer(c.copyBuf.dst, c.copyBuf.dstOff, c.copyBuf.src, c.copyBuf.srcOff, c.copyBuf.bytes); } break;
            case Op::CopyTexture: { perf::Timer t(perf::C().copyNs); CopyTexture(c); } break;
            case Op::CopyResource: { perf::Timer t(perf::C().copyNs); CopyWhole(c.copyRes.dst, c.copyRes.src); } break;
            case Op::Resolve: { perf::Timer t(perf::C().copyNs); CopyWhole(c.resolve.dst, c.resolve.src); } break;
            case Op::Topology: topology = c.topology; break;
            case Op::Viewport: viewport = c.viewport, dirtyView = true; break;
            case Op::Scissor: scissor = c.scissor, dirtyView = true; break;
            case Op::BlendFactor: memcpy(blend, c.blend, sizeof blend), dirtyBlend = true; break;
            case Op::Pso: pso = c.pso; break;
            case Op::Root:
                if (root != c.root)
                    root = c.root, memset(tables, 0, sizeof tables), memset(cbv, 0, sizeof cbv), memset(srv, 0, sizeof srv), memset(pushed, 0, sizeof pushed);
                break;
            case Op::Table: if (c.bind.param < 16) tables[c.bind.param] = c.bind.at; break;
            case Op::Cbv: if (c.bind.param < 16) cbv[c.bind.param] = c.bind.at; break;
            case Op::Srv: if (c.bind.param < 16) srv[c.bind.param] = c.bind.at; break;
            case Op::Constants:
                if (c.constants.param < 16)
                {
                    auto& w = rootWords[c.constants.param];
                    if (w.size() < c.constants.offset + c.constants.n)
                        w.resize(c.constants.offset + c.constants.n);
                    memcpy(w.data() + c.constants.offset, l.words.data() + c.constants.at, c.constants.n * 4);
                }
                break;
            case Op::Ib: ib = c.ib; break;
            case Op::Vb: if (c.vb.slot < 2) vb[c.vb.slot] = c.vb.view; break;
            case Op::Targets:
                nTargets = c.targets.n, memcpy(rtv, c.targets.rtv, sizeof rtv), dsv = c.targets.dsv;
                break;
            case Op::ClearColor: Clear(c, false); break;
            case Op::ClearDepth: Clear(c, true); break;
            case Op::Indirect: Indirect(c); break;
            }
        MakeHeld();
        fetched.clear();
        FlushClears();
        EndPasses();
    }
};

struct Queue final : Com<ID3D12CommandQueue>
{
    const bool copies;               // a copy queue, on a thread of its own (texture_upload.inl ArtUpload): nothing shared with the drawing thread's
    std::shared_ptr<Submitted> last; // its last command buffer
    explicit Queue(bool copies = false) : copies(copies) {}
    // ab_test.h: a picture's GPU time, to its block of 16; each two blocks side by side give one difference (the first pictures of
    // a block left out: they still wait for what the other side left)
    static void AbTime(unsigned picture, uint64_t ns)
    {
        static const double from = getenv("GT4_AB_FROM") ? atof(getenv("GT4_AB_FROM")) : 13.0;
        static unsigned at = ~0u, blockN = 0;
        static double sum = 0, prev = -1;
        static bool prevOn = false;
        static std::vector<double> diffs, sides[2];
        if (hal::GameSeconds() < from)
            return;
        const unsigned block = picture >> 4;
        if (block != at)
        {
            if (blockN >= 8)
            {
                const double v = sum / blockN / 1e6;
                const bool on = at & 1;
                sides[on].push_back(v);
                if (prev >= 0 && prevOn != on)
                    diffs.push_back(on ? v - prev : prev - v);
                prev = v, prevOn = on;
                if (diffs.size() >= 8 && diffs.size() % 8 == 0)
                {
                    std::vector<double> d = diffs;
                    std::sort(d.begin(), d.end());
                    const size_t cut = d.size() / 8;
                    double m = 0, q = 0, a[2]{};
                    for (size_t i = cut; i < d.size() - cut; i++) m += d[i];
                    m /= double(d.size() - 2 * cut);
                    for (size_t i = cut; i < d.size() - cut; i++) q += (d[i] - m) * (d[i] - m);
                    for (int s = 0; s < 2; s++) { for (double x : sides[s]) a[s] += x; a[s] /= double(std::max<size_t>(sides[s].size(), 1)); }
                    const double k = double(d.size() - 2 * cut);
                    Log("ab: %s: off %.2f, on %.2f ms a picture; on - off %+.3f ms (+- %.3f, %zu pairs)", host::ab::name, a[0], a[1], m, 2.0 * std::sqrt(q / std::max(k - 1, 1.0) / k), d.size());
                }
            }
            else
                prev = -1;
            at = block, blockN = 0, sum = 0;
        }
        if ((picture & 15) >= 3)
            sum += double(ns), blockN++;
    }
    void ExecuteCommandLists(UINT n, ID3D12CommandList* const* lists) override
    {
        if (const uint64_t f = perf::g_firstCmd.exchange(0, std::memory_order_relaxed))
            perf::C().recordNs += perf::Now() - f;
        if (!copies) // (the copy queue touches no drawing surface)
            zeroing::Flush();
        for (UINT i = 0; i < n; i++)
        {
            CommandList& l = *static_cast<CommandList*>(static_cast<ID3D12GraphicsCommandList*>(lists[i]));
            perf::C().lists++;
            Replayer r(l);
            r.ownStage = copies;
            {
                perf::Timer t(perf::C().replayNs);
                r.Run();
            }
            if (r.stage && copies)
                SDL_ReleaseGPUTransferBuffer(g_dev, r.stage);
            if (r.cb)
            {
                perf::Timer t(perf::C().submitNs);
                auto s = std::make_shared<Submitted>();
                s->fence = SDL_SubmitGPUCommandBufferAndAcquireFence(r.cb);
                (copies ? last : g_lastSubmit) = s;
                // GT4_SDL_GPUTIME=1 (with GT4_SDL_PERF): each list waited for at once, so the wait is about the GPU's time for it
                // (pictures come slower: a measuring aid)
                static const bool gpuTime = getenv("GT4_SDL_GPUTIME") != nullptr;
                if (gpuTime && s->fence && perf::On())
                {
                    const uint64_t t0 = perf::Now();
                    SDL_GPUFence* f = s->fence;
                    SDL_WaitForGPUFences(g_dev, true, &f, 1);
                    const uint64_t took = perf::Now() - t0;
                    perf::C().gpuNs += took;
                    if (host::ab::name)
                        AbTime(l.abPicture, took);
                }
            }
        }
    }
    HRESULT Signal(ID3D12Fence* fence, UINT64 value) override
    {
        Fence* f = static_cast<Fence*>(fence);
        std::lock_guard lock(f->m);
        f->pending.push_back({ value, copies ? last : g_lastSubmit });
        return S_OK;
    }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }
};

// ---- the device ----

struct Device final : Com<ID3D12Device>
{
    HRESULT CreateCommandQueue(const D3D12_COMMAND_QUEUE_DESC* desc, REFIID id, void** out) override { return Give<Queue, ID3D12CommandQueue>(new Queue(desc && desc->Type == D3D12_COMMAND_LIST_TYPE_COPY), id, out); }
    HRESULT CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE, REFIID id, void** out) override { return Give<Allocator, ID3D12CommandAllocator>(new Allocator, id, out); }
    HRESULT CreateCommandList(UINT, D3D12_COMMAND_LIST_TYPE, ID3D12CommandAllocator*, ID3D12PipelineState* pso, REFIID id, void** out) override
    {
        CommandList* l = new CommandList;
        if (pso)
            l->SetPipelineState(pso);
        return Give<CommandList, ID3D12GraphicsCommandList>(l, id, out);
    }
    HRESULT CreateGraphicsPipelineState(const D3D12_GRAPHICS_PIPELINE_STATE_DESC* desc, REFIID id, void** out) override
    {
        Pso* p = new Pso;
        p->desc = *desc;
        p->layout.assign(desc->InputLayout.pInputElementDescs, desc->InputLayout.pInputElementDescs + desc->InputLayout.NumElements);
        p->desc.InputLayout = {};
        p->desc.VS = p->desc.PS = {};
        p->desc.pRootSignature = nullptr;
        p->vs = ShaderFor(desc->VS);
        p->ps = ShaderFor(desc->PS);
        if (!p->vs || (desc->PS.pShaderBytecode && !p->ps))
        {
            p->Release();
            if (out)
                *out = nullptr;
            return E_FAIL;
        }
        p->Name();
        ahead::Queue(p);
        return Give<Pso, ID3D12PipelineState>(p, id, out);
    }
    HRESULT CheckFeatureSupport(D3D12_FEATURE feature, void* data, UINT) override
    {
        if (feature == D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS)
            static_cast<D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS*>(data)->NumQualityLevels = 0; // (no MSAA here yet)
        return E_FAIL;
    }
    HRESULT CreateDescriptorHeap(const D3D12_DESCRIPTOR_HEAP_DESC* desc, REFIID id, void** out) override
    {
        DescriptorHeap* h = new DescriptorHeap;
        h->desc = *desc;
        h->views.resize(std::max<UINT>(desc->NumDescriptors, 1));
        return Give<DescriptorHeap, ID3D12DescriptorHeap>(h, id, out);
    }
    UINT GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE) override { return sizeof(View); }
    HRESULT CreateRootSignature(UINT, const void* blob, SIZE_T size, REFIID id, void** out) override
    {
        const uint8_t* p = static_cast<const uint8_t*>(blob);
        uint32_t np, ns;
        if (size < 8)
            return E_INVALIDARG;
        memcpy(&np, p, 4), memcpy(&ns, p + 4, 4);
        if (size < 8 + np * sizeof(SerialParam) + ns * sizeof(SerialSampler))
            return E_INVALIDARG;
        RootSig* r = new RootSig;
        const SerialParam* sp = reinterpret_cast<const SerialParam*>(p + 8);
        for (uint32_t i = 0; i < np; i++)
        {
            RootParam rp{ D3D12_ROOT_PARAMETER_TYPE(sp[i].type), sp[i].reg, D3D12_SHADER_VISIBILITY(sp[i].vis) };
            memcpy(rp.ranges, sp[i].ranges, sizeof rp.ranges), rp.nRanges = std::min(sp[i].nRanges, 4u);
            r->params.push_back(rp);
        }
        const SerialSampler* ss = reinterpret_cast<const SerialSampler*>(p + 8 + np * sizeof(SerialParam));
        for (uint32_t i = 0; i < ns; i++)
            if (ss[i].d.ShaderRegister < 16)
                r->samplers[ss[i].d.ShaderRegister] = MakeSampler(ss[i].d);
        return Give<RootSig, ID3D12RootSignature>(r, id, out);
    }
    void CreateShaderResourceView(ID3D12Resource* r, const D3D12_SHADER_RESOURCE_VIEW_DESC* desc, D3D12_CPU_DESCRIPTOR_HANDLE at) override
    {
        View* v = ViewAt(at.ptr);
        *v = { static_cast<Resource*>(r), desc ? desc->Format : DXGI_FORMAT_UNKNOWN, desc && desc->ViewDimension == D3D12_SRV_DIMENSION_TEXTURE2D ? desc->Texture2D.MostDetailedMip : 0 };
        if (r && desc && desc->ViewDimension == D3D12_SRV_DIMENSION_BUFFER)
        {
            const UINT one = desc->Buffer.StructureByteStride ? desc->Buffer.StructureByteStride : std::max<UINT>(FormatBytes(desc->Format), 1);
            v->at = desc->Buffer.FirstElement * one, v->bytes = uint64_t(desc->Buffer.NumElements) * one;
        }
        v->array = desc && desc->ViewDimension == D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
        // (SDL has no views of another format: the texture is read as made)
        if (Resource* res = static_cast<Resource*>(r); res && res->tex && desc && desc->Format != DXGI_FORMAT_UNKNOWN && desc->Format != res->desc.Format)
        {
            char m[120];
            snprintf(m, sizeof m, "a shader resource view of format %d on a texture of format %d", int(desc->Format), int(res->desc.Format));
            Warn(m);
        }
    }
    void CreateRenderTargetView(ID3D12Resource* r, const D3D12_RENDER_TARGET_VIEW_DESC* desc, D3D12_CPU_DESCRIPTOR_HANDLE at) override
    {
        View* v = ViewAt(at.ptr);
        *v = { static_cast<Resource*>(r), desc ? desc->Format : DXGI_FORMAT_UNKNOWN, desc && desc->ViewDimension == D3D12_RTV_DIMENSION_TEXTURE2D ? desc->Texture2D.MipSlice : 0 };
    }
    void CreateDepthStencilView(ID3D12Resource* r, const D3D12_DEPTH_STENCIL_VIEW_DESC* desc, D3D12_CPU_DESCRIPTOR_HANDLE at) override
    {
        View* v = ViewAt(at.ptr);
        *v = { static_cast<Resource*>(r), desc ? desc->Format : DXGI_FORMAT_UNKNOWN, 0 };
        if (desc && desc->ViewDimension == D3D12_DSV_DIMENSION_TEXTURE2DARRAY)
            v->layer = desc->Texture2DArray.FirstArraySlice;
    }
    D3D12_RESOURCE_ALLOCATION_INFO GetResourceAllocationInfo(UINT, UINT n, const D3D12_RESOURCE_DESC* descs) override
    {
        D3D12_RESOURCE_ALLOCATION_INFO ai{ 0, 65536 };
        for (UINT i = 0; i < n; i++)
        {
            const D3D12_RESOURCE_DESC& d = descs[i];
            UINT64 bytes = d.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER ? d.Width : 0;
            if (d.Dimension != D3D12_RESOURCE_DIMENSION_BUFFER)
                for (UINT m = 0; m < std::max<UINT>(d.MipLevels, 1); m++)
                    bytes += std::max<UINT64>(d.Width >> m, 1) * std::max<UINT>(d.Height >> m, 1) * FormatBytes(d.Format) * std::max<UINT>(d.SampleDesc.Count, 1);
            ai.SizeInBytes += (bytes + 65535) & ~UINT64(65535);
        }
        return ai;
    }
    HRESULT CreateCommittedResource(const D3D12_HEAP_PROPERTIES* heap, D3D12_HEAP_FLAGS, const D3D12_RESOURCE_DESC* desc, D3D12_RESOURCE_STATES, const D3D12_CLEAR_VALUE*,
                                    REFIID id, void** out) override
    {
        Resource* r = Make(heap->Type, *desc);
        if (!r)
            return out ? (*out = nullptr, E_OUTOFMEMORY) : E_OUTOFMEMORY;
        return Give<Resource, ID3D12Resource>(r, id, out);
    }
    HRESULT CreateHeap(const D3D12_HEAP_DESC* desc, REFIID id, void** out) override
    {
        Heap* h = new Heap;
        h->desc = *desc;
        return Give<Heap, ID3D12Heap>(h, id, out);
    }
    HRESULT CreatePlacedResource(ID3D12Heap* heap, UINT64, const D3D12_RESOURCE_DESC* desc, D3D12_RESOURCE_STATES, const D3D12_CLEAR_VALUE*, REFIID id, void** out) override
    {
        // (made on its own: SDL places resources itself)
        Resource* r = Make(heap ? static_cast<Heap*>(heap)->desc.Properties.Type : D3D12_HEAP_TYPE_DEFAULT, *desc);
        if (!r)
            return out ? (*out = nullptr, E_OUTOFMEMORY) : E_OUTOFMEMORY;
        return Give<Resource, ID3D12Resource>(r, id, out);
    }
    HRESULT CreateFence(UINT64 initial, D3D12_FENCE_FLAGS, REFIID id, void** out) override
    {
        Fence* f = new Fence;
        f->done = initial;
        return Give<Fence, ID3D12Fence>(f, id, out);
    }
    void GetCopyableFootprints(const D3D12_RESOURCE_DESC* d, UINT first, UINT n, UINT64 base, D3D12_PLACED_SUBRESOURCE_FOOTPRINT* layouts, UINT* rows, UINT64* rowBytes,
                               UINT64* total) override
    {
        UINT64 at = base;
        const UINT mips = std::max<UINT>(d->MipLevels, 1);
        for (UINT i = 0; i < n; i++)
        {
            const UINT sub = first + i, m = sub % mips;
            const UINT w = d->Dimension == D3D12_RESOURCE_DIMENSION_BUFFER ? UINT(d->Width) : UINT(std::max<UINT64>(d->Width >> m, 1));
            const UINT h = d->Dimension == D3D12_RESOURCE_DIMENSION_BUFFER ? 1 : std::max<UINT>(d->Height >> m, 1);
            const UINT bpp = d->Dimension == D3D12_RESOURCE_DIMENSION_BUFFER ? 1 : FormatBytes(d->Format);
            const UINT pitch = (w * bpp + 255) & ~255u;
            at = (at + 511) & ~UINT64(511);
            if (layouts)
                layouts[i].Offset = at, layouts[i].Footprint = { d->Format, w, h, 1, pitch };
            if (rows)
                rows[i] = h;
            if (rowBytes)
                rowBytes[i] = UINT64(w) * bpp;
            at += UINT64(pitch) * h;
        }
        if (total)
            *total = at - base;
    }
    HRESULT CreateCommandSignature(const D3D12_COMMAND_SIGNATURE_DESC* desc, ID3D12RootSignature*, REFIID id, void** out) override
    {
        CommandSignature* s = new CommandSignature;
        s->desc = *desc;
        s->args.assign(desc->pArgumentDescs, desc->pArgumentDescs + desc->NumArgumentDescs);
        s->desc.pArgumentDescs = nullptr;
        return Give<CommandSignature, ID3D12CommandSignature>(s, id, out);
    }
    HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) override { return Com::GetPrivateData(id, size, data); }
    HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) override { return Com::SetPrivateDataInterface(id, value); }

    static Resource* Make(D3D12_HEAP_TYPE heap, const D3D12_RESOURCE_DESC& d)
    {
        Resource* r = new Resource;
        r->desc = d, r->heap = heap;
        if (d.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER)
        {
            if (!d.Width) // (Direct3D refuses an empty buffer, and the renderer counts on it)
                return delete r, nullptr;
            if (heap == D3D12_HEAP_TYPE_READBACK)
            {
                SDL_GPUTransferBufferCreateInfo ti{};
                ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
                ti.size = Uint32(d.Width);
                r->down = SDL_CreateGPUTransferBuffer(g_dev, &ti);
                if (!r->down)
                    return delete r, nullptr;
            }
            else
            {
                if (heap == D3D12_HEAP_TYPE_UPLOAD)
                {
                    r->cpu = static_cast<uint8_t*>(aligned_alloc(256, (size_t(d.Width) + 255) & ~size_t(255)));
                    if (!r->cpu)
                        return delete r, nullptr;
                }
                // a default-heap buffer small enough keeps a CPU copy from the start: constant buffer views read it, and
                // the copies that fill it can come before the first view
                if (heap == D3D12_HEAP_TYPE_DEFAULT && d.Width <= (16u << 20))
                    r->wantShadow = true, r->shadow.assign(size_t(d.Width), 0);
                SDL_GPUBufferCreateInfo bi{};
                bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_INDEX | SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ | SDL_GPU_BUFFERUSAGE_INDIRECT;
                bi.size = Uint32(std::max<UINT64>(d.Width, 4));
                r->buf = SDL_CreateGPUBuffer(g_dev, &bi);
                if (!r->buf)
                    return delete r, nullptr;
            }
            std::lock_guard lock(g_resMutex);
            if (!g_freeIds.empty())
                r->id = g_freeIds.back(), g_freeIds.pop_back(), g_byId[r->id] = r;
            else
                r->id = uint32_t(g_byId.size()), g_byId.push_back(r);
            return r;
        }
        const bool depth = (d.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL) != 0;
        r->fmt = TexFormat(d.Format, depth);
        if (r->fmt == SDL_GPU_TEXTUREFORMAT_INVALID)
        {
            // (told three times at most: the weather light asks for D24S8 again at every picture, and filled the log)
            char m[60];
            snprintf(m, sizeof m, "no texture format for DXGI format %d", int(d.Format));
            Warn(m);
            return delete r, nullptr;
        }
        if (d.SampleDesc.Count > 1)
            return delete r, nullptr; // (MSAA: not here yet)
        SDL_GPUTextureCreateInfo ti{};
        ti.type = d.DepthOrArraySize > 1 ? SDL_GPU_TEXTURETYPE_2D_ARRAY : SDL_GPU_TEXTURETYPE_2D;
        ti.format = r->fmt;
        ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        if (d.Flags & D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET)
            ti.usage |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        if (depth)
            ti.usage |= SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
        ti.width = std::max<UINT>(UINT(d.Width), 1), ti.height = std::max<UINT>(d.Height, 1); // (Metal has no 0 x 0 texture)
        ti.layer_count_or_depth = std::max<UINT>(d.DepthOrArraySize, 1);
        ti.num_levels = std::max<UINT>(d.MipLevels, 1);
        ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
        {
            perf::Timer tt(perf::C().texNs);
            r->tex = SDL_CreateGPUTexture(g_dev, &ti);
            perf::C().texMade++;
        }
        if (!r->tex)
        {
            Log("d3d12 on sdl: a %ux%u texture was not made: %s", ti.width, ti.height, SDL_GetError());
            return delete r, nullptr;
        }
        // D3D12 hands a committed texture out zeroed; Metal's holds whatever the memory had (a target drawn only in
        // part showed it: the Driving Options popup's striped boxes). Targets are cleared to 0 here. GT4_SDL_NOZERO=1: not.
        static const bool noZero = getenv("GT4_SDL_NOZERO") != nullptr;
        if (!noZero && (ti.usage & (SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)))
            zeroing::Add(r);
        // GT4_SDL_ZEROALL=1: other textures too, mip 0 of layer 0 (a test: a texture drawn before its upload lands shows black)
        static const bool zeroAll = getenv("GT4_SDL_ZEROALL") != nullptr;
        if (zeroAll && !(ti.usage & (SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)))
        {
            const Uint32 bytes = Uint32(ti.width * ti.height * std::max<UINT>(FormatBytes(d.Format), 1));
            SDL_GPUTransferBufferCreateInfo bi{ SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0 };
            if (SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(g_dev, &bi))
            {
                if (void* m = SDL_MapGPUTransferBuffer(g_dev, tb, false))
                {
                    memset(m, 0, bytes);
                    SDL_UnmapGPUTransferBuffer(g_dev, tb);
                    if (SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g_dev))
                    {
                        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
                        SDL_GPUTextureTransferInfo from{ tb, 0, ti.width, ti.height };
                        SDL_GPUTextureRegion to{ r->tex, 0, 0, 0, 0, 0, ti.width, ti.height, 1 };
                        SDL_UploadToGPUTexture(cp, &from, &to, false);
                        SDL_EndGPUCopyPass(cp);
                        SDL_SubmitGPUCommandBuffer(cb);
                    }
                }
                SDL_ReleaseGPUTransferBuffer(g_dev, tb);
            }
        }
        return r;
    }
};

Device* g_device = nullptr;
Queue* g_queue = nullptr;

// ---- D3DCompile: HLSL -> SPIR-V (glslang) -> Metal (SPIRV-Cross) ----

std::once_flag g_glslangOnce;

// D3D's Load returns 0 past a texture's edge; Metal's read() is undefined there. GT4_SDL_BOUND=1: every read() goes
// through a bounds-checked one (off by default: it cost about 10% in the rain, and no picture was found that needs it;
// the shader clamps its own reads).
std::string BoundedReads(const std::string& msl)
{
    static const bool off = !getenv("GT4_SDL_BOUND") || *getenv("GT4_SDL_BOUND") == '0';
    static const std::string kUsing = "using namespace metal;\n";
    const size_t at = msl.find(kUsing);
    if (off || at == std::string::npos)
        return msl;
    static const char* const kHelpers =
        "template<typename T, access A> inline vec<T, 4> gt4_read(texture2d<T, A> t, uint2 c, uint l = 0) { return c.x < t.get_width(l) && c.y < t.get_height(l) ? t.read(c, l) : vec<T, 4>(0); }\n"
        "template<typename T, access A> inline vec<T, 4> gt4_read(texture2d_ms<T, A> t, uint2 c, uint s) { return c.x < t.get_width() && c.y < t.get_height() ? t.read(c, s) : vec<T, 4>(0); }\n"
        "template<typename T, access A> inline T gt4_read(depth2d<T, A> t, uint2 c, uint l = 0) { return c.x < t.get_width(l) && c.y < t.get_height(l) ? t.read(c, l) : T(0); }\n"
        "template<typename T, access A> inline T gt4_read(depth2d_ms<T, A> t, uint2 c, uint s) { return c.x < t.get_width() && c.y < t.get_height() ? t.read(c, s) : T(0); }\n";
    static const std::regex read(R"(\b([A-Za-z_][A-Za-z0-9_]*)\.read\()");
    const size_t from = at + kUsing.size();
    return msl.substr(0, from) + kHelpers + std::regex_replace(msl.substr(from), read, "gt4_read($1, ");
}

std::string CompileMsl(const char* src, size_t len, const D3D_SHADER_MACRO* defines, const char* entry, bool fragment, ShaderHeader& h, std::string& err)
{
    std::call_once(g_glslangOnce, [] { glslang_initialize_process(); });
    std::string preamble = "#define GT4_SDL_BUFFERS 1\n"; // (no typed buffers, and structs as Metal packs them: envlight_hlsl.h)
    for (const D3D_SHADER_MACRO* d = defines; d && d->Name; d++)
        preamble += std::string("#define ") + d->Name + " " + (d->Definition ? d->Definition : "1") + "\n";
    const std::string code(src, len);
    glslang_input_t in{};
    in.language = GLSLANG_SOURCE_HLSL;
    in.stage = fragment ? GLSLANG_STAGE_FRAGMENT : GLSLANG_STAGE_VERTEX;
    in.client = GLSLANG_CLIENT_VULKAN;
    in.client_version = GLSLANG_TARGET_VULKAN_1_2;
    in.target_language = GLSLANG_TARGET_SPV;
    in.target_language_version = GLSLANG_TARGET_SPV_1_5;
    in.code = code.c_str();
    in.default_version = 100;
    in.default_profile = GLSLANG_NO_PROFILE;
    in.messages = glslang_messages_t(GLSLANG_MSG_DEFAULT_BIT | GLSLANG_MSG_READ_HLSL_BIT | GLSLANG_MSG_SPV_RULES_BIT | GLSLANG_MSG_VULKAN_RULES_BIT);
    in.resource = glslang_default_resource();
    glslang_shader_t* sh = glslang_shader_create(&in);
    glslang_shader_set_entry_point(sh, entry);
    glslang_shader_set_preamble(sh, preamble.c_str());
    std::vector<unsigned> spirv;
    if (!glslang_shader_preprocess(sh, &in) || !glslang_shader_parse(sh, &in))
    {
        err = glslang_shader_get_info_log(sh);
        glslang_shader_delete(sh);
        return {};
    }
    glslang_program_t* prog = glslang_program_create();
    glslang_program_add_shader(prog, sh);
    if (!glslang_program_link(prog, in.messages))
    {
        err = glslang_program_get_info_log(prog);
        glslang_program_delete(prog), glslang_shader_delete(sh);
        return {};
    }
    glslang_program_SPIRV_generate(prog, in.stage);
    spirv.resize(glslang_program_SPIRV_get_size(prog));
    glslang_program_SPIRV_get(prog, spirv.data());
    glslang_program_delete(prog), glslang_shader_delete(sh);

    spvc_context ctx = nullptr;
    spvc_context_create(&ctx);
    spvc_parsed_ir ir = nullptr;
    spvc_compiler comp = nullptr;
    std::string out;
    const SpvExecutionModel model = fragment ? SpvExecutionModelFragment : SpvExecutionModelVertex;
    if (spvc_context_parse_spirv(ctx, spirv.data(), spirv.size(), &ir) == SPVC_SUCCESS &&
        spvc_context_create_compiler(ctx, SPVC_BACKEND_MSL, ir, SPVC_CAPTURE_MODE_TAKE_OWNERSHIP, &comp) == SPVC_SUCCESS)
    {
        spvc_compiler_options opts = nullptr;
        spvc_compiler_create_compiler_options(comp, &opts);
        spvc_compiler_options_set_uint(opts, SPVC_COMPILER_OPTION_MSL_VERSION, SPVC_MAKE_MSL_VERSION(2, 3, 0));
        spvc_compiler_options_set_uint(opts, SPVC_COMPILER_OPTION_MSL_PLATFORM, SPVC_MSL_PLATFORM_MACOS);
        spvc_compiler_options_set_bool(opts, SPVC_COMPILER_OPTION_MSL_FRAMEBUFFER_FETCH_SUBPASS, SPVC_TRUE); // (DSTC_FETCH: [[color(n)]])
        spvc_compiler_install_compiler_options(comp, opts);
        spvc_resources res = nullptr;
        spvc_compiler_create_shader_resources(comp, &res);
        const spvc_reflected_resource* list;
        size_t n;
        const auto add = [&](uint32_t binding, uint32_t buffer, uint32_t texture, uint32_t sampler) {
            spvc_msl_resource_binding b;
            spvc_msl_resource_binding_init(&b);
            b.stage = model, b.desc_set = 0, b.binding = binding, b.msl_buffer = buffer, b.msl_texture = texture, b.msl_sampler = sampler;
            spvc_compiler_msl_add_resource_binding(comp, &b);
        };
        // uniform buffers in register order, slots 0..; then storage buffers after them
        std::vector<std::pair<uint32_t, spvc_reflected_resource>> ubs, sbs;
        spvc_resources_get_resource_list_for_type(res, SPVC_RESOURCE_TYPE_UNIFORM_BUFFER, &list, &n);
        for (size_t i = 0; i < n; i++)
            ubs.push_back({ spvc_compiler_get_decoration(comp, list[i].id, SpvDecorationBinding), list[i] });
        spvc_resources_get_resource_list_for_type(res, SPVC_RESOURCE_TYPE_STORAGE_BUFFER, &list, &n);
        for (size_t i = 0; i < n; i++)
            sbs.push_back({ spvc_compiler_get_decoration(comp, list[i].id, SpvDecorationBinding), list[i] });
        std::sort(ubs.begin(), ubs.end(), [](auto& a, auto& b) { return a.first < b.first; });
        std::sort(sbs.begin(), sbs.end(), [](auto& a, auto& b) { return a.first < b.first; });
        // glslang gives b2, t2 and s2 the same binding, 2: each class is moved to its own range first, so the
        // remaps below can't overwrite each other (a texture's at binding 2 took cbuffer S2's buffer slot, and the
        // native shapes' vertex shader read its constants from cbuffer C)
        constexpr uint32_t kUbo = 1000, kSampler = 2000, kTexture = 3000;
        h.nUniform = uint32_t(std::min<size_t>(ubs.size(), 4));
        for (uint32_t i = 0; i < h.nUniform; i++)
        {
            size_t size = 0;
            spvc_compiler_get_declared_struct_size(comp, spvc_compiler_get_type_handle(comp, ubs[i].second.base_type_id), &size);
            h.uniformReg[i] = ubs[i].first, h.uniformSize[i] = uint32_t(size);
            spvc_compiler_set_decoration(comp, ubs[i].second.id, SpvDecorationBinding, kUbo + ubs[i].first);
            add(kUbo + ubs[i].first, i, 0, 0);
        }
        h.nStorage = uint32_t(std::min<size_t>(sbs.size(), 8));
        for (uint32_t i = 0; i < h.nStorage; i++)
            h.storageReg[i] = sbs[i].first, add(sbs[i].first, h.nUniform + i, 0, 0);
        // textures and samplers keep their register numbers (slot n: t<n> with s<n>); of a shader with registers past the
        // 16 slots there are, the textures it has take the slots in order (its samplers keep theirs: slot n is bound with s<n>)
        uint32_t slots = 0;
        for (uint32_t i = 0; i < 16; i++)
            h.texReg[i] = i;
        // (the render target read where it is drawn, DSTC_FETCH: by its number. It has no register, so 0, and with that it had
        // t0's place: the variant for target 1 read target 0's red for the alpha byte)
        spvc_resources_get_resource_list_for_type(res, SPVC_RESOURCE_TYPE_SUBPASS_INPUT, &list, &n);
        for (size_t i = 0; i < n; i++)
            spvc_compiler_set_decoration(comp, list[i].id, SpvDecorationBinding, 4000 + uint32_t(i));
        std::vector<uint32_t> regs; // (of the textures it reads: gs.hlsl declares others at the same registers)
        spvc_set active = nullptr;
        spvc_resources read = nullptr;
        spvc_compiler_get_active_interface_variables(comp, &active);
        spvc_compiler_create_shader_resources_for_active_variables(comp, &read, active);
        spvc_resources_get_resource_list_for_type(read, SPVC_RESOURCE_TYPE_SEPARATE_IMAGE, &list, &n);
        for (size_t i = 0; i < n; i++)
            regs.push_back(spvc_compiler_get_decoration(comp, list[i].id, SpvDecorationBinding));
        std::sort(regs.begin(), regs.end());
        // (a texture read both with and without comparing is two of glslang's, at one register: a slot each)
        if (getenv("GT4_SDL_REGLOG"))
        {
            std::string t;
            for (const uint32_t x : regs)
                t += " t" + std::to_string(x);
            Log("reglog: %s:%s", entry, t.c_str());
        }
        const bool packed = !regs.empty() && (regs.back() >= 16 || std::adjacent_find(regs.begin(), regs.end()) != regs.end());
        std::map<uint32_t, uint32_t> seen; // (how many of a register's textures have had their slots)
        for (size_t i = 0; packed && i < regs.size() && i < 16; i++)
            h.texReg[i] = regs[i];
        for (spvc_resource_type t : { SPVC_RESOURCE_TYPE_SEPARATE_IMAGE, SPVC_RESOURCE_TYPE_SEPARATE_SAMPLERS, SPVC_RESOURCE_TYPE_SAMPLED_IMAGE })
        {
            spvc_resources_get_resource_list_for_type(packed ? read : res, t, &list, &n);
            for (size_t i = 0; i < n; i++)
            {
                const uint32_t b = spvc_compiler_get_decoration(comp, list[i].id, SpvDecorationBinding);
                if (t == SPVC_RESOURCE_TYPE_SEPARATE_SAMPLERS)
                    spvc_compiler_set_decoration(comp, list[i].id, SpvDecorationBinding, kSampler + b), add(kSampler + b, 0, b, b);
                else
                {
                    uint32_t at = b;
                    if (packed)
                    {
                        at = uint32_t(std::find(regs.begin(), regs.end(), b) - regs.begin()) + seen[b]++;
                        spvc_compiler_set_decoration(comp, list[i].id, SpvDecorationBinding, kTexture + at), add(kTexture + at, 0, at, at);
                    }
                    else
                        add(b, 0, b, b);
                    slots = std::max(slots, at + 1);
                    continue;
                }
                slots = std::max(slots, b + 1);
            }
        }
        h.samplers = slots;
        const char* msl = nullptr;
        if (spvc_compiler_compile(comp, &msl) == SPVC_SUCCESS && msl)
        {
            // SDL compiles MSL with Metal's defaults: fast maths, fusing multiplies into adds where D3D keeps `precise`
            // (the GS's exact byte maths). Relaxed maths and no contraction: safe maths cost half the speed in the rain
            // (wet Tsukuba ran at half speed at render scale 2), relaxed costs nothing. GT4_SDL_FASTMATH=1: as SDL has it.
            // GT4_SDL_FPMODE=safe|relaxed|fast, GT4_SDL_FPCONTRACT=off|on|fast: the two pragmas (tests)
            static const bool fast = getenv("GT4_SDL_FASTMATH") != nullptr;
            static const std::string mode = getenv("GT4_SDL_FPMODE") ? getenv("GT4_SDL_FPMODE") : "relaxed";
            static const std::string contract = getenv("GT4_SDL_FPCONTRACT") ? getenv("GT4_SDL_FPCONTRACT") : "off";
            out = fast ? std::string(msl) : "#pragma METAL fp math_mode(" + mode + ")\n#pragma METAL fp contract(" + contract + ")\n" + msl;
            // Metal wants a target read as the type it is written with: the alpha bytes' is one number (gs.hlsl PO), where
            // SPIRV-Cross always reads four
            if (out.find("float4 dstFetch [[color(1)]]") != std::string::npos)
            {
                static const std::regex type(R"(\bfloat4 dstFetch\b)"), first(R"(\bdstFetch\.x\b)");
                out = std::regex_replace(std::regex_replace(out, type, "float dstFetch"), first, "dstFetch");
            }
            out = BoundedReads(out);
            const char* name = spvc_compiler_get_cleansed_entry_point_name(comp, entry, model);
            err = name ? name : entry; // (the caller takes the entry point's name from here)
        }
        else
            err = spvc_context_get_last_error_string(ctx);
    }
    else
        err = spvc_context_get_last_error_string(ctx);
    spvc_context_destroy(ctx);
    return out;
}
}

// ---- the API's free functions ----

HRESULT D3D12SerializeRootSignature(const D3D12_ROOT_SIGNATURE_DESC* desc, D3D_ROOT_SIGNATURE_VERSION, ID3DBlob** blob, ID3DBlob** errors)
{
    if (errors)
        *errors = nullptr;
    std::vector<uint8_t> b(8);
    const uint32_t np = desc->NumParameters, ns = desc->NumStaticSamplers;
    memcpy(b.data(), &np, 4), memcpy(b.data() + 4, &ns, 4);
    for (uint32_t i = 0; i < np; i++)
    {
        const D3D12_ROOT_PARAMETER& p = desc->pParameters[i];
        SerialParam s{ uint32_t(p.ParameterType), 0, uint32_t(p.ShaderVisibility) };
        if (p.ParameterType == D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE)
        {
            s.reg = p.DescriptorTable.NumDescriptorRanges ? p.DescriptorTable.pDescriptorRanges[0].BaseShaderRegister : 0;
            UINT next = 0;
            for (UINT k = 0; k < p.DescriptorTable.NumDescriptorRanges; k++)
            {
                const D3D12_DESCRIPTOR_RANGE& g = p.DescriptorTable.pDescriptorRanges[k];
                const UINT at = g.OffsetInDescriptorsFromTableStart == 0xFFFFFFFFu ? next : g.OffsetInDescriptorsFromTableStart;
                next = at + g.NumDescriptors;
                if (g.RangeType == D3D12_DESCRIPTOR_RANGE_TYPE_SRV && s.nRanges < 4)
                    s.ranges[s.nRanges++] = { g.BaseShaderRegister, g.NumDescriptors, at };
            }
        }
        else if (p.ParameterType == D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS)
            s.reg = p.Constants.ShaderRegister;
        else
            s.reg = p.Descriptor.ShaderRegister;
        b.insert(b.end(), reinterpret_cast<const uint8_t*>(&s), reinterpret_cast<const uint8_t*>(&s) + sizeof s);
    }
    for (uint32_t i = 0; i < ns; i++)
    {
        SerialSampler s{ desc->pStaticSamplers[i] };
        b.insert(b.end(), reinterpret_cast<const uint8_t*>(&s), reinterpret_cast<const uint8_t*>(&s) + sizeof s);
    }
    *blob = MakeBlob(b.data(), b.size());
    return S_OK;
}

HRESULT D3DCreateBlob(SIZE_T size, ID3DBlob** blob)
{
    Blob* b = new Blob;
    b->bytes.resize(size);
    *blob = b;
    return S_OK;
}

HRESULT D3DCompile(LPCVOID src, SIZE_T size, LPCSTR srcName, const D3D_SHADER_MACRO* defines, ID3DInclude*, LPCSTR entry, LPCSTR target, UINT, UINT, ID3DBlob** code, ID3DBlob** errors)
{
    *code = nullptr;
    if (errors)
        *errors = nullptr;
    const bool fragment = target && target[0] == 'p';
    ShaderHeader h{};
    memcpy(h.magic, "GMS5", 4);
    h.what = Hash(srcName ? srcName : "", srcName ? strlen(srcName) : 0);
    const auto what = [&](const char* s) { h.what = (h.what ^ Hash(s ? s : "", s ? strlen(s) + 1 : 1)) * 0x100000001B3ull; };
    what(entry), what(target);
    for (const D3D_SHADER_MACRO* d = defines; d && d->Name; d++)
        what(d->Name), what(d->Definition);
    h.stage = fragment;
    std::string err;
    const std::string msl = CompileMsl(static_cast<const char*>(src), size, defines, entry, fragment, h, err);
    if (msl.empty())
    {
        if (errors)
            *errors = MakeBlob(err.c_str(), err.size() + 1);
        return E_FAIL;
    }
    const std::string name = err; // (the Metal entry point's name)
    // a pixel shader that reads dstc: its variants that read the render target where they draw instead (DSTC_FETCH, gs.hlsl)
    std::string fetch[2];
    if (fragment && msl.find("dstc") != std::string::npos && std::string_view(static_cast<const char*>(src), size).find("DSTC_FETCH") != std::string_view::npos)
        for (int k = 0; k < 2; k++)
        {
            std::vector<D3D_SHADER_MACRO> more;
            for (const D3D_SHADER_MACRO* d = defines; d && d->Name; d++)
                more.push_back(*d);
            more.push_back({ "DSTC_FETCH", k ? "1" : "0" }), more.push_back({ nullptr, nullptr });
            ShaderHeader hk = h;
            std::string e2;
            fetch[k] = CompileMsl(static_cast<const char*>(src), size, more.data(), entry, true, hk, e2);
            if (fetch[k].empty())
                Log("d3d12 on sdl: %s reading target %d where it draws did not compile: %s", entry, k, e2.c_str());
            else if (e2 != name || hk.samplers != h.samplers || hk.nUniform != h.nUniform || hk.nStorage != h.nStorage)
                fetch[k].clear(); // (laid out differently: not used)
        }
    h.entryLen = uint32_t(name.size()), h.srcLen = uint32_t(msl.size());
    h.fetchLen[0] = uint32_t(fetch[0].size()), h.fetchLen[1] = uint32_t(fetch[1].size());
    std::vector<uint8_t> b(sizeof h + name.size() + msl.size() + fetch[0].size() + fetch[1].size());
    memcpy(b.data(), &h, sizeof h);
    memcpy(b.data() + sizeof h, name.data(), name.size());
    memcpy(b.data() + sizeof h + name.size(), msl.data(), msl.size());
    memcpy(b.data() + sizeof h + name.size() + msl.size(), fetch[0].data(), fetch[0].size());
    memcpy(b.data() + sizeof h + name.size() + msl.size() + fetch[0].size(), fetch[1].data(), fetch[1].size());
    *code = MakeBlob(b.data(), b.size());
    return S_OK;
}
// the CAMetalLayer under the window's content view (SDL's Metal view is a subview of it): its drawable count
static void SetDrawables(SDL_Window* window, int n)
{
    void* nswin = SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    if (!nswin)
        return Log("d3d12 on sdl: no Cocoa window for the drawable count");
    const auto obj = reinterpret_cast<void* (*)(void*, void*)>(objc_msgSend);
    const auto isKind = reinterpret_cast<signed char (*)(void*, void*, void*)>(objc_msgSend);
    const auto setCount = reinterpret_cast<void (*)(void*, void*, unsigned long)>(objc_msgSend);
    const auto count = reinterpret_cast<unsigned long (*)(void*, void*)>(objc_msgSend);
    const auto at = reinterpret_cast<void* (*)(void*, void*, unsigned long)>(objc_msgSend);
    void* metalLayer = objc_getClass("CAMetalLayer");
    std::vector<void*> views{ obj(nswin, sel_registerName("contentView")) };
    for (size_t k = 0; k < views.size() && k < 64; k++)
    {
        if (!views[k])
            continue;
        void* layer = obj(views[k], sel_registerName("layer"));
        if (layer && metalLayer && isKind(layer, sel_registerName("isKindOfClass:"), metalLayer))
        {
            setCount(layer, sel_registerName("setMaximumDrawableCount:"), (unsigned long)n);
            return Log("d3d12 on sdl: %d drawables", n);
        }
        void* subs = obj(views[k], sel_registerName("subviews"));
        const unsigned long c = subs ? count(subs, sel_registerName("count")) : 0;
        for (unsigned long i = 0; i < c; i++)
            views.push_back(at(subs, sel_registerName("objectAtIndex:"), i));
    }
    Log("d3d12 on sdl: no Metal layer found for the drawable count");
}


// The screen lock (sdl_host.cpp) makes 2 the count for a window with vsync on: each picture is ready in the refresh it is
// shown after, so a third only ever held a queue. In full screen it must be 3: macOS hands the pictures to the screen
// itself there, and with 2 each came back only every second refresh, for seconds at a time (races at 30 fps, 150 ms from
// a step to the screen; 50-66 with 3). Looked at with every present, as full screen comes and goes.
static void DrawablesFor(SDL_Window* window)
{
    static const int fixed = [] { const char* e = getenv("GT4_SDL_DRAWABLES"); const int n = e ? atoi(e) : 0; return n == 2 || n == 3 ? n : 0; }();
    static int now = 0; // (0: macOS's own, 3)
    const int want = fixed ? fixed : !GetSettings().vsync || !ScreenLockOn() || FullscreenOrGoing() || (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) ? 3 : 2;
    if (want == (now ? now : 3))
        return;
    now = want;
    SetDrawables(window, want);
}

// ---- for the Mac's presenter (d3d12_sdl.h) ----

namespace gpu_shim
{
bool Start(SDL_Window* window, bool debug)
{
    if (g_dev)
        return true;
    g_dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL, debug, "metal");
    if (!g_dev)
        return Log("d3d12 on sdl: no GPU device: %s", SDL_GetError()), false;
    ahead::Start();
    if (window && !SDL_ClaimWindowForGPUDevice(g_dev, window))
        return Log("d3d12 on sdl: the window is not the GPU's: %s", SDL_GetError()), false;
    // vsync off (the settings' vsync = 0): pictures shown as they come, tearing allowed
    if (window && !GetSettings().vsync)
    {
        const SDL_GPUPresentMode mode = SDL_WindowSupportsGPUPresentMode(g_dev, window, SDL_GPU_PRESENTMODE_IMMEDIATE) ? SDL_GPU_PRESENTMODE_IMMEDIATE
                                      : SDL_WindowSupportsGPUPresentMode(g_dev, window, SDL_GPU_PRESENTMODE_MAILBOX)  ? SDL_GPU_PRESENTMODE_MAILBOX
                                                                                                                       : SDL_GPU_PRESENTMODE_VSYNC;
        if (!SDL_SetGPUSwapchainParameters(g_dev, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode))
            Log("d3d12 on sdl: vsync stays on: %s", SDL_GetError());
    }
    // GT4_SDL_DRAWABLES=2|3: the window layer's drawables (CAMetalLayer maximumDrawableCount; macOS's default 3).
    // With vsync on, each picture waited behind two others shown or queued: 2 takes a refresh off the latency.
    // (the presents set it: DrawablesFor)
    // GT4_SDL_INFLIGHT=n: frames the CPU may run ahead of the GPU (SDL's default 2, at most 3)
    if (const char* e = getenv("GT4_SDL_INFLIGHT"); e && atoi(e) >= 1 && atoi(e) <= 3)
        SDL_SetGPUAllowedFramesInFlight(g_dev, Uint32(atoi(e)));
    g_device = new ::Device;
    g_queue = new ::Queue;
    SDL_GPUTextureCreateInfo ti{};
    ti.type = SDL_GPU_TEXTURETYPE_2D, ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ti.width = ti.height = 1, ti.layer_count_or_depth = ti.num_levels = 1;
    g_blank = SDL_CreateGPUTexture(g_dev, &ti);
    ti.type = SDL_GPU_TEXTURETYPE_2D_ARRAY, ti.layer_count_or_depth = 4;
    g_blankArray = SDL_CreateGPUTexture(g_dev, &ti);
    SDL_GPUSamplerCreateInfo si{};
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    si.max_lod = 1000;
    g_pointSampler = SDL_CreateGPUSampler(g_dev, &si);
    // the blank texture's one texel: white, opaque
    if (SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g_dev))
    {
        SDL_GPUTransferBufferCreateInfo bi{};
        bi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bi.size = 4;
        SDL_GPUTransferBuffer* t = SDL_CreateGPUTransferBuffer(g_dev, &bi);
        if (void* p = t ? SDL_MapGPUTransferBuffer(g_dev, t, false) : nullptr)
        {
            memset(p, 0xFF, 4);
            SDL_UnmapGPUTransferBuffer(g_dev, t);
            SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
            SDL_GPUTextureTransferInfo from{ t, 0, 1, 1 };
            SDL_GPUTextureRegion to{ g_blank, 0, 0, 0, 0, 0, 1, 1, 1 };
            SDL_UploadToGPUTexture(cp, &from, &to, false);
            to.texture = g_blankArray;
            for (to.layer = 0; to.layer < 4; to.layer++)
                SDL_UploadToGPUTexture(cp, &from, &to, false);
            SDL_EndGPUCopyPass(cp);
        }
        SDL_SubmitGPUCommandBuffer(cb);
        if (t)
            SDL_ReleaseGPUTransferBuffer(g_dev, t);
    }
    Log("d3d12 on sdl: SDL3 GPU on %s", SDL_GetGPUDeviceDriver(g_dev));
    return true;
}

SDL_GPUDevice* Gpu() { return g_dev; }
ID3D12Device* Device() { return g_device; }
ID3D12CommandQueue* Queue() { return g_queue; }

ID3D12Resource* MakeTexture(uint32_t w, uint32_t h, DXGI_FORMAT format, bool target)
{
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Width = w, d.Height = h, d.DepthOrArraySize = 1, d.MipLevels = 1, d.Format = format, d.SampleDesc.Count = 1;
    d.Flags = target ? D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET : D3D12_RESOURCE_FLAG_NONE;
    return ::Device::Make(D3D12_HEAP_TYPE_DEFAULT, d);
}

SDL_GPUTexture* Texture(ID3D12Resource* r) { return r ? static_cast<Resource*>(r)->tex : nullptr; }

void SetView(D3D12_CPU_DESCRIPTOR_HANDLE at, ID3D12Resource* r)
{
    *ViewAt(at.ptr) = { static_cast<Resource*>(r), r ? static_cast<Resource*>(r)->desc.Format : DXGI_FORMAT_UNKNOWN, 0 };
}

// Present thread (vsync off; GT4_SDL_PRESENT_THREAD=0 turns it off, =1 forces it with vsync on).
// Getting a window texture (CAMetalLayer nextDrawable) waits until the GPU has finished the frame before,
// so the render thread sat ~5 ms a picture while the GPU worked, and the processor and GPU took turns
// (races stopped near 112 fps at any scale). Now the picture is copied into one of three textures of our
// own on the frame's queue, and this thread waits for the window texture and draws the newest copy into
// it: the render thread goes straight on to the next frame. A copy not yet drawn is replaced by a newer one.
namespace pt
{
struct Slot
{
    SDL_GPUTexture* tex = nullptr;
    Uint32 w = 0, h = 0;
};
// (the last three: the presenter's own back buffers, drawn in turn, so that nothing is copied: FreeBack)
Slot g_slots[6];
int g_pending = -1, g_busy = -1; // slot waiting for the thread; slot the thread is drawing
uint64_t g_pendingNo = 0;        // and the waiting one's present
SDL_Window* g_window = nullptr;
bool g_working = false;
std::mutex g_m;
std::condition_variable g_cv;

bool On()
{
    static const int on = [] {
        const char* e = getenv("GT4_SDL_PRESENT_THREAD");
        if (e && *e)
            return atoi(e) != 0 ? 1 : 0;
        return GetSettings().vsync ? 0 : 1;
    }();
    return on != 0;
}

void Run()
{
    for (;;)
    {
        int k;
        uint64_t no;
        SDL_Window* window;
        {
            std::unique_lock lk(g_m);
            g_cv.wait(lk, [] { return g_pending >= 0; });
            no = g_pendingNo;
            k = g_pending, g_pending = -1, g_busy = k, g_working = true;
            window = g_window;
        }
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g_dev);
        if (cb)
        {
            SDL_GPUTexture* swap = nullptr;
            Uint32 w = 0, h = 0;
            {
                perf::Timer t(perf::C().acquireNs);
                if (!SDL_WaitAndAcquireGPUSwapchainTexture(cb, window, &swap, &w, &h))
                    swap = nullptr;
            }
            if (swap)
            {
                SDL_GPUBlitInfo bi{};
                bi.source = { g_slots[k].tex, 0, 0, 0, 0, g_slots[k].w, g_slots[k].h };
                bi.destination = { swap, 0, 0, 0, 0, w, h };
                bi.load_op = SDL_GPU_LOADOP_DONT_CARE;
                bi.filter = SDL_GPU_FILTER_LINEAR;
                SDL_BlitGPUTexture(cb, &bi);
            }
            NoteSent(no, swap != nullptr);
            SDL_SubmitGPUCommandBuffer(cb);
        }
        else
            NoteSent(no, false);
        {
            std::lock_guard lk(g_m);
            g_busy = -1, g_working = false;
        }
        g_cv.notify_all();
    }
}

// (g_m held) the slot for the thread to draw next
void Queue(int slot, SDL_Window* window)
{
    if (g_pending >= 0)
        NoteSent(g_pendingNo, false);
    g_shownAs[g_presentsMade & 1023].store(-2, std::memory_order_relaxed);
    g_pending = slot, g_pendingNo = g_presentsMade, g_window = window;
}

// the frame's picture handed to the thread: one of the presenter's back buffers (back >= 0) as it is, else copied into a free slot
bool Hand(SDL_Window* window, Resource* p, int back)
{
    static std::once_flag started;
    std::call_once(started, [] { std::thread(Run).detach(); });
    if (!p || !p->tex)
        return false;
    if (back >= 0)
    {
        {
            std::lock_guard lk(g_m);
            g_slots[3 + back] = { p->tex, Uint32(p->desc.Width), p->desc.Height };
            Queue(3 + back, window);
        }
        g_cv.notify_all();
        return true;
    }
    int k;
    {
        std::lock_guard lk(g_m);
        k = 0;
        while (k == g_pending || k == g_busy)
            k++;
    }
    Slot& sl = g_slots[k];
    const Uint32 w = Uint32(p->desc.Width), h = p->desc.Height;
    if (!sl.tex || sl.w != w || sl.h != h)
    {
        if (sl.tex)
            SDL_ReleaseGPUTexture(g_dev, sl.tex);
        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D, ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ti.width = w, ti.height = h, ti.layer_count_or_depth = ti.num_levels = 1;
        sl.tex = SDL_CreateGPUTexture(g_dev, &ti), sl.w = w, sl.h = h;
        if (!sl.tex)
            return false;
    }
    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g_dev);
    if (!cb)
        return false;
    SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureLocation from{ p->tex, 0, 0, 0, 0, 0 }, to{ sl.tex, 0, 0, 0, 0, 0 };
    SDL_CopyGPUTextureToTexture(cp, &from, &to, w, h, 1, false);
    SDL_EndGPUCopyPass(cp);
    auto s = std::make_shared<Submitted>();
    s->fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    g_lastSubmit = s;
    {
        std::lock_guard lk(g_m);
        Queue(k, window); // a copy still waiting is dropped for this newer one
    }
    g_cv.notify_all();
    return true;
}

void Drain()
{
    std::unique_lock lk(g_m);
    g_cv.wait(lk, [] { return g_pending < 0 && !g_working; });
}
}

// Which of the presenter's three back buffers the next picture may be drawn into: one the present thread neither has nor
// waits for. The copy into a texture of the thread's own was a whole window's memory read and written, every picture.
// GT4_SDL_BACK_RING=0: that copy, one back buffer.
int FreeBack()
{
    static const bool on = !getenv("GT4_SDL_BACK_RING") || atoi(getenv("GT4_SDL_BACK_RING")) != 0;
    if (!on || !pt::On())
        return -1;
    std::lock_guard lk(pt::g_m);
    int k = 0;
    while (3 + k == pt::g_pending || 3 + k == pt::g_busy)
        k++;
    return k;
}
void DrainPresents() { pt::Drain(); }

// the picture to the window: a command buffer of its own after the frame's, the swapchain texture filled
// by a blit (scaled to fit), then sent. Races go through the present thread; menus (paced at 60 by the
// game, nothing to gain) present here as before, once the thread has finished.
int PipelinesLeft() { return ahead::left; }
bool Present(SDL_Window* window, ID3D12Resource* picture, int back)
{
    if (g_presentsMade % 60 == 0)
        ahead::Save(false);
    DrawablesFor(window);
    const bool threaded = pt::On() && (RaceRunning() || getenv("GT4_SDL_PRESENT_THREAD"));
    if (pt::On() && !threaded)
        pt::Drain();
    if (threaded)
    {
        perf::C().presents++, perf::g_frame++;
        perf::Gap();
        perf::Tick();
        const bool ok = pt::Hand(window, static_cast<Resource*>(picture), back);
        if (ok)
            g_presentsMade++;
        if (perf::On())
            perf::g_presentEnd = perf::Now(), perf::g_firstCmd = 0;
        return ok;
    }

    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g_dev);
    if (!cb)
        return false;
    SDL_GPUTexture* swap = nullptr;
    Uint32 w = 0, h = 0;
    perf::C().presents++, perf::g_frame++;
    perf::Gap();
    perf::Tick();
    bool got;
    {
        perf::Timer t(perf::C().acquireNs);
        got = SDL_WaitAndAcquireGPUSwapchainTexture(cb, window, &swap, &w, &h);
    }
    if (!got || !swap)
    {
        SDL_SubmitGPUCommandBuffer(cb);
        return false;
    }
    Resource* p = static_cast<Resource*>(picture);
    if (p && p->tex)
    {
        SDL_GPUBlitInfo bi{};
        bi.source = { p->tex, 0, 0, 0, 0, UINT(p->desc.Width), p->desc.Height };
        bi.destination = { swap, 0, 0, 0, 0, w, h };
        bi.load_op = SDL_GPU_LOADOP_DONT_CARE;
        bi.filter = SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(cb, &bi);
    }
    auto s = std::make_shared<Submitted>();
    s->fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    g_lastSubmit = s;
    NoteSent(g_presentsMade, true);
    g_presentsMade++;
    if (perf::On())
        perf::g_presentEnd = perf::Now(), perf::g_firstCmd = 0;
    return true;
}

void WaitIdle()
{
    if (g_dev && pt::On())
        pt::Drain();
    if (g_dev)
        SDL_WaitForGPUIdle(g_dev);
}
uint64_t PresentsMade() { return g_presentsMade; }
int64_t ShownAs(uint64_t present) { return g_shownAs[present & 1023].load(std::memory_order_acquire); }
void* LastPresentToken() { return g_lastSubmit ? new std::shared_ptr<Submitted>(g_lastSubmit) : nullptr; }
bool PresentDone(void* token)
{
    auto* s = static_cast<std::shared_ptr<Submitted>*>(token);
    if (s && *s && (*s)->fence && !SDL_QueryGPUFence(g_dev, (*s)->fence))
        return false;
    delete s;
    return true;
}
}
