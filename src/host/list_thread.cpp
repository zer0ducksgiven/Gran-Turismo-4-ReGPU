#include "list_thread.h"
#include "log.h"
#include "../hal/kernel.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <emmintrin.h>

namespace host::list_thread
{
#if GT4_MACOS
bool On() { return false; } // (its lists are written by the port's own Metal layer)
ID3D12GraphicsCommandList* Begin(ID3D12GraphicsCommandList* real, ID3D12CommandAllocator*) { return real; }
uint64_t Closed() { return 0; }
void Until(uint64_t) {}
void Drain() {}
#else
namespace
{
constexpr uint32_t kWords = 1u << 18;    // the ring, 8 bytes each: several pictures' calls
constexpr uint32_t kMostWords = 1u << 12; // of one call; a longer one is made directly
constexpr uint32_t kTell = 256;           // words noted before the thread is told of them

enum class Op : uint32_t
{
    Skip, Reset, Close, Draw, DrawIndexed, CopyBuffer, CopyTexture, CopyResource, Resolve, Topology, Viewports, Scissors, BlendFactor, StencilRef,
    Pipeline, Barriers, Heaps, RootSignature, Table, Constants, Cbv, Srv, IndexBuffer, NoIndexBuffer, VertexBuffers, Targets, ClearDepth, ClearTarget,
    Discard, EndQuery, ResolveQuery, Indirect, Structure
};
struct Head { Op op; uint32_t words; };
static_assert(sizeof(Head) == 8);

alignas(64) uint64_t g_ring[kWords];
alignas(64) std::atomic<uint64_t> g_told{ 0 }; // words the thread may read
alignas(64) std::atomic<uint64_t> g_done{ 0 }; // words it is done with
alignas(64) std::atomic<bool> g_asleep{ false };
std::atomic<uint64_t> g_closed{ 0 };           // lists written to their end
std::atomic<int> g_waiting{ 0 };
std::mutex g_m;
std::condition_variable g_wake, g_progress;
uint64_t g_at = 0, g_toldAt = 0, g_doneSeen = 0, g_closes = 0; // the renderer's own
ID3D12GraphicsCommandList* g_real = nullptr;
DWORD g_writer = 0; // (the renderer's thread: another making descriptors of its own has nothing to wait for)
bool g_direct = false; // this list's calls go to it from here on

template <class T> const T* Next(const uint8_t*& p, size_t n = 1)
{
    const T* at = reinterpret_cast<const T*>(p);
    p += (sizeof(T) * n + 7) & ~size_t(7);
    return at;
}

struct ResetArgs { ID3D12GraphicsCommandList* list; ID3D12CommandAllocator* allocator; };
struct DrawArgs { UINT vertices, instances, first, firstInstance; };
struct DrawIndexedArgs { UINT indices, instances, first; INT base; UINT firstInstance, pad; };
struct CopyBufferArgs { ID3D12Resource* dst; UINT64 dstAt; ID3D12Resource* src; UINT64 srcAt, bytes; };
struct CopyTextureArgs { D3D12_TEXTURE_COPY_LOCATION dst, src; UINT x, y, z; BOOL boxed; D3D12_BOX box; };
struct ResolveArgs { ID3D12Resource* dst; ID3D12Resource* src; UINT dstSub, srcSub; DXGI_FORMAT format; UINT pad; };
struct RootArgs { UINT at, pad; UINT64 value; };
struct ConstantsArgs { UINT at, count, offset, pad; };
struct TargetsArgs { UINT count; BOOL range; UINT given; BOOL depth; D3D12_CPU_DESCRIPTOR_HANDLE dsv; };
struct ClearDepthArgs { D3D12_CPU_DESCRIPTOR_HANDLE dsv; D3D12_CLEAR_FLAGS flags; float depth; UINT stencil, rects; };
struct ClearTargetArgs { D3D12_CPU_DESCRIPTOR_HANDLE rtv; float colour[4]; UINT rects, pad; };
struct QueryArgs { ID3D12QueryHeap* heap; D3D12_QUERY_TYPE type; UINT at, count, pad; ID3D12Resource* to; UINT64 toAt; };
struct IndirectArgs { ID3D12CommandSignature* signature; ID3D12Resource* args; UINT64 argsAt; ID3D12Resource* count; UINT64 countAt; UINT most, pad; };
struct CountArgs { UINT count, start; };
struct StructureArgs { D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC desc; D3D12_RAYTRACING_GEOMETRY_DESC geometry; };
void Build(ID3D12GraphicsCommandList* l, const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC& d)
{
    ID3D12GraphicsCommandList4* l4 = nullptr;
    if (SUCCEEDED(l->QueryInterface(__uuidof(ID3D12GraphicsCommandList4), reinterpret_cast<void**>(&l4))))
        l4->BuildRaytracingAccelerationStructure(&d, 0, nullptr), l4->Release();
}

ID3D12GraphicsCommandList* Make(ID3D12GraphicsCommandList* l, Op op, const uint8_t* p)
{
    switch (op)
    {
    case Op::Skip: break;
    case Op::Reset: { const auto& a = *Next<ResetArgs>(p); l = a.list, l->Reset(a.allocator, nullptr); break; }
    case Op::Close:
        if (const HRESULT hr = l->Close(); FAILED(hr))
        {
            static int told = 0;
            if (told++ < 5)
                Log("list thread: a command list failed (%08lX)", hr);
        }
        break;
    case Op::Draw: { const auto& a = *Next<DrawArgs>(p); l->DrawInstanced(a.vertices, a.instances, a.first, a.firstInstance); break; }
    case Op::DrawIndexed: { const auto& a = *Next<DrawIndexedArgs>(p); l->DrawIndexedInstanced(a.indices, a.instances, a.first, a.base, a.firstInstance); break; }
    case Op::CopyBuffer: { const auto& a = *Next<CopyBufferArgs>(p); l->CopyBufferRegion(a.dst, a.dstAt, a.src, a.srcAt, a.bytes); break; }
    case Op::CopyTexture: { const auto& a = *Next<CopyTextureArgs>(p); l->CopyTextureRegion(&a.dst, a.x, a.y, a.z, &a.src, a.boxed ? &a.box : nullptr); break; }
    case Op::CopyResource: { ID3D12Resource* const* r = Next<ID3D12Resource*>(p, 2); l->CopyResource(r[0], r[1]); break; }
    case Op::Resolve: { const auto& a = *Next<ResolveArgs>(p); l->ResolveSubresource(a.dst, a.dstSub, a.src, a.srcSub, a.format); break; }
    case Op::Topology: l->IASetPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY(*Next<UINT64>(p))); break;
    case Op::Viewports: { const UINT n = Next<CountArgs>(p)->count; l->RSSetViewports(n, Next<D3D12_VIEWPORT>(p, n)); break; }
    case Op::Scissors: { const UINT n = Next<CountArgs>(p)->count; l->RSSetScissorRects(n, Next<D3D12_RECT>(p, n)); break; }
    case Op::BlendFactor: l->OMSetBlendFactor(Next<float>(p, 4)); break;
    case Op::StencilRef: l->OMSetStencilRef(UINT(*Next<UINT64>(p))); break;
    case Op::Pipeline: l->SetPipelineState(*Next<ID3D12PipelineState*>(p)); break;
    case Op::Barriers: { const UINT n = Next<CountArgs>(p)->count; l->ResourceBarrier(n, Next<D3D12_RESOURCE_BARRIER>(p, n)); break; }
    case Op::Heaps: { const UINT n = Next<CountArgs>(p)->count; l->SetDescriptorHeaps(n, Next<ID3D12DescriptorHeap*>(p, n)); break; }
    case Op::RootSignature: l->SetGraphicsRootSignature(*Next<ID3D12RootSignature*>(p)); break;
    case Op::Table: { const auto& a = *Next<RootArgs>(p); l->SetGraphicsRootDescriptorTable(a.at, { a.value }); break; }
    case Op::Constants: { const auto& a = *Next<ConstantsArgs>(p); l->SetGraphicsRoot32BitConstants(a.at, a.count, Next<uint32_t>(p, a.count), a.offset); break; }
    case Op::Cbv: { const auto& a = *Next<RootArgs>(p); l->SetGraphicsRootConstantBufferView(a.at, a.value); break; }
    case Op::Srv: { const auto& a = *Next<RootArgs>(p); l->SetGraphicsRootShaderResourceView(a.at, a.value); break; }
    case Op::IndexBuffer: l->IASetIndexBuffer(Next<D3D12_INDEX_BUFFER_VIEW>(p)); break;
    case Op::NoIndexBuffer: l->IASetIndexBuffer(nullptr); break;
    case Op::VertexBuffers: { const auto& a = *Next<CountArgs>(p); l->IASetVertexBuffers(a.start, a.count, Next<D3D12_VERTEX_BUFFER_VIEW>(p, a.count)); break; }
    case Op::Targets:
    {
        const auto& a = *Next<TargetsArgs>(p);
        l->OMSetRenderTargets(a.count, a.given ? Next<D3D12_CPU_DESCRIPTOR_HANDLE>(p, a.given) : nullptr, a.range, a.depth ? &a.dsv : nullptr);
        break;
    }
    case Op::ClearDepth: { const auto& a = *Next<ClearDepthArgs>(p); l->ClearDepthStencilView(a.dsv, a.flags, a.depth, UINT8(a.stencil), a.rects, a.rects ? Next<D3D12_RECT>(p, a.rects) : nullptr); break; }
    case Op::ClearTarget: { const auto& a = *Next<ClearTargetArgs>(p); l->ClearRenderTargetView(a.rtv, a.colour, a.rects, a.rects ? Next<D3D12_RECT>(p, a.rects) : nullptr); break; }
    case Op::Discard: l->DiscardResource(*Next<ID3D12Resource*>(p), nullptr); break;
    case Op::EndQuery: { const auto& a = *Next<QueryArgs>(p); l->EndQuery(a.heap, a.type, a.at); break; }
    case Op::ResolveQuery: { const auto& a = *Next<QueryArgs>(p); l->ResolveQueryData(a.heap, a.type, a.at, a.count, a.to, a.toAt); break; }
    case Op::Indirect: { const auto& a = *Next<IndirectArgs>(p); l->ExecuteIndirect(a.signature, a.most, a.args, a.argsAt, a.count, a.countAt); break; }
    case Op::Structure:
    {
        StructureArgs a = *Next<StructureArgs>(p);
        if (a.desc.Inputs.Type == D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL)
            a.desc.Inputs.pGeometryDescs = &a.geometry;
        Build(l, a.desc);
        break;
    }
    }
    return l;
}

const unsigned g_spinUs = getenv("GT4_LIST_SPIN") ? unsigned(atoi(getenv("GT4_LIST_SPIN"))) : 0;

void Progress()
{
    // (the order with g_waiting in WaitFor: one of the two sees the other)
    std::atomic_thread_fence(std::memory_order_seq_cst);
    if (g_waiting.load(std::memory_order_relaxed))
    {
        { std::lock_guard lock(g_m); }
        g_progress.notify_all();
    }
}

void Run()
{
    SetThreadDescription(GetCurrentThread(), L"gt4 lists");
    hal::BusyThread();
    ID3D12GraphicsCommandList* list = nullptr;
    uint64_t at = 0;
    for (;;)
    {
        uint64_t to = g_told.load(std::memory_order_acquire);
        if (to == at && g_spinUs)
        {
            const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(g_spinUs);
            do
                for (int k = 0; k < 32; k++)
                    _mm_pause();
            while ((to = g_told.load(std::memory_order_acquire)) == at && std::chrono::steady_clock::now() < until);
        }
        if (to == at)
        {
            std::unique_lock lock(g_m);
            g_asleep.store(true, std::memory_order_seq_cst);
            g_wake.wait(lock, [&] { return (to = g_told.load(std::memory_order_seq_cst)) != at; });
            g_asleep.store(false, std::memory_order_relaxed);
        }
        while (at != to)
        {
            const uint64_t* w = g_ring + (at & (kWords - 1));
            Head h;
            memcpy(&h, w, sizeof h);
            list = Make(list, h.op, reinterpret_cast<const uint8_t*>(w + 1));
            at += h.words;
            if (h.op == Op::Close)
            {
                g_done.store(at, std::memory_order_release);
                g_closed.fetch_add(1, std::memory_order_release);
                Progress();
            }
        }
        g_done.store(at, std::memory_order_release);
        Progress();
    }
}

template <class Pred> void WaitFor(Pred pred)
{
    if (pred())
        return;
    std::unique_lock lock(g_m);
    g_waiting.fetch_add(1, std::memory_order_seq_cst);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    g_progress.wait(lock, pred);
    g_waiting.fetch_sub(1, std::memory_order_relaxed);
}

void Tell()
{
    if (g_toldAt == g_at)
        return;
    g_told.store(g_toldAt = g_at, std::memory_order_seq_cst);
    if (g_asleep.load(std::memory_order_seq_cst))
    {
        { std::lock_guard lock(g_m); }
        g_wake.notify_one();
    }
}

// Room for a call of that many bytes, noted; null: longer than one may be
uint8_t* Note(Op op, size_t bytes)
{
    const uint32_t words = 1 + uint32_t((bytes + 7) / 8);
    if (words > kMostWords)
        return nullptr;
    const auto room = [&](uint32_t n) {
        if (g_at + n - g_doneSeen <= kWords)
            return;
        if (g_at + n - (g_doneSeen = g_done.load(std::memory_order_acquire)) <= kWords)
            return;
        Tell();
        WaitFor([&] { return g_at + n - (g_doneSeen = g_done.load(std::memory_order_acquire)) <= kWords; });
    };
    if (const uint32_t left = kWords - uint32_t(g_at & (kWords - 1)); left < words) // (a call lies in one piece)
    {
        room(left);
        const Head skip{ Op::Skip, left };
        memcpy(g_ring + (g_at & (kWords - 1)), &skip, sizeof skip);
        g_at += left;
    }
    room(words);
    uint64_t* w = g_ring + (g_at & (kWords - 1));
    const Head h{ op, words };
    memcpy(w, &h, sizeof h);
    return reinterpret_cast<uint8_t*>(w + 1);
}
void Noted(uint8_t* at)
{
    g_at += reinterpret_cast<const Head*>(at - 8)->words;
    if (g_at - g_toldAt >= kTell)
        Tell();
}
template <class T> uint8_t* Put(uint8_t* p, const T* v, size_t n = 1)
{
    memcpy(p, v, sizeof(T) * n);
    return p + ((sizeof(T) * n + 7) & ~size_t(7));
}
template <class T> constexpr size_t Size(size_t n = 1) { return (sizeof(T) * n + 7) & ~size_t(7); }
template <class T> void One(Op op, const T& v)
{
    uint8_t* const p = Note(op, sizeof(T));
    memcpy(p, &v, sizeof(T)), Noted(p);
}

struct Recorder final : ID3D12GraphicsCommandList
{
    // from here on this list's calls are made at once, by the renderer's thread
    ID3D12GraphicsCommandList* Direct()
    {
        if (!g_direct)
            Drain(), g_direct = true;
        return g_real;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override
    {
        if (id == __uuidof(IUnknown) || id == __uuidof(ID3D12Object) || id == __uuidof(ID3D12DeviceChild) || id == __uuidof(ID3D12CommandList) || id == __uuidof(ID3D12GraphicsCommandList))
            return *out = static_cast<ID3D12GraphicsCommandList*>(this), S_OK;
        return Direct()->QueryInterface(id, out);
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID g, UINT* n, void* d) override { return g_real->GetPrivateData(g, n, d); }
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID g, UINT n, const void* d) override { return g_real->SetPrivateData(g, n, d); }
    HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID g, const IUnknown* d) override { return g_real->SetPrivateDataInterface(g, d); }
    HRESULT STDMETHODCALLTYPE SetName(LPCWSTR n) override { return g_real->SetName(n); }
    HRESULT STDMETHODCALLTYPE GetDevice(REFIID id, void** out) override { return g_real->GetDevice(id, out); }
    D3D12_COMMAND_LIST_TYPE STDMETHODCALLTYPE GetType() override { return D3D12_COMMAND_LIST_TYPE_DIRECT; }

    HRESULT STDMETHODCALLTYPE Close() override
    {
        g_closes++;
        if (g_direct)
        {
            const HRESULT hr = g_real->Close();
            g_closed.fetch_add(1, std::memory_order_release);
            Progress();
            return hr;
        }
        Noted(Note(Op::Close, 0)), Tell();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Reset(ID3D12CommandAllocator* a, ID3D12PipelineState* s) override { return Direct()->Reset(a, s); }
    void STDMETHODCALLTYPE ClearState(ID3D12PipelineState* s) override { Direct()->ClearState(s); }
    void STDMETHODCALLTYPE DrawInstanced(UINT v, UINT n, UINT first, UINT firstInstance) override
    {
        g_direct ? g_real->DrawInstanced(v, n, first, firstInstance) : One(Op::Draw, DrawArgs{ v, n, first, firstInstance });
    }
    void STDMETHODCALLTYPE DrawIndexedInstanced(UINT i, UINT n, UINT first, INT base, UINT firstInstance) override
    {
        g_direct ? g_real->DrawIndexedInstanced(i, n, first, base, firstInstance) : One(Op::DrawIndexed, DrawIndexedArgs{ i, n, first, base, firstInstance, 0 });
    }
    void STDMETHODCALLTYPE Dispatch(UINT x, UINT y, UINT z) override { Direct()->Dispatch(x, y, z); }
    void STDMETHODCALLTYPE CopyBufferRegion(ID3D12Resource* d, UINT64 da, ID3D12Resource* s, UINT64 sa, UINT64 n) override
    {
        g_direct ? g_real->CopyBufferRegion(d, da, s, sa, n) : One(Op::CopyBuffer, CopyBufferArgs{ d, da, s, sa, n });
    }
    void STDMETHODCALLTYPE CopyTextureRegion(const D3D12_TEXTURE_COPY_LOCATION* d, UINT x, UINT y, UINT z, const D3D12_TEXTURE_COPY_LOCATION* s, const D3D12_BOX* box) override
    {
        g_direct ? g_real->CopyTextureRegion(d, x, y, z, s, box) : One(Op::CopyTexture, CopyTextureArgs{ *d, *s, x, y, z, box != nullptr, box ? *box : D3D12_BOX{} });
    }
    void STDMETHODCALLTYPE CopyResource(ID3D12Resource* d, ID3D12Resource* s) override
    {
        struct Two { ID3D12Resource *d, *s; };
        g_direct ? g_real->CopyResource(d, s) : One(Op::CopyResource, Two{ d, s });
    }
    void STDMETHODCALLTYPE CopyTiles(ID3D12Resource* t, const D3D12_TILED_RESOURCE_COORDINATE* c, const D3D12_TILE_REGION_SIZE* r, ID3D12Resource* b, UINT64 at, D3D12_TILE_COPY_FLAGS f) override { Direct()->CopyTiles(t, c, r, b, at, f); }
    void STDMETHODCALLTYPE ResolveSubresource(ID3D12Resource* d, UINT ds, ID3D12Resource* s, UINT ss, DXGI_FORMAT f) override
    {
        g_direct ? g_real->ResolveSubresource(d, ds, s, ss, f) : One(Op::Resolve, ResolveArgs{ d, s, ds, ss, f, 0 });
    }
    void STDMETHODCALLTYPE IASetPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY t) override { g_direct ? g_real->IASetPrimitiveTopology(t) : One(Op::Topology, UINT64(t)); }
    void STDMETHODCALLTYPE RSSetViewports(UINT n, const D3D12_VIEWPORT* v) override { g_direct || !Many(Op::Viewports, n, 0, v) ? Direct()->RSSetViewports(n, v) : void(); }
    void STDMETHODCALLTYPE RSSetScissorRects(UINT n, const D3D12_RECT* r) override { g_direct || !Many(Op::Scissors, n, 0, r) ? Direct()->RSSetScissorRects(n, r) : void(); }
    void STDMETHODCALLTYPE OMSetBlendFactor(const FLOAT f[4]) override
    {
        struct Four { float f[4]; } v{ { 1, 1, 1, 1 } };
        if (f)
            memcpy(v.f, f, sizeof v);
        g_direct ? g_real->OMSetBlendFactor(f) : One(Op::BlendFactor, v);
    }
    void STDMETHODCALLTYPE OMSetStencilRef(UINT r) override { g_direct ? g_real->OMSetStencilRef(r) : One(Op::StencilRef, UINT64(r)); }
    void STDMETHODCALLTYPE SetPipelineState(ID3D12PipelineState* s) override { g_direct ? g_real->SetPipelineState(s) : One(Op::Pipeline, s); }
    void STDMETHODCALLTYPE ResourceBarrier(UINT n, const D3D12_RESOURCE_BARRIER* b) override { g_direct || !Many(Op::Barriers, n, 0, b) ? Direct()->ResourceBarrier(n, b) : void(); }
    void STDMETHODCALLTYPE ExecuteBundle(ID3D12GraphicsCommandList* l) override { Direct()->ExecuteBundle(l); }
    void STDMETHODCALLTYPE SetDescriptorHeaps(UINT n, ID3D12DescriptorHeap* const* h) override { g_direct || !Many(Op::Heaps, n, 0, h) ? Direct()->SetDescriptorHeaps(n, h) : void(); }
    void STDMETHODCALLTYPE SetComputeRootSignature(ID3D12RootSignature* r) override { Direct()->SetComputeRootSignature(r); }
    void STDMETHODCALLTYPE SetGraphicsRootSignature(ID3D12RootSignature* r) override { g_direct ? g_real->SetGraphicsRootSignature(r) : One(Op::RootSignature, r); }
    void STDMETHODCALLTYPE SetComputeRootDescriptorTable(UINT i, D3D12_GPU_DESCRIPTOR_HANDLE h) override { Direct()->SetComputeRootDescriptorTable(i, h); }
    void STDMETHODCALLTYPE SetGraphicsRootDescriptorTable(UINT i, D3D12_GPU_DESCRIPTOR_HANDLE h) override { g_direct ? g_real->SetGraphicsRootDescriptorTable(i, h) : One(Op::Table, RootArgs{ i, 0, h.ptr }); }
    void STDMETHODCALLTYPE SetComputeRoot32BitConstant(UINT i, UINT v, UINT at) override { Direct()->SetComputeRoot32BitConstant(i, v, at); }
    void STDMETHODCALLTYPE SetGraphicsRoot32BitConstant(UINT i, UINT v, UINT at) override { SetGraphicsRoot32BitConstants(i, 1, &v, at); }
    void STDMETHODCALLTYPE SetComputeRoot32BitConstants(UINT i, UINT n, const void* v, UINT at) override { Direct()->SetComputeRoot32BitConstants(i, n, v, at); }
    void STDMETHODCALLTYPE SetGraphicsRoot32BitConstants(UINT i, UINT n, const void* v, UINT at) override
    {
        if (g_direct)
            return g_real->SetGraphicsRoot32BitConstants(i, n, v, at);
        const ConstantsArgs a{ i, n, at, 0 };
        uint8_t* const p = Note(Op::Constants, sizeof a + n * 4); // (64 at most)
        Put(Put(p, &a), static_cast<const uint32_t*>(v), n), Noted(p);
    }
    void STDMETHODCALLTYPE SetComputeRootConstantBufferView(UINT i, D3D12_GPU_VIRTUAL_ADDRESS a) override { Direct()->SetComputeRootConstantBufferView(i, a); }
    void STDMETHODCALLTYPE SetGraphicsRootConstantBufferView(UINT i, D3D12_GPU_VIRTUAL_ADDRESS a) override { g_direct ? g_real->SetGraphicsRootConstantBufferView(i, a) : One(Op::Cbv, RootArgs{ i, 0, a }); }
    void STDMETHODCALLTYPE SetComputeRootShaderResourceView(UINT i, D3D12_GPU_VIRTUAL_ADDRESS a) override { Direct()->SetComputeRootShaderResourceView(i, a); }
    void STDMETHODCALLTYPE SetGraphicsRootShaderResourceView(UINT i, D3D12_GPU_VIRTUAL_ADDRESS a) override { g_direct ? g_real->SetGraphicsRootShaderResourceView(i, a) : One(Op::Srv, RootArgs{ i, 0, a }); }
    void STDMETHODCALLTYPE SetComputeRootUnorderedAccessView(UINT i, D3D12_GPU_VIRTUAL_ADDRESS a) override { Direct()->SetComputeRootUnorderedAccessView(i, a); }
    void STDMETHODCALLTYPE SetGraphicsRootUnorderedAccessView(UINT i, D3D12_GPU_VIRTUAL_ADDRESS a) override { Direct()->SetGraphicsRootUnorderedAccessView(i, a); }
    void STDMETHODCALLTYPE IASetIndexBuffer(const D3D12_INDEX_BUFFER_VIEW* v) override
    {
        if (g_direct)
            g_real->IASetIndexBuffer(v);
        else if (v)
            One(Op::IndexBuffer, *v);
        else
            Noted(Note(Op::NoIndexBuffer, 0));
    }
    void STDMETHODCALLTYPE IASetVertexBuffers(UINT start, UINT n, const D3D12_VERTEX_BUFFER_VIEW* v) override { g_direct || !v || !Many(Op::VertexBuffers, n, start, v) ? Direct()->IASetVertexBuffers(start, n, v) : void(); }
    void STDMETHODCALLTYPE SOSetTargets(UINT s, UINT n, const D3D12_STREAM_OUTPUT_BUFFER_VIEW* v) override { Direct()->SOSetTargets(s, n, v); }
    void STDMETHODCALLTYPE OMSetRenderTargets(UINT n, const D3D12_CPU_DESCRIPTOR_HANDLE* r, BOOL range, const D3D12_CPU_DESCRIPTOR_HANDLE* d) override
    {
        if (g_direct)
            return g_real->OMSetRenderTargets(n, r, range, d);
        const TargetsArgs a{ n, range, !r ? 0 : range ? std::min(n, 1u) : n, d != nullptr, d ? *d : D3D12_CPU_DESCRIPTOR_HANDLE{} };
        uint8_t* const p = Note(Op::Targets, sizeof a + Size<D3D12_CPU_DESCRIPTOR_HANDLE>(a.given));
        Put(Put(p, &a), r, a.given), Noted(p);
    }
    void STDMETHODCALLTYPE ClearDepthStencilView(D3D12_CPU_DESCRIPTOR_HANDLE h, D3D12_CLEAR_FLAGS f, FLOAT z, UINT8 s, UINT n, const D3D12_RECT* r) override
    {
        const ClearDepthArgs a{ h, f, z, s, n };
        uint8_t* const p = g_direct ? nullptr : Note(Op::ClearDepth, sizeof a + Size<D3D12_RECT>(n));
        if (!p)
            return Direct()->ClearDepthStencilView(h, f, z, s, n, r);
        Put(Put(p, &a), r, n), Noted(p);
    }
    void STDMETHODCALLTYPE ClearRenderTargetView(D3D12_CPU_DESCRIPTOR_HANDLE h, const FLOAT c[4], UINT n, const D3D12_RECT* r) override
    {
        const ClearTargetArgs a{ h, { c[0], c[1], c[2], c[3] }, n, 0 };
        uint8_t* const p = g_direct ? nullptr : Note(Op::ClearTarget, sizeof a + Size<D3D12_RECT>(n));
        if (!p)
            return Direct()->ClearRenderTargetView(h, c, n, r);
        Put(Put(p, &a), r, n), Noted(p);
    }
    void STDMETHODCALLTYPE ClearUnorderedAccessViewUint(D3D12_GPU_DESCRIPTOR_HANDLE g, D3D12_CPU_DESCRIPTOR_HANDLE c, ID3D12Resource* r, const UINT v[4], UINT n, const D3D12_RECT* q) override { Direct()->ClearUnorderedAccessViewUint(g, c, r, v, n, q); }
    void STDMETHODCALLTYPE ClearUnorderedAccessViewFloat(D3D12_GPU_DESCRIPTOR_HANDLE g, D3D12_CPU_DESCRIPTOR_HANDLE c, ID3D12Resource* r, const FLOAT v[4], UINT n, const D3D12_RECT* q) override { Direct()->ClearUnorderedAccessViewFloat(g, c, r, v, n, q); }
    void STDMETHODCALLTYPE DiscardResource(ID3D12Resource* r, const D3D12_DISCARD_REGION* q) override { g_direct || q ? Direct()->DiscardResource(r, q) : One(Op::Discard, r); }
    void STDMETHODCALLTYPE BeginQuery(ID3D12QueryHeap* h, D3D12_QUERY_TYPE t, UINT i) override { Direct()->BeginQuery(h, t, i); }
    void STDMETHODCALLTYPE EndQuery(ID3D12QueryHeap* h, D3D12_QUERY_TYPE t, UINT i) override { g_direct ? g_real->EndQuery(h, t, i) : One(Op::EndQuery, QueryArgs{ h, t, i, 0, 0, nullptr, 0 }); }
    void STDMETHODCALLTYPE ResolveQueryData(ID3D12QueryHeap* h, D3D12_QUERY_TYPE t, UINT i, UINT n, ID3D12Resource* to, UINT64 at) override
    {
        g_direct ? g_real->ResolveQueryData(h, t, i, n, to, at) : One(Op::ResolveQuery, QueryArgs{ h, t, i, n, 0, to, at });
    }
    void STDMETHODCALLTYPE SetPredication(ID3D12Resource* b, UINT64 at, D3D12_PREDICATION_OP o) override { Direct()->SetPredication(b, at, o); }
    void STDMETHODCALLTYPE SetMarker(UINT m, const void* d, UINT n) override { Direct()->SetMarker(m, d, n); }
    void STDMETHODCALLTYPE BeginEvent(UINT m, const void* d, UINT n) override { Direct()->BeginEvent(m, d, n); }
    void STDMETHODCALLTYPE EndEvent() override { Direct()->EndEvent(); }
    void STDMETHODCALLTYPE ExecuteIndirect(ID3D12CommandSignature* s, UINT most, ID3D12Resource* a, UINT64 at, ID3D12Resource* c, UINT64 cat) override
    {
        g_direct ? g_real->ExecuteIndirect(s, most, a, at, c, cat) : One(Op::Indirect, IndirectArgs{ s, a, at, c, cat, most, 0 });
    }

private:
    template <class T> static bool Many(Op op, UINT n, UINT start, const T* v)
    {
        uint8_t* const p = Note(op, sizeof(CountArgs) + Size<T>(n));
        if (!p)
            return false;
        const CountArgs a{ n, start };
        Put(Put(p, &a), v, n), Noted(p);
        return true;
    }
};
Recorder g_recorder;
} // namespace

bool On()
{
    // (by itself with four processors or more; with four alone it was as fast or a little faster, with eight 6 %, on an
    // FX-8350, where the renderer was what pictures waited for, 23 %)
    static const bool on = [] {
        const char* e = getenv("GT4_LIST_THREAD");
        return e ? atoi(e) != 0 : std::thread::hardware_concurrency() >= 4;
    }();
    return on;
}

ID3D12GraphicsCommandList* Begin(ID3D12GraphicsCommandList* real, ID3D12CommandAllocator* allocator)
{
    static const bool started = (std::thread(Run).detach(), true);
    (void)started;
    g_real = real, g_direct = false, g_writer = GetCurrentThreadId();
    One(Op::Reset, ResetArgs{ real, allocator });
    return &g_recorder;
}
uint64_t Closed() { return g_closes; }
void Until(uint64_t closed)
{
    WaitFor([closed] { return g_closed.load(std::memory_order_acquire) >= closed; });
}
void Drain()
{
    if (!g_real || g_direct || GetCurrentThreadId() != g_writer)
        return;
    Tell();
    const uint64_t to = g_at;
    WaitFor([to] { return g_done.load(std::memory_order_acquire) >= to; });
}
void BuildStructure(ID3D12GraphicsCommandList* list, const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC& d)
{
    if (list != &g_recorder || g_direct)
        return Build(list == &g_recorder ? g_real : list, d);
    StructureArgs a{ d, {} };
    if (d.Inputs.Type == D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL)
        a.geometry = *d.Inputs.pGeometryDescs;
    One(Op::Structure, a);
}
#endif
} // namespace host::list_thread
