// GT4_GPU_LIFETIME=1 (test runs): does a picture the GPU has not done yet use memory that is gone?
//
// That hangs a GPU, but only when the freed memory's place is empty by the time the GPU gets there: nothing shows in a test, and
// the validation layers do not follow what is read through a descriptor table, which is how the renderer reads nearly everything.
// So the device's and the command lists' methods are taken over here (their tables, one for all of them): each resource
// is noted with the fence value of the last picture that uses it, and the log says, with "gpu lifetime:", when
//  - a resource goes while a picture that uses it is not done
//  - a list uses a resource, or a view of one, that has gone
//  - a view is written over while a picture that reads it is not done, or a command allocator started over
//  - a texture is copied, cleared, drawn on or put through a barrier in another state than it is in (GT4_GPU_LIFETIME=2: read
//    through a table as well, which a table the shader does not read may be too)
//  - a buffer bound by its bare address is not there, or ends before what is bound of it
// Only the lists the pictures are drawn with are followed (not the copy and compute queues', with fences of their own), as the
// renderer calls them: where a thread of its own writes them (list_thread.h), the stand-in's methods are the ones taken over, since
// by the time the real ones are called the renderer may be a picture further.
#include "gpu_lifetime.h"
#if GT4_MACOS // (its Direct3D is the port's own Metal layer: no driver's methods to take over)
bool GpuLifetimeOn() { return false; }
void GpuLifetimeDevice(ID3D12Device*) {}
void GpuLifetimeList(ID3D12GraphicsCommandList*, ID3D12GraphicsCommandList*, ID3D12CommandAllocator*) {}
void GpuLifetimeGone(ID3D12Resource*) {}
void GpuLifetimeTell() {}
#else
#include "log.h"
#include "presenter.h"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <d3d12.h>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <windows.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace
{
struct Info // of a resource (or a pipeline, a heap of views, an allocator), kept after it
{
    const char* kind = nullptr; // something else than a resource: a pipeline, a descriptor heap, a command allocator
    D3D12_RESOURCE_DESC desc{};
    D3D12_GPU_VIRTUAL_ADDRESS va = 0;
    const void* maker = nullptr; // where it was made
    uint64_t use = 0;            // the fence value of the last picture that uses it
    const char* how = "";        // ... and by what
    bool alive = true;
    uint64_t bytes = 0; // it takes, as the driver lays it out
    int pool = 0;       // the kind of memory (D3D12_HEAP_TYPE)
    bool placed = false;
    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON; // a texture's, as the lists written so far leave it
    bool stateKnown = false;
};
using Ref = std::shared_ptr<Info>;
struct View
{
    Ref of;
    uint64_t use = 0;
};
struct Heap
{
    SIZE_T cpu;
    UINT64 gpu, bytes;
};
struct Root // a root signature: how many views each parameter's table has (0: not a table)
{
    std::vector<UINT> tables;
};
struct Bound // what a list has bound
{
    Root root;
    std::vector<std::vector<Ref>> read; // through each table
    std::vector<Ref> drawn;             // the targets
    Ref z;
};

std::recursive_mutex g_m; // (a resource's last Release may come from within any of these)
std::unordered_map<ID3D12Object*, Ref> g_live;
std::map<D3D12_GPU_VIRTUAL_ADDRESS, Ref> g_buffers; // by where they start
std::unordered_map<SIZE_T, View> g_views;           // by CPU handle
std::vector<Heap> g_heaps;                          // the shader-visible ones
std::unordered_map<ID3D12RootSignature*, Root> g_roots;
std::unordered_map<void*, Bound> g_bound; // each list's
UINT g_step[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES];
std::atomic<unsigned> g_found{ 0 };
uint64_t g_uses = 0;

uint64_t Now() { return PresenterLastFence() + 1; } // what the list being written will signal

std::string Name(const Info& i)
{
    char s[160];
    if (i.kind)
        snprintf(s, sizeof s, "a %s", i.kind);
    else if (i.desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER)
        snprintf(s, sizeof s, "a buffer of %llu bytes", (unsigned long long)i.desc.Width);
    else
        snprintf(s, sizeof s, "a picture of %llu x %u (format %d, %u samples, flags %X)", (unsigned long long)i.desc.Width, i.desc.Height, int(i.desc.Format),
                 i.desc.SampleDesc.Count, unsigned(i.desc.Flags));
    std::string out = s;
    snprintf(s, sizeof s, ", made or first used at +%llX", (unsigned long long)(static_cast<const char*>(i.maker) - reinterpret_cast<const char*>(GetModuleHandleW(nullptr))));
    return out + s;
}

// What takes the memory: everything alive, those alike as one line, the largest first
void TellSizes()
{
    struct Sum { unsigned n = 0; uint64_t bytes = 0; };
    std::map<std::string, Sum> by;
    uint64_t pools[5] = {};
    for (const auto& [o, i] : g_live)
        if (!i->kind)
        {
            static const char* const kPools[5] = { "?", "card", "upload", "readback", "custom" };
            const int pool = i->pool >= 0 && i->pool < 5 ? i->pool : 0;
            Sum& s = by[std::string(kPools[pool]) + (i->placed ? ", placed, " : ", ") + Name(*i)];
            s.n++, s.bytes += i->bytes, pools[pool] += i->bytes;
        }
    std::vector<std::pair<std::string, Sum>> all(by.begin(), by.end());
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.second.bytes > b.second.bytes; });
    Log("gpu memory: %llu MB on the card, %llu upload, %llu readback", (unsigned long long)(pools[1] >> 20), (unsigned long long)(pools[2] >> 20), (unsigned long long)(pools[3] >> 20));
    for (size_t k = 0; k < all.size() && k < 60 && all[k].second.bytes >> 19; k++)
        Log("gpu memory: %7.1f MB, %4u: %s", double(all[k].second.bytes) / (1 << 20), all[k].second.n, all[k].first.c_str());
}

// (each once for a place and kind: a fault comes back every picture)
void Found(const char* what, const void* at, const std::string& more)
{
    static std::set<std::pair<const char*, const void*>> said;
    if (!said.insert({ what, at }).second)
        return;
    g_found++;
    Log("gpu lifetime: %s: %s (at +%llX, picture %llu)", what, more.c_str(),
        (unsigned long long)(static_cast<const char*>(at) - reinterpret_cast<const char*>(GetModuleHandleW(nullptr))), (unsigned long long)Now());
    LogFlush(); // (what it tells of may end the game next)
}

struct Tombstone final : IUnknown // what is followed holds the only one: goes with it
{
    std::atomic<ULONG> refs{ 1 };
    Ref info;
    ID3D12Object* object;
    Tombstone(Ref i, ID3D12Object* o) : info(std::move(i)), object(o) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void** out) override { return *out = nullptr, E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG n = --refs;
        if (n)
            return n;
        {
            std::lock_guard lock(g_m);
            info->alive = false;
            if (auto it = g_live.find(object); it != g_live.end() && it->second == info)
                g_live.erase(it);
            if (auto it = g_buffers.find(info->va); info->va && it != g_buffers.end() && it->second == info)
                g_buffers.erase(it);
            if (info->use > PresenterDoneFence())
            {
                Found("let go while a picture uses it", info->maker, Name(*info) + ", used by picture " + std::to_string(info->use) + " (" + info->how + "), the GPU has done " + std::to_string(PresenterDoneFence()));
            }
        }
        delete this;
        return 0;
    }
};
// {0C6E1B52-6B7B-4B0F-9B0F-3C55D0A2F7E1}
constexpr GUID kTombstone = { 0x0c6e1b52, 0x6b7b, 0x4b0f, { 0x9b, 0x0f, 0x3c, 0x55, 0xd0, 0xa2, 0xf7, 0xe1 } };

void Follow(ID3D12Object* o, const Ref& i)
{
    Tombstone* t = new Tombstone(i, o);
    o->SetPrivateDataInterface(kTombstone, t);
    t->Release(); // (it holds it now)
    g_live[o] = i;
}
void Made(ID3D12Resource* r, D3D12_RESOURCE_STATES state, const void* at, bool placed)
{
    Ref i = std::make_shared<Info>();
    i->placed = placed;
    D3D12_HEAP_PROPERTIES hp{};
    if (SUCCEEDED(r->GetHeapProperties(&hp, nullptr)))
        i->pool = hp.Type;
    if (ComPtr<ID3D12Device> d; SUCCEEDED(r->GetDevice(IID_PPV_ARGS(&d))))
    {
        const D3D12_RESOURCE_DESC rd = r->GetDesc();
        i->bytes = d->GetResourceAllocationInfo(0, 1, &rd).SizeInBytes;
    }
    i->desc = r->GetDesc(), i->maker = at, i->state = state, i->stateKnown = i->desc.Dimension != D3D12_RESOURCE_DIMENSION_BUFFER;
    if (i->desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER)
        i->va = r->GetGPUVirtualAddress();
    std::lock_guard lock(g_m);
    Follow(r, i);
    if (i->va)
        g_buffers[i->va] = i;
}

void Use(const Ref& i, const char* how, const void* at)
{
    if (!i)
        return;
    g_uses++;
    if (!i->alive)
        return Found("a view of what has gone", at, Name(*i) + ", " + how);
    i->use = Now(), i->how = how;
}
void Use(ID3D12Resource* r, const char* how, const void* at)
{
    if (!r)
        return;
    if (auto it = g_live.find(r); it != g_live.end())
        Use(it->second, how, at);
    // (else the window's own buffers, or shared ones)
}
// (what is not a resource is followed from its first use on)
void UseOther(ID3D12Object* o, const char* kind, const void* at)
{
    if (!o)
        return;
    auto it = g_live.find(o);
    if (it == g_live.end())
    {
        Ref i = std::make_shared<Info>();
        i->kind = kind, i->maker = at;
        Follow(o, i), it = g_live.find(o);
    }
    Use(it->second, "used by a list", at);
}
void UseAddress(D3D12_GPU_VIRTUAL_ADDRESS va, UINT64 bytes, const char* how, const void* at)
{
    if (!va)
        return;
    auto it = g_buffers.upper_bound(va);
    if (it == g_buffers.begin())
        return Found("an address of no buffer", at, how);
    --it;
    const Ref i = it->second;
    if (va + std::max<UINT64>(bytes, 1) > i->va + i->desc.Width)
        return Found("an address past its buffer's end", at, std::string(how) + ", " + std::to_string(va - i->va) + " + " + std::to_string(bytes) + " bytes in " + Name(*i));
    Use(i, how, at);
}
Ref UseView(SIZE_T cpu, const char* how, const void* at)
{
    auto it = g_views.find(cpu);
    if (it == g_views.end())
        return nullptr;
    Use(it->second.of, how, at), it->second.use = Now();
    return it->second.of;
}
// (a texture in COMMON goes to a state it is read or copied in by itself; buffers always do)
void NeedState(const Ref& i, UINT any, const char* what, const void* at)
{
    if (!i || !i->alive || !i->stateKnown || i->state == D3D12_RESOURCE_STATE_COMMON || (i->state & any))
        return;
    char s[96];
    snprintf(s, sizeof s, ", in state %X, not %X", unsigned(i->state), any);
    Found(what, at, Name(*i) + s);
}
Ref Live(ID3D12Resource* r)
{
    const auto it = r ? g_live.find(r) : g_live.end();
    return it == g_live.end() ? nullptr : it->second;
}
void CopyStates(ID3D12Resource* d, ID3D12Resource* s, const void* at)
{
    NeedState(Live(d), D3D12_RESOURCE_STATE_COPY_DEST, "a copy into a texture in another state", at);
    NeedState(Live(s), D3D12_RESOURCE_STATE_COPY_SOURCE, "a copy from a texture in another state", at);
}
void ResolveStates(ID3D12Resource* d, ID3D12Resource* s, const void* at)
{
    NeedState(Live(d), D3D12_RESOURCE_STATE_RESOLVE_DEST, "a resolve into a texture in another state", at);
    NeedState(Live(s), D3D12_RESOURCE_STATE_RESOLVE_SOURCE, "a resolve from a texture in another state", at);
}
// a draw: its targets, and with 2 what its tables have (one left over from another draw may be of anything, unread)
void Drawing(void* list, const void* at)
{
    const Bound& b = g_bound[list];
    for (const Ref& t : b.drawn)
        NeedState(t, D3D12_RESOURCE_STATE_RENDER_TARGET, "a draw on a target in another state", at);
    NeedState(b.z, D3D12_RESOURCE_STATE_DEPTH_WRITE | D3D12_RESOURCE_STATE_DEPTH_READ, "a draw with a Z buffer in another state", at);
    if (static const bool reads = atoi(getenv("GT4_GPU_LIFETIME")) >= 2; reads)
        for (const auto& t : b.read)
            for (const Ref& i : t)
                NeedState(i, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, "a table's texture in another state", at);
}
void SetView(SIZE_T cpu, ID3D12Resource* r, const void* at)
{
    std::lock_guard lock(g_m);
    View& v = g_views[cpu];
    if (v.use > PresenterDoneFence())
        for (const Heap& h : g_heaps)
            if (cpu >= h.cpu && cpu < h.cpu + h.bytes)
            {
                Found("a view written over while a picture reads it", at, (v.of ? Name(*v.of) : std::string("of nothing")) + ", read by picture " + std::to_string(v.use) + ", the GPU has done " + std::to_string(PresenterDoneFence()));
                break;
            }
    v = {};
    if (r)
        if (auto it = g_live.find(r); it != g_live.end())
            v.of = it->second;
}

#define AT __builtin_return_address(0)
#define REAL(name, ...) reinterpret_cast<decltype(&My##name)>(g_real##name)(__VA_ARGS__)
#define HOOK(ret, name, ...)  \
    void* g_real##name = nullptr; \
    ret STDMETHODCALLTYPE My##name(__VA_ARGS__)

// --- the device
HOOK(HRESULT, CreateDescriptorHeap, ID3D12Device* d, const D3D12_DESCRIPTOR_HEAP_DESC* desc, REFIID id, void** out)
{
    const HRESULT hr = REAL(CreateDescriptorHeap, d, desc, id, out);
    if (SUCCEEDED(hr) && out && (desc->Flags & D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE) && desc->Type == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)
    {
        auto* h = static_cast<ID3D12DescriptorHeap*>(*out);
        std::lock_guard lock(g_m);
        g_heaps.push_back({ h->GetCPUDescriptorHandleForHeapStart().ptr, h->GetGPUDescriptorHandleForHeapStart().ptr, UINT64(desc->NumDescriptors) * g_step[desc->Type] });
    }
    return hr;
}
HOOK(HRESULT, CreateRootSignature, ID3D12Device* d, UINT node, const void* blob, SIZE_T bytes, REFIID id, void** out)
{
    const HRESULT hr = REAL(CreateRootSignature, d, node, blob, bytes, id, out);
    ComPtr<ID3D12RootSignatureDeserializer> read;
    if (SUCCEEDED(hr) && out && SUCCEEDED(D3D12CreateRootSignatureDeserializer(blob, bytes, IID_PPV_ARGS(&read))))
    {
        Root r;
        const D3D12_ROOT_SIGNATURE_DESC* rd = read->GetRootSignatureDesc();
        for (UINT p = 0; p < rd->NumParameters; p++)
        {
            UINT n = 0;
            if (const auto& at = rd->pParameters[p]; at.ParameterType == D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE)
                for (UINT k = 0; k < at.DescriptorTable.NumDescriptorRanges; k++)
                    n += at.DescriptorTable.pDescriptorRanges[k].NumDescriptors;
            r.tables.push_back(n);
        }
        std::lock_guard lock(g_m);
        g_roots[static_cast<ID3D12RootSignature*>(*out)] = std::move(r);
    }
    return hr;
}
HOOK(void, CreateShaderResourceView, ID3D12Device* d, ID3D12Resource* r, const D3D12_SHADER_RESOURCE_VIEW_DESC* v, D3D12_CPU_DESCRIPTOR_HANDLE h)
{
    SetView(h.ptr, r, AT);
    REAL(CreateShaderResourceView, d, r, v, h);
}
HOOK(void, CreateUnorderedAccessView, ID3D12Device* d, ID3D12Resource* r, ID3D12Resource* c, const D3D12_UNORDERED_ACCESS_VIEW_DESC* v, D3D12_CPU_DESCRIPTOR_HANDLE h)
{
    SetView(h.ptr, r, AT);
    REAL(CreateUnorderedAccessView, d, r, c, v, h);
}
HOOK(void, CreateRenderTargetView, ID3D12Device* d, ID3D12Resource* r, const D3D12_RENDER_TARGET_VIEW_DESC* v, D3D12_CPU_DESCRIPTOR_HANDLE h)
{
    SetView(h.ptr, r, AT);
    REAL(CreateRenderTargetView, d, r, v, h);
}
HOOK(void, CreateDepthStencilView, ID3D12Device* d, ID3D12Resource* r, const D3D12_DEPTH_STENCIL_VIEW_DESC* v, D3D12_CPU_DESCRIPTOR_HANDLE h)
{
    SetView(h.ptr, r, AT);
    REAL(CreateDepthStencilView, d, r, v, h);
}
HOOK(HRESULT, CreateCommittedResource, ID3D12Device* d, const D3D12_HEAP_PROPERTIES* hp, D3D12_HEAP_FLAGS f, const D3D12_RESOURCE_DESC* rd, D3D12_RESOURCE_STATES s, const D3D12_CLEAR_VALUE* c, REFIID id, void** out)
{
    const HRESULT hr = REAL(CreateCommittedResource, d, hp, f, rd, s, c, id, out);
    if (SUCCEEDED(hr) && out)
        Made(static_cast<ID3D12Resource*>(*out), s, AT, false);
    return hr;
}
HOOK(HRESULT, CreatePlacedResource, ID3D12Device* d, ID3D12Heap* heap, UINT64 off, const D3D12_RESOURCE_DESC* rd, D3D12_RESOURCE_STATES s, const D3D12_CLEAR_VALUE* c, REFIID id, void** out)
{
    const HRESULT hr = REAL(CreatePlacedResource, d, heap, off, rd, s, c, id, out);
    if (SUCCEEDED(hr) && out)
        Made(static_cast<ID3D12Resource*>(*out), s, AT, true);
    return hr;
}
HOOK(HRESULT, CreateReservedResource, ID3D12Device* d, const D3D12_RESOURCE_DESC* rd, D3D12_RESOURCE_STATES s, const D3D12_CLEAR_VALUE* c, REFIID id, void** out)
{
    const HRESULT hr = REAL(CreateReservedResource, d, rd, s, c, id, out);
    if (SUCCEEDED(hr) && out)
        Made(static_cast<ID3D12Resource*>(*out), s, AT, true);
    return hr;
}

// --- the lists
using List = ID3D12GraphicsCommandList;
bool Followed(List* l) { return l->GetType() == D3D12_COMMAND_LIST_TYPE_DIRECT; }
#define FOLLOW(l)                 \
    const void* const at = AT;    \
    std::unique_lock lock(g_m);   \
    if (!Followed(l))             \
        lock.unlock();            \
    if (lock)

HOOK(HRESULT, AllocatorReset, ID3D12CommandAllocator* a)
{
    {
        std::lock_guard lock(g_m);
        if (auto it = g_live.find(a); it != g_live.end() && it->second->use > PresenterDoneFence())
            Found("a command allocator started over while a picture's list in it runs", AT, "picture " + std::to_string(it->second->use) + ", the GPU has done " + std::to_string(PresenterDoneFence()));
    }
    return REAL(AllocatorReset, a);
}
HOOK(void, SetPipelineState, List* l, ID3D12PipelineState* p)
{
    {
        FOLLOW(l) UseOther(p, "pipeline", at);
    }
    REAL(SetPipelineState, l, p);
}
HOOK(void, SetDescriptorHeaps, List* l, UINT n, ID3D12DescriptorHeap* const* h)
{
    {
        FOLLOW(l) for (UINT i = 0; i < n; i++)
            UseOther(h[i], "heap of views", at);
    }
    REAL(SetDescriptorHeaps, l, n, h);
}
HOOK(void, CopyBufferRegion, List* l, ID3D12Resource* d, UINT64 to, ID3D12Resource* s, UINT64 from, UINT64 n)
{
    {
        FOLLOW(l) Use(d, "written by a copy", at), Use(s, "read by a copy", at);
    }
    REAL(CopyBufferRegion, l, d, to, s, from, n);
}
HOOK(void, CopyTextureRegion, List* l, const D3D12_TEXTURE_COPY_LOCATION* d, UINT x, UINT y, UINT z, const D3D12_TEXTURE_COPY_LOCATION* s, const D3D12_BOX* b)
{
    {
        FOLLOW(l) Use(d->pResource, "written by a copy", at), Use(s->pResource, "read by a copy", at), CopyStates(d->pResource, s->pResource, at);
    }
    REAL(CopyTextureRegion, l, d, x, y, z, s, b);
}
HOOK(void, CopyResource, List* l, ID3D12Resource* d, ID3D12Resource* s)
{
    {
        FOLLOW(l) Use(d, "written by a copy", at), Use(s, "read by a copy", at), CopyStates(d, s, at);
    }
    REAL(CopyResource, l, d, s);
}
HOOK(void, ResolveSubresource, List* l, ID3D12Resource* d, UINT ds, ID3D12Resource* s, UINT ss, DXGI_FORMAT f)
{
    {
        FOLLOW(l) Use(d, "written by a resolve", at), Use(s, "read by a resolve", at), ResolveStates(d, s, at);
    }
    REAL(ResolveSubresource, l, d, ds, s, ss, f);
}
HOOK(void, ResolveSubresourceRegion, List* l, ID3D12Resource* d, UINT ds, UINT x, UINT y, ID3D12Resource* s, UINT ss, D3D12_RECT* r, DXGI_FORMAT f, D3D12_RESOLVE_MODE m)
{
    {
        FOLLOW(l) Use(d, "written by a resolve", at), Use(s, "read by a resolve", at), ResolveStates(d, s, at);
    }
    REAL(ResolveSubresourceRegion, l, d, ds, x, y, s, ss, r, f, m);
}
HOOK(void, ResourceBarrier, List* l, UINT n, const D3D12_RESOURCE_BARRIER* b)
{
    {
        FOLLOW(l) for (UINT i = 0; i < n; i++)
            if (b[i].Type == D3D12_RESOURCE_BARRIER_TYPE_TRANSITION)
            {
                Use(b[i].Transition.pResource, "in a barrier", at);
                const Ref r = Live(b[i].Transition.pResource);
                if (!r || !r->alive || r->desc.Dimension == D3D12_RESOURCE_DIMENSION_BUFFER)
                    continue;
                if (r->stateKnown && r->state != b[i].Transition.StateBefore)
                {
                    char s[96];
                    snprintf(s, sizeof s, ", in state %X, said to be in %X", unsigned(r->state), unsigned(b[i].Transition.StateBefore));
                    Found("a barrier from a state the texture is not in", at, Name(*r) + s);
                }
                // (part of it alone: no one state any more. The first half of a split barrier: not there yet)
                if (!(b[i].Flags & D3D12_RESOURCE_BARRIER_FLAG_BEGIN_ONLY))
                    r->state = b[i].Transition.StateAfter, r->stateKnown = b[i].Transition.Subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES || r->desc.MipLevels * r->desc.DepthOrArraySize == 1;
            }
    }
    REAL(ResourceBarrier, l, n, b);
}
HOOK(void, SetGraphicsRootSignature, List* l, ID3D12RootSignature* r)
{
    {
        FOLLOW(l) g_bound[l].root = g_roots[r], g_bound[l].read.clear(), UseOther(r, "root signature", at);
    }
    REAL(SetGraphicsRootSignature, l, r);
}
HOOK(void, SetGraphicsRootDescriptorTable, List* l, UINT p, D3D12_GPU_DESCRIPTOR_HANDLE h)
{
    {
        FOLLOW(l)
        {
            const Root& r = g_bound[l].root;
            const UINT n = p < r.tables.size() && r.tables[p] != UINT_MAX ? r.tables[p] : 0 /* (one without an end: rt_reflect.inl) */, step = g_step[D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV];
            const Heap* in = nullptr;
            for (const Heap& k : g_heaps)
                if (h.ptr >= k.gpu && h.ptr + UINT64(n) * step <= k.gpu + k.bytes)
                    in = &k;
            if (!in)
                Found("a table of no heap", at, "parameter " + std::to_string(p));
            else
            {
                auto& read = g_bound[l].read;
                if (read.size() <= p)
                    read.resize(p + 1);
                read[p].clear();
                for (UINT i = 0; i < n; i++)
                    read[p].push_back(UseView(in->cpu + SIZE_T(h.ptr - in->gpu) + SIZE_T(i) * step, "read through a table", at));
            }
        }
    }
    REAL(SetGraphicsRootDescriptorTable, l, p, h);
}
HOOK(void, SetGraphicsRootConstantBufferView, List* l, UINT p, D3D12_GPU_VIRTUAL_ADDRESS a)
{
    {
        FOLLOW(l) UseAddress(a, 256, "constants", at);
    }
    REAL(SetGraphicsRootConstantBufferView, l, p, a);
}
HOOK(void, SetGraphicsRootShaderResourceView, List* l, UINT p, D3D12_GPU_VIRTUAL_ADDRESS a)
{
    {
        FOLLOW(l) UseAddress(a, 4, "a buffer read by its address", at);
    }
    REAL(SetGraphicsRootShaderResourceView, l, p, a);
}
HOOK(void, IASetIndexBuffer, List* l, const D3D12_INDEX_BUFFER_VIEW* v)
{
    {
        FOLLOW(l) if (v) UseAddress(v->BufferLocation, v->SizeInBytes, "indices", at);
    }
    REAL(IASetIndexBuffer, l, v);
}
HOOK(void, IASetVertexBuffers, List* l, UINT slot, UINT n, const D3D12_VERTEX_BUFFER_VIEW* v)
{
    {
        FOLLOW(l) for (UINT i = 0; v && i < n; i++)
            if (v[i].SizeInBytes)
                UseAddress(v[i].BufferLocation, v[i].SizeInBytes, "vertices", at);
    }
    REAL(IASetVertexBuffers, l, slot, n, v);
}
HOOK(void, OMSetRenderTargets, List* l, UINT n, const D3D12_CPU_DESCRIPTOR_HANDLE* t, BOOL one, const D3D12_CPU_DESCRIPTOR_HANDLE* z)
{
    {
        FOLLOW(l)
        {
            Bound& b = g_bound[l];
            b.drawn.clear(), b.z = nullptr;
            for (UINT i = 0; i < n; i++)
                b.drawn.push_back(UseView(one ? t[0].ptr + SIZE_T(i) * g_step[D3D12_DESCRIPTOR_HEAP_TYPE_RTV] : t[i].ptr, "drawn on", at));
            if (z)
                b.z = UseView(z->ptr, "drawn with as the Z buffer", at);
        }
    }
    REAL(OMSetRenderTargets, l, n, t, one, z);
}
HOOK(void, ClearDepthStencilView, List* l, D3D12_CPU_DESCRIPTOR_HANDLE h, D3D12_CLEAR_FLAGS f, FLOAT z, UINT8 s, UINT n, const D3D12_RECT* r)
{
    {
        FOLLOW(l) NeedState(UseView(h.ptr, "cleared", at), D3D12_RESOURCE_STATE_DEPTH_WRITE, "a clear of a Z buffer in another state", at);
    }
    REAL(ClearDepthStencilView, l, h, f, z, s, n, r);
}
HOOK(void, ClearRenderTargetView, List* l, D3D12_CPU_DESCRIPTOR_HANDLE h, const FLOAT* c, UINT n, const D3D12_RECT* r)
{
    {
        FOLLOW(l) NeedState(UseView(h.ptr, "cleared", at), D3D12_RESOURCE_STATE_RENDER_TARGET, "a clear of a target in another state", at);
    }
    REAL(ClearRenderTargetView, l, h, c, n, r);
}
HOOK(void, DrawInstanced, List* l, UINT v, UINT n, UINT first, UINT from)
{
    {
        FOLLOW(l) Drawing(l, at);
    }
    REAL(DrawInstanced, l, v, n, first, from);
}
HOOK(void, DrawIndexedInstanced, List* l, UINT i, UINT n, UINT first, INT base, UINT from)
{
    {
        FOLLOW(l) Drawing(l, at);
    }
    REAL(DrawIndexedInstanced, l, i, n, first, base, from);
}
HOOK(void, ExecuteIndirect, List* l, ID3D12CommandSignature* s, UINT n, ID3D12Resource* a, UINT64 ao, ID3D12Resource* c, UINT64 co)
{
    {
        FOLLOW(l) Use(a, "indirect draws' arguments", at), Use(c, "indirect draws' count", at), Drawing(l, at);
    }
    REAL(ExecuteIndirect, l, s, n, a, ao, c, co);
}

void Take(void* object, int slot, void* mine, void*& real)
{
    void** at = *static_cast<void***>(object) + slot;
    DWORD was = 0;
    if (*at == mine || !VirtualProtect(at, sizeof *at, PAGE_READWRITE, &was))
        return;
    real = *at, *at = mine;
    VirtualProtect(at, sizeof *at, was, &was);
}
#define TAKE(object, slot, name) Take(object, slot, reinterpret_cast<void*>(&My##name), g_real##name)
} // namespace

bool GpuLifetimeOn()
{
    static const bool on = [] { const char* e = getenv("GT4_GPU_LIFETIME"); return e && atoi(e); }();
    return on;
}

// (the numbers: the methods' places in d3d12.h's ID3D12DeviceVtbl and ID3D12GraphicsCommandList1Vtbl)
void GpuLifetimeDevice(ID3D12Device* device)
{
    if (!GpuLifetimeOn() || !device)
        return;
    for (int t = 0; t < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES; t++)
        g_step[t] = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE(t));
    TAKE(device, 14, CreateDescriptorHeap), TAKE(device, 16, CreateRootSignature), TAKE(device, 18, CreateShaderResourceView);
    TAKE(device, 19, CreateUnorderedAccessView), TAKE(device, 20, CreateRenderTargetView), TAKE(device, 21, CreateDepthStencilView);
    // (GetResourceAllocationInfo and the like have one slot each: d3d12.h lists them twice, for two ways of returning)
    TAKE(device, 27, CreateCommittedResource), TAKE(device, 29, CreatePlacedResource), TAKE(device, 30, CreateReservedResource);
    Log("gpu lifetime: following the GPU's memory");
}

void GpuLifetimeList(ID3D12GraphicsCommandList* list, ID3D12GraphicsCommandList* real, ID3D12CommandAllocator* allocator)
{
    if (!GpuLifetimeOn())
        return;
    std::lock_guard lock(g_m);
    UseOther(allocator, "command allocator", AT);
    if (static bool taken = false; std::exchange(taken, true))
        return;
    TAKE(allocator, 8, AllocatorReset);
    TAKE(list, 12, DrawInstanced), TAKE(list, 13, DrawIndexedInstanced), TAKE(list, 25, SetPipelineState), TAKE(list, 28, SetDescriptorHeaps);
    TAKE(list, 15, CopyBufferRegion), TAKE(list, 16, CopyTextureRegion), TAKE(list, 17, CopyResource), TAKE(list, 19, ResolveSubresource);
    TAKE(list, 26, ResourceBarrier), TAKE(list, 30, SetGraphicsRootSignature), TAKE(list, 32, SetGraphicsRootDescriptorTable);
    TAKE(list, 38, SetGraphicsRootConstantBufferView), TAKE(list, 40, SetGraphicsRootShaderResourceView), TAKE(list, 43, IASetIndexBuffer);
    TAKE(list, 44, IASetVertexBuffers), TAKE(list, 46, OMSetRenderTargets), TAKE(list, 47, ClearDepthStencilView);
    TAKE(list, 48, ClearRenderTargetView), TAKE(list, 59, ExecuteIndirect);
    if (ComPtr<ID3D12GraphicsCommandList1> l1; SUCCEEDED(real->QueryInterface(IID_PPV_ARGS(&l1)))) // (no one asks the stand-in for it: it gives the real one)
        TAKE(l1.Get(), 64, ResolveSubresourceRegion);
}

void GpuLifetimeGone(ID3D12Resource* resource)
{
    if (resource)
        resource->SetPrivateDataInterface(kTombstone, nullptr);
}

void GpuLifetimeTell()
{
    if (!GpuLifetimeOn())
        return;
    static uint64_t next = 600;
    if (PresenterLastFence() < next)
        return;
    next = PresenterLastFence() + 600;
    std::lock_guard lock(g_m);
    Log("gpu lifetime: %llu pictures, %llu uses, %zu resources and pipelines, %u faults", (unsigned long long)PresenterLastFence(), (unsigned long long)g_uses, g_live.size(), g_found.load());
    if (static int n = 0; n++ % 2 == 1)
        TellSizes();
}
#endif
