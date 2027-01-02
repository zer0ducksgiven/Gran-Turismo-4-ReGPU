// A mod course's scenery as small as the disc's own (docs/MODS.md, "New tracks").
// GT4 Revisited's tracks come as GT4 course files, but made for a program with memory to spare: every corner of every
// triangle on its own, with whole floats, so that one track can have 180 MB of shapes where the disc's have 4. Here each
// pre-lit shape is written again as the disc has them (docs/formats/model.md of GT4 Revisited, "Shapes"): long strips, places
// as 16 bit steps from one corner to the next on the disc's 2 mm grid, and 16 bit texture places. What is drawn is the same.
#include "hal/mod_scenery.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <thread>

#include "hal/mod_mesh.h"

namespace
{
using mods::Bytes;
constexpr float kGrid = 0.002f; // metres
constexpr float kTexel = 4096;  // of a texture's side
constexpr size_t kMost = 64;    // corners a packet
constexpr size_t kStrips = 60;  // strips a packet (their table is in the texture places' 64 fourth words, its count first)

template <class T> T Get(const uint8_t* d, size_t at) { T v; memcpy(&v, d + at, sizeof v); return v; }
template <class T> void Set(Bytes& b, size_t at, T v) { memcpy(&b[at], &v, sizeof v); }
template <class T> void Add(Bytes& b, T v)
{
    const size_t at = b.size();
    b.resize(at + sizeof v);
    memcpy(&b[at], &v, sizeof v);
}
void Align(Bytes& b, size_t to) { b.resize((b.size() + to - 1) / to * to); }

struct Corner
{
    float at[3], uv[2];
    uint8_t rgba[4];
};

// One packet's corners and strips; false when it is anything but plain floats
bool ReadPacket(const uint8_t* p, const uint8_t* end, uint32_t (&tag)[3], std::vector<Corner>& corners, std::vector<uint8_t>& strips)
{
    const uint8_t *at = nullptr, *uv = nullptr, *rgba = nullptr, *table = nullptr;
    uint32_t n = 0, nUv = 0, nRgba = 0, nTable = 0;
    bool tagged = false;
    while (p + 4 <= end)
    {
        const uint32_t to = Get<uint16_t>(p, 0) & 0x3FF, flags = Get<uint16_t>(p, 0) & 0xC000, count = p[2] ? p[2] : 256, op = p[3];
        p += 4;
        if (op == 0 || op == 0x05) continue; // (nothing, or a mode, which here can only be "none")
        if (op == 0x20) { p += 4; continue; }
        if ((op & 0x60) != 0x60 || !(flags & 0x8000)) return false;
        const uint32_t each = (((op >> 2) & 3) + 1) * (32 >> (op & 3)) / 8, size = (each * count + 3) / 4 * 4;
        if ((op & 3) == 3 || p + size > end) return false;
        switch (op & 0x6F)
        {
        case 0x68:
            if (to == 0xC0 && count == 1) memcpy(tag, p, 12), tagged = true;
            else if (to == 0) at = p, n = count;
            else return false;
            break;
        case 0x64: if (to != 0x40) return false; uv = p, nUv = count; break;
        case 0x6E: if (to != 0x80) return false; rgba = p, nRgba = count; break;
        case 0x62: if (to != 0x40) return false; table = p, nTable = count; break;
        default: return false;
        }
        p += size;
    }
    if (!tagged || !at || !uv || !rgba || !table || nUv != n || nRgba != n || nTable < 1u + table[0]) return false;
    uint32_t all = 0;
    for (uint32_t i = 0; i < table[0]; i++)
    {
        if (table[1 + i] % 3 || !table[1 + i]) return false;
        all += table[1 + i] / 3 + 2;
    }
    if (all != n) return false;
    strips.assign(table + 1, table + 1 + table[0]);
    corners.resize(n);
    for (uint32_t i = 0; i < n; i++)
        memcpy(corners[i].at, at + i * 12, 12), memcpy(corners[i].uv, uv + i * 8, 8), memcpy(corners[i].rgba, rgba + i * 4, 4);
    return true;
}

void Unpack(Bytes& b, uint32_t op, uint32_t to, size_t n, bool isSigned) { Add<uint32_t>(b, to | (isSigned ? 0x8000u : 0xC000u) | uint32_t(n) << 16 | op << 24); }

using mods::Vertex; // p: whole grid steps; uv: whole 4096ths; n[0]: red, green and blue, n[1]: alpha
Bytes WritePacket(const std::vector<Vertex>& v, const Bytes& strips, const uint32_t (&tag)[3])
{
    Bytes d;
    const size_t n = v.size();
    Unpack(d, 0x68, 0xC0, 1, false);
    Add<uint32_t>(d, uint32_t(n) | 0x8000), Add<uint32_t>(d, tag[1]), Add<uint32_t>(d, tag[2]);
    bool steps = true;
    for (size_t i = 1; i < n && steps; i++)
        for (int k = 0; k < 3; k++) steps &= std::fabs(v[i].p[k] - v[i - 1].p[k]) <= 32767;
    if (steps)
    {
        Add<uint32_t>(d, 0x05000002), Add<uint32_t>(d, 0x30000000);
        for (int k = 0; k < 3; k++) Add<int32_t>(d, int32_t(v[0].p[k]));
        Add<uint32_t>(d, 0);
        Unpack(d, 0x69, 0, n, true);
        for (size_t i = 0; i < n; i++)
            for (int k = 0; k < 3; k++) Add<int16_t>(d, i ? int16_t(v[i].p[k] - v[i - 1].p[k]) : int16_t(0));
        Align(d, 4);
        Add<uint32_t>(d, 0x05000000);
    }
    else
    {
        Unpack(d, 0x68, 0, n, true);
        for (const Vertex& x : v)
            for (float p : x.p) Add<int32_t>(d, int32_t(p));
    }
    Unpack(d, 0x6E, 0x80, n, false);
    for (const Vertex& x : v) Add<uint32_t>(d, uint32_t(x.n[0]) | uint32_t(x.n[1]) << 24);
    // the pictures repeat, so whole pictures can be taken off a packet's places until they fit 16 bits
    float low[2] = { 1e30f, 1e30f }, high[2] = { -1e30f, -1e30f };
    for (const Vertex& x : v)
        for (int k = 0; k < 2; k++) low[k] = std::min(low[k], x.uv[k]), high[k] = std::max(high[k], x.uv[k]);
    bool narrow = true;
    for (int k = 0; k < 2; k++)
    {
        low[k] = low[k] < -32767 || high[k] > 32767 ? (std::floor(low[k] / kTexel) + (high[k] - low[k] > 28000 ? 8 : 0)) * kTexel : 0;
        for (const Vertex& x : v) narrow &= std::fabs(x.uv[k] - low[k]) <= 32767;
    }
    Unpack(d, narrow ? 0x65 : 0x64, 0x40, n, true);
    for (const Vertex& x : v)
        for (int k = 0; k < 2; k++)
            if (narrow) Add<int16_t>(d, int16_t(x.uv[k] - low[k]));
            else Add<int32_t>(d, int32_t(std::clamp(x.uv[k], -8388607.0f, 8388607.0f)));
    Add<uint32_t>(d, 0x20000000), Add<uint32_t>(d, 0x3F3F3F3F);
    Unpack(d, 0x72, 0x40, strips.size() + 1, false);
    d.push_back(uint8_t(strips.size()));
    d.insert(d.end(), strips.begin(), strips.end());
    Align(d, 16);
    return d;
}

struct Packet
{
    Bytes data;
    uint16_t use; // its texture and material
};
Bytes WriteShape(uint16_t flags, const std::vector<Packet>& packets, size_t vertices, size_t triangles)
{
    Bytes b(16);
    Set(b, 4, kGrid);
    Set<uint16_t>(b, 8, flags | 0x80), Set<uint16_t>(b, 10, uint16_t(packets.size()));
    Set<uint16_t>(b, 12, uint16_t(std::min<size_t>(vertices, 65535))), Set<uint16_t>(b, 14, uint16_t(std::min<size_t>(triangles, 65535)));
    b.resize(16 + packets.size() * 8);
    Align(b, 16);
    for (size_t i = 0; i < packets.size(); i++)
    {
        Set<uint32_t>(b, 16 + i * 8, uint32_t(b.size()));
        Set<uint16_t>(b, 20 + i * 8, uint16_t(packets[i].data.size() / 16)), Set<uint16_t>(b, 22 + i * 8, packets[i].use);
        b.insert(b.end(), packets[i].data.begin(), packets[i].data.end());
    }
    return b;
}

// The shape again, or empty: it stays as it is
Bytes PackShape(const uint8_t* d, size_t size, size_t shape)
{
    const uint16_t flags = Get<uint16_t>(d, shape + 8), count = Get<uint16_t>(d, shape + 10);
    if (Get<float>(d, shape + 4) != 0 || (flags & ~0x4100) != 0 || shape + 16 + count * 8 > size) return {};
    std::vector<Packet> out;
    size_t vertices = 0, triangles = 0;
    std::vector<Corner> corners;
    std::vector<uint8_t> runs;
    for (size_t first = 0; first < count;)
    {
        // the packets with one texture and one tag, all together
        mods::Mesh mesh;
        uint32_t tag[3] = {};
        const uint16_t use = Get<uint16_t>(d, shape + 16 + first * 8 + 6);
        size_t next = first;
        for (; next < count && Get<uint16_t>(d, shape + 16 + next * 8 + 6) == use; next++)
        {
            const size_t at = shape + Get<uint32_t>(d, shape + 16 + next * 8), end = at + Get<uint16_t>(d, shape + 16 + next * 8 + 4) * 16;
            uint32_t mine[3];
            if (end > size || !ReadPacket(d + at, d + end, mine, corners, runs)) return {};
            if (next == first) memcpy(tag, mine, sizeof tag);
            else if (memcmp(tag + 1, mine + 1, 8)) break;
            const uint32_t base = uint32_t(mesh.vertices.size());
            for (const Corner& c : corners)
            {
                Vertex v{};
                for (int k = 0; k < 3; k++)
                {
                    v.p[k] = std::round(c.at[k] / kGrid) + 0.0f;
                    if (!(std::fabs(v.p[k]) < 16777216)) return {}; // (33 km: past it a float has no 2 mm)
                }
                for (int k = 0; k < 2; k++) v.uv[k] = std::round(c.uv[k] * kTexel) + 0.0f;
                if (!std::isfinite(v.uv[0]) || !std::isfinite(v.uv[1])) return {};
                v.n[0] = float(c.rgba[0] | c.rgba[1] << 8 | c.rgba[2] << 16), v.n[1] = c.rgba[3];
                mesh.vertices.push_back(v);
            }
            uint32_t from = base;
            for (const uint8_t r : runs)
            {
                for (uint32_t t = 0; t < r / 3u; t++)
                {
                    const uint32_t a = from + t, odd = t & 1;
                    mesh.indices.insert(mesh.indices.end(), { a + odd, a + 1 - odd, a + 2 });
                }
                from += r / 3u + 2;
            }
        }
        std::vector<Vertex> v;
        Bytes strips;
        const auto flush = [&] {
            if (!v.empty()) out.push_back({ WritePacket(v, strips, tag), use });
            v.clear(), strips.clear();
        };
        for (const std::vector<uint32_t>& whole : mods::Strips(mesh))
            for (size_t from = 0; from + 2 < whole.size();)
            {
                if (kMost - v.size() < 3 || strips.size() >= kStrips) flush();
                size_t n = std::min(whole.size() - from, kMost - v.size());
                if (from + n < whole.size() && n & 1) n--; // the next piece starts with an even triangle
                if (n < 3) { flush(); continue; }
                for (size_t i = 0; i < n; i++) v.push_back(mesh.vertices[whole[from + i]]);
                strips.push_back(uint8_t((n - 2) * 3));
                vertices += n, triangles += n - 2;
                from += n - 2;
            }
        flush();
        first = next;
    }
    if (out.size() > 65535) return {};
    return WriteShape(flags, out, vertices, triangles);
}
}

Bytes mods::PackScenery(const uint8_t* d, size_t size, std::string& error)
{
    const auto bad = [&](const char* why) { return error = why, Bytes{}; };
    if (size < 0x80 || memcmp(d, "MDLS", 4)) return bad("it is not a set of models");
    const size_t shapes = Get<uint16_t>(d, 0x18), sets = Get<uint16_t>(d, 0x1C), lists = Get<uint16_t>(d, 0x1E), models = Get<uint16_t>(d, 0x16);
    const size_t table = Get<uint32_t>(d, 0x3C), listTable = Get<uint32_t>(d, 0x44);
    if (table + shapes * 4 > size || listTable + lists * 4 > size) return bad("its tables are cut off");
    std::vector<uint32_t> at(shapes);
    if (shapes) memcpy(at.data(), d + table, shapes * 4);
    if (!shapes || !std::is_sorted(at.begin(), at.end())) return bad("its shapes are not in order");
    // The shapes must be one block, with everything that is after them moved by the same distance
    size_t end = at.back() + 16;
    if (end > size) return bad("its shapes are cut off");
    for (uint32_t k = 0, n = Get<uint16_t>(d, at.back() + 10); k < n; k++)
    {
        const size_t p = at.back() + 16 + k * 8;
        if (p + 8 > size) return bad("its shapes are cut off");
        end = std::max<size_t>(end, at.back() + Get<uint32_t>(d, p) + Get<uint16_t>(d, p + 4) * 16);
    }
    const size_t start = at.front();
    // What is written again below lies before the shapes or after them (a mod's list of textures lay among them: the game closed as it started)
    const auto apart = [&](size_t from, size_t bytes) { return from + bytes <= start || from >= end; };
    const size_t records = Get<uint32_t>(d, 0x38);
    if (records + models * 0x28 > size) return bad("its models are cut off");
    bool clear = start >= 0x80 && apart(table, shapes * 4) && apart(listTable, lists * 4) && apart(records, models * 0x28);
    for (size_t l = 0; l < lists && clear; l++)
    {
        const size_t list = Get<uint32_t>(d, listTable + l * 4);
        if (list + sets * 4 > size) return bad("its textures are cut off");
        clear = apart(list, sets * 4);
    }
    if (!clear) return bad("it has tables among its shapes");
    std::vector<Bytes> made(shapes);
    std::atomic<size_t> next{ 0 };
    std::vector<std::thread> workers;
    for (unsigned i = 0, n = std::clamp(std::thread::hardware_concurrency(), 2u, 16u); i < n; i++)
        workers.emplace_back([&] {
            for (size_t s; (s = next++) < shapes;)
            {
                made[s] = PackShape(d, size, at[s]);
                if (made[s].empty()) // as it is, up to the next one
                    made[s].assign(d + at[s], d + std::min(size, s + 1 < shapes ? size_t(at[s + 1]) : end));
            }
        });
    for (std::thread& t : workers) t.join();

    Bytes out(d, d + start);
    std::vector<uint32_t> moved(shapes);
    for (size_t s = 0; s < shapes; s++)
    {
        Align(out, 16);
        moved[s] = uint32_t(out.size());
        out.insert(out.end(), made[s].begin(), made[s].end());
        made[s] = {};
    }
    while (out.size() % 128 != end % 128) out.push_back(0); // (what follows keeps its alignment)
    const int64_t delta = int64_t(out.size()) - int64_t(end);
    if (end < size) out.insert(out.end(), d + end, d + size);
    // an offset is past the shapes, or before them, never inside
    bool good = true;
    const auto move = [&](uint32_t v) {
        good &= v < start || v >= end || !v;
        return v >= end ? uint32_t(v + delta) : v;
    };
    const auto place = [&](size_t was) { return size_t(was >= end ? was + delta : was); };
    for (const size_t h : { 0x04, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C, 0x50, 0x54, 0x58, 0x5C, 0x60, 0x68 })
        if (const uint32_t v = Get<uint32_t>(d, h)) Set(out, h, move(v));
    Set<uint32_t>(out, 0x10, uint32_t(out.size()));
    for (size_t s = 0; s < shapes; s++) Set(out, place(table) + s * 4, moved[s]);
    for (size_t m = 0; m < models; m++)
        for (const size_t f : { 0x04, 0x18 })
            if (const uint32_t v = Get<uint32_t>(d, records + m * 0x28 + f)) Set(out, place(records) + m * 0x28 + f, move(v));
    for (size_t l = 0; l < lists; l++)
    {
        const size_t list = Get<uint32_t>(d, listTable + l * 4);
        Set(out, place(listTable) + l * 4, move(uint32_t(list)));
        for (size_t s = 0; s < sets; s++)
            if (const uint32_t v = Get<uint32_t>(d, list + s * 4)) Set(out, place(list) + s * 4, move(v));
    }
    if (!good) return bad("it has tables among its shapes");
    // (made without a list of what to move when loaded: the offsets are from the set's start)
    return out;
}

// Each model of theirs is a place's shapes, whatever their textures: a picture went through the same 80 sets of textures
// (350 KB each) up to 2,600 times, which took most of its time. Here the whole scenery is one model: what is solid first,
// then what has holes, each set of textures once in both, and each place's box still tested for being in view.
bool mods::OrderScenery(std::vector<uint8_t>& d)
{
    if (d.size() < 0x80 || memcmp(d.data(), "MDLS", 4) || Get<uint32_t>(d.data(), 8)) return false;
    const size_t size = d.size(), models = Get<uint16_t>(d.data(), 0x16), records = Get<uint32_t>(d.data(), 0x38), shapes = Get<uint16_t>(d.data(), 0x18);
    if (models < 2 || records + models * 0x28 > size) return false;
    constexpr size_t kBox = 2 + 8 * 12; // the command, how many points, the points
    struct Group { size_t box; std::vector<uint16_t> shapes; };
    std::map<std::pair<int, uint32_t>, std::vector<Group>> order; // by kind (0 solid, 1 the ground under all, 2 with holes) and textures
    float low[3] = { 1e30f, 1e30f, 1e30f }, high[3] = { -1e30f, -1e30f, -1e30f };
    for (size_t m = 0; m < models; m++)
    {
        size_t at = Get<uint32_t>(d.data(), records + m * 0x28 + 0x18);
        const size_t box = at;
        if (at + kBox + 2 > size || d[at] != 0x0A || d[at + 1] != 8) return false;
        for (int i = 0; i < 24; i++)
        {
            const float v = Get<float>(d.data(), at + 2 + i * 4);
            if (!std::isfinite(v)) return false;
            low[i % 3] = std::min(low[i % 3], v), high[i % 3] = std::max(high[i % 3], v);
        }
        const size_t skipped = at + kBox + Get<int16_t>(d.data(), at + kBox);
        at += kBox + 2;
        int kind = 0;
        uint32_t textures = 0;
        for (bool done = false; !done;)
        {
            if (at + 4 > size) return false;
            const auto shape = [&](uint32_t which) {
                std::vector<Group>& in = order[{ kind, textures }];
                if (in.empty() || in.back().box != box) in.push_back({ box, {} });
                in.back().shapes.push_back(uint16_t(which));
                return which < shapes;
            };
            switch (d[at])
            {
            case 0x04: if (!shape(d[at + 1])) return false; at += 2; break;
            case 0x05: if (!shape(Get<uint16_t>(d.data(), at + 1))) return false; at += 3; break;
            case 0x2B: textures = d[at + 1], at += 2; break;
            case 0x2C: textures = Get<uint16_t>(d.data(), at + 1), at += 3; break;
            case 0x1C: // the alpha test: for holes, and back
                if (d[at + 1] == 6 && d[at + 2] == 0x3F && d[at + 3] == 0x2E) kind = 2;
                else if (d[at + 1] == 6 && d[at + 2] == 0x20 && d[at + 3] == 0x2D) kind = 0;
                else return false;
                at += 4;
                break;
            case 0x2E: if (kind) return false; kind = 1, at++; break;
            case 0x0B: // (what it changed is put back after its box)
            {
                const uint8_t* rest = &d[at + 1];
                if (at + 8 > size || at + 1 != skipped) return false;
                if (kind == 1 && *rest++ != 0x2D) return false;
                if (kind == 2 && *rest == 0x1C) rest += 4;
                if (*rest) return false;
                done = true;
                break;
            }
            default: return false;
            }
        }
    }
    Bytes b;
    int kind = 0;
    for (const auto& [what, groups] : order)
    {
        if (what.first != kind)
        {
            if (kind == 1) b.push_back(0x2D);
            kind = what.first;
            if (kind == 1) b.push_back(0x2E);
            else b.insert(b.end(), { 0x1C, 6, 0x3F, 0x2E });
        }
        b.push_back(0x2C), Add<uint16_t>(b, uint16_t(what.second));
        for (const Group& g : groups)
            for (size_t from = 0; from < g.shapes.size(); from += 10000) // (a jump is 16 bits)
            {
                const size_t n = std::min<size_t>(g.shapes.size() - from, 10000);
                b.insert(b.end(), d.begin() + g.box, d.begin() + g.box + kBox);
                Add<int16_t>(b, int16_t(2 + n * 3 + 1));
                for (size_t i = 0; i < n; i++) b.push_back(0x05), Add<uint16_t>(b, g.shapes[from + i]);
                b.push_back(0x0B);
            }
    }
    if (kind == 1) b.push_back(0x2D);
    if (kind == 2) b.insert(b.end(), { 0x1C, 6, 0x20, 0x2D });
    b.push_back(0);
    Align(d, 16);
    const uint32_t program = uint32_t(d.size());
    d.insert(d.end(), b.begin(), b.end());
    Align(d, 128);
    Set<uint16_t>(d, 0x16, 1), Set<uint32_t>(d, 0x10, uint32_t(d.size()));
    Set<uint32_t>(d, records + 0x18, program);
    float reach = 0;
    for (int k = 0; k < 3; k++) Set<float>(d, records + 0x0C + k * 4, (low[k] + high[k]) / 2), reach += (high[k] - low[k]) * (high[k] - low[k]) / 4;
    Set<float>(d, records + 0x08, std::sqrt(reach));
    return true;
}

// GT4 Revisited draws a model that doesn't say which textures it has with the set's first; GT4 keeps the ones last used, those of
// another set even (Odawara Pikes Peak's mist came out as walls). Such models say it here. One with anything unknown stays as it is
static void NameTextures(Bytes& d)
{
    const size_t size = d.size(), models = Get<uint16_t>(d.data(), 0x16), records = Get<uint32_t>(d.data(), 0x38);
    if (!Get<uint16_t>(d.data(), 0x1C) || !Get<uint16_t>(d.data(), 0x1E) || records + models * 0x28 > size) return;
    Bytes added;
    std::vector<std::pair<size_t, size_t>> moved; // a model's record, its program's place in added
    for (size_t m = 0; m < models; m++)
    {
        const size_t record = records + m * 0x28, start = Get<uint32_t>(d.data(), record + 0x18);
        bool shapes = false, done = false, known = true;
        size_t at = start;
        while (known && !done && at + 4 <= size)
            switch (d[at])
            {
            case 0x00: done = true, at++; break;
            case 0x04: shapes = true, at += 2; break;
            case 0x05: shapes = true, at += 3; break;
            case 0x0A: at += 2 + d[at + 1] * 12 + 2; break; // the box, and how far to go past what is in it
            case 0x1C: at += 3; break;                      // the alpha test
            case 0x0B: case 0x25: case 0x26: case 0x2D: case 0x2E: at++; break;
            default: known = false; // (0x2B and 0x2C, which name them, too)
            }
        if (!known || !done || !shapes) continue;
        moved.push_back({ record, added.size() });
        added.push_back(0x2B), added.push_back(0);
        added.insert(added.end(), d.begin() + start, d.begin() + at);
    }
    if (moved.empty()) return;
    Align(d, 16);
    for (const auto& [record, at] : moved) Set<uint32_t>(d, record + 0x18, uint32_t(d.size() + at));
    d.insert(d.end(), added.begin(), added.end());
    Align(d, 128);
    Set<uint32_t>(d, 0x10, uint32_t(d.size()));
}

bool mods::CompleteSet(std::vector<uint8_t>& d)
{
    const auto u32 = [&](size_t at) { uint32_t v = 0; if (at + 4 <= d.size()) memcpy(&v, &d[at], 4); return v; };
    const auto u16 = [&](size_t at) { uint16_t v = 0; if (at + 2 <= d.size()) memcpy(&v, &d[at], 2); return uint32_t(v); };
    if (d.size() < 0x80 || memcmp(d.data(), "MDLS", 4)) return false;
    if (u32(8)) return true; // (the disc's: it has its list)
    NameTextures(d);
    const uint32_t size = u32(0x10), models = u16(0x16), shapes = u16(0x18), sets = u16(0x1C), lists = u16(0x1E);
    const uint32_t modelsAt = u32(0x38), shapesAt = u32(0x3C), materialsAt = u32(0x40), listsAt = u32(0x44);
    if (size > d.size() || uint64_t(modelsAt) + models * 0x28 > size || uint64_t(shapesAt) + shapes * 4 > size || uint64_t(materialsAt) + u16(0x1A) * 0x50 > size ||
        uint64_t(listsAt) + lists * 4 > size || u16(0x2A) || u16(0x2E) || u32(0x48) || u32(0x68)) // (names, skinned sets: none of theirs has them)
        return false;
    d.resize(size);
    std::vector<uint32_t> at;
    const auto pointer = [&](uint32_t where) {
        const uint32_t v = u32(where);
        if (v) at.push_back(where);
        return v < size;
    };
    bool good = true;
    for (uint32_t p : { 0x38, 0x3C, 0x40, 0x44 }) good = pointer(p) && good;
    for (uint32_t i = 0; i < models; i++) good = pointer(modelsAt + i * 0x28 + 4) && pointer(modelsAt + i * 0x28 + 0x18) && good;
    for (uint32_t i = 0; i < shapes; i++) good = pointer(shapesAt + i * 4) && good;
    for (uint32_t i = 0; listsAt && i < lists; i++)
    {
        good = pointer(listsAt + i * 4) && good;
        const uint32_t list = u32(listsAt + i * 4);
        if (!list) continue;
        if (uint64_t(list) + sets * 4 > size) return false;
        for (uint32_t k = 0; k < sets; k++) good = pointer(list + k * 4) && good;
    }
    if (!good) return false;
    const auto put = [&](size_t where, auto v) { memcpy(&d[where], &v, sizeof v); };
    // the instance, then the list of the materials' variations: one
    constexpr uint32_t kInstance = 0x20;
    d.resize((d.size() + 15) / 16 * 16);
    const uint32_t instance = uint32_t(d.size()), variations = instance + kInstance;
    d.resize(variations + 16);
    put(0x7C, instance), put(0x36, int16_t(-int(kInstance))), d[0x14] = d[0x15] = 1;
    put(variations, materialsAt), put(0x60, variations), d[0x2C] = 1;
    for (uint32_t p : { 0x60u, 0x7Cu, variations }) at.push_back(p);
    std::sort(at.begin(), at.end());
    at.erase(std::unique(at.begin(), at.end()), at.end());
    // the pointers' places, each from the one before (func_0057A680)
    const uint32_t reloc = uint32_t(d.size());
    std::vector<uint8_t> r(8);
    const auto packed = [&](uint32_t v) { // func_0057A090
        if (v < 0x80) r.push_back(uint8_t(v));
        else if (v < 0x4000) r.push_back(uint8_t(0x80 | v >> 8)), r.push_back(uint8_t(v));
        else r.push_back(uint8_t(0xC0 | v >> 24)), r.push_back(uint8_t(v >> 16)), r.push_back(uint8_t(v >> 8)), r.push_back(uint8_t(v));
    };
    packed(3), packed(0), packed(uint32_t(at.size())), packed(at[0]);
    for (size_t i = 1; i < at.size();)
    {
        const uint32_t each = at[i] - at[i - 1];
        size_t n = 1;
        while (i + n < at.size() && n < 0x80 && at[i + n] - at[i + n - 1] == each) n++;
        r.push_back(uint8_t(n == 1 ? 0 : 0x7F + n)), packed(each);
        i += n;
    }
    r.push_back(0);
    const uint32_t length = uint32_t(r.size());
    memcpy(r.data(), &length, 4);
    r.resize(r.size() + 8); // (no names after it)
    d.insert(d.end(), r.begin(), r.end());
    put(4, reloc), put(8, uint32_t(r.size())), put(0x0C, 0u);
    d.resize((d.size() + 127) / 128 * 128);
    put(0x10, uint32_t(d.size()));
    return true;
}
