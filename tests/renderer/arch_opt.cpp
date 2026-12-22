#include "hal/gs_dependencies.h"
#include "hal/gs_source.h"
#include "native/geometry_cache.h"
#include <cassert>

int main()
{
    // One GIF batch spans two output chunks. Retiring the first must
    // neither invalidate the second nor release the allocation early.
    hal::BackChunk a, b;
    static hal::Bytes recycled;
    std::weak_ptr<const hal::Bytes> weak;
    const uint8_t* payload;
    {
        hal::Bytes batch;
        batch.resize(4096);
        batch.data()[63] = 123;
        payload = batch.data();
        hal::GsSource src{batch, {}, [](hal::Bytes& bytes) { recycled = std::move(bytes); }};
        a.Keep(src);
        a.Keep(src);
        assert(a.Weight() == 4096 && batch.empty());
        weak = src.owner;
        b.Keep(src);
    }
    a = {};
    assert(!weak.expired() && payload[63] == 123);
    b = {};
    assert(weak.expired() && recycled.data() == payload);

    // Interleaved borrows from two sources must not duplicate inputs or double-count retained bytes.
    {
        hal::Bytes ba, bb;
        ba.resize(1024);
        bb.resize(2048);
        hal::GsSource sa{ba, {}, nullptr}, sb{bb, {}, nullptr};
        assert(sa.Buffer().data() == ba.data() && sa.Buffer().size() == 1024);
        hal::BackChunk c;
        c.Keep(sa);
        c.Keep(sb);
        c.Keep(sa);
        c.Keep(sb);
        assert(c.inputs.size() == 2 && c.Weight() == 3072);
        assert(sa.Buffer().size() == 1024 && sb.Buffer().size() == 2048);
    }

    uint32_t pixels[] = {99, 1, 2, 3, 99, 4, 5, 6};
    uint8_t dst[32]{};
    assert(!hal::CopyReadbackRows(dst, 1, pixels + 1, 4, 3, 2));
    assert(!hal::CopyReadbackRows(dst, 2, pixels + 1, 4, 0, 2));
    uint32_t expected[] = {1, 2, 3, 4, 5, 6, 0, 0};
    assert(dst[0] == 0);
    assert(hal::CopyReadbackRows(dst, 2, pixels + 1, 4, 3, 2) == dst + 24);
    assert(!memcmp(dst, expected, sizeof dst));

    hal::FrameWrites writes;
    struct Prim { uint64_t frame; };
    std::vector<Prim> draws{{2}, {3}, {0xFFFFFFFF000001FFull}};
    assert(writes.Contains(draws, 64));
    assert(!writes.Contains(draws, 65));
    assert(writes.Contains(draws, 511 * 32));
    assert(writes.Contains(draws, 96));
    assert(!writes.Contains(draws, 0));
    draws.push_back({512});
    assert(writes.Contains(draws, 0));
    writes.Reset();
    draws.clear();
    assert(!writes.Contains(draws, 0));

    uint8_t mem[16384]{};
    native::GeometrySnapshot saved;
    native::ShapeCall call{};
    call.strips = 1;
    call.strip[0] = call.verts = 32;
    call.pre = 4;
    call.top = 832;
    assert(saved.Fits(call));
    saved.Capture(mem, call);
    for (unsigned byte = call.top * 16; byte < sizeof mem; ++byte)
    {
        mem[byte] = 1;
        assert(!saved.Matches(mem, call));
        mem[byte] = 0;
    }
    call.mix = 0.75f; // dynamic constants still evaluated on every call
    assert(saved.Matches(mem, call));
    call.strip[0] = 31;
    assert(!saved.Matches(mem, call));
    call.top++;
    assert(!saved.Fits(call)); // VU memory wrap: run normal lookup

    call.pre = 0;
    call.top = 0;
    call.strip[0] = 32;
    saved.Capture(mem, call);
    mem[32 * 16] = 1; // unrelated second set
    assert(saved.Matches(mem, call));
    mem[128 * 16 + 15] = 1;
    assert(!saved.Matches(mem, call));
    mem[128 * 16 + 15] = 0;
    call.pre = 1;
    assert(!saved.Matches(mem, call));

    // LightRows matches shape_math.inl's constant rows for every lighting routine 0..14.
    assert(native::LightRows(0) == 0);
    assert(native::LightRows(1) == 9 && native::LightRows(2) == 9 && native::LightRows(3) == 9 && native::LightRows(4) == 9);
    assert(native::LightRows(5) == 5 && native::LightRows(8) == 5 && native::LightRows(14) == 5);
    assert(native::LightRows(6) == 6 && native::LightRows(9) == 6);
    assert(native::LightRows(7) == 3 && native::LightRows(10) == 1);
    assert(native::LightRows(11) == 16 && native::LightRows(12) == 16 && native::LightRows(13) == 16);
}
