// The Mac's D3D12 stand-in: the part of the D3D12 API the GS renderer (src/host/gs_renderer.cpp)
// uses, carried out on SDL3 GPU (Metal) by src/platform/macos/d3d12_sdl.cpp. The enums and structs
// are the SDK's own (d3d12_types.h); the interfaces have only the methods the renderer calls.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "platform/macos/win32.h"

typedef float FLOAT;
typedef int INT;
typedef uint8_t UINT8;
typedef uint16_t UINT16;
typedef size_t SIZE_T;
typedef const void* LPCVOID;
#ifndef GT4_MAC_GUID
#define GT4_MAC_GUID
struct GUID { uint32_t Data1; uint16_t Data2, Data3; uint8_t Data4[8]; };
inline bool operator==(const GUID& a, const GUID& b) { return memcmp(&a, &b, sizeof a) == 0; }
inline bool operator!=(const GUID& a, const GUID& b) { return !(a == b); }
typedef GUID IID;
typedef const GUID& REFIID;
typedef const GUID& REFGUID;
#endif
#ifndef STDMETHODCALLTYPE
#define STDMETHODCALLTYPE
#endif
#ifndef E_NOINTERFACE
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#endif
#ifndef E_FAIL
#define E_FAIL ((HRESULT)0x80004005L)
#endif
#ifndef E_NOTIMPL
#define E_NOTIMPL ((HRESULT)0x80004001L)
#endif
#ifndef E_INVALIDARG
#define E_INVALIDARG ((HRESULT)0x80070057L)
#endif
#ifndef E_OUTOFMEMORY
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#endif
#ifndef DXGI_ERROR_NOT_FOUND
#define DXGI_ERROR_NOT_FOUND ((HRESULT)0x887A0002L)
#endif

typedef RECT D3D12_RECT;
typedef uint64_t D3D12_GPU_VIRTUAL_ADDRESS;

struct ID3D12Resource;
struct ID3D12RootSignature;
#define _Field_size_bytes_full_(x)
#define _Field_size_full_(x)
#define _In_reads_(x)
#ifndef _In_
#define _In_
#endif
#ifndef _Out_
#define _Out_
#endif
#include "d3d12_types.h"
// the flag enums' operators (DEFINE_ENUM_FLAG_OPERATORS on Windows)
#define GT4_D3D_FLAGS(E) \
    constexpr E operator|(E a, E b) { return E(unsigned(a) | unsigned(b)); } \
    constexpr E operator&(E a, E b) { return E(unsigned(a) & unsigned(b)); } \
    constexpr E operator~(E a) { return E(~unsigned(a)); } \
    inline E& operator|=(E& a, E b) { return a = a | b; } \
    inline E& operator&=(E& a, E b) { return a = a & b; }
GT4_D3D_FLAGS(D3D12_RESOURCE_STATES)
GT4_D3D_FLAGS(D3D12_RESOURCE_FLAGS)
GT4_D3D_FLAGS(D3D12_HEAP_FLAGS)
GT4_D3D_FLAGS(D3D12_CLEAR_FLAGS)
GT4_D3D_FLAGS(D3D12_DESCRIPTOR_HEAP_FLAGS)
GT4_D3D_FLAGS(D3D12_FENCE_FLAGS)
GT4_D3D_FLAGS(D3D12_COMMAND_QUEUE_FLAGS)
GT4_D3D_FLAGS(D3D12_ROOT_SIGNATURE_FLAGS)
typedef D3D_PRIMITIVE_TOPOLOGY D3D12_PRIMITIVE_TOPOLOGY;
#define D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING 0x1688
// (views here show a texture's own channels whatever they ask for: the renderer keeps to RGBA on the Mac, ArtBytes)
enum { D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_0, D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_1, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1 = 5 };
#define D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(r, g, b, a) UINT((r) | (g) << 3 | (b) << 6 | (a) << 9 | 1 << 12)
#ifndef D3D12_FLOAT32_MAX
#define D3D12_FLOAT32_MAX 3.402823466e+38f
#endif

// Interface ids: each interface type names its own (ShimIid), which is all QueryInterface and
// IID_PPV_ARGS need here.
template <class T> inline const GUID& ShimIid() { return T::kIid; }
#define __uuidof(x) ShimIid<std::remove_cv_t<std::remove_reference_t<decltype(*(x*)nullptr)>>>()
#define IID_PPV_ARGS(pp) ShimIid<std::remove_cv_t<std::remove_reference_t<decltype(**(pp))>>>(), reinterpret_cast<void**>(pp)
#define GT4_IID(n) static constexpr GUID kIid = { 0x6d3d1200u + (n), 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } }

struct IUnknown
{
    GT4_IID(0);
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) = 0;
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
    virtual ULONG STDMETHODCALLTYPE Release() = 0;
    virtual ~IUnknown() = default;
};

struct ID3DBlob : IUnknown
{
    GT4_IID(1);
    virtual void* GetBufferPointer() = 0;
    virtual SIZE_T GetBufferSize() = 0;
};
typedef ID3DBlob ID3D10Blob;

struct ID3D12Object : IUnknown
{
    virtual HRESULT GetPrivateData(REFGUID id, UINT* size, void* data) = 0;
    virtual HRESULT SetPrivateDataInterface(REFGUID id, const IUnknown* value) = 0;
    virtual HRESULT SetName(const wchar_t*) { return S_OK; }
};
struct ID3D12DeviceChild : ID3D12Object {};
struct ID3D12Pageable : ID3D12DeviceChild {};

struct ID3D12Heap : ID3D12Pageable
{
    GT4_IID(2);
    virtual D3D12_HEAP_DESC GetDesc() = 0;
};

struct ID3D12Resource : ID3D12Pageable
{
    GT4_IID(3);
    virtual HRESULT Map(UINT sub, const D3D12_RANGE* read, void** data) = 0;
    virtual void Unmap(UINT sub, const D3D12_RANGE* written) = 0;
    virtual D3D12_RESOURCE_DESC GetDesc() = 0;
    virtual D3D12_GPU_VIRTUAL_ADDRESS GetGPUVirtualAddress() = 0;
};

struct ID3D12RootSignature : ID3D12DeviceChild { GT4_IID(4); };
struct ID3D12PipelineState : ID3D12Pageable { GT4_IID(5); };
struct ID3D12CommandSignature : ID3D12Pageable { GT4_IID(6); };
struct ID3D12QueryHeap : ID3D12Pageable { GT4_IID(7); };

struct ID3D12DescriptorHeap : ID3D12Pageable
{
    GT4_IID(8);
    virtual D3D12_DESCRIPTOR_HEAP_DESC GetDesc() = 0;
    virtual D3D12_CPU_DESCRIPTOR_HANDLE GetCPUDescriptorHandleForHeapStart() = 0;
    virtual D3D12_GPU_DESCRIPTOR_HANDLE GetGPUDescriptorHandleForHeapStart() = 0;
};

struct ID3D12Fence : ID3D12Pageable
{
    GT4_IID(9);
    virtual UINT64 GetCompletedValue() = 0;
    virtual HRESULT SetEventOnCompletion(UINT64 value, HANDLE event) = 0;
    virtual HRESULT Signal(UINT64 value) = 0;
};

struct ID3D12CommandAllocator : ID3D12Pageable
{
    GT4_IID(10);
    virtual HRESULT Reset() = 0;
};

struct ID3D12CommandList : ID3D12DeviceChild { GT4_IID(11); };

struct ID3D12GraphicsCommandList : ID3D12CommandList
{
    GT4_IID(12);
    virtual HRESULT Close() = 0;
    virtual HRESULT Reset(ID3D12CommandAllocator* allocator, ID3D12PipelineState* pso) = 0;
    virtual void DrawInstanced(UINT vertices, UINT instances, UINT firstVertex, UINT firstInstance) = 0;
    virtual void DrawIndexedInstanced(UINT indices, UINT instances, UINT firstIndex, INT baseVertex, UINT firstInstance) = 0;
    virtual void CopyBufferRegion(ID3D12Resource* dst, UINT64 dstOffset, ID3D12Resource* src, UINT64 srcOffset, UINT64 bytes) = 0;
    virtual void CopyTextureRegion(const D3D12_TEXTURE_COPY_LOCATION* dst, UINT x, UINT y, UINT z, const D3D12_TEXTURE_COPY_LOCATION* src, const D3D12_BOX* box) = 0;
    virtual void CopyResource(ID3D12Resource* dst, ID3D12Resource* src) = 0;
    virtual void ResolveSubresource(ID3D12Resource* dst, UINT dstSub, ID3D12Resource* src, UINT srcSub, DXGI_FORMAT format) = 0;
    virtual void IASetPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY topology) = 0;
    virtual void RSSetViewports(UINT n, const D3D12_VIEWPORT* viewports) = 0;
    virtual void RSSetScissorRects(UINT n, const D3D12_RECT* rects) = 0;
    virtual void OMSetBlendFactor(const FLOAT factor[4]) = 0;
    virtual void OMSetStencilRef(UINT) {}
    virtual void SetPipelineState(ID3D12PipelineState* pso) = 0;
    virtual void ResourceBarrier(UINT n, const D3D12_RESOURCE_BARRIER* barriers) = 0;
    virtual void SetDescriptorHeaps(UINT n, ID3D12DescriptorHeap* const* heaps) = 0;
    virtual void SetGraphicsRootSignature(ID3D12RootSignature* root) = 0;
    virtual void SetGraphicsRootDescriptorTable(UINT param, D3D12_GPU_DESCRIPTOR_HANDLE table) = 0;
    virtual void SetGraphicsRoot32BitConstants(UINT param, UINT n, const void* data, UINT offset) = 0;
    virtual void SetGraphicsRootConstantBufferView(UINT param, D3D12_GPU_VIRTUAL_ADDRESS va) = 0;
    virtual void SetGraphicsRootShaderResourceView(UINT param, D3D12_GPU_VIRTUAL_ADDRESS va) = 0;
    virtual void IASetIndexBuffer(const D3D12_INDEX_BUFFER_VIEW* view) = 0;
    virtual void IASetVertexBuffers(UINT first, UINT n, const D3D12_VERTEX_BUFFER_VIEW* views) = 0;
    virtual void OMSetRenderTargets(UINT n, const D3D12_CPU_DESCRIPTOR_HANDLE* rtvs, BOOL single, const D3D12_CPU_DESCRIPTOR_HANDLE* dsv) = 0;
    virtual void ClearDepthStencilView(D3D12_CPU_DESCRIPTOR_HANDLE dsv, D3D12_CLEAR_FLAGS flags, FLOAT depth, UINT8 stencil, UINT n, const D3D12_RECT* rects) = 0;
    virtual void ClearRenderTargetView(D3D12_CPU_DESCRIPTOR_HANDLE rtv, const FLOAT color[4], UINT n, const D3D12_RECT* rects) = 0;
    virtual void DiscardResource(ID3D12Resource* r, const D3D12_DISCARD_REGION* region) = 0;
    virtual void BeginQuery(ID3D12QueryHeap*, D3D12_QUERY_TYPE, UINT) {}
    virtual void EndQuery(ID3D12QueryHeap*, D3D12_QUERY_TYPE, UINT) {}
    virtual void ResolveQueryData(ID3D12QueryHeap*, D3D12_QUERY_TYPE, UINT, UINT, ID3D12Resource*, UINT64) {}
    virtual void ExecuteIndirect(ID3D12CommandSignature* sig, UINT most, ID3D12Resource* args, UINT64 argsOffset, ID3D12Resource* count, UINT64 countOffset) = 0;
};
struct ID3D12GraphicsCommandList1 : ID3D12GraphicsCommandList
{
    GT4_IID(13);
    virtual void ResolveSubresourceRegion(ID3D12Resource* dst, UINT dstSub, UINT x, UINT y, ID3D12Resource* src, UINT srcSub, D3D12_RECT* rect, DXGI_FORMAT format,
                                          D3D12_RESOLVE_MODE mode) = 0;
};

struct ID3D12CommandQueue : ID3D12Pageable
{
    GT4_IID(14);
    virtual void ExecuteCommandLists(UINT n, ID3D12CommandList* const* lists) = 0;
    virtual HRESULT Signal(ID3D12Fence* fence, UINT64 value) = 0;
};

struct ID3D12PipelineLibrary : ID3D12DeviceChild
{
    GT4_IID(15);
    virtual HRESULT StorePipeline(const wchar_t* name, ID3D12PipelineState* pso) = 0;
    virtual HRESULT LoadGraphicsPipeline(const wchar_t* name, const D3D12_GRAPHICS_PIPELINE_STATE_DESC* desc, REFIID id, void** out) = 0;
    virtual SIZE_T GetSerializedSize() = 0;
    virtual HRESULT Serialize(void* data, SIZE_T size) = 0;
};

struct ID3D12Device : ID3D12Object
{
    GT4_IID(16);
    virtual HRESULT CreateCommandQueue(const D3D12_COMMAND_QUEUE_DESC* desc, REFIID id, void** out) = 0;
    virtual HRESULT CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE type, REFIID id, void** out) = 0;
    virtual HRESULT CreateGraphicsPipelineState(const D3D12_GRAPHICS_PIPELINE_STATE_DESC* desc, REFIID id, void** out) = 0;
    virtual HRESULT CreateCommandList(UINT node, D3D12_COMMAND_LIST_TYPE type, ID3D12CommandAllocator* allocator, ID3D12PipelineState* pso, REFIID id, void** out) = 0;
    virtual HRESULT CheckFeatureSupport(D3D12_FEATURE feature, void* data, UINT size) = 0;
    virtual HRESULT CreateDescriptorHeap(const D3D12_DESCRIPTOR_HEAP_DESC* desc, REFIID id, void** out) = 0;
    virtual UINT GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE type) = 0;
    virtual HRESULT CreateRootSignature(UINT node, const void* blob, SIZE_T size, REFIID id, void** out) = 0;
    virtual void CreateShaderResourceView(ID3D12Resource* r, const D3D12_SHADER_RESOURCE_VIEW_DESC* desc, D3D12_CPU_DESCRIPTOR_HANDLE at) = 0;
    virtual void CreateRenderTargetView(ID3D12Resource* r, const D3D12_RENDER_TARGET_VIEW_DESC* desc, D3D12_CPU_DESCRIPTOR_HANDLE at) = 0;
    virtual void CreateDepthStencilView(ID3D12Resource* r, const D3D12_DEPTH_STENCIL_VIEW_DESC* desc, D3D12_CPU_DESCRIPTOR_HANDLE at) = 0;
    virtual D3D12_RESOURCE_ALLOCATION_INFO GetResourceAllocationInfo(UINT visible, UINT n, const D3D12_RESOURCE_DESC* descs) = 0;
    virtual HRESULT CreateCommittedResource(const D3D12_HEAP_PROPERTIES* heap, D3D12_HEAP_FLAGS flags, const D3D12_RESOURCE_DESC* desc, D3D12_RESOURCE_STATES state,
                                            const D3D12_CLEAR_VALUE* clear, REFIID id, void** out) = 0;
    virtual HRESULT CreateHeap(const D3D12_HEAP_DESC* desc, REFIID id, void** out) = 0;
    virtual HRESULT CreatePlacedResource(ID3D12Heap* heap, UINT64 offset, const D3D12_RESOURCE_DESC* desc, D3D12_RESOURCE_STATES state, const D3D12_CLEAR_VALUE* clear,
                                         REFIID id, void** out) = 0;
    virtual HRESULT CreateFence(UINT64 initial, D3D12_FENCE_FLAGS flags, REFIID id, void** out) = 0;
    virtual void GetCopyableFootprints(const D3D12_RESOURCE_DESC* desc, UINT first, UINT n, UINT64 base, D3D12_PLACED_SUBRESOURCE_FOOTPRINT* layouts, UINT* rows,
                                       UINT64* rowBytes, UINT64* total) = 0;
    virtual HRESULT CreateQueryHeap(const D3D12_QUERY_HEAP_DESC*, REFIID, void** out) { *out = nullptr; return E_NOTIMPL; }
    virtual HRESULT CreateCommandSignature(const D3D12_COMMAND_SIGNATURE_DESC* desc, ID3D12RootSignature* root, REFIID id, void** out) = 0;
    virtual HRESULT GetDeviceRemovedReason() { return S_OK; }
};
struct ID3D12Device1 : ID3D12Device
{
    GT4_IID(17);
    virtual HRESULT CreatePipelineLibrary(const void* blob, SIZE_T size, REFIID id, void** out) = 0;
};

HRESULT D3D12SerializeRootSignature(const D3D12_ROOT_SIGNATURE_DESC* desc, D3D_ROOT_SIGNATURE_VERSION version, ID3DBlob** blob, ID3DBlob** errors);
