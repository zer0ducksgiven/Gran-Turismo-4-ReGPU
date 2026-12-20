#pragma once
#include "hal/bytes.h"
#include <algorithm>
#include <memory>
#include <vector>

namespace hal
{
// Borrow records from an immutable GIF or held VU1 ring batch. The first borrow moves
// the backing Bytes into a refcounted Owned block whose destructor recycles the buffer.
struct GsSource
{
    Bytes& batch;
    std::shared_ptr<const Bytes> owner;
    using Recycle = void (*)(Bytes&);
    Recycle recycle = nullptr;

    const Bytes& Buffer() const { return owner ? *owner : batch; }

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
        if (std::find(inputs.begin(), inputs.end(), src.owner) == inputs.end())
        {
            retained += src.owner->size();
            inputs.push_back(src.owner);
        }
    }
    size_t Weight() const { return records.size() + retained; }
};
}
