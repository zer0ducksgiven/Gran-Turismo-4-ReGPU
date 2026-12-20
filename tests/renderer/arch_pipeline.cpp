#include "hal/arch_opt.h"
#include "hal/dma_wake.h"
#include "hal/frame_storage.h"
#include "host/renderer/shape_rows.h"
#include <cassert>
#include <cstdint>
#include <memory>

int main()
{
    using hal::arch::RenderHelpers;
    static_assert(RenderHelpers(0, 3) == 3 && RenderHelpers(8, 3) == 3);
    static_assert(RenderHelpers(1, 1) == 0 && RenderHelpers(2, 3) == 0);
    static_assert(RenderHelpers(3, 3) == 1 && RenderHelpers(4, 1) == 1);

    // Every ordering of a nudge relative to the walker's sleep window.
    hal::DmaWake wake;
    assert(!wake.Nudge()); // before arm: consume on next poll without sleeping
    assert(!wake.Nudge());
    assert(!wake.Arm());
    wake.Disarm();
    assert(wake.Arm());
    assert(wake.Nudge()); // already armed: wake the walker once
    assert(!wake.Nudge());
    wake.Disarm();
    assert(wake.Arm());
    wake.Disarm(); // timeout
    assert(!wake.Nudge());
    assert(!wake.Arm());
    wake.Disarm();

    using Ref = std::shared_ptr<int>;
    hal::FrameStorage<Ref> pool;
    std::vector<Ref> frame, next;
    frame.reserve(100);
    frame.push_back(std::make_shared<int>(17));
    const auto* memory = frame.data();
    std::weak_ptr<int> ref = frame.front();
    pool.Give(frame);
    pool.Take(next);
    assert(next.capacity() == 0 && *frame.front() == 17);
    frame.clear();
    pool.Give(frame);
    assert(ref.expired() && !frame.capacity());
    pool.Take(next);
    assert(next.empty() && next.data() == memory);
    std::vector<int> buffers[4];
    hal::FrameStorage<int> shapes;
    for (unsigned i = 0; i < 4; ++i)
    {
        buffers[i].reserve(10 * (i + 1));
        shapes.Give(buffers[i]);
    }
    assert(buffers[3].capacity() >= 40);
    shapes.Take(buffers[0]);
    assert(buffers[0].capacity() >= 30);

    // Include arbitrary float bit patterns, packed integer flags and
    // padding beyond the last shader row in the comparison.
    float source[23][4], draw[26][4], original[32][4], direct[128];
    uint32_t bits = 1;
    auto fill = [&](void* dest, size_t bytes) {
        auto* p = static_cast<uint8_t*>(dest);
        for (size_t i = 0; i < bytes; ++i)
            p[i] = uint8_t((bits = bits * 1664525u + 1013904223u) >> 24);
    };
    for (int i = 0; i < 1024; ++i)
    {
        fill(source, sizeof source);
        fill(draw, sizeof draw);
        memset(original, 0x5a, sizeof original);
        memset(direct, 0x5a, sizeof direct);
        memcpy(original, source, sizeof source);
        memcpy(original + 4, draw + 4, 2 * sizeof draw[0]);
        memcpy(original + 23, draw + 23, 3 * sizeof draw[0]);
        renderer::WriteShapeRows(direct, source, draw);
        assert(!memcmp(original, direct, sizeof original));
    }
}
