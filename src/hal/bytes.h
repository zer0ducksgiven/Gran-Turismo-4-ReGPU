// Byte buffers for the render threads' queues (src/hal/gif.cpp, src/hal/gs.cpp): grown without
// zeroing what is about to be written over, and moved and grown with realloc/memcpy. (A
// std::vector with a no-init allocator still constructed, moved and value-initialised element by
// element: 44-70% of the VU1 thread in races.)
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <utility>

namespace hal
{
class Bytes
{
public:
    Bytes() = default;
    Bytes(const Bytes&) = delete;
    Bytes& operator=(const Bytes&) = delete;
    Bytes(Bytes&& o) noexcept : p_(o.p_), size_(o.size_), cap_(o.cap_) { o.p_ = nullptr, o.size_ = o.cap_ = 0; }
    Bytes& operator=(Bytes&& o) noexcept
    {
        if (this != &o)
        {
            free(p_);
            p_ = o.p_, size_ = o.size_, cap_ = o.cap_;
            o.p_ = nullptr, o.size_ = o.cap_ = 0;
        }
        return *this;
    }
    ~Bytes() { free(p_); }

    uint8_t* data() { return p_; }
    const uint8_t* data() const { return p_; }
    size_t size() const { return size_; }
    size_t capacity() const { return cap_; }
    bool empty() const { return size_ == 0; }
    void clear() { size_ = 0; }
    void reserve(size_t n)
    {
        if (n <= cap_)
            return;
        // Allocate and copy only the live bytes with the executable's own SIMD memcpy: under Wine,
        // ntdll's HeapReAlloc moves blocks one byte at a time (and realloc copies unused capacity).
        void* q = malloc(n);
        if (!q)
            throw std::bad_alloc();
        if (size_)
            memcpy(q, p_, size_);
        free(p_);
        p_ = static_cast<uint8_t*>(q), cap_ = n;
    }
    // the new bytes are left as they are: the caller writes them
    void resize(size_t n)
    {
        if (n > cap_)
            reserve(n > cap_ * 2 ? n : cap_ * 2);
        size_ = n;
    }
    friend void swap(Bytes& a, Bytes& b) noexcept
    {
        std::swap(a.p_, b.p_), std::swap(a.size_, b.size_), std::swap(a.cap_, b.cap_);
    }

private:
    uint8_t* p_ = nullptr;
    size_t size_ = 0, cap_ = 0;
};
}
