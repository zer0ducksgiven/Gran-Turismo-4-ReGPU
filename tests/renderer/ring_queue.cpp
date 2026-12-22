#include "hal/bytes.h"
#include "hal/flat_counter.h"
#include "hal/ring_queue.h"
#include <cassert>
#include <cstdint>
#include <memory>
#include <unordered_map>

int main()
{
    // Bytes: reserve on empty copies nothing, reserve on non-empty preserves exact live bytes.
    hal::Bytes b;
    b.reserve(64);
    assert(b.capacity() >= 64 && b.size() == 0);
    b.resize(40);
    for (size_t i = 0; i < 40; i++)
        b.data()[i] = uint8_t(i * 7 + 3);
    b.reserve(4096);
    assert(b.capacity() >= 4096 && b.size() == 40);
    for (size_t i = 0; i < 40; i++)
        assert(b.data()[i] == uint8_t(i * 7 + 3));
    b.clear();
    b.reserve(65536);
    assert(b.capacity() >= 65536 && b.size() == 0);

    // RingQueue: wrap-around, growth while wrapped, back()/front(), and immediate release on pop_front.
    hal::RingQueue<std::unique_ptr<int>> q;
    assert(q.empty() && q.size() == 0);
    for (int i = 0; i < 12; i++)
        q.push_back(std::make_unique<int>(i));
    for (int i = 0; i < 8; i++)
    {
        assert(*q.front() == i);
        q.pop_front();
    }
    assert(q.size() == 4 && *q.front() == 8 && *q.back() == 11);
    // Push past initial capacity (16) while head_ == 8 to test wrapped growth.
    for (int i = 12; i < 50; i++)
    {
        q.push_back(std::make_unique<int>(i));
        assert(*q.back() == i);
    }
    assert(q.size() == 42);
    for (int i = 8; i < 50; i++)
    {
        assert(*q.front() == i);
        q.pop_front();
    }
    assert(q.empty());

    // Ownership release on pop_front (important for Bytes/BackChunk shared_ptr lifetimes).
    hal::RingQueue<std::shared_ptr<int>> sq;
    auto sp = std::make_shared<int>(99);
    std::weak_ptr<int> wp = sp;
    sq.push_back(std::move(sp));
    assert(!wp.expired());
    sq.pop_front();
    assert(wp.expired());

    // FlatCounter: exact match against unordered_map across rehashes and generation clears.
    hal::FlatCounter fc(16);
    std::unordered_map<uint64_t, uint32_t> ref;
    uint64_t rng = 0x123456789ABCDEF0ull;
    for (int round = 0; round < 5; round++)
    {
        fc.Clear();
        ref.clear();
        for (int i = 0; i < 400; i++)
        {
            rng ^= rng >> 12;
            rng ^= rng << 25;
            rng ^= rng >> 27;
            const uint64_t key = (rng * 0x2545F4914F6CDD1Dull) % 97 + 1;
            assert(fc.PostIncrement(key) == ref[key]++);
        }
    }
    return 0;
}
