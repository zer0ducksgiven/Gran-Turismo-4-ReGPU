#pragma once
#include "hal/bytes.h"
#include <memory>
#include <vector>

namespace hal
{
// Only borrow records stored inline in an immutable GIF batch. A kRecRef
// points into a different buffer whose lifetime ends at the GS front end.
struct GsSource
{
    Bytes& batch;
    std::shared_ptr<const Bytes> owner;
    using Recycle = void (*)(Bytes&);
    Recycle recycle = nullptr;

    struct Owned : Bytes
    {
        Recycle recycle;
        Owned(Bytes&& b, Recycle f) : Bytes(std::move(b)), recycle(f) {}
        ~Owned() { if (recycle) recycle(*this); }
    };
};

// A batch can cross chunk boundaries. Keep it alive in every chunk that
// reads it. Count the retained input against the back queue's byte limit.
struct BackChunk
{
    Bytes records;
    std::vector<std::shared_ptr<const Bytes>> inputs;
    size_t retained = 0;

    void Keep(GsSource& src)
    {
        if (!src.owner)
            src.owner = std::make_shared<GsSource::Owned>(std::move(src.batch), src.recycle);
        if (inputs.empty() || inputs.back() != src.owner)
        {
            retained += src.owner->size();
            inputs.push_back(src.owner);
        }
    }
    size_t Weight() const { return records.size() + retained; }
};
}
