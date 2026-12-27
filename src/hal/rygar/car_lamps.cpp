// The lit lamps of the race's cars (car_lamps.h), for the game's thread as it draws them (src/game/runtime/rygar_scene.c).
#include "hal/rygar/car_lamps.h"

#include <cstring>
#include <deque>
#include <unordered_map>

#include "hal/game_abi.h"
#include "hal/memory.h"
#include "host/log.h"

namespace
{
using namespace hal;
template <class T> T At(uint32_t address)
{
    T v;
    memcpy(&v, Ptr(address), sizeof v);
    return v;
}
struct Model
{
    uint64_t what = 0; // (another car's may come to lie at the same place)
    rygar::LitShapeMap lit;
};
std::deque<Model> models;
}

// Of a model in memory (a ModelSet2 and which of its models) the shapes that are lamps as they shine: a number for gt4_rygar_lit_pictures,
// 0: none. Its program is read once, a millisecond or so
extern "C" int GT4_GAME_ABI gt4_rygar_lit_model(const void* set, int index)
{
    const uint32_t self = GuestAddr(set), model = At<uint32_t>(self + 0x38) + uint32_t(index) * 40, program = At<uint32_t>(model + 0x18), shapes = At<uint32_t>(self + 0x3C), count = At<uint16_t>(self + 0x18);
    if (!program || !shapes)
        return 0;
    // the box its program is seen by and the program's first steps tell cars apart
    uint64_t what = 14695981039346656037ull;
    const auto add = [&](uint32_t from, uint32_t bytes) {
        for (uint32_t i = 0; i + 4 <= bytes; i += 4)
            what = (what ^ At<uint32_t>(from + i)) * 1099511628211ull;
    };
    if (const uint32_t box = At<uint32_t>(model + 4))
        add(box, At<uint8_t>(model + 1) * 12u);
    add(program, 64);
    what = (what ^ shapes ^ uint64_t(count) << 32) * 1099511628211ull;
    static std::unordered_map<uint32_t, int> at;
    if (models.size() > 2000)
        models.clear(), at.clear();
    const auto [it, fresh] = at.try_emplace(program, int(models.size()));
    if (fresh)
        models.emplace_back();
    Model& m = models[size_t(it->second)];
    if (m.what != what)
    {
        m.what = what;
        // (an address is a place in this, as an offset is in a file)
        const std::span<const uint8_t> memory{ Ptr(0), 0x40000000u };
        m.lit = rygar::LitShapes(memory, program, [&](uint32_t k) { return k < count ? At<uint32_t>(shapes + k * 4) : 0u; }, true);
        size_t pictures = 0;
        for (const auto& [shape, numbers] : m.lit)
            pictures += numbers.size();
        if (!m.lit.empty())
            Log("rygar: a car's lamps: model %d at %08X, %u shapes, %zu of them with %zu pictures of lit lamps", index, program, count, m.lit.size(), pictures);
    }
    return m.lit.empty() ? 0 : it->second + 1;
}

// A shape of it: the numbers (from 1) of its pictures that shine, at most room; how many
extern "C" int GT4_GAME_ABI gt4_rygar_lit_pictures(int model, int shape, int* numbers, int room)
{
    const rygar::LitShapeMap& lit = models[size_t(model - 1)].lit;
    const auto it = lit.find(uint32_t(shape));
    int n = 0;
    if (it != lit.end())
        for (const uint32_t t : it->second)
            if (n < room)
                numbers[n++] = int(t);
    return n;
}
