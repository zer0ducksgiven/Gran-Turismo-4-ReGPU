// Microsoft::WRL::ComPtr for the Mac's D3D12 stand-in (include/d3d12.h): a reference-counting pointer
// over IUnknown's AddRef and Release, with the members the renderer uses.
#pragma once
#include <memory>
#include <utility>
#include "d3d12.h"
namespace Microsoft::WRL
{
template <class T> class ComPtr
{
public:
    using InterfaceType = T;
    ComPtr() = default;
    ComPtr(std::nullptr_t) {}
    ComPtr(T* p) : p_(p) { if (p_) p_->AddRef(); }
    ComPtr(const ComPtr& o) : p_(o.p_) { if (p_) p_->AddRef(); }
    template <class U> ComPtr(const ComPtr<U>& o) : p_(o.Get()) { if (p_) p_->AddRef(); }
    ComPtr(ComPtr&& o) noexcept : p_(std::exchange(o.p_, nullptr)) {}
    template <class U> ComPtr(ComPtr<U>&& o) noexcept : p_(o.Detach()) {}
    ~ComPtr() { InternalRelease(); }
    ComPtr& operator=(std::nullptr_t) { InternalRelease(); return *this; }
    ComPtr& operator=(T* p) { if (p_ != p) { ComPtr(p).Swap(*this); } return *this; }
    ComPtr& operator=(const ComPtr& o) { if (p_ != o.p_) { ComPtr(o).Swap(*this); } return *this; }
    ComPtr& operator=(ComPtr&& o) noexcept { if (this != std::addressof(o)) { ComPtr(std::move(o)).Swap(*this); } return *this; }
    template <class U> ComPtr& operator=(const ComPtr<U>& o) { ComPtr(o).Swap(*this); return *this; }
    void Swap(ComPtr& o) { std::swap(p_, o.p_); }
    T* Get() const { return p_; }
    T* operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
    T** GetAddressOf() { return &p_; }
    T* const* GetAddressOf() const { return &p_; }
    T** ReleaseAndGetAddressOf() { InternalRelease(); return &p_; }
    T** operator&() { InternalRelease(); return &p_; }
    T* Detach() { return std::exchange(p_, nullptr); }
    void Attach(T* p) { InternalRelease(); p_ = p; }
    unsigned long Reset() { return InternalRelease(); }
    HRESULT CopyTo(T** out) const { if (p_) p_->AddRef(); *out = p_; return S_OK; }
    template <class U> HRESULT As(ComPtr<U>* out) const { return p_ ? p_->QueryInterface(ShimIid<U>(), reinterpret_cast<void**>(out->ReleaseAndGetAddressOf())) : E_NOINTERFACE; }
    template <class U> HRESULT As(ComPtr<U>& out) const { return As(&out); }
    bool operator==(const ComPtr& o) const { return p_ == o.p_; }
    bool operator!=(const ComPtr& o) const { return p_ != o.p_; }
    bool operator==(std::nullptr_t) const { return !p_; }
    bool operator!=(std::nullptr_t) const { return p_ != nullptr; }
private:
    unsigned long InternalRelease() { T* p = std::exchange(p_, nullptr); return p ? p->Release() : 0; }
    T* p_ = nullptr;
};
}
