// Generation-stamped flat open-addressed uint64_t -> uint32_t counter table.
// Replaces per-frame cleared std::unordered_map<uint64_t, uint32_t> (GsBatch): O(1) clear,
// zero heap allocations per frame, and exact counts for arbitrarily many keys (grows at 50% load).
#pragma once
#include <cstdint>
#include <vector>

namespace hal
{
class FlatCounter
{
public:
    explicit FlatCounter(size_t initialCap = 1024) : slots_(initialCap) {}

    uint32_t PostIncrement(uint64_t key)
    {
        if (used_ * 2 >= slots_.size())
            rehash(slots_.size() * 2);
        const size_t mask = slots_.size() - 1;
        size_t i = hash(key) & mask;
        for (;;)
        {
            Slot& s = slots_[i];
            if (s.gen != gen_)
            {
                s = { key, 1, gen_ };
                used_++;
                return 0;
            }
            if (s.key == key)
                return s.count++;
            i = (i + 1) & mask;
        }
    }

    void Clear()
    {
        used_ = 0;
        if (++gen_ == 0)
        {
            for (Slot& s : slots_)
                s.gen = 0;
            gen_ = 1;
        }
    }

private:
    struct Slot
    {
        uint64_t key = 0;
        uint32_t count = 0;
        uint32_t gen = 0;
    };

    static size_t hash(uint64_t k)
    {
        k ^= k >> 33;
        k *= 0xFF51AFD7ED558CCDull;
        return size_t(k ^ (k >> 33));
    }

    void rehash(size_t nextCap)
    {
        std::vector<Slot> next(nextCap);
        const size_t mask = nextCap - 1;
        for (const Slot& s : slots_)
        {
            if (s.gen != gen_)
                continue;
            size_t i = hash(s.key) & mask;
            while (next[i].gen == gen_)
                i = (i + 1) & mask;
            next[i] = s;
        }
        slots_.swap(next);
    }

    std::vector<Slot> slots_;
    size_t used_ = 0;
    uint32_t gen_ = 1;
};
}
