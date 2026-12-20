#pragma once
#include <array>
#include <cstddef>
#include <vector>

namespace hal
{
// Only empty arrays pass between frames. The renderer releases texture
// references and retires the last mesh ticket before returning storage.
// Give and Take run under the frame queue lock.
template<class T>
class FrameStorage
{
    std::array<std::vector<T>, 3> slots;
public:
    void Give(std::vector<T>& empty)
    {
        if (!empty.empty() || !empty.capacity() || empty.capacity() > (8u << 20) / sizeof(T))
            return;
        for (auto& slot : slots)
            if (!slot.capacity())
            {
                slot.swap(empty);
                return;
            }
    }

    void Take(std::vector<T>& empty)
    {
        auto* best = &slots[0];
        for (auto& slot : slots)
            if (slot.capacity() > best->capacity())
                best = &slot;
        if (empty.empty() && best->capacity() > empty.capacity())
            empty.swap(*best);
    }
};
}
