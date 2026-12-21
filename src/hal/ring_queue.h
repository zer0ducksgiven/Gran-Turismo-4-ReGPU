// Fixed-overhead FIFO queue backed by a circular buffer: avoids MSVC std::deque's one-element
// heap block per push_back whenever sizeof(T) > 8 (hal::Bytes, hal::BackChunk, QueueOp).
#pragma once
#include <cstddef>
#include <utility>
#include <vector>

namespace hal
{
template <class T>
class RingQueue
{
public:
    bool empty() const { return count_ == 0; }
    size_t size() const { return count_; }
    T& front() { return buf_[head_]; }
    const T& front() const { return buf_[head_]; }
    T& back() { return buf_[(head_ + count_ - 1) & (buf_.size() - 1)]; }
    const T& back() const { return buf_[(head_ + count_ - 1) & (buf_.size() - 1)]; }

    void push_back(T&& v)
    {
        if (count_ == buf_.size())
            grow();
        buf_[(head_ + count_) & (buf_.size() - 1)] = std::move(v);
        count_++;
    }
    void push_back(const T& v)
    {
        if (count_ == buf_.size())
            grow();
        buf_[(head_ + count_) & (buf_.size() - 1)] = v;
        count_++;
    }
    void pop_front()
    {
        buf_[head_] = T{};
        head_ = (head_ + 1) & (buf_.size() - 1);
        count_--;
    }
    void clear()
    {
        while (count_)
            pop_front();
        head_ = 0;
    }

private:
    void grow()
    {
        const size_t nextCap = buf_.empty() ? 16 : buf_.size() * 2;
        std::vector<T> next(nextCap);
        const size_t mask = buf_.size() - 1;
        for (size_t i = 0; i < count_; i++)
            next[i] = std::move(buf_[(head_ + i) & mask]);
        buf_.swap(next);
        head_ = 0;
    }

    std::vector<T> buf_;
    size_t head_ = 0, count_ = 0;
};
}
