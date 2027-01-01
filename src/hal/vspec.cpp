// Vspec (docs/VSPEC-PLAN.md): the game's own car and event tables, changed as they load. The disc is never written.
//
// The tables are specdb/GT4_US2560/*.dbt and *.idi. The game's loaders (the overrides of func_00448FF8, func_00449070,
// func_00449898) hand each file here; a table with edits is unpacked, changed and given back in the format's own plain
// form (flag bit 0 clear: func_004490F8, DatabaseTable::getRowN), so the game reads it with its own code.
//
//   .dbt  "GTDB", u16 flags (1: packed), u16, count, row size, { key, offset } sorted by key, rows
//   .idi  "GTID", count, u32, table, { offset, key } sorted by name (length, then bytes), { u16 length + 1, name, 0 }
//
// Edits are lines of text, the built-in ones (vspec_tables.h) and those of the file in GT4_VSPEC_TABLES:
//   TABLE name field=value ...            change a row; name is the row's own, or its key as a number
//   TABLE +name from other field=value    a new row that starts as a copy of another
// A field is a name from kFields or @offset:type (u8 s8 u16 s16 u32 s32). '#' starts a comment.
#include "hal/low_memory.h"
#include "hal/game_abi.h"
#include "hal/rygar/circuit.h"
#include "hal/vspec.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "hal/cheats.h"
#include "hal/data_patches.h"
#include "hal/disc_volume.h"
#include "hal/vspec_about.h"
#include "hal/vspec_engines.h"
#include "hal/vspec_cars.h"
#include "hal/vspec_hidden.h"
#include "hal/vspec_super.h"
#include "hal/mod_events.h"
#include "hal/stills.h"
#include "hal/vspec_tables.h"
#include "hal/vspec_wheels.h"
#include "host/log.h"
#include "host/settings.h"

namespace
{
using Bytes = std::vector<uint8_t>;
constexpr char kDir[] = "specdb/GT4_US2560/";

uint32_t U32(const uint8_t* p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}
void Put32(Bytes& b, uint32_t v)
{
    b.insert(b.end(), reinterpret_cast<uint8_t*>(&v), reinterpret_cast<uint8_t*>(&v) + 4);
}

struct Table
{
    uint16_t flags = 0, kind = 0;
    bool packed = false; // as the disc has it (written packed again: PackTable)
    uint32_t size = 0;
    std::map<uint32_t, Bytes> rows;
    std::vector<std::pair<uint32_t, Bytes>> list; // instead, for a table with several rows to a key (VARIATION: a row a paint)
};

// one packed row (func_00449440: Huffman codes, lowest bit first; func_00449600: a copy, or a change of a shared row)
bool UnpackRow(const uint8_t* p, const uint8_t* end, const uint8_t* shortCodes, const std::map<uint64_t, uint8_t>& longCodes, const uint8_t* shared,
    const uint8_t* sharedEnd, uint32_t size, Bytes& row)
{
    if (p >= end)
        return false;
    const uint32_t n = *p++;
    Bytes b;
    for (uint32_t bit = 0; b.size() < n;)
    {
        uint64_t v = 0;
        for (uint32_t i = 0; i < 5 && p + bit / 8 + i < end; i++)
            v |= uint64_t(p[bit / 8 + i]) << (8 * i);
        v = v >> (bit % 8) & 0xFFFFFFFF;
        uint8_t value = shortCodes[2 * (v & 255)], length = shortCodes[2 * (v & 255) + 1];
        for (uint32_t l = 9; !length && l < 33; l++)
            if (const auto at = longCodes.find(uint64_t(l) << 32 | (v & ((uint64_t(1) << l) - 1))); at != longCodes.end())
                value = at->second, length = uint8_t(l);
        if (!length || p + bit / 8 >= end)
            return false;
        b.push_back(value);
        bit += length;
    }
    if (b.empty())
        return false;
    const uint32_t kind = b[0] >> 6, from = (b[0] & 63) * size;
    if (kind == 1)
    {
        if (b.size() < 1 + size)
            return false;
        row.assign(b.begin() + 1, b.begin() + 1 + size);
        return true;
    }
    if (kind == 3 || shared + from + size > sharedEnd)
        return false;
    row.assign(shared + from, shared + from + size);
    if (kind == 2)
    {
        size_t next = 1 + (size + 7) / 8;
        for (uint32_t i = 0; i < size; i++)
            if (b[1 + i / 8] >> (i % 8) & 1)
            {
                if (next >= b.size())
                    return false;
                row[i] = b[next++];
            }
    }
    return true;
}

bool ReadTable(const uint8_t* d, size_t n, Table& t, bool asList = false)
{
    const auto add = [&](uint32_t k, Bytes&& row) {
        if (!asList)
            return t.rows.emplace(k, std::move(row)).second;
        t.list.emplace_back(k, std::move(row));
        return true;
    };
    if (n < 16 || memcmp(d, "GTDB", 4))
        return false;
    const uint32_t flags = d[4] | d[5] << 8, count = U32(d + 8);
    t.flags = uint16_t(flags & ~1u); // not packed any more
    t.packed = flags & 1;
    t.kind = uint16_t(d[6] | d[7] << 8);
    t.size = U32(d + 12);
    const size_t after = 16 + size_t(count) * 8;
    if (!t.size || after > n)
        return false;
    const auto key = [&](uint32_t i) { return U32(d + 16 + i * 8); };
    const auto offset = [&](uint32_t i) { return size_t(U32(d + 20 + i * 8)); };
    if (!(flags & 1))
    {
        for (uint32_t i = 0; i < count; i++)
        {
            if (after + offset(i) + t.size > n || !add(key(i), Bytes(d + after + offset(i), d + after + offset(i) + t.size)))
                return false;
        }
        return true;
    }
    if (after + 0x208 > n)
        return false;
    const size_t sharedAt = after + U32(d + after), longCount = U32(d + after + 4);
    if (sharedAt + 8 > n || after + 0x208 + longCount * 8 > sharedAt)
        return false;
    std::map<uint64_t, uint8_t> longCodes;
    for (size_t i = 0; i < longCount; i++)
    {
        const uint8_t* e = d + after + 0x208 + i * 8;
        longCodes[uint64_t(e[0]) << 32 | U32(e + 4)] = e[1];
    }
    const size_t rows = sharedAt + U32(d + sharedAt);
    if (rows > n)
        return false;
    for (uint32_t i = 0; i < count; i++)
    {
        Bytes row;
        // (two rows with one key: no table with edits has them, and a map would drop one)
        if (rows + offset(i) >= n || !UnpackRow(d + rows + offset(i), d + n, d + after + 8, longCodes, d + sharedAt + 8, d + rows, t.size, row) ||
            !add(key(i), std::move(row)))
            return false;
    }
    return true;
}

// A table in the disc's packed form (what ReadTable and func_00449440/func_00449600 read): each row a copy of one of 64
// shared rows, that with some bytes changed, or itself, as bytes in Huffman codes. The game holds its tables on its own
// heap, and RACE unpacked is three times its packed size: with the Championship Builder's and the events folder's rows
// that crowded out the World Map. Empty if this table cannot be packed (then it goes plain).
// A table with several rows to a key (t.list: VARIATION, a row a paint) packs as the disc has it too, its rows in their
// order: VARIATIONamerican plain is 84 KB more of the heap, enough that the page after a championship's race could not
// load its model (func_00578CF0 waiting for memory nothing frees).
Bytes PackTable(const Table& t)
{
    const uint32_t size = t.size;
    if ((t.list.empty() == t.rows.empty()) || size + 1 > 255)
        return {};
    std::vector<std::pair<uint32_t, const Bytes*>> all; // the rows in the order they are written
    for (const auto& r : t.rows)
        all.emplace_back(r.first, &r.second);
    for (const auto& r : t.list)
        all.emplace_back(r.first, &r.second);
    for (const auto& r : all)
        if (r.second->size() != size)
            return {};
    // the shared rows: each row that is far from all those so far, while there is room
    std::vector<const Bytes*> shared;
    const auto differ = [&](const Bytes& a, const Bytes& b) {
        uint32_t n = 0;
        for (uint32_t i = 0; i < size; i++)
            n += a[i] != b[i];
        return n;
    };
    for (const auto& r : all)
    {
        uint32_t best = size + 1;
        for (const Bytes* s : shared)
            best = std::min(best, differ(*s, *r.second));
        if (best > size / 6 && shared.size() < 64)
            shared.push_back(r.second);
    }
    // each row as bytes before the codes
    std::vector<Bytes> plain;
    std::array<uint64_t, 256> count{};
    for (const auto& r : all)
    {
        const Bytes& value = *r.second;
        uint32_t best = size + 1, at = 0;
        for (uint32_t i = 0; i < shared.size(); i++)
            if (const uint32_t n = differ(*shared[i], value); n < best)
                best = n, at = i;
        Bytes b;
        if (best == 0)
            b.push_back(uint8_t(at));
        else if (1 + (size + 7) / 8 + best < 1 + size)
        {
            b.push_back(uint8_t(0x80 | at));
            b.resize(1 + (size + 7) / 8, 0);
            for (uint32_t i = 0; i < size; i++)
                if (value[i] != (*shared[at])[i])
                    b[1 + i / 8] |= uint8_t(1 << (i % 8));
            for (uint32_t i = 0; i < size; i++)
                if (value[i] != (*shared[at])[i])
                    b.push_back(value[i]);
        }
        else
        {
            b.push_back(0x40);
            b.insert(b.end(), value.begin(), value.end());
        }
        if (b.size() > 255)
            return {};
        for (const uint8_t c : b)
            count[c]++;
        plain.push_back(std::move(b));
    }
    // Huffman code lengths (no longer than 24: the game reads 25 bits at a time)
    std::array<int, 256> length{};
    {
        struct Node
        {
            uint64_t weight;
            int left, right;
        };
        std::vector<Node> nodes;
        std::vector<std::pair<uint64_t, int>> heap;
        for (int c = 0; c < 256; c++)
            if (count[c])
                nodes.push_back({ count[c], -1, c }), heap.push_back({ count[c], int(nodes.size()) - 1 });
        if (heap.size() == 1)
            length[nodes[0].right] = 1;
        const auto greater = [](const auto& a, const auto& b) { return a.first > b.first; };
        std::make_heap(heap.begin(), heap.end(), greater);
        while (heap.size() > 1)
        {
            std::pop_heap(heap.begin(), heap.end(), greater);
            const auto a = heap.back();
            heap.pop_back();
            std::pop_heap(heap.begin(), heap.end(), greater);
            const auto b = heap.back();
            heap.pop_back();
            nodes.push_back({ a.first + b.first, a.second, b.second });
            heap.push_back({ a.first + b.first, int(nodes.size()) - 1 });
            std::push_heap(heap.begin(), heap.end(), greater);
        }
        std::vector<std::pair<int, int>> walk{ { int(nodes.size()) - 1, 0 } };
        while (heap.size() == 1 && !walk.empty())
        {
            const auto [n, depth] = walk.back();
            walk.pop_back();
            if (nodes[n].left < 0)
                length[nodes[n].right] = std::max(depth, 1);
            else
                walk.push_back({ nodes[n].left, depth + 1 }), walk.push_back({ nodes[n].right, depth + 1 });
        }
        for (const int l : length)
            if (l > 24)
                return {};
    }
    // canonical codes, written first bit lowest
    std::array<uint32_t, 256> code{};
    std::vector<int> order;
    for (int c = 0; c < 256; c++)
        if (length[c])
            order.push_back(c);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return length[a] != length[b] ? length[a] < length[b] : a < b; });
    {
        uint32_t next = 0;
        int last = length[order[0]];
        for (const int c : order)
        {
            next <<= length[c] - last, last = length[c];
            uint32_t r = 0;
            for (int i = 0; i < length[c]; i++)
                r |= (next >> i & 1) << (length[c] - 1 - i);
            code[c] = r, next++;
        }
    }
    // the rows' bits
    Bytes rows;
    std::vector<uint32_t> offsets;
    for (const Bytes& b : plain)
    {
        offsets.push_back(uint32_t(rows.size()));
        rows.push_back(uint8_t(b.size()));
        const size_t start = rows.size();
        uint64_t bit = 0;
        for (const uint8_t c : b)
            for (int i = 0; i < length[c]; i++, bit++)
            {
                if (start + bit / 8 >= rows.size())
                    rows.push_back(0);
                rows[start + bit / 8] |= uint8_t((code[c] >> i & 1) << (bit % 8));
            }
    }
    rows.resize(rows.size() + 8, 0); // (the game reads four bytes past a row's last)

    Bytes out{ 'G', 'T', 'D', 'B', uint8_t(t.flags | 1), uint8_t((t.flags | 1) >> 8), uint8_t(t.kind), uint8_t(t.kind >> 8) };
    Put32(out, uint32_t(all.size()));
    Put32(out, size);
    size_t i = 0;
    for (const auto& r : all)
        Put32(out, r.first), Put32(out, offsets[i++]);
    std::vector<std::pair<uint64_t, uint8_t>> longs; // every code, by length and then code (func_00449558 searches those of 9 bits and more)
    for (const int c : order)
        longs.push_back({ uint64_t(length[c]) << 32 | code[c], uint8_t(c) });
    std::sort(longs.begin(), longs.end());
    Put32(out, uint32_t(8 + 0x200 + longs.size() * 8));
    Put32(out, uint32_t(longs.size()));
    Bytes table(0x200, 0);
    for (const int c : order)
        if (length[c] <= 8)
            for (uint32_t v = code[c]; v < 256; v += 1u << length[c])
                table[2 * v] = uint8_t(c), table[2 * v + 1] = uint8_t(length[c]);
    out.insert(out.end(), table.begin(), table.end());
    for (const auto& [key, value] : longs)
    {
        out.push_back(uint8_t(key >> 32)), out.push_back(value), out.push_back(0), out.push_back(0);
        Put32(out, uint32_t(key));
    }
    Put32(out, uint32_t(8 + shared.size() * size));
    Put32(out, uint32_t(shared.size()));
    for (const Bytes* s : shared)
        out.insert(out.end(), s->begin(), s->end());
    out.insert(out.end(), rows.begin(), rows.end());
    return out;
}

Bytes WriteTable(const Table& t)
{
    if (t.packed)
        if (Bytes packed = PackTable(t); !packed.empty())
        {
            Table back; // read back as the game will, or it goes plain
            const bool asList = !t.list.empty();
            if (ReadTable(packed.data(), packed.size(), back, asList) && (asList ? back.list == t.list : back.rows == t.rows))
                return packed;
            Log("vspec: a packed table did not read back the same: written plain");
        }

    Bytes b{ 'G', 'T', 'D', 'B', uint8_t(t.flags), uint8_t(t.flags >> 8), uint8_t(t.kind), uint8_t(t.kind >> 8) };
    Put32(b, uint32_t(t.rows.size() + t.list.size()));
    Put32(b, t.size);
    uint32_t at = 0;
    for (const auto& r : t.rows)
        Put32(b, r.first), Put32(b, at), at += t.size;
    for (const auto& r : t.list)
        Put32(b, r.first), Put32(b, at), at += t.size;
    for (const auto& r : t.rows)
        b.insert(b.end(), r.second.begin(), r.second.end());
    for (const auto& r : t.list)
        b.insert(b.end(), r.second.begin(), r.second.end());
    return b;
}

struct ByName
{
    bool operator()(const std::string& a, const std::string& b) const { return a.size() != b.size() ? a.size() < b.size() : a < b; }
};
using Names = std::map<std::string, uint32_t, ByName>;

bool ReadNames(const uint8_t* d, size_t n, Names& names)
{
    if (n < 16 || memcmp(d, "GTID", 4))
        return false;
    const uint32_t count = U32(d + 4);
    const size_t text = 16 + size_t(count) * 8;
    if (text > n)
        return false;
    for (uint32_t i = 0; i < count; i++)
    {
        const size_t at = text + U32(d + 16 + i * 8);
        const uint32_t length = at + 2 <= n ? d[at] | d[at + 1] << 8 : 0;
        if (!length || at + 2 + length > n)
            return false;
        names[std::string(reinterpret_cast<const char*>(d + at + 2), length - 1)] = U32(d + 20 + i * 8);
    }
    return true;
}

Bytes WriteNames(const Names& names, const uint8_t* head)
{
    Bytes b(head, head + 16), text;
    const uint32_t count = uint32_t(names.size());
    memcpy(&b[4], &count, 4);
    for (const auto& e : names)
    {
        Put32(b, uint32_t(text.size()));
        Put32(b, e.second);
        const uint32_t length = uint32_t(e.first.size()) + 1;
        text.push_back(uint8_t(length)), text.push_back(uint8_t(length >> 8));
        text.insert(text.end(), e.first.begin(), e.first.end());
        text.push_back(0);
        if (text.size() & 1) // the game reads the lengths as u16
            text.push_back(0);
    }
    b.insert(b.end(), text.begin(), text.end());
    return b;
}

// The fields with names, found by reading the game's own getters and the values in its rows
struct Field
{
    const char *table, *name;
    uint32_t offset;
    const char* type;
};
constexpr Field kFields[] = {
    { "RACE", "laps", 0x43, "u8" }, // func_003B7850: course +0; 0 is a race without laps
};

struct Set
{
    uint32_t offset, bytes;
    uint32_t value;
};
struct Edit
{
    std::string table, name, from; // from: a new row
    uint32_t key = 0;               // a new row's own key (+name=key), else one made from its name
    std::vector<Set> sets;
    bool car = false; // one of the car changes, which old replays must not have
    bool append = false; // rows: after the disc's rows of that key (VARIATION: Spec II's extra paints for a disc car)
    std::vector<Bytes> rows; // a new row whole (several for VARIATION): Spec II's cars, from the user's image
};

std::vector<std::string> Words(const std::string& line)
{
    std::vector<std::string> w;
    for (size_t i = 0; i < line.size();)
    {
        const size_t a = line.find_first_not_of(" \t\r", i);
        if (a == std::string::npos || line[a] == '#')
            break;
        const size_t e = std::min(line.find_first_of(" \t\r", a), line.size());
        w.push_back(line.substr(a, e - a));
        i = e;
    }
    return w;
}

bool ParseSet(const std::string& table, const std::string& word, Set& s)
{
    const size_t eq = word.find('=');
    if (eq == std::string::npos)
        return false;
    std::string field = word.substr(0, eq), type;
    char* end = nullptr;
    if (field[0] == '@')
    {
        const size_t colon = field.find(':');
        if (colon == std::string::npos)
            return false;
        type = field.substr(colon + 1);
        s.offset = strtoul(field.c_str() + 1, &end, 0);
    }
    else
    {
        const Field* f = std::find_if(std::begin(kFields), std::end(kFields), [&](const Field& k) { return table == k.table && field == k.name; });
        if (f == std::end(kFields))
            return false;
        s.offset = f->offset, type = f->type;
    }
    s.bytes = type == "u8" || type == "s8" ? 1 : type == "u16" || type == "s16" ? 2 : type == "u32" || type == "s32" ? 4 : 0;
    const long long v = strtoll(word.c_str() + eq + 1, &end, 0);
    s.value = uint32_t(v);
    const long long top = 1ll << (8 * s.bytes);
    return s.bytes && end != word.c_str() + eq + 1 && !*end && (type[0] == 'u' ? v >= 0 && v < top : v >= -top / 2 && v < top / 2);
}

void Parse(const std::string& text, const char* where, std::vector<Edit>& edits)
{
    int number = 0;
    for (size_t i = 0; i < text.size();)
    {
        const size_t e = std::min(text.find('\n', i), text.size());
        const std::vector<std::string> w = Words(text.substr(i, e - i));
        i = e + 1;
        number++;
        if (w.empty())
            continue;
        Edit d;
        size_t sets = 2;
        bool ok = w.size() >= 2;
        if (ok)
        {
            d.table = w[0], d.name = w[1];
            if (d.name[0] == '+')
            {
                ok = d.name.size() > 1 && w.size() >= 4 && w[2] == "from";
                d.name.erase(0, 1);
                if (const size_t eq = d.name.find('='); eq != std::string::npos)
                    d.key = uint32_t(strtoul(d.name.c_str() + eq + 1, nullptr, 0)), d.name.resize(eq), ok = ok && d.key;
                if (ok)
                    d.from = w[3], sets = 4;
            }
        }
        for (size_t k = sets; ok && k < w.size(); k++)
            if (d.sets.emplace_back(); !ParseSet(d.table, w[k], d.sets.back()))
                ok = false;
        if (ok)
            edits.push_back(std::move(d));
        else
            Log("vspec: %s line %d is not an edit, left out", where, number);
    }
}

std::string ReadTextFile(const char* path)
{
    std::string text;
    const HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return text;
    LARGE_INTEGER size{};
    GetFileSizeEx(f, &size);
    text.resize(size_t(std::min<LONGLONG>(size.QuadPart, 4 << 20)));
    DWORD got = 0;
    if (!ReadFile(f, text.data(), DWORD(text.size()), &got, nullptr))
        got = 0;
    text.resize(got);
    CloseHandle(f);
    return text;
}

struct State
{
    std::vector<Edit> edits;
    std::map<std::string, Names> names;      // per table with edits: its names, the new rows' keys among them
    std::vector<std::pair<uint32_t, uint32_t>> newCars; // the new cars' keys and their sources'
    std::map<uint64_t, uint32_t> fileCopies; // table << 32 | new key: the key whose CARS/ or RACES/ file it uses
};
std::mutex g_lock;

// the table numbers in the game's 64-bit ids and file names (D_006234B0)
uint32_t TableNumber(const std::string& t) { return t == "RACE" ? 35 : 0; }
bool HasFiles(const std::string& t) { return t == "RACE" || t == "GENERIC_CAR"; }

// The tables with a row per car (by the car's key) that a new car needs as well: it starts with its source's rows there
constexpr const char* kPerCar[] = { "CAR_NAME_", "CAR_VARIATION_", "ARCADEINFO_NORMAL" };

// Spec II's course (docs/SPECII-ASSETS.md), from the user's own image: its row, with Spec II's key (after the disc's 176)
constexpr const char kSpecIICourse[] = "tt_valencia";
constexpr uint32_t kSpecIICourseKey = 177;

// The texts that the disc has not: their numbers in the tables start here, and the game asks for them (gt4_vspec_string).
// Each starts with its length and the 0 after it, as GT4's do.
constexpr uint32_t kTexts = 0x50000000;
std::deque<std::string> g_texts;
uint32_t TextNumber(const char* text)
{
    const uint16_t n = uint16_t(strlen(text) + 1);
    const std::string s = std::string(reinterpret_cast<const char*>(&n), 2) + text;
    const auto at = std::find(g_texts.begin(), g_texts.end(), s);
    const uint32_t i = uint32_t(at - g_texts.begin());
    if (at == g_texts.end())
        g_texts.push_back(s);
    return kTexts + i;
}
const HiddenCar* Hidden(const State& s, uint32_t car)
{
    const auto names = s.names.find("GENERIC_CAR");
    if (names != s.names.end() && car >= 0x40000000)
        for (const HiddenCar& h : kHiddenCars)
            if (const auto n = names->second.find(h.label); n != names->second.end() && n->second == car)
                return &h;
    return nullptr;
}

// Spec II's cars that retail GT4 has not (docs/SPECII-ASSETS.md), from the user's own image: their rows in every table, with
// Spec II's keys (none is one of the disc's), texts renumbered as ours (Spec II's text files are not the disc's)
constexpr const char* kSpecIICars[] = { "_206_wrc_99", "_905b_evo1_92", "click_r_04", "fpv_gt_no_stripe_04", "lexus_is200_gt1_race_04",
    "mx5_gms_05", "primera_20te_90", "tascani_ccs_03", "tiburon_turbulence_99", "vauxhall_astra_race_00" };
constexpr const char* kSpecIICarTables[] = { "GENERIC_CAR", "CAR_NAME_american", "CAR_VARIATION_american", "ARCADEINFO_NORMAL", "BRAKE",
    "BRAKECONTROLLER", "CHASSIS", "CLUTCH", "COMPUTER", "DEFAULT_PARAM", "DEFAULT_PARTS", "DRIVETRAIN", "ENEMY_CARS", "ENGINE",
    "ENGINEBALANCE", "FLYWHEEL", "FRONTTIRE", "GEAR", "LIGHTWEIGHT", "LSD", "MUFFLER", "NATUNE", "NOS", "PORTPOLISH", "PROPELLERSHAFT",
    "RACINGMODIFY", "REARTIRE", "SUPERCHARGER", "SUSPENSION", "TURBINEKIT" };
// Their engines' sound with specii_sounds off, or without the image: that of the disc's car nearest to each
constexpr std::pair<const char*, const char*> kSpecIICarSounds[] = { { "_206_wrc_99", "_206_wrc_exxon_99" },
    { "_905b_evo1_92", "_905b_evo1_exxon_92" }, { "click_r_04", "xsara_vtr_03" }, { "fpv_gt_no_stripe_04", "fpv_gt_04" },
    { "lexus_is200_gt1_race_04", "altezza_lm_race_00" }, { "mx5_gms_05", "miata_18rs_98" }, { "primera_20te_90", "s14_silvia_qs_aero_93" },
    { "tascani_ccs_03", "tiburon_gt_v6_01" }, { "tiburon_turbulence_99", "megane_20_16v_02" }, { "vauxhall_astra_race_00", "opel_astra_race_00" } };
constexpr char kSpecIIDir[] = "specdb/GT4_PREMIUM_US2560/";
bool SpecIICar(const std::string& name)
{
    for (const char* c : kSpecIICars)
    {
        const std::string car = c;
        const size_t at = name.find(car);
        if (at != std::string::npos && (at == 0 || name[at - 1] == '_') && (at + car.size() == name.size() || name[at + car.size()] == '_'))
            return true;
    }
    return false;
}
// a text file's texts (UnistrDB, american_StrDB): GTST, how many at +4, their offsets at 16, each a u16 length and the text
std::vector<std::string> ReadTexts(const Bytes& d)
{
    std::vector<std::string> out;
    if (d.size() < 16 || memcmp(d.data(), "GTST", 4))
        return out;
    const uint32_t n = U32(&d[4]);
    const size_t base = 16 + size_t(n) * 4;
    for (uint32_t i = 0; i < n && base <= d.size(); i++)
    {
        const size_t at = base + U32(&d[16 + i * 4]);
        if (at + 2 > d.size())
            break;
        const size_t len = std::min<size_t>(d[at] | d[at + 1] << 8, d.size() - at - 2);
        out.emplace_back(reinterpret_cast<const char*>(&d[at + 2]), strnlen(reinterpret_cast<const char*>(&d[at + 2]), len));
    }
    return out;
}
std::vector<Edit> g_specIIFiles; // (the files' list: table "file", name the path, rows[0] Spec II's path)
std::set<std::string> g_specIIReplaces; // those that take the place of the disc's
// A save with one of Spec II's cars must still load without the image (moved, left out of the settings, or Z-tune off: the
// garage's car page crashed on a car with no rows). Whenever the image gives them, the new cars' rows and files are kept
// beside the program in specii_cars.bin, and that is used when the image is not there. (Not their opponents' rows, nor the
// disc cars' extra paints: those are the image's alone.) So are the rows of Spec II's parts that Z-tune
// makes none of its own for (a fourth turbo stage, ...): a save's car may be fitted with one.
std::vector<std::pair<std::string, Bytes>> g_cachedFiles;
const std::map<std::string, std::pair<std::string, Bytes>>& SpecIIParts();
// a turbo kit stage, supercharger or AWD conversion that Z-tune makes itself (vspec_super.h): Spec II's of that name gives way
bool OwnPart(const std::string& name)
{
    for (const Supercharger& c : kSuperchargers)
        if (name == std::string("sc_") + c.car + "_b")
            return true;
    for (const TurboKit& t : kTurboKits)
        for (const char stage : { 'b', 'c', 'd' })
            if (name == std::string("tk_") + t.car + "_" + stage)
                return true;
    for (const char* car : kAwdSwaps)
        if (name == std::string("dt_") + car + "_b")
            return true;
    return false;
}
std::filesystem::path SpecIICacheFile()
{
    wchar_t p[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    return std::filesystem::path(p).parent_path() / L"specii_cars.bin";
}
// A second one lies in memcard, beside the cards, for saves taken to another folder or computer without the program's. (Not in a
// card's own folder: it would go into each of the launcher's backups, and fill the card in versions before this one.)
std::filesystem::path SpecIICacheCopy()
{
    const std::filesystem::path cards = hal::CardRoot().parent_path();
    return _wcsicmp(cards.filename().c_str(), L"memcard") ? std::filesystem::path() : cards / L"specii_cars.bin";
}
constexpr char kCacheMagic[8] = { 'G', 'T', '4', 'S', '2', 'C', '0', '2' };
// the rows with texts of ours (names, engines' texts, paints): those numbers are this run's, so the cache keeps the texts
bool HasTexts(const std::string& table) { return table == "CAR_NAME_american" || table == "ENGINE" || table == "VARIATIONamerican"; }
void PutU32(Bytes& o, uint32_t v) { for (int i = 0; i < 4; i++) o.push_back(uint8_t(v >> (8 * i))); }
void PutBytes(Bytes& o, const uint8_t* d, size_t n) { PutU32(o, uint32_t(n)); o.insert(o.end(), d, d + n); }
void PutText(Bytes& o, const std::string& t) { PutBytes(o, reinterpret_cast<const uint8_t*>(t.data()), t.size()); }
Bytes ReadWhole(const std::filesystem::path& path, size_t most = ~size_t(0))
{
    Bytes d;
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return d;
    LARGE_INTEGER size = {};
    DWORD got = 0;
    if (GetFileSizeEx(f, &size) && size.QuadPart < (256 << 20))
        d.resize(std::min(size_t(size.QuadPart), most));
    if (!ReadFile(f, d.data(), DWORD(d.size()), &got, nullptr) || got != d.size())
        d.clear();
    CloseHandle(f);
    return d;
}
// the file at `from` put at `to` too, unless it is there (its head, with the stamp, and its size tell)
void CopySpecIICache(const std::filesystem::path& from, const std::filesystem::path& to)
{
    std::error_code ec, ec2;
    const Bytes head = ReadWhole(from, 12);
    if (to.empty() || head.size() != 12 || memcmp(head.data(), kCacheMagic, 8) ||
        (ReadWhole(to, 12) == head && std::filesystem::file_size(to, ec) == std::filesystem::file_size(from, ec2)))
        return;
    const std::filesystem::path temp = to.wstring() + L".new";
    if (CopyFileW(from.c_str(), temp.c_str(), FALSE) && MoveFileExW(temp.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING))
        Log("Spec II image: specii_cars.bin copied beside %s", to == SpecIICacheFile() ? "the game" : "the cards");
    else
        DeleteFileW(temp.c_str()), Log("Spec II image: specii_cars.bin could not be copied beside %s", to == SpecIICacheFile() ? "the game" : "the cards");
}
void SaveSpecIICache(const std::vector<Edit>& edits, size_t firstEdit, size_t firstFile, const std::set<std::string>& newModels,
    const std::set<std::string>& newWheels)
{
    std::vector<const Edit*> keep;
    for (size_t i = firstEdit; i < edits.size(); i++)
        if (const Edit& e = edits[i]; e.sets.empty() && !e.rows.empty() && !e.append && e.table != "ENEMY_CARS" && e.table != "ARCADEINFO_NORMAL")
            keep.push_back(&e);
    std::vector<Edit> parts; // (Spec II's parts for the disc's cars are not among SpecIICars' rows)
    for (const auto& [name, row] : SpecIIParts())
        if (!OwnPart(name))
        {
            Edit e;
            e.table = row.first, e.name = name, e.key = hal::VspecNewKey(name);
            e.rows.push_back(row.second);
            parts.push_back(std::move(e));
        }
    for (const Edit& e : parts)
        keep.push_back(&e);
    std::vector<const Edit*> files;
    for (size_t i = firstFile; i < g_specIIFiles.size(); i++)
    {
        const std::string& path = g_specIIFiles[i].name;
        std::string last = path.substr(path.find_last_of('/') + 1);
        if (last.size() > 4 && !last.compare(last.size() - 4, 4, ".pat"))
            last.resize(last.size() - 4);
        if (!path.compare(0, 6, "wheel/") ? newModels.count(last) > 0 || newWheels.count(last) > 0 :
            !path.compare(0, 4, "car/") ? newModels.count(last) > 0 : path.compare(0, 6, "sound/") != 0) // (its recordings are the image's alone)
            files.push_back(&g_specIIFiles[i]);
    }
    // the cache's stamp: what it holds, so the image's files are read again only when that changes
    uint32_t stamp = 2166136261u;
    const auto mix = [&stamp](const std::string& t) { for (const char c : t) stamp = (stamp ^ uint8_t(c)) * 16777619u; stamp = (stamp ^ 0xFF) * 16777619u; };
    for (const Edit* e : keep)
        mix(e->table + "/" + e->name + "/" + std::to_string(e->key) + "/" + std::to_string(e->rows.size()) + "/" + std::to_string(e->rows[0].size()));
    for (const Edit* f : files)
        mix(f->name + "=" + std::string(f->rows[0].begin(), f->rows[0].end()));
    const std::filesystem::path path = SpecIICacheFile();
    const Bytes head = ReadWhole(path, 12);
    if (head.size() == 12 && !memcmp(head.data(), kCacheMagic, 8) && U32(&head[8]) == stamp)
        return;
    Bytes out(kCacheMagic, kCacheMagic + 8);
    PutU32(out, stamp);
    PutU32(out, uint32_t(keep.size()));
    for (const Edit* e : keep)
    {
        PutText(out, e->table), PutText(out, e->name), PutU32(out, e->key), PutU32(out, uint32_t(e->rows.size()));
        std::vector<std::pair<uint32_t, std::string>> texts; // (row << 16 | offset, the text)
        for (size_t r = 0; r < e->rows.size(); r++)
        {
            PutBytes(out, e->rows[r].data(), e->rows[r].size());
            for (size_t o = 0; HasTexts(e->table) && o + 4 <= e->rows[r].size() && o < 0x40; o += 4)
                if (const uint32_t v = U32(&e->rows[r][o]); v >= kTexts && v - kTexts < g_texts.size())
                    texts.emplace_back(uint32_t(r << 16 | o), g_texts[v - kTexts].substr(2));
        }
        PutU32(out, uint32_t(texts.size()));
        for (const auto& [where, t] : texts)
            PutU32(out, where), PutText(out, t);
    }
    std::set<std::string> done;
    std::vector<std::pair<std::string, Bytes>> got;
    for (const Edit* f : files) // (the first one the image has, as the volume takes them)
        if (!done.count(f->name))
            if (Bytes d = hal::SpecIIFile(std::string(f->rows[0].begin(), f->rows[0].end()).c_str()); !d.empty())
                done.insert(f->name), got.emplace_back(f->name, std::move(d));
    PutU32(out, uint32_t(got.size()));
    for (const auto& [name, d] : got)
        PutText(out, name), PutBytes(out, d.data(), d.size());
    const std::filesystem::path temp = path.wstring() + L".new";
    const HANDLE f = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return Log("Spec II image: specii_cars.bin could not be written");
    DWORD put = 0;
    const bool ok = WriteFile(f, out.data(), DWORD(out.size()), &put, nullptr) && put == out.size();
    CloseHandle(f);
    if (ok && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
        Log("Spec II image: its cars kept in specii_cars.bin (%u rows, %u files, %u KB), for saves with them without the image",
            unsigned(keep.size()), unsigned(got.size()), unsigned(out.size() / 1024));
    else
        DeleteFileW(temp.c_str()), Log("Spec II image: specii_cars.bin could not be written");
}
// An ENGINE row of one of Spec II's cars: the number of its sound (+0x18) becomes the disc's nearest car's
void DiscSound(const std::string& name, Bytes& row)
{
    static const std::map<std::string, uint16_t> numbers = [] {
        std::map<std::string, uint16_t> out;
        Names names;
        Table t;
        const Bytes i = hal::DiscVolumeFile((kDir + std::string("ENGINE.idi")).c_str()), d = hal::DiscVolumeFile((kDir + std::string("ENGINE.dbt")).c_str());
        if (ReadNames(i.data(), i.size(), names) && ReadTable(d.data(), d.size(), t))
            for (const auto& [car, like] : kSpecIICarSounds)
                if (const auto k = names.find(std::string("en_") + like + "_a"); k != names.end())
                    if (const auto r = t.rows.find(k->second); r != t.rows.end() && r->second.size() >= 0x1A)
                        out[car] = uint16_t(r->second[0x18] | r->second[0x19] << 8);
        if (out.size() != std::size(kSpecIICarSounds))
            Log("Spec II image: %u of its %u cars have a sound of the disc's", unsigned(out.size()), unsigned(std::size(kSpecIICarSounds)));
        return out;
    }();
    if (row.size() < 0x1A)
        return;
    uint16_t number = numbers.empty() ? 0 : numbers.begin()->second;
    for (const auto& [car, n] : numbers)
        if (name.find(car) != std::string::npos)
            number = n;
    row[0x18] = uint8_t(number), row[0x19] = uint8_t(number >> 8);
}
// Without the image: the cars' rows into edits, their files into g_cachedFiles (when there is a specii_cars.bin at the path)
bool ReadSpecIICache(const std::filesystem::path& path, std::vector<Edit>& edits)
{
    const Bytes d = ReadWhole(path);
    if (d.size() < 16 || memcmp(d.data(), kCacheMagic, 8))
        return false;
    size_t at = 12;
    bool bad = false;
    const auto u32 = [&]() -> uint32_t { if (at + 4 > d.size()) { bad = true; return 0; } at += 4; return U32(&d[at - 4]); };
    const auto bytes = [&]() -> Bytes { const uint32_t n = u32(); if (bad || n > d.size() - at) { bad = true; return {}; } at += n; return Bytes(d.begin() + (at - n), d.begin() + at); };
    const auto text = [&]() { const Bytes b = bytes(); return std::string(b.begin(), b.end()); };
    std::vector<Edit> rows;
    for (uint32_t n = u32(); n-- && !bad;)
    {
        Edit e;
        e.table = text(), e.name = text(), e.key = u32();
        for (uint32_t r = u32(); r-- && !bad;)
            e.rows.push_back(bytes());
        for (uint32_t t = u32(); t-- && !bad;)
        {
            const uint32_t where = u32(), r = where >> 16, o = where & 0xFFFF;
            const std::string tx = text();
            if (!bad && r < e.rows.size() && o + 4 <= e.rows[r].size())
            {
                const uint32_t v = TextNumber(tx.c_str());
                memcpy(&e.rows[r][o], &v, 4);
            }
        }
        if (e.table == "ENGINE")
            for (Bytes& r : e.rows)
                DiscSound(e.name, r); // (it may have Spec II's, whose recordings are not kept)
        rows.push_back(std::move(e));
    }
    std::vector<std::pair<std::string, Bytes>> files;
    for (uint32_t n = u32(); n-- && !bad;)
    {
        std::string name = text();
        Bytes data = bytes();
        if (name.compare(0, 6, "sound/")) // (nor its recordings)
            files.emplace_back(std::move(name), std::move(data));
    }
    if (bad)
        return Log("Spec II image: not there; specii_cars.bin beside %s is damaged, left out", path == SpecIICacheFile() ? "the game" : "the cards"), false;
    Log("Spec II image: not there; Spec II's cars from specii_cars.bin (%u rows, %u files), so saves with them still load",
        unsigned(rows.size()), unsigned(files.size()));
    edits.insert(edits.end(), std::make_move_iterator(rows.begin()), std::make_move_iterator(rows.end()));
    g_cachedFiles = std::move(files);
    return true;
}
void LoadSpecIICache(std::vector<Edit>& edits)
{
    const std::filesystem::path own = SpecIICacheFile(), copy = SpecIICacheCopy();
    if (ReadSpecIICache(own, edits))
        CopySpecIICache(own, copy);
    else if (!copy.empty() && ReadSpecIICache(copy, edits))
        CopySpecIICache(copy, own);
}
void SpecIICars(std::vector<Edit>& edits)
{
    const size_t firstEdit = edits.size(), firstFile = g_specIIFiles.size();
    const std::vector<std::string> unistr = ReadTexts(hal::SpecIIFile((std::string(kSpecIIDir) + "UnistrDB.sdb").c_str())),
        strs = ReadTexts(hal::SpecIIFile((std::string(kSpecIIDir) + "american_StrDB.sdb").c_str()));
    const auto text = [](const std::vector<std::string>& in, uint32_t i) {
        std::string t = i < in.size() ? in[i] : "";
        std::replace(t.begin(), t.end(), '\'', '`'); // (GT4's own car names have this one)
        return TextNumber(t.c_str());
    };
    const auto table = [](const char* name, Names& names, Table& t, bool list = false) {
        const Bytes i = hal::SpecIIFile((std::string(kSpecIIDir) + name + ".idi").c_str()), d = hal::SpecIIFile((std::string(kSpecIIDir) + name + ".dbt").c_str());
        return ReadNames(i.data(), i.size(), names) && ReadTable(d.data(), d.size(), t, list);
    };
    std::set<uint32_t> variations;
    char off[4] = {}; // specii_sounds (main.cpp); off: the disc's own sounds
    const bool theirSounds = !GetEnvironmentVariableA("GT4_SPECII_SOUNDS", off, sizeof off) || off[0] != '0';
    std::set<uint16_t> sounds;
    unsigned rows = 0;
    for (const char* name : kSpecIICarTables)
    {
        Names names;
        Table t;
        if (!table(name, names, t))
        {
            Log("Spec II image: no table %s", name);
            continue;
        }
        for (const auto& [n, key] : names)
            if (const auto r = t.rows.find(key); SpecIICar(n) && r != t.rows.end())
            {
                Bytes b = r->second;
                const std::string tn = name;
                if (tn == "ENGINE" && b.size() >= 0x1A) // six texts (layout, valves, ...), then the engine sound's number
                {
                    for (int o = 0; o < 0x18; o += 4)
                    {
                        const uint32_t v = text(unistr, U32(&b[o]));
                        memcpy(&b[o], &v, 4);
                    }
                    if (theirSounds && b.size() >= 0x1A)
                        sounds.insert(uint16_t(b[0x18] | b[0x19] << 8));
                    else
                        DiscSound(n, b);
                }
                else if (tn == "CAR_NAME_american" && b.size() >= 12)
                    for (int o = 0; o < 12; o += 4)
                    {
                        const uint32_t v = text(strs, U32(&b[o]));
                        memcpy(&b[o], &v, 4);
                    }
                else if (tn == "CAR_VARIATION_american" && b.size() >= 4)
                    variations.insert(U32(&b[0]));
                // the buy sheet's catalogue figures: Spec II leaves them 0 where GT4's own cars repeat the real ones (chassis
                // length, height, weight at +8/+10/+12 from +0/+2/+6; the body's width at +8 from +6), so it read "-x-x-", "----"
                const auto fill = [&b](size_t to, size_t from) {
                    if (b.size() >= to + 2 && !b[to] && !b[to + 1])
                        b[to] = b[from], b[to + 1] = b[from + 1];
                };
                if (tn == "CHASSIS")
                    fill(8, 0), fill(10, 2), fill(12, 6);
                else if (tn == "RACINGMODIFY")
                    fill(8, 6);
                Edit e;
                e.table = name, e.name = n, e.key = key;
                e.rows.push_back(std::move(b));
                edits.push_back(std::move(e)), rows++;
            }
    }
    // the shared rows Spec II added that its cars use (the IS200 GT1's tyres are sz302): every one the disc has not
    for (const char* name : { "TIRESIZE", "TIRECOMPOUND" })
    {
        Names names, disc;
        Table t;
        const Bytes d = hal::DiscVolumeFile((kDir + std::string(name) + ".idi").c_str());
        if (!table(name, names, t) || !ReadNames(d.data(), d.size(), disc))
            continue;
        std::set<uint32_t> keys;
        for (const auto& n : disc)
            keys.insert(n.second);
        for (const auto& [n, key] : names)
            if (const auto r = t.rows.find(key); !disc.count(n) && !keys.count(key) && r != t.rows.end())
            {
                Edit e;
                e.table = name, e.name = n, e.key = key;
                e.rows.push_back(r->second);
                edits.push_back(std::move(e)), rows++;
            }
    }
    // their paints (a row each: the model, its number, the model, the paint's name), unless the disc has them under that key
    Names names, disc;
    Table t;
    const Bytes discNames = hal::DiscVolumeFile((kDir + std::string("VARIATIONamerican.idi")).c_str()),
        discPaints = hal::DiscVolumeFile((kDir + std::string("VARIATIONamerican.dbt")).c_str());
    Table discTable;
    std::map<uint32_t, std::set<uint32_t>> discNumbers; // the disc's paints a key, by their numbers
    if (ReadTable(discPaints.data(), discPaints.size(), discTable, true))
        for (const auto& r : discTable.list)
            if (r.second.size() >= 8)
                discNumbers[r.first].insert(U32(&r.second[4]));
    std::set<std::string> models, newModels, moreModels;
    unsigned morePaints = 0, moreCars = 0;
    if (table("VARIATIONamerican", names, t, true) && ReadNames(discNames.data(), discNames.size(), disc))
        for (const auto& [n, key] : names)
        {
            // a disc car Spec II gives more paints (13 cars, 15 paints): the new paints after the disc's (whose order a save's
            // car keeps), and the models from the image, whose Pat0 patches hold the colours (the disc's the same in them)
            bool more = false;
            if (disc.count(n))
            {
                if (disc.at(n) != key)
                {
                    Log("Spec II image: paints %s are %08X on the disc, %08X in Spec II", n.c_str(), unsigned(disc.at(n)), unsigned(key));
                    continue;
                }
                const auto& ours = discNumbers[key];
                const unsigned extra = unsigned(std::count_if(t.list.begin(), t.list.end(),
                    [&](const auto& r) { return r.first == key && r.second.size() >= 8 && !ours.count(U32(&r.second[4])); }));
                if (ours.empty() || !extra || variations.count(key))
                    continue;
                more = true, morePaints += extra, moreCars++;
            }
            else if (!variations.count(key))
                continue;
            Edit e;
            e.table = "VARIATIONamerican", e.name = n, e.key = key, e.append = more;
            for (const auto& [k, row] : t.list)
                if (k == key && row.size() >= 16 && !(more && discNumbers[key].count(U32(&row[4]))))
                {
                    Bytes b = row;
                    const uint32_t model = text(strs, U32(&b[0])), paint = text(strs, U32(&b[12]));
                    models.insert(U32(&b[0]) < strs.size() ? strs[U32(&b[0])] : "");
                    (more ? moreModels : newModels).insert(U32(&b[0]) < strs.size() ? strs[U32(&b[0])] : "");
                    memcpy(&b[0], &model, 4), memcpy(&b[8], &model, 4), memcpy(&b[12], &paint, 4);
                    e.rows.push_back(std::move(b));
                }
            if (!e.rows.empty())
                edits.push_back(std::move(e));
        }
    if (moreCars)
        Log("Spec II image: %u more paints for %u of the disc's cars", morePaints, moreCars);
    // the files they need: models, wheels, pictures, the per-car files, engine sounds
    const auto file = [](const std::string& ours, const std::string& theirs) {
        Edit e;
        e.table = "file", e.name = ours;
        e.rows.push_back(Bytes(theirs.begin(), theirs.end()));
        g_specIIFiles.push_back(std::move(e));
    };
    for (const std::string& m : models)
        for (const char* f : { "car/lod/", "car/menu/", "car/open/", "wheel/lod/", "wheel/menu/" })
        {
            file(f + m, f + m);
            if (moreModels.count(m))
                g_specIIReplaces.insert(f + m), g_specIIReplaces.insert(f + m + ".pat");
            if (!strcmp(f, "car/lod/") || !strcmp(f, "car/open/"))
                file(f + m + ".pat", f + m + ".pat");
        }
    // Spec II's own wheels (WHEEL rows the disc has not, with Spec II's keys): a car of a Spec II save may wear one. The disc
    // holds most of their models, the image the rest. No shop lists them (the shops' lists are the scripts' and kWheelMakers).
    // A row only where there is a model: a car whose wheel has no row, or a row with no model, never finishes loading
    std::set<std::string> newWheels; // those with the image's models, kept in specii_cars.bin with their rows
    {
        Names theirs, ours;
        Table wheelRows;
        const Bytes d = hal::DiscVolumeFile((kDir + std::string("WHEEL.idi")).c_str());
        unsigned wheels = 0;
        if (table("WHEEL", theirs, wheelRows) && ReadNames(d.data(), d.size(), ours))
        {
            std::set<uint32_t> keys;
            for (const auto& n : ours)
                keys.insert(n.second);
            const auto onDisc = [](const std::string& path) {
                uint64_t at = 0;
                uint32_t bytes = 0;
                return hal::DiscVolumeWhere(path.c_str(), at, bytes);
            };
            for (const auto& [n, key] : theirs)
            {
                const auto r = wheelRows.rows.find(key);
                if (ours.count(n) || keys.count(key) || r == wheelRows.rows.end())
                    continue;
                const std::string race = "wheel/lod/" + n, menu = "wheel/menu/" + n;
                if (!onDisc(race) || !onDisc(menu))
                {
                    if (hal::SpecIIFile(race.c_str()).empty() || hal::SpecIIFile(menu.c_str()).empty())
                        continue; // (fpv_0003 and a stray "dir.txt": no model anywhere)
                    file(race, race), file(menu, menu);
                    newWheels.insert(n);
                }
                Edit e;
                e.table = "WHEEL", e.name = n, e.key = key;
                e.rows.push_back(r->second);
                edits.push_back(std::move(e)), wheels++;
            }
        }
        Log("Spec II image: %u more wheels, %zu of them with its own models", wheels, newWheels.size());
    }
    Names cars;
    const Bytes carNames = hal::SpecIIFile((std::string(kSpecIIDir) + "GENERIC_CAR.idi").c_str());
    if (ReadNames(carNames.data(), carNames.size(), cars))
        for (const char* c : kSpecIICars)
            if (const auto k = cars.find(c); k != cars.end())
            {
                char id[17];
                snprintf(id, sizeof id, "%016X", unsigned(k->second));
                file(std::string(kDir) + "CARS/" + id, std::string(kSpecIIDir) + "CARS/" + id);
                for (const char* f : { "piece/car_logo/", "piece/car_logo2/", "piece/car_mini/", "piece/car_pict/" })
                    file(f + std::string(c) + ".img", f + std::string(c) + ".img");
            }
    // Spec II's engine sounds for the disc's cars too: ENGINE +0x18 as Spec II has it (GT4_SPECII_SOUNDS=0: the disc's)
    if (theirSounds)
    {
        Names theirs, disc;
        Table t, ours;
        const Bytes i = hal::DiscVolumeFile((kDir + std::string("ENGINE.idi")).c_str()), d = hal::DiscVolumeFile((kDir + std::string("ENGINE.dbt")).c_str());
        unsigned changed = 0;
        if (table("ENGINE", theirs, t) && ReadNames(i.data(), i.size(), disc) && ReadTable(d.data(), d.size(), ours))
            for (const auto& [n, key] : disc)
            {
                const auto a = ours.rows.find(key);
                const auto b = theirs.count(n) ? t.rows.find(theirs.at(n)) : t.rows.end();
                if (a == ours.rows.end() || b == t.rows.end() || a->second.size() < 0x1A || b->second.size() < 0x1A)
                    continue;
                const uint16_t was = uint16_t(a->second[0x18] | a->second[0x19] << 8), now = uint16_t(b->second[0x18] | b->second[0x19] << 8);
                sounds.insert(now);
                if (was == now)
                    continue;
                Edit e;
                e.table = "ENGINE", e.name = n;
                e.sets.push_back({ 0x18, 2, now });
                edits.push_back(std::move(e)), changed++;
            }
        Log("Spec II image: engine sounds for %u of the disc's engines", changed);
    }
    for (const uint16_t n : sounds)
    {
        char id[8];
        snprintf(id, sizeof id, "%05u", unsigned(n));
        file(std::string("sound/engine/") + id, std::string("carsound/engine/") + id);
        // The second layer is the exhaust, one per muffler: normal0 to 3 (0 the car's own), turbo0 to 3 with a turbo kit, as
        // in Spec II's own game (its executable names only these eight). Every one is served, so a muffler or kit never
        // finds the disc's exhaust for this number under Spec II's engine: where Spec II has none, the nearest it has, in
        // the order the race takes them (func_003923D0: the other mufflers, then without the turbo). Spec II's many sounds
        // with neither have its unused exh0 to 3 copies instead (retail's race needs a second layer); then the engine.
        static const char* const kLayers[8] = { "normal0", "normal1", "normal2", "normal3", "turbo0", "turbo1", "turbo2", "turbo3" };
        for (int type = 0; type < 8; type++)
        {
            const int muffler = type & 3, turbo = type & 4;
            for (int k = 0; k < 8; k++)
                file(std::string("sound/") + kLayers[type] + "/" + id,
                    std::string("carsound/") + kLayers[(k < 4 ? turbo : turbo ^ 4) | ((muffler - k) & 3)] + "/" + id);
            for (const char* layer : { "exh0", "exh1", "exh2", "exh3", "engine" })
                file(std::string("sound/") + kLayers[type] + "/" + id, std::string("carsound/") + layer + "/" + id);
        }
    }
    Log("Spec II image: %u car rows, %u paint sets, %u models, %u engine sounds", rows, unsigned(variations.size()), unsigned(models.size()), unsigned(sounds.size()));
    SaveSpecIICache(edits, firstEdit, firstFile, newModels, newWheels);
    CopySpecIICache(SpecIICacheFile(), SpecIICacheCopy());
}

// Spec II's events the disc has not (docs/SPECII-ASSETS.md), from the user's own image, in the halls Spec II has them in.
// Each race is Spec II's own row under a code of ours (mod events' kind, mod_events.cpp: results kept outside the save),
// its opponents Spec II's (ENEMY_CARS, with their tunes: DEFAULT_PARTS, DEFAULT_PARAM and the parts rows those name),
// its entry rule Spec II's (ALLOW_ENTRY): all with Spec II's keys, which are the disc's wherever the name is the disc's
struct SpecIISeriesAt
{
    const char *name, *list;
};
constexpr SpecIISeriesAt kSpecIISeries[] = {
    { "am_fourcyl", "BeginnerHallEvents" }, { "am_wagon", "BeginnerHallEvents" }, { "am_sixcyl", "BeginnerHallEvents" },
    { "pr_concept", "ProfessionalHallEvents" }, { "pr_city", "ProfessionalHallEvents" }, { "pr_clubman_race", "ProfessionalHallEvents" },
    { "pr_homologation", "ProfessionalHallEvents" }, { "ex_eightcyl", "ExtremeHallEvents" }, { "en_trialmt", "EnduranceEvents" },
    { "en_midfield", "EnduranceEvents" }, { "en_route5", "EnduranceEvents" }, { "en_seattle", "EnduranceEvents" },
    { "jp_jgtc300", "JapaneseRaceEvents" }, { "jp_jgtc500", "JapaneseRaceEvents" }, { "jp_honda_beat", "hondaEvents" },
    { "jp_toyota_sports", "toyotaEvents" }, { "us_dodge_viper", "dodgeEvents" }, { "us_ford_focus", "fordEvents" },
    { "us_ford_mustang", "fordEvents" }, { "uk_jaguar", "jaguarEvents" }, { "de_ruf", "rufEvents" },
};
// a tune's (DEFAULT_PARTS) slots: { the table its key is a row of }, the ones that may be Spec II's own (ENGINE's have texts)
constexpr std::pair<uint32_t, const char*> kTuneSlots[] = { { 1, "BRAKE" }, { 3, "SUSPENSION" }, { 6, "CHASSIS" }, { 7, "RACINGMODIFY" },
    { 10, "DRIVETRAIN" }, { 11, "GEAR" }, { 12, "ENGINE" }, { 14, "TURBINEKIT" }, { 20, "MUFFLER" }, { 24, "LSD" }, { 25, "FRONTTIRE" },
    { 26, "REARTIRE" } };
struct SpecIIEventsData
{
    std::vector<hal::SpecIIEvent> events;
    std::vector<Edit> edits, files;
    std::map<std::string, std::string> layouts; // each car's engine layout (ENGINE's second text: L4, Boxer6, V8, Rotor2)
    std::vector<std::pair<uint32_t, std::vector<uint32_t>>> changedPools;
};
// Spec II names its Four, Six and Eight-Plus Cylinder events but its tables have no field for the rule: ours
int CylinderRule(const std::string& series)
{
    return series == "am_fourcyl" ? 4 : series == "am_sixcyl" ? 6 : series == "ex_eightcyl" ? 8 : 0;
}
// a layout's cylinders (rotaries: none)
int Cylinders(const std::string& layout)
{
    if (layout.empty() || !layout.compare(0, 3, "Rot"))
        return 0;
    const size_t at = layout.find_first_of("0123456789");
    return at == std::string::npos ? 0 : atoi(layout.c_str() + at);
}
// a menu text file's group (RT03: groups { name, how many, where their { key, text } pairs are, "^^^^" })
std::map<std::string, std::string> TextGroup(const Bytes& d, const char* group)
{
    std::map<std::string, std::string> out;
    const auto str = [&](uint32_t at) { return at < d.size() ? std::string(reinterpret_cast<const char*>(&d[at]), strnlen(reinterpret_cast<const char*>(&d[at]), d.size() - at)) : std::string(); };
    if (d.size() < 16 || memcmp(d.data(), "RT03", 4))
        return out;
    for (uint32_t i = 0, n = U32(&d[12]); i < n && 32 + 16 * size_t(i) <= d.size(); i++)
    {
        const uint32_t count = U32(&d[20 + 16 * i]), at = U32(&d[24 + 16 * i]);
        if (str(U32(&d[16 + 16 * i])) != group || at > d.size() || count > (d.size() - at) / 8)
            continue;
        for (uint32_t k = 0; k < count; k++)
            out[str(U32(&d[at + 8 * k]))] = str(U32(&d[at + 8 * k + 4]));
    }
    return out;
}
const SpecIIEventsData& SpecIIEventsMade()
{
    static const SpecIIEventsData made = [] {
        SpecIIEventsData out;
        if (!hal::VspecOn() || !hal::SpecIIOn())
            return out;
        struct Tab
        {
            Names theirs, disc;
            Table t;
            std::map<uint32_t, std::string> nameOf;
            std::set<uint32_t> discKeys, added;
            bool ok = false;
        };
        std::map<std::string, Tab> tabs;
        const auto tab = [&](const char* name) -> Tab& {
            Tab& x = tabs[name];
            if (x.ok)
                return x;
            const Bytes i = hal::SpecIIFile((std::string(kSpecIIDir) + name + ".idi").c_str()), d = hal::SpecIIFile((std::string(kSpecIIDir) + name + ".dbt").c_str());
            const Bytes di = hal::DiscVolumeFile((kDir + std::string(name) + ".idi").c_str());
            x.ok = ReadNames(i.data(), i.size(), x.theirs) && ReadTable(d.data(), d.size(), x.t) && ReadNames(di.data(), di.size(), x.disc);
            for (const auto& [n, k] : x.theirs)
                x.nameOf[k] = n;
            for (const auto& [n, k] : x.disc)
                x.discKeys.insert(k);
            if (!x.ok)
                Log("Spec II image: events: no table %s", name);
            return x;
        };
        // a row of Spec II's the disc has not, with Spec II's key: false when that key is one of the disc's own
        const auto copy = [&](const char* name, uint32_t key) {
            Tab& x = tab(name);
            const auto n = x.nameOf.find(key);
            const auto r = x.t.rows.find(key);
            if (!x.ok || n == x.nameOf.end() || r == x.t.rows.end())
                return false;
            if (x.disc.count(n->second))
                return x.disc.at(n->second) == key;
            if (x.discKeys.count(key))
                return false;
            if (x.added.insert(key).second)
            {
                Edit e;
                e.table = name, e.name = n->second, e.key = key;
                e.rows.push_back(r->second);
                out.edits.push_back(std::move(e));
            }
            return true;
        };
        std::set<uint32_t> cars; // the disc's, and Spec II's own that Vspec adds
        for (const auto& [n, k] : tab("GENERIC_CAR").disc)
            cars.insert(k);
        for (const char* c : kSpecIICars)
            if (tab("GENERIC_CAR").theirs.count(c))
                cars.insert(tab("GENERIC_CAR").theirs.at(c));
        std::map<uint32_t, bool> enemyOk;
        const auto enemy = [&](uint32_t key) {
            if (const auto m = enemyOk.find(key); m != enemyOk.end())
                return m->second;
            Tab& x = tab("ENEMY_CARS");
            const auto r = x.t.rows.find(key);
            bool ok = r != x.t.rows.end() && r->second.size() >= 24 && x.nameOf.count(key);
            if (ok && !x.disc.count(x.nameOf[key]))
            {
                const Bytes& b = r->second;
                const uint32_t car = U32(&b[0]), parts = U32(&b[8]), param = U32(&b[16]);
                ok = cars.count(car) && !x.discKeys.count(key);
                if (ok && parts != ~0u)
                {
                    Tab& p = tab("DEFAULT_PARTS");
                    const auto pr = p.t.rows.find(parts);
                    ok = pr != p.t.rows.end();
                    for (size_t o = 0; ok && o + 8 <= pr->second.size(); o += 8)
                    {
                        const uint32_t k = U32(&pr->second[o]), id = U32(&pr->second[o + 4]);
                        for (const auto& [slot, t] : kTuneSlots)
                            if (k != ~0u && id == slot)
                            {
                                Tab& s = tab(t);
                                const bool theirs = s.nameOf.count(k) && !s.disc.count(s.nameOf[k]);
                                // a part of one of Spec II's cars Vspec adds (its engine too) is in already, with that key
                                const bool newCar = theirs && std::any_of(std::begin(kSpecIICars), std::end(kSpecIICars),
                                    [&](const char* c) { return s.nameOf[k].find(c) != std::string::npos; });
                                ok = ok && (!theirs || newCar || (strcmp(t, "ENGINE") && copy(t, k)));
                            }
                    }
                    ok = ok && copy("DEFAULT_PARTS", parts);
                }
                ok = ok && (param == ~0u || copy("DEFAULT_PARAM", param)) && copy("ENEMY_CARS", key);
            }
            return enemyOk[key] = ok;
        };
        // an opponent whose car or tune this game has not: Spec II's copies of the disc's cars under its own names (the Vauxhalls are the
        // disc's Opels, the Altezzas its Lexus IS) race as the disc's own car, its gt4sample opponent (stock); the 2001 Esso
        // Supra and the 1998 Mini Cooper 1.3i, which the disc has not, as the nearest it has
        static const std::pair<const char*, const char*> kStandIns[] = {
            { "vauxhall_vx220_00", "opel_speedster_00" }, { "vauxhall_vx220_turbo_00", "opel_speedster_turbo_00" },
            { "vauxhall_tigra_16i_99", "opel_tigra_16i_99" }, { "vauxhall_vectra_32v6_jp_03", "opel_vectra_32v6_jp_03" },
            { "vauxhall_corsa_comf_14_3dr_01", "opel_corsa_comf_14_3dr_01" }, { "vauxhall_calibra_race_94", "opel_calibra_race_94" },
            { "altezza_rs200_98", "lexus_is200_rs200_98" }, { "altezza_as200_98", "lexus_is200_rs200_98" },
            { "altezza_gita_as300_01", "lexus_is300_sc_us_01" }, { "gt_one_race_99", "gt_one_race_exxon_99" },
            { "esso_supra_01", "au_supra_01" }, { "mini_cooper_13i_98", "mini_one_02" } };
        unsigned stoodIn = 0;
        const auto standIn = [&](uint32_t key) -> uint32_t {
            Tab& x = tab("ENEMY_CARS");
            const auto r = x.t.rows.find(key);
            if (r == x.t.rows.end() || r->second.size() < 8)
                return 0;
            Tab& g = tab("GENERIC_CAR");
            const auto car = g.nameOf.find(U32(&r->second[0]));
            if (car == g.nameOf.end())
                return 0;
            std::string ours = car->second; // a disc car whose Spec II tune this game cannot make (an engine only Spec II has): stock
            for (const auto& [theirs, disc] : kStandIns)
                if (car->second == theirs)
                    ours = disc;
            for (const char* pre : { "gt4sample_", "gt4sample_d_", "gt4sample_s_" })
                if (const auto d = x.disc.find(pre + ours); d != x.disc.end())
                    return stoodIn++, d->second;
            static std::set<std::string> told;
            if (told.insert(car->second).second)
                Log("Spec II image: no opponent for %s", car->second.c_str());
            return 0;
        };
        Tab& race = tab("RACE");
        Tab& allow = tab("ALLOW_ENTRY");
        const Bytes text = hal::SpecIIFile("projects/gtmode/US/rtext.rt2");
        const std::map<std::string, std::string> titles = TextGroup(text, "EventName"), abouts = TextGroup(text, "EventInfo");
        unsigned races = 0, dropped = 0;
        for (const SpecIISeriesAt& s : kSpecIISeries)
        {
            std::vector<std::string> codes;
            for (const auto& [n, k] : race.theirs)
                if (n.size() == strlen(s.name) + 5 && !n.compare(0, strlen(s.name), s.name) && n[strlen(s.name)] == '_' &&
                    std::all_of(n.end() - 4, n.end(), [](char c) { return c >= '0' && c <= '9'; }))
                    codes.push_back(n);
            if (codes.empty())
            {
                Log("Spec II image: events: no races %s", s.name);
                continue;
            }
            hal::SpecIIEvent e;
            const std::string name = s.name;
            e.series = name.substr(0, 2) + "_zzs2" + name.substr(3) + "x", e.theirs = name, e.cylinders = CylinderRule(name);
            e.title = titles.count(name) ? titles.at(name) : name;
            e.about = abouts.count(name) ? abouts.at(name) : "";
            e.list = s.list;
            e.entry = "_" + codes[0].substr(codes[0].size() - 4, 2) + "00"; // (the rounds of a championship, 00: single races)
            for (const std::string& c : codes)
            {
                Bytes row = race.t.rows.at(race.theirs.at(c));
                if (row.size() < 0x14)
                    continue;
                if (const uint32_t v = U32(&row[0x10]); v >= 10) // (the disc's are Spec II's less ten)
                {
                    const uint32_t w = v - 10;
                    memcpy(&row[0x10], &w, 4);
                }
                if (const uint32_t a = U32(&row[8]); a != ~0u && allow.nameOf.count(a) && !allow.disc.count(allow.nameOf[a]))
                {
                    if (!allow.added.count(a) && allow.t.rows.count(a) && !allow.discKeys.count(a))
                    {
                        Bytes b = allow.t.rows.at(a), keep;
                        for (size_t o = 0; o + 8 <= b.size(); o += 8) // the cars this game has
                            if (const int32_t car = int32_t(U32(&b[o])); car >= 0 && cars.count(uint32_t(car)))
                                keep.insert(keep.end(), b.begin() + o, b.begin() + o + 8);
                        keep.resize(b.size(), 0xFF);
                        allow.added.insert(a);
                        Edit x;
                        x.table = "ALLOW_ENTRY", x.name = allow.nameOf[a], x.key = a;
                        x.rows.push_back(std::move(keep));
                        out.edits.push_back(std::move(x));
                    }
                    if (!allow.added.count(a))
                        memset(&row[8], 0xFF, 8); // (no rule then)
                }
                const std::string code = e.series + c.substr(c.size() - 5);
                Edit x;
                x.table = "RACE", x.name = code, x.key = hal::VspecNewKey(code), x.from = "am_sunday_0001";
                x.rows.push_back(std::move(row));
                out.edits.push_back(std::move(x));
                races++;
                char path[64];
                snprintf(path, sizeof path, "%sRACES/00000023%08X", kSpecIIDir, unsigned(race.theirs.at(c)));
                const Bytes f = hal::SpecIIFile(path);
                std::vector<uint32_t> pool;
                for (uint32_t i = 0, n = f.size() >= 8 ? U32(&f[0]) : 0; i < n && 8 + 16 * size_t(i) + 16 <= f.size(); i++)
                    if (const uint32_t k = U32(&f[8 + 16 * i]); enemy(k))
                        pool.push_back(k);
                    else if (const uint32_t d = standIn(k))
                        pool.push_back(d);
                    else
                        dropped++;
                e.pools.emplace_back(code, std::move(pool));
            }
            for (const char* pre : { "", "s_", "ts_" }) // the flyers: under our name, from Spec II's
                for (const char* from : { pre, "ts_", "", "s_" })
                {
                    Edit x;
                    x.table = "file", x.name = std::string("piece/event_flyer/") + pre + e.series + ".img";
                    const std::string theirs = std::string("piece/event_flyer/") + from + name + ".img";
                    x.rows.push_back(Bytes(theirs.begin(), theirs.end()));
                    out.files.push_back(std::move(x));
                }
            out.events.push_back(std::move(e));
        }
        // GT4's own events as Spec II changed them (courses, laps, prizes, entry rules, rivals): the fields of each race row
        // that differ, and Spec II's opponents where its list differs. Not the licences (no '_'), not the free run, and not
        // the races Spec II dropped (they stay: results in the save name them). Where Spec II dropped a race and put a later one
        // of the event in its row (the Sunday Cup's third: High Speed Ring out, Clubman Stage Route 5 in from the fourth), the
        // changes go to the disc's race on that course and the dropped one keeps its own, or the event had the course twice
        const auto counts = [](const std::string& n) {
            return n.size() >= 6 && n[n.size() - 5] == '_' && std::all_of(n.end() - 4, n.end(), [](char c) { return c >= '0' && c <= '9'; }) &&
                n.compare(0, 3, "sp_") && n.find("unused") == std::string::npos && n.find("eventgen") == std::string::npos;
        };
        std::map<std::string, std::string> movedFrom; // the disc's race: the Spec II row that is now it
        std::set<std::string> movedOver;              // the races whose rows those were
        unsigned changedRows = 0, changedPools = 0;
        if (char off[4] = {}; !GetEnvironmentVariableA("GT4_SPECII_EVENT_CHANGES", off, sizeof off) || off[0] != '0')
        {
            const Bytes dd = hal::DiscVolumeFile((kDir + std::string("RACE.dbt")).c_str());
            Table disc;
            if (ReadTable(dd.data(), dd.size(), disc))
            {
                const auto course = [](const Table& t, uint32_t key) {
                    const auto r = t.rows.find(key);
                    return r == t.rows.end() || r->second.size() < 0x14 ? ~0u : U32(&r->second[0]);
                };
                for (const auto& [n, key] : race.disc)
                {
                    const auto theirs = race.theirs.find(n);
                    if (theirs == race.theirs.end() || theirs->second != key || !counts(n))
                        continue;
                    const uint32_t now = course(race.t, key);
                    if (now == ~0u || now == course(disc, key))
                        continue;
                    for (const auto& [m, other] : race.disc)
                        if (m.size() == n.size() && !m.compare(0, n.size() - 2, n, 0, n.size() - 2) && !race.theirs.count(m) &&
                            !movedFrom.count(m) && course(disc, other) == now)
                        {
                            movedFrom[m] = n, movedOver.insert(n);
                            break;
                        }
                }
                for (const auto& [n, key] : race.disc)
                {
                    if (movedOver.count(n))
                        continue;
                    const auto from = movedFrom.find(n);
                    const auto theirs = race.theirs.find(from == movedFrom.end() ? n : from->second);
                    if (theirs == race.theirs.end() || (from == movedFrom.end() && theirs->second != key) || !counts(n))
                        continue;
                    const auto mine = disc.rows.find(key);
                    const auto row = race.t.rows.find(theirs->second);
                    if (mine == disc.rows.end() || row == race.t.rows.end() || mine->second.size() != row->second.size() || row->second.size() < 0x14)
                        continue;
                    Bytes b = row->second;
                    if (const uint32_t v = U32(&b[0x10]); v >= 10)
                    {
                        const uint32_t w = v - 10;
                        memcpy(&b[0x10], &w, 4);
                    }
                    if (const uint32_t a = U32(&b[8]); a != ~0u && allow.nameOf.count(a) && !allow.disc.count(allow.nameOf[a]))
                    {
                        if (!allow.added.count(a) && allow.t.rows.count(a) && !allow.discKeys.count(a))
                        {
                            Bytes r = allow.t.rows.at(a), keep;
                            for (size_t o = 0; o + 8 <= r.size(); o += 8)
                                if (const int32_t car = int32_t(U32(&r[o])); car >= 0 && cars.count(uint32_t(car)))
                                    keep.insert(keep.end(), r.begin() + o, r.begin() + o + 8);
                            keep.resize(r.size(), 0xFF);
                            allow.added.insert(a);
                            Edit x;
                            x.table = "ALLOW_ENTRY", x.name = allow.nameOf[a], x.key = a;
                            x.rows.push_back(std::move(keep));
                            out.edits.push_back(std::move(x));
                        }
                        if (!allow.added.count(a))
                            memcpy(&b[8], &mine->second[8], 8); // (the disc's rule then)
                    }
                    Edit x;
                    x.table = "RACE", x.name = n;
                    for (uint32_t o = 0; o + 4 <= b.size(); o += 4)
                        if (memcmp(&b[o], &mine->second[o], 4))
                            x.sets.push_back({ o, 4, U32(&b[o]) });
                    for (uint32_t o = uint32_t(b.size() & ~size_t(3)); o < b.size(); o++)
                        if (b[o] != mine->second[o])
                            x.sets.push_back({ o, 1, b[o] });
                    if (!x.sets.empty())
                        out.edits.push_back(std::move(x)), changedRows++;
                    char path[64];
                    snprintf(path, sizeof path, "RACES/00000023%08X", unsigned(theirs->second));
                    const Bytes f = hal::SpecIIFile((std::string(kSpecIIDir) + path).c_str());
                    snprintf(path, sizeof path, "RACES/00000023%08X", unsigned(key));
                    const Bytes was = hal::DiscVolumeFile((kDir + std::string(path)).c_str());
                    if (f.size() < 8 || f == was)
                        continue;
                    std::vector<uint32_t> pool;
                    for (uint32_t i = 0, count = U32(&f[0]); i < count && 8 + 16 * size_t(i) + 16 <= f.size(); i++)
                        if (const uint32_t k = U32(&f[8 + 16 * i]); enemy(k))
                            pool.push_back(k);
                        else if (const uint32_t d = standIn(k))
                            pool.push_back(d);
                    if (!pool.empty())
                        out.changedPools.emplace_back(key, std::move(pool)), changedPools++;
                }
            }
        }
        Log("Spec II image: %u of the disc's races changed, %u with other opponents, %zu found under another number", changedRows, changedPools, movedFrom.size());
        // The races Spec II dropped from an event stay (results in the save name them), but on GT4's prize money, a fifth of
        // Spec II's in the Sunday Cup: they pay what the event's Spec II races pay (the six places' u16s at 0x20, x100). So do
        // those whose name Spec II gave to another row of its own (FR Challenge race 3) or whose row to another race (movedOver),
        // which the fields above leave alone too
        unsigned prizeRows = 0;
        const Bytes dd = hal::DiscVolumeFile((kDir + std::string("RACE.dbt")).c_str());
        Table disc;
        if (char off[4] = {}; (!GetEnvironmentVariableA("GT4_SPECII_EVENT_CHANGES", off, sizeof off) || off[0] != '0') && ReadTable(dd.data(), dd.size(), disc))
            for (const auto& [n, key] : race.disc)
            {
                const auto same = race.theirs.find(n);
                if ((same != race.theirs.end() && same->second == key && !movedOver.count(n)) || movedFrom.count(n) || n.size() < 6 || n[n.size() - 5] != '_' || !n.compare(0, 3, "sp_") ||
                    n.find("unused") != std::string::npos || n.find("eventgen") != std::string::npos)
                    continue;
                const auto mine = disc.rows.find(key);
                if (mine == disc.rows.end() || mine->second.size() < 0x2C)
                    continue;
                const std::string event = n.substr(0, n.size() - 2);
                for (const auto& [m, theirKey] : race.theirs)
                    if (same != race.theirs.end() ? m == n : m.size() == n.size() && !m.compare(0, event.size(), event))
                    {
                        const auto row = race.t.rows.find(theirKey);
                        if (row == race.t.rows.end() || row->second.size() < 0x2C)
                            continue;
                        Edit x;
                        x.table = "RACE", x.name = n;
                        for (uint32_t o = 0x20; o < 0x2C; o += 4)
                            if (memcmp(&row->second[o], &mine->second[o], 4))
                                x.sets.push_back({ o, 4, U32(&row->second[o]) });
                        if (!x.sets.empty())
                            out.edits.push_back(std::move(x)), prizeRows++;
                        break;
                    }
            }
        Log("Spec II image: %u races Spec II dropped or renumbered pay its prizes", prizeRows);
        Log("Spec II image: %u opponents race as the disc's own stock car (Opel for Vauxhall, ...)", stoodIn);
        // the cars' engine layouts, for the cylinder rules: Spec II's tables name the disc's cars as the disc does
        {
            const std::vector<std::string> unistr = ReadTexts(hal::SpecIIFile((std::string(kSpecIIDir) + "UnistrDB.sdb").c_str()));
            Tab& generic = tab("GENERIC_CAR");
            Tab& parts = tab("DEFAULT_PARTS");
            Tab& engine = tab("ENGINE");
            for (const auto& [car, key] : generic.theirs)
            {
                const auto g = generic.t.rows.find(key);
                const auto p = g == generic.t.rows.end() || g->second.size() < 4 ? parts.t.rows.end() : parts.t.rows.find(U32(&g->second[0]));
                if (p == parts.t.rows.end())
                    continue;
                for (size_t o = 0; o + 8 <= p->second.size(); o += 8)
                    if (U32(&p->second[o + 4]) == 12)
                        if (const auto en = engine.t.rows.find(U32(&p->second[o])); en != engine.t.rows.end() && en->second.size() >= 8)
                            if (const uint32_t t = U32(&en->second[4]); t < unistr.size())
                                out.layouts[car] = unistr[t];
            }
        }
        Log("Spec II image: %zu events, %u races, %zu rows for them, %u opponents left out (cars this game has not)", out.events.size(), races,
            out.edits.size() - races, dropped);
        return out;
    }();
    return made;
}

// Spec II's turbo kits, AWD conversions and superchargers for the disc's own cars (from the user's image): the rows it has that
// the disc has not, whole, for cars the disc has (its new cars' parts come with them). Ours of the same name give way;
// each keeps the key ours would have, so a car fitted with ours before is fitted with Spec II's.
std::map<std::string, std::pair<std::string, Bytes>> SpecIIPartsMade();
const std::map<std::string, std::pair<std::string, Bytes>>& SpecIIParts()
{
    static const auto made = SpecIIPartsMade();
    return made;
}
std::map<std::string, std::pair<std::string, Bytes>> SpecIIPartsMade()
{
    std::map<std::string, std::pair<std::string, Bytes>> out; // name: { table, row }
    if (!hal::VspecOn() || !hal::SpecIIOn())
        return out;
    Names cars;
    const Bytes g = hal::DiscVolumeFile((kDir + std::string("GENERIC_CAR.idi")).c_str());
    if (!ReadNames(g.data(), g.size(), cars))
        return out;
    unsigned counts[3] = {};
    int at = 0;
    for (const char* name : { "TURBINEKIT", "DRIVETRAIN", "SUPERCHARGER" })
    {
        Names theirs, disc;
        Table t;
        const Bytes i = hal::SpecIIFile((std::string(kSpecIIDir) + name + ".idi").c_str()), d = hal::SpecIIFile((std::string(kSpecIIDir) + name + ".dbt").c_str());
        const Bytes mine = hal::DiscVolumeFile((kDir + std::string(name) + ".idi").c_str());
        if (ReadNames(i.data(), i.size(), theirs) && ReadTable(d.data(), d.size(), t) && ReadNames(mine.data(), mine.size(), disc))
            for (const auto& [n, key] : theirs)
            {
                const auto row = t.rows.find(key);
                if (disc.count(n) || n.size() < 6 || n[2] != '_' || n[n.size() - 2] != '_' || !cars.count(n.substr(3, n.size() - 5)) || row == t.rows.end())
                    continue;
                out[n] = { name, row->second };
                counts[at]++;
            }
        at++;
    }
    Log("Spec II image: %u turbo kit stages, %u AWD conversions, %u superchargers for the disc's cars", counts[0], counts[1], counts[2]);
    return out;
}

const State& Get()
{
    static const State state = [] {
        State s;
        // known with Vspec off too, where no showroom has them: a save with one in its garage must still load
        Parse(kHiddenTables, "the hidden cars", s.edits);
        std::string superchargers; // (these too: a car in the garage may have one)
        const auto& specII = SpecIIParts();
        const auto theirs = [&](const std::string& name) { return specII.count(name) > 0; };
        for (const Supercharger& c : kSuperchargers)
            if (!theirs(std::string("sc_") + c.car + "_b"))
                superchargers += std::string("SUPERCHARGER +sc_") + c.car + "_b from sc_" + c.from + "_b\n";
        for (const TurboKit& t : kTurboKits)
            if (!theirs(std::string("tk_") + t.car + "_b")) // (Spec II's kit, all its stages, else ours)
                for (const char stage : { 'b', 'c', 'd' })
                    superchargers += std::string("TURBINEKIT +tk_") + t.car + "_" + stage + " from tk_" + t.from + "_" + stage + " @0x0B:u8=" + std::to_string(t.rpm) + "\n";
        for (const CloseGear& g : kNewCloseGears) // (before the super-close boxes made from them)
        {
            const std::string spread = std::to_string(g.spread);
            superchargers += std::string("GEAR +ge_") + g.car + "_b from ge_" + g.car + "_a @0x20:u16=5500 @0x22:u8=1 @0x25:u8=1 @0x26:u8=" + spread + " @0x27:u8=" + spread + " @0x28:u8=" + spread + "\n";
        }
        for (const CloseGear& g : kCloseGears)
        {
            const std::string spread = std::to_string(g.spread);
            superchargers += std::string("GEAR +ge_") + g.car + "_c from ge_" + g.car + "_b @0x22:u8=2 @0x24:u8=6 @0x26:u8=" + spread + " @0x27:u8=" + spread + " @0x28:u8=" + spread + "\n";
        }
        for (const NaTune& n : kNaTunes)
        {
            const std::string p = std::to_string(n.power), r = std::to_string(n.revs);
            superchargers += std::string("NATUNE +nt_") + n.car + "_d from nt_" + n.car + "_c @0x00:u32=65000 @0x04:u16=" + p + " @0x06:u16=" + p + " @0x08:u8=3 @0x09:u8=" + r + " @0x0A:u8=" + r + "\n";
        }
        for (const char* car : kAwdSwaps)
            if (!theirs(std::string("dt_") + car + "_b"))
                superchargers += std::string("DRIVETRAIN +dt_") + car + "_b from dt_" + car + "_a @0x04:u16=560 @0x06:u16=560 @0x08:u16=40 @0x0A:u16=300 @0x0C:u16=25000"
                " @0x0E:u8=1 @0x0F:u8=1 @0x10:u8=2 @0x11:u8=2 @0x12:u8=10 @0x13:u8=50 @0x14:u8=35\n";
        Parse(superchargers, "the superchargers, turbo kits, gearboxes, engine tuning and AWD conversions", s.edits);
        for (const auto& [name, row] : specII)
        {
            Edit e;
            e.table = row.first, e.name = name, e.key = hal::VspecNewKey(name);
            e.rows.push_back(row.second);
            s.edits.push_back(std::move(e));
        }
        if (hal::VspecOn())
        {
            if (hal::VspecFeature("shorter_races"))
                Parse(kVspecTables, "the built-in table", s.edits);
            if (hal::VspecFeature("shown_power"))
                Parse(kShownPower, "the power and torque shown", s.edits);
            char off[8];
            const DWORD o = GetEnvironmentVariableA("GT4_VSPEC_CARS", off, sizeof off); // 0: GT4's cars as they were
            const size_t before = s.edits.size();
            for (const char* part : kVspecCars)
                if ((!o || off[0] != '0') && hal::VspecFeature("car_stats"))
                    Parse(part, "the cars", s.edits);
            for (size_t i = before; i < s.edits.size(); i++)
                s.edits[i].car = true;
        }
        if (hal::VspecOn() && hal::SpecIIOn()) // the user's Spec II image (docs/SPECII-ASSETS.md): its course's row, Spec II's key
            Parse(std::string("COURSE +") + kSpecIICourse + "=" + std::to_string(kSpecIICourseKey) + " from tsukuba @0x00:u32=" + std::to_string(TextNumber(kSpecIICourse)) +
                " @0x14:u8=0\n", "Spec II's course", s.edits); // (+0x00: its files' name)
        if (hal::VspecOn() && hal::SpecIIOn())
        {
            SpecIICars(s.edits);
            const SpecIIEventsData& ev = SpecIIEventsMade(); // (its rows before the mod events', whose list holds them)
            s.edits.insert(s.edits.end(), ev.edits.begin(), ev.edits.end());
            g_specIIFiles.insert(g_specIIFiles.end(), ev.files.begin(), ev.files.end());
        }
        else
            LoadSpecIICache(s.edits);
        char path[MAX_PATH];
        if (const DWORD n = GetEnvironmentVariableA("GT4_VSPEC_TABLES", path, sizeof path); n && n < sizeof path)
            Parse(ReadTextFile(path), path, s.edits);
        hal::DataPatchesStart(); // (its edits too, which game.cpp's start would bring too late)
        hal::ModEventsStart(); // (its rows must be in: without the Spec II image nothing has started it before the tables are made)
        Parse(hal::DataPatchesEdits(), "the data patches", s.edits); // (before the mod events, which copy rows)
        Parse(hal::ModEventsEdits(), "the mod events", s.edits);
        Parse(hal::rygar::CircuitEdits(), "the Circuit Experience", s.edits);
        for (const Edit& e : s.edits)
        {
            Names& names = s.names[e.table];
            if (names.empty())
            {
                const Bytes d = hal::DiscVolumeFile((kDir + e.table + ".idi").c_str());
                if (!ReadNames(d.data(), d.size(), names))
                    Log("vspec: no names for table %s", e.table.c_str());
            }
            if (!e.rows.empty()) // whole rows: Spec II's, with their keys
            {
                for (const auto& n : names)
                    if (n.second == e.key && n.first != e.name)
                        Log("vspec: %s and %s share key %08X", n.first.c_str(), e.name.c_str(), unsigned(e.key));
                names[e.name] = e.key;
                if (!e.from.empty() && HasFiles(e.table)) // (Spec II's events: a file of the disc's for the game to open,
                    if (const auto from = names.find(e.from); from != names.end()) // the opponents being their own)
                        s.fileCopies[uint64_t(TableNumber(e.table)) << 32 | e.key] = from->second;
                continue;
            }
            if (e.from.empty())
                continue;
            const auto from = names.find(e.from);
            if (from == names.end() || names.count(e.name))
            {
                Log("vspec: %s: cannot add %s from %s", e.table.c_str(), e.name.c_str(), e.from.c_str());
                continue;
            }
            const uint32_t key = e.key ? e.key : hal::VspecNewKey(e.name);
            for (const auto& n : names)
                if (n.second == key)
                    Log("vspec: %s and %s share key %08X", n.first.c_str(), e.name.c_str(), unsigned(key));
            names[e.name] = key;
            uint32_t source = from->second;
            if (const auto c = s.fileCopies.find(uint64_t(TableNumber(e.table)) << 32 | source); c != s.fileCopies.end())
                source = c->second;
            if (HasFiles(e.table))
                s.fileCopies[uint64_t(TableNumber(e.table)) << 32 | key] = source;
            if (e.table == "GENERIC_CAR")
                s.newCars.emplace_back(key, from->second);
        }
        if (!s.edits.empty())
            Log("vspec: %u table edits", unsigned(s.edits.size()));
        return s;
    }();
    return state;
}

bool KeyOf(const State& s, const std::string& table, const std::string& name, uint32_t& key)
{
    if (const auto t = s.names.find(table); t != s.names.end())
        if (const auto n = t->second.find(name); n != t->second.end())
        {
            key = n->second;
            return true;
        }
    char* end = nullptr;
    key = strtoul(name.c_str(), &end, 0);
    return end != name.c_str() && !*end;
}

Bytes g_result;

// What the car changes replaced: table number << 32 | key -> the fields with the disc's values
std::map<uint64_t, std::vector<Set>> g_discCars;
// the tables' numbers among a car's parts (DEFAULT_PARTS) and in the game's ids
uint32_t CarTable(const std::string& t) { return t == "CHASSIS" ? 6 : t == "RACINGMODIFY" ? 7 : t == "DRIVETRAIN" ? 10 : t == "ENGINE" ? 12 : 0; }
}

bool hal::VspecSpecIIReplaces(const std::string& path)
{
    std::lock_guard guard(g_lock);
    return g_specIIReplaces.count(path) > 0;
}
std::vector<std::pair<std::string, std::string>> hal::VspecSpecIIFiles()
{
    std::lock_guard guard(g_lock);
    Get();
    std::vector<std::pair<std::string, std::string>> out;
    for (const Edit& e : g_specIIFiles)
        out.emplace_back(e.name, std::string(e.rows[0].begin(), e.rows[0].end()));
    return out;
}
std::vector<std::pair<std::string, std::vector<uint8_t>>> hal::VspecSpecIICachedFiles()
{
    std::lock_guard guard(g_lock);
    Get();
    return g_cachedFiles;
}
const std::vector<hal::SpecIIEvent>& hal::SpecIIEvents() { return SpecIIEventsMade().events; }
std::vector<std::pair<std::string, std::vector<uint8_t>>> hal::SpecIIEventRows()
{
    std::vector<std::pair<std::string, std::vector<uint8_t>>> rows;
    for (const Edit& e : SpecIIEventsMade().edits)
        if (e.table == "RACE" && !e.rows.empty())
            rows.emplace_back(e.name, e.rows[0]);
    return rows;
}
bool hal::VspecHasCar(const std::string& label)
{
    static const std::set<std::string> cars = [] {
        std::map<std::string, uint32_t> names;
        std::set<std::string> all;
        VspecNames("GENERIC_CAR", names);
        for (const auto& n : names)
            all.insert(n.first);
        std::lock_guard guard(g_lock);
        for (const Edit& e : Get().edits)
            if (e.table == "GENERIC_CAR")
                all.insert(e.name);
        return all;
    }();
    return cars.count(label) != 0;
}
const std::vector<std::pair<uint32_t, std::vector<uint32_t>>>& hal::SpecIIChangedPools() { return SpecIIEventsMade().changedPools; }
namespace
{
const hal::SpecIIEvent* EventOf(const std::string& code)
{
    for (const hal::SpecIIEvent& e : SpecIIEventsMade().events)
        if (!code.compare(0, e.series.size(), e.series) && code.size() > e.series.size() && code[e.series.size()] == '_')
            return &e;
    return nullptr;
}
}
std::string hal::SpecIICylinderRule(const std::string& code)
{
    const SpecIIEvent* e = EventOf(code);
    return !e || !e->cylinders ? "" : e->cylinders == 4 ? "Four cylinders" : e->cylinders == 6 ? "Six cylinders" : "Eight cylinders or more";
}
bool hal::SpecIICylinderFits(const std::string& code, const std::string& car)
{
    const SpecIIEvent* e = EventOf(code);
    if (!e || !e->cylinders)
        return true;
    const auto& layouts = SpecIIEventsMade().layouts;
    const auto l = layouts.find(car);
    const int n = l == layouts.end() ? 0 : Cylinders(l->second);
    return e->cylinders == 8 ? n >= 8 : n == e->cylinders;
}
uint32_t hal::VspecNewKey(const std::string& name)
{
    uint32_t key = 0x40000000; // far above the disc's own, so that a save keeps meaning the same row
    for (const char c : name)  // from the name, not from its place in the list: the list will grow
        key = (key ^ uint8_t(c)) * 16777619u;
    return 0x40000000 | (key & 0x0FFFFFFF);
}
bool hal::VspecNames(const char* table, std::map<std::string, uint32_t>& names)
{
    Names n;
    const Bytes d = DiscVolumeFile((kDir + std::string(table) + ".idi").c_str());
    if (!ReadNames(d.data(), d.size(), n))
        return false;
    names.insert(n.begin(), n.end());
    if (!strcmp(table, "COURSE") && hal::VspecOn() && hal::SpecIIOn()) // with Spec II's course (from the user's image; not Get():
        names.emplace(kSpecIICourse, kSpecIICourseKey);                  // that is made once, and the Synthesizer's rows come later)
    return true;
}
bool hal::VspecRows(const char* table, std::map<uint32_t, std::vector<uint8_t>>& rows)
{
    Table t;
    const Bytes d = DiscVolumeFile((kDir + std::string(table) + ".dbt").c_str());
    if (!ReadTable(d.data(), d.size(), t))
        return false;
    rows = std::move(t.rows);
    return true;
}

bool hal::VspecCounts(const char* table, std::map<uint32_t, int>& counts)
{
    const Bytes d = DiscVolumeFile((kDir + std::string(table) + ".dbt").c_str());
    if (d.size() < 16 || memcmp(d.data(), "GTDB", 4) || 16 + size_t(U32(d.data() + 8)) * 8 > d.size())
        return false;
    for (uint32_t i = 0; i < U32(d.data() + 8); i++)
        counts[U32(d.data() + 16 + i * 8)]++;
    return true;
}

bool hal::VspecOn()
{
    static const bool on = [] {
        char e[8];
        const DWORD n = GetEnvironmentVariableA("GT4_VSPEC", e, sizeof e);
        return n && n < sizeof e ? e[0] != '0' : GetSettings().vspec;
    }();
    return on;
}
extern "C" int GT4_GAME_ABI gt4_vspec_on(void) { return hal::VspecOn(); }
// one feature of Z-tune (src/hal/vspec_features.h): on unless evo_off (or GT4_EVO_OFF) lists it; one that is off at first,
// only when evo_on (or GT4_EVO_ON) lists it
bool hal::VspecFeature(const char* key)
{
    static const auto listed = [](const char* env, const std::string& setting, const char* name, const char* state) {
        char e[2048];
        const DWORD n = GetEnvironmentVariableA(env, e, sizeof e);
        const std::string list = n && n < sizeof e ? std::string(e) : setting;
        std::set<std::string> keys;
        for (size_t at = 0; at <= list.size();)
        {
            size_t end = list.find(',', at);
            if (end == std::string::npos)
                end = list.size();
            std::string k = list.substr(at, end - at);
            k.erase(0, k.find_first_not_of(" \t"));
            k.erase(k.find_last_not_of(" \t") + 1);
            if (!k.empty())
            {
                if (std::none_of(std::begin(kVspecFeatures), std::end(kVspecFeatures), [&](const VspecFeatureInfo& f) { return k == f.key; }))
                    Log("Z-tune: %s: no feature %s", name, k.c_str());
                else
                    Log("Z-tune: %s is %s", k.c_str(), state);
                keys.insert(k);
            }
            at = end + 1;
        }
        return keys;
    };
    static const std::set<std::string> off = listed("GT4_EVO_OFF", GetSettings().evoOff, "evo_off", "off");
    static const std::set<std::string> on = listed("GT4_EVO_ON", GetSettings().evoOn, "evo_on", "on");
    if (!VspecOn() || !key || off.count(key))
        return false;
    const auto f = std::find_if(std::begin(kVspecFeatures), std::end(kVspecFeatures), [&](const VspecFeatureInfo& i) { return !strcmp(key, i.key); });
    return f == std::end(kVspecFeatures) || !f->offAtFirst || on.count(key);
}
extern "C" int GT4_GAME_ABI gt4_vspec_feature(const char* key) { return hal::VspecFeature(key); }

bool hal::VspecSeed(const char* what, uint64_t& number)
{
    char e[64];
    DWORD n = GetEnvironmentVariableA("GT4_VSPEC_RANDOM", e, sizeof e);
    const bool on = n && n < sizeof e ? strstr(e, what) != nullptr : !strcmp(what, "prizes") ? GetSettings().randomPrizes : GetSettings().randomTracks;
    if (!on || !VspecOn())
        return false;
    n = GetEnvironmentVariableA("GT4_VSPEC_SEED", e, sizeof e);
    const std::string seed = (n && n < sizeof e ? std::string(e) : GetSettings().randomSeed) + "/" + what; // (each has its own order)
    number = 0xCBF29CE484222325; // FNV-1a
    for (const char c : seed)
        number = (number ^ uint8_t(c >= 'A' && c <= 'Z' ? c + 32 : c)) * 0x100000001B3;
    return true;
}

bool hal::VspecTable(const char* table, std::map<std::string, uint32_t>& names, std::map<uint32_t, std::vector<uint8_t>>& rows)
{
    const std::string path = std::string(kDir) + table;
    const Bytes n = DiscVolumeFile((path + ".idi").c_str()), d = DiscVolumeFile((path + ".dbt").c_str());
    Names read;
    Table t;
    if (!ReadNames(n.data(), n.size(), read) || !ReadTable(d.data(), d.size(), t))
        return false;
    names.clear();
    names.insert(read.begin(), read.end());
    rows = std::move(t.rows);
    std::lock_guard guard(g_lock);
    for (const Edit& e : Get().edits)
        if (const auto name = names.find(e.name); e.table == table && e.from.empty() && name != names.end())
            if (const auto row = rows.find(name->second); row != rows.end())
                for (const Set& x : e.sets)
                    if (x.offset + x.bytes <= t.size)
                        memcpy(&row->second[x.offset], &x.value, x.bytes);
    return true;
}

// "14 cars (12 of 721)": the garage's cars, and how many different ones of all there are
extern "C" void GT4_GAME_ABI gt4_vspec_cars_text(char* out, int size, int count, int different, int all)
{
    const std::string s = std::to_string(count) + (count == 1 ? " car (" : " cars (") + std::to_string(different) + " of " + std::to_string(all) + ")";
    lstrcpynA(out, s.c_str(), size);
}

// What a script's GetFormatString("@owned", label) gives: the mark after the name of a car that the garage has
static const char* impl_gt4_vspec_owned_text(int count);
extern "C" const char* GT4_GAME_ABI gt4_vspec_owned_text(int count)
{
    return hal::GameString(impl_gt4_vspec_owned_text(count));
}
static const char* impl_gt4_vspec_owned_text(int count)
{
    static std::array<std::string, 1001> text;
    std::lock_guard guard(g_lock);
    if (count <= 0)
        return "";
    std::string& s = text[std::min(count, 1000)];
    if (s.empty())
        s = count == 1 ? " (owned)" : " (" + std::to_string(count) + " owned)";
    return s.c_str();
}

namespace
{
// GT4's text widget starts a new line only where the text has one, so the window's text gets them here, by the rough
// widths of hm_16's letters (a small letter is 10)
std::string InLines(const char* text, int most)
{
    std::string out;
    int width = 0;
    for (const char* at = text; *at;)
    {
        const size_t n = strcspn(at, " \n");
        int word = 0;
        for (size_t i = 0; i < n; i++)
            word += strchr("iljI.,':;!", at[i]) ? 5 : strchr("frt-()", at[i]) ? 7 : strchr("mwMW", at[i]) ? 15 : at[i] >= 'A' && at[i] <= 'Z' ? 13 : 10;
        if (!out.empty() && out.back() != '\n')
        {
            const bool next = width + 5 + word > most;
            out += next ? '\n' : ' ';
            width = next ? 0 : width + 5;
        }
        out.append(at, n);
        width += word;
        at += n + (at[n] == ' ');
        for (; *at == '\n'; at++, width = 0)
            out += '\n';
    }
    return out;
}
// a label among labels with a space between
bool Among(const char* labels, const char* label)
{
    const size_t n = strlen(label);
    for (const char* at = strstr(labels, label); at; at = strstr(at + 1, label))
        if ((at == labels || at[-1] == ' ') && (!at[n] || at[n] == ' '))
            return true;
    return false;
}
}

// the maker's name for a car's engine ("" when none is known)
static const char* impl_gt4_vspec_engine(const char* label);
extern "C" const char* GT4_GAME_ABI gt4_vspec_engine(const char* label)
{
    return hal::GameString(impl_gt4_vspec_engine(label));
}
static const char* impl_gt4_vspec_engine(const char* label)
{
    if (label && *label && hal::VspecOn())
        for (const CarEngine& e : kEngines)
            if (Among(e.cars, label))
                return e.code;
    return "";
}

// car makers' wheels, for the Wheel Shop (src/hal/vspec_wheels.h)
static const char* impl_gt4_vspec_wheel(const char* what, const char* text);
extern "C" const char* GT4_GAME_ABI gt4_vspec_wheel(const char* what, const char* text)
{
    return hal::GameString(impl_gt4_vspec_wheel(what, text));
}
static const char* impl_gt4_vspec_wheel(const char* what, const char* text)
{
    static std::string answer;
    if (!text || !hal::VspecOn())
        return "";
    if (!strcmp(what, "car") || !strcmp(what, "name"))
    {
        if (strlen(text) != 8)
            return "";
        for (const WheelMaker& m : kWheelMakers)
        {
            const char* car = m.cars;
            for (const char* w = m.wheels; *w; w += 8, car = strchr(car, ' ') + 1)
                if (!memcmp(w, text, 8))
                {
                    const size_t n = strchr(car, ' ') - car;
                    const bool has = n != 1 || *car != '-';
                    if (*what == 'c')
                        answer = has ? std::string(car, n) : "";
                    else // "Mazda 14", from the number in its code
                        answer = has ? "" : m.name + (" " + std::to_string(strtoul(text + (text[7] == 'w' ? 5 : 4), nullptr, 10)));
                    return answer.c_str();
                }
        }
        return "";
    }
    const unsigned i = strtoul(text, nullptr, 10);
    if (i >= std::size(kWheelMakers))
        return *what == 's' ? "--------" : "";
    if (!strcmp(what, "logo"))
        return kWheelMakers[i].logo;
    if (!strcmp(what, "maker"))
        return kWheelMakers[i].name;
    answer = kWheelMakers[i].wheels;
    answer += "--------"; // the end
    return answer.c_str();
}

// "1998cc" or "4675" in eight digits (00001998), a rotary's "654x2cc" multiplied; "----" is 0, any other text stays.
// A mileage, "12,345.6 miles" or "km", in tenths (00123456), and the oil's "85%%"
static const char* impl_gt4_vspec_number(const char* text);
extern "C" const char* GT4_GAME_ABI gt4_vspec_number(const char* text)
{
    return hal::GameString(impl_gt4_vspec_number(text));
}
static const char* impl_gt4_vspec_number(const char* text)
{
    static char number[16];
    if (!text)
        return "";
    char* end = const_cast<char*>(text);
    unsigned n = isdigit(uint8_t(*text)) ? strtoul(text, &end, 10) : 0;
    if (end != text && *end == 'x' && isdigit(uint8_t(end[1])))
        n *= strtoul(end + 1, &end, 10);
    if (end != text && (*end == ',' || *end == '.')) // a mileage: thousands, then one decimal
    {
        while (*end == ',' && isdigit(uint8_t(end[1])))
            n = n * 1000 + strtoul(end + 1, &end, 10);
        n *= 10;
        if (*end == '.' && isdigit(uint8_t(end[1])))
            n += end[1] - '0', end += 2;
        while (*end == ' ')
            end++;
        if (strcmp(end, "miles") && strcmp(end, "mi") && strcmp(end, "km"))
            return text;
    }
    else if (end != text && !strcmp(end, "%%"))
        end += 2;
    if (*end && strcmp(end, "cc") && strspn(text, "-") != strlen(text))
        return text;
    wsprintfA(number, "%08u", std::min(n, 99999999u));
    return number;
}

// the oil's life left as "85%%", from the script's getOilLifeRate, which is how much of it is used up: 0 just changed, 1
// worn out (GT4's own shows it only as a colour at the oil change)
static const char* impl_gt4_vspec_oil(const char* rate);
extern "C" const char* GT4_GAME_ABI gt4_vspec_oil(const char* rate)
{
    return hal::GameString(impl_gt4_vspec_oil(rate));
}
static const char* impl_gt4_vspec_oil(const char* rate)
{
    static char text[16];
    const double r = rate ? atof(rate) : 0;
    wsprintfA(text, "%d%%%%", int((1 - std::clamp(r, 0.0, 1.0)) * 100 + 0.5)); // the list's texts are printf formats: "85%%" shows "85%"
    return text;
}

// "@awd": the tune shop's text for a car's AWD conversion (kAwdSwaps), "" for any other car
static const char* impl_gt4_vspec_awd(const char* label);
extern "C" const char* GT4_GAME_ABI gt4_vspec_awd(const char* label)
{
    return hal::GameString(impl_gt4_vspec_awd(label));
}
static const char* impl_gt4_vspec_awd(const char* label)
{
    if (!label)
        return "";
    if (const auto& specII = SpecIIParts(); specII.count(std::string("dt_") + label + "_b")) // (Spec II's, from the user's image)
    {
        const Bytes& r = specII.at(std::string("dt_") + label + "_b").second;
        static char text[320];
        if (r.size() < 0x15)
            return "";
        snprintf(text, sizeof text, "Converts the car to four-wheel drive: a centre differential sends %u to %u percent of the torque to the front "
            "wheels, %u to start with, and the split is set in Car Settings like a VCD's. Grip out of corners improves, at the cost of some "
            "weight and a car that turns in less sharply.", unsigned(r[0x12]), unsigned(r[0x13]), unsigned(r[0x14]));
        return text;
    }
    if (std::none_of(std::begin(kAwdSwaps), std::end(kAwdSwaps), [&](const char* c) { return !strcmp(c, label); }))
        return "";
    return "Converts the car to four-wheel drive: a centre differential sends 10 to 50 percent of the torque to the front wheels, "
           "35 to start with, and the split is set in Car Settings like a VCD's. Grip out of corners improves, at the cost of some weight "
           "and a car that turns in less sharply.";
}

// the code of a race's event, as the prizes' list has it: am_sunday_0003 is of am_sunday_0000, eurbritish_gt_0502 of ..._0500
static const char* impl_gt4_vspec_event(const char* race);
extern "C" const char* GT4_GAME_ABI gt4_vspec_event(const char* race)
{
    return hal::GameString(impl_gt4_vspec_event(race));
}
static const char* impl_gt4_vspec_event(const char* race)
{
    static char event[64];
    const size_t n = race ? strlen(race) : 0;
    if (n < 2 || n >= sizeof event)
        return "";
    memcpy(event, race, n + 1);
    event[n - 1] = event[n - 2] = '0';
    return event;
}

// The cars a race can give you as opponents: the label of the n-th in the order of their labels, null past the last.
// RACES/ has a file per race: how many, 0, then { ENEMY_CARS row, its table, colour } each; the row starts with the car
static const char* impl_gt4_vspec_rival(const char* race, int n);
extern "C" const char* GT4_GAME_ABI gt4_vspec_rival(const char* race, int n)
{
    return hal::GameString(impl_gt4_vspec_rival(race, n));
}
static const char* impl_gt4_vspec_rival(const char* race, int n)
{
    if (!race || !*race || n < 0 || !hal::VspecOn())
        return nullptr;
    struct Disc
    {
        Names races;
        Table enemies;
        std::map<uint32_t, std::string> cars;
    };
    static const Disc disc = [] {
        Disc all;
        Names cars;
        const auto file = [](const char* name) { return hal::DiscVolumeFile((std::string(kDir) + name).c_str()); };
        const Bytes r = file("RACE.idi"), c = file("GENERIC_CAR.idi"), e = file("ENEMY_CARS.dbt");
        if (!ReadNames(r.data(), r.size(), all.races) || !ReadNames(c.data(), c.size(), cars) || !ReadTable(e.data(), e.size(), all.enemies))
            Log("vspec: the opponents' tables did not read");
        for (const auto& car : cars)
            all.cars.emplace(car.second, car.first);
        return all;
    }();
    static std::map<std::string, std::vector<std::string>> lists; // (an entry never changes)
    std::lock_guard guard(g_lock);
    const auto [entry, isNew] = lists.try_emplace(race);
    std::vector<std::string>& list = entry->second;
    if (const auto key = disc.races.find(race); isNew && key != disc.races.end())
    {
        char name[96];
        wsprintfA(name, "%sRACES/%08X%08X", kDir, 35, key->second);
        const Bytes d = hal::DiscVolumeFile(name);
        const uint32_t count = d.size() >= 8 ? U32(d.data()) : 0;
        std::set<std::string> labels;
        for (uint32_t i = 0; i < count && 24 + size_t(i) * 16 <= d.size(); i++)
            if (const auto row = disc.enemies.rows.find(U32(&d[8 + i * 16])); row != disc.enemies.rows.end())
                if (const auto car = disc.cars.find(U32(row->second.data())); car != disc.cars.end())
                    labels.insert(car->second);
        list.assign(labels.begin(), labels.end());
    }
    return size_t(n) < list.size() ? list[n].c_str() : nullptr;
}

// what Vspec says of a car, in one line for the bottom of a page or in lines for the game's message window ("" when nothing)
static const char* impl_gt4_vspec_about(const char* label, int lines);
extern "C" const char* GT4_GAME_ABI gt4_vspec_about(const char* label, int lines)
{
    return hal::GameString(impl_gt4_vspec_about(label, lines));
}
static const char* impl_gt4_vspec_about(const char* label, int lines)
{
    if (!label || !*label || !hal::VspecOn())
        return "";
    for (const CarAbout& a : kAbout)
        if (Among(a.cars, label))
        {
            if (!lines)
                return a.line;
            static std::map<std::string, std::string> texts; // (an entry never moves)
            const char* engine = gt4_vspec_engine(label);
            std::lock_guard guard(g_lock);
            std::string& s = texts[label];
            if (s.empty())
            {
                s = InLines(a.text, 800);
                const bool room = std::count(s.begin(), s.end(), '\n') < 15; // the window holds 17 lines
                if (*engine)
                    s = "Engine: " + std::string(engine) + (room ? "\n\n" : "\n") + s;
            }
            return s.c_str();
        }
    return "";
}

// Car names: GT4's have runs of spaces ("3000GT    SL"), years and codes without one ("(J)`95"), the maker twice
// ("Mazda Mazda6"), and a few slips. The year keeps its `, which the game looks for.
// the open model type GT Mode's scripts see: Spec II's cars whose roof is always down (its MX-5) count as convertibles, so the
// halls take them (GT4 keeps its own always-open cars out of events); the race still loads their open model
extern "C" int GT4_GAME_ABI gt4_vspec_open_type(const char* label, int type)
{
    return type == 2 && label && hal::VspecOn() && (hal::SpecIIOn() || !g_cachedFiles.empty()) && SpecIICar(label) ? 1 : type; // (or from specii_cars.bin)
}
// Spec II's course, by either half of its key: never locked, as GT Mode's calendar opens the disc's courses alone (func_0042EA80)
extern "C" int GT4_GAME_ABI gt4_specii_course(unsigned low, unsigned high)
{
    return (low == kSpecIICourseKey || high == kSpecIICourseKey) && hal::VspecOn() && hal::SpecIIOn() ? 1 : 0;
}
// Its still picture behind Arcade's page of courses, out of Spec II's archive of them
static const Bytes& CourseStill()
{
    static const Bytes still = [] {
        Bytes out;
        if (!hal::VspecOn() || !hal::SpecIIOn())
            return out;
        const Bytes theirs = hal::SpecIIFile("mpeg/main/course.ipic");
        const hal::Stills stills(theirs.size() > 0x1000 ? theirs.data() : nullptr);
        const auto at = stills.Find(kSpecIICourse);
        if (at && at->first <= theirs.size() && at->second <= theirs.size() - at->first)
            out.assign(theirs.begin() + at->first, theirs.begin() + at->first + at->second);
        Log("Spec II image: %s's picture for Arcade's page of courses: %s", kSpecIICourse, out.empty() ? "not there" : "in");
        return out;
    }();
    return still;
}
// The game's archive of stills (func_001FD528): the size it has with that picture in it, 0 to leave it as it is; and it made
extern "C" unsigned GT4_GAME_ABI gt4_course_still_room(const void* archive)
{
    const Bytes& still = CourseStill();
    const hal::Stills stills(still.empty() ? nullptr : static_cast<const uint8_t*>(archive));
    return stills.Find("tsukuba") && !stills.Find(kSpecIICourse) ? stills.With(uint32_t(still.size())) : 0;
}
extern "C" void GT4_GAME_ABI gt4_course_still(void* to, const void* archive)
{
    const Bytes& still = CourseStill();
    hal::Stills(static_cast<const uint8_t*>(archive)).Add(static_cast<uint8_t*>(to), kSpecIICourse, still.data(), uint32_t(still.size()));
}
static const char* impl_gt4_vspec_car_name(const char* name);
extern "C" const char* GT4_GAME_ABI gt4_vspec_car_name(const char* name)
{
    return hal::GameString(impl_gt4_vspec_car_name(name));
}
static const char* impl_gt4_vspec_car_name(const char* name)
{
    if (!name || !*name || !hal::VspecFeature("car_names"))
        return name;
    static std::map<std::string, std::string> names; // (an entry never moves: the game may keep the text)
    std::lock_guard guard(g_lock);
    const auto [entry, isNew] = names.try_emplace(name);
    std::string& s = entry->second;
    if (!isNew)
        return s == entry->first ? name : s.c_str();
    for (const char* c = name; *c; c++)
    {
        const bool gap = s.empty() || s.back() == ' ';
        if (*c == ' ' && gap)
            continue;
        if (!gap && (*c == '`' || (*c == '(' && isalnum(uint8_t(s.back())))))
            s += ' ';
        s += *c;
    }
    const size_t maker = s.find(' ');
    if (maker != std::string::npos && !_strnicmp(s.c_str(), s.c_str() + maker + 1, maker))
    {
        const char next = s.size() > 2 * maker + 1 ? s[2 * maker + 1] : ' ';
        if (next == ' ') // "Subaru SUBARU 360", "Mazda Mazda 323F"
            s.erase(maker, maker + 1);
        else // "Mazda Mazda6", "Mazda Mazdaspeed 6"
            s.erase(0, maker + 1);
    }
    constexpr const char* kSlips[][2] = { { "2000 Ford Falcon XR8", "Ford Falcon XR8 `00" }, { "GT-R Vspec", "GT-R V-spec" }, { "Lupo1.4", "Lupo 1.4" }, { "Phase2", "Phase 2" },
        { "PT-Cruiser", "PT Cruiser" }, { "Talon Esi", "Talon ESi" }, { "2.0GT specB", "2.0GT spec.B" }, { "2.0GT sp.B", "2.0GT spec.B" } };
    for (const auto& slip : kSlips)
        if (const size_t at = s.find(slip[0]); at != std::string::npos)
            s.replace(at, strlen(slip[0]), slip[1]);
    return s == entry->first ? name : s.c_str();
}

// A table or name file has loaded from path: the size it takes with the edits (then gt4_vspec_table_copy), 0 to keep it
extern "C" int GT4_GAME_ABI gt4_vspec_table(const char* path, const void* data, int size)
{
    std::lock_guard guard(g_lock);
    const State& s = Get();
    const char* file = strrchr(path, '/');
    const char* dot = strrchr(path, '.');
    if (s.edits.empty() || !file || !dot || dot < file || size <= 0)
        return 0;
    const std::string table(file + 1, dot);
    if (s.newCars.empty() && !table.compare(0, 9, "VARIATION"))
        return 0;
    const bool perCar = !s.newCars.empty() && !strcmp(dot, ".dbt") &&
        std::any_of(std::begin(kPerCar), std::end(kPerCar), [&](const char* t) { return !table.compare(0, strlen(t), t); });
    if (!perCar && table.compare(0, 9, "VARIATION") && std::none_of(s.edits.begin(), s.edits.end(), [&](const Edit& e) { return e.table == table; }))
        return 0;
    const uint8_t* d = static_cast<const uint8_t*>(data);
    if (!strcmp(dot, ".idi"))
    {
        const auto names = s.names.find(table);
        Names had;
        if (names == s.names.end() || names->second.empty() || !ReadNames(d, size_t(size), had))
            return 0;
        // the names the game was given are the disc's and a mod's new cars': ours start from the disc's alone, so a mod's are kept
        Names all = names->second;
        for (const auto& n : had)
            all.emplace(n.first, n.second);
        if (all.size() == had.size())
            return 0;
        g_result = WriteNames(all, d);
        return int(g_result.size());
    }
    Table t;
    if (!table.compare(0, 9, "VARIATION") && !strcmp(dot, ".dbt"))
    {
        // a row a paint: the model, the paint's number in it, the model, the paint's name; +0x24 its color. The rest is the same
        // for all of a car's: from the car that the new one came from, whose rows CAR_VARIATION names
        Table cars;
        const Bytes c = hal::DiscVolumeFile((std::string(kDir) + "CAR_VARIATION_" + table.substr(9) + ".dbt").c_str());
        if (s.newCars.empty() || !ReadTable(d, size_t(size), t, true) || t.size < 0x28 || !ReadTable(c.data(), c.size(), cars))
            return 0;
        std::vector<std::pair<uint32_t, Bytes>> added;
        for (const auto& car : s.newCars)
            if (const HiddenCar* h = Hidden(s, car.first))
                if (const auto from = cars.rows.find(car.second); from != cars.rows.end())
                    if (const auto row = std::find_if(t.list.begin(), t.list.end(), [&](const auto& r) { return r.first == U32(from->second.data()); }); row != t.list.end())
                        for (const HiddenPaint& p : h->paints)
                        {
                            Bytes b = row->second;
                            const uint32_t model = TextNumber(h->model), number = p.number, name = TextNumber(p.name);
                            memcpy(&b[0], &model, 4), memcpy(&b[4], &number, 4), memcpy(&b[8], &model, 4), memcpy(&b[12], &name, 4);
                            memcpy(&b[0x24], &p.color, 4);
                            added.emplace_back(car.first, std::move(b));
                        }
        for (const Edit& e : s.edits)
        {
            if (e.table != table || e.rows.empty() || std::any_of(e.rows.begin(), e.rows.end(), [&](const Bytes& b) { return b.size() != t.size; }))
                continue;
            if (!e.append && std::any_of(t.list.begin(), t.list.end(), [&](const auto& r) { return r.first == e.key; }))
                continue;
            for (const Bytes& b : e.rows)
                added.emplace_back(e.key, b);
        }
        t.list.insert(t.list.end(), added.begin(), added.end());
        // the game searches by key, and a mod's new cars have keys among ours
        std::stable_sort(t.list.begin(), t.list.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        g_result = WriteTable(t);
        Log("vspec: %s: %u paints of hidden cars (%d to %u bytes)", table.c_str(), unsigned(added.size()), size, unsigned(g_result.size()));
        return int(g_result.size());
    }
    if (strcmp(dot, ".dbt") || !ReadTable(d, size_t(size), t))
    {
        Log("vspec: %s is not a table this can change", path);
        return 0;
    }
    unsigned done = 0, added = 0;
    for (const Edit& e : s.edits)
    {
        if (e.table != table)
            continue;
        if (!e.rows.empty())
        {
            if (!t.rows.count(e.key) && e.rows[0].size() == t.size)
                t.rows[e.key] = e.rows[0], done++, added++;
            continue;
        }
        uint32_t key = 0, from = 0;
        bool ok = KeyOf(s, table, e.name, key);
        if (ok && !e.from.empty())
        {
            ok = KeyOf(s, table, e.from, from) && t.rows.count(from) && !t.rows.count(key);
            if (ok)
                t.rows[key] = Bytes(t.rows[from]), added++;
        }
        const auto row = t.rows.find(key);
        ok = ok && row != t.rows.end() && std::all_of(e.sets.begin(), e.sets.end(), [&](const Set& x) { return x.offset + x.bytes <= t.size; });
        if (!ok)
        {
            Log("vspec: %s %s: no such row or field", table.c_str(), e.name.c_str());
            continue;
        }
        std::vector<Set>* disc = e.car && CarTable(table) ? &g_discCars[uint64_t(CarTable(table)) << 32 | key] : nullptr;
        if (disc)
            disc->clear();
        for (const Set& x : e.sets)
        {
            if (disc)
            {
                Set was{ x.offset, x.bytes, 0 };
                memcpy(&was.value, &row->second[x.offset], x.bytes);
                disc->push_back(was);
            }
            memcpy(&row->second[x.offset], &x.value, x.bytes);
        }
        done++;
    }
    for (const auto& car : s.newCars)
        if (const auto from = t.rows.find(car.second); perCar && from != t.rows.end() && !t.rows.count(car.first))
        {
            Bytes b = from->second;
            if (const HiddenCar* h = Hidden(s, car.first))
            {
                const uint32_t name = TextNumber(h->name);
                if (!table.compare(0, 9, "CAR_NAME_") && b.size() >= 12)
                    memcpy(&b[0], &name, 4), memcpy(&b[4], &name, 4), memcpy(&b[8], &name, 4);
                else if (!table.compare(0, 14, "CAR_VARIATION_")) // its own rows in VARIATION
                    memcpy(&b[0], &car.first, 4);
            }
            t.rows[car.first] = std::move(b), done++, added++;
        }
    if (!done)
        return 0;
    g_result = WriteTable(t);
    Log("vspec: %s: %u edits, %u of them new rows (%d to %u bytes)", table.c_str(), done, added, size, unsigned(g_result.size()));
    return int(g_result.size());
}
static const char* impl_gt4_vspec_menu(const char* what);
extern "C" const char* GT4_GAME_ABI gt4_vspec_menu(const char* what)
{
    return hal::GameString(impl_gt4_vspec_menu(what));
}
static const char* impl_gt4_vspec_menu(const char* what)
{
    static std::string text;
    if (!strcmp(what, "version"))
    {
        // (0.99.1 is the first release candidate of 1.0: the number stays below 1.0's, which is an update to it)
        constexpr std::string_view v = GT4PC_VERSION, rc = "0.99.";
        text = v.starts_with(rc) ? "ReGPU 1.0 RC" + std::string(v.substr(rc.size())) + " Z-tune" : "ReGPU " GT4PC_VERSION " Z-tune";
    }
    else if (!strncmp(what, "Dealer", 6))
        for (text = what + 6; char& c : text)
            c = char(tolower(uint8_t(c)));
    else
        text = "tuners"; // TunerCar, the Tuner Village
    return text.c_str();
}
// the text of a number past the disc's, its length before it (u16); null for the disc's own
extern "C" const char* GT4_GAME_ABI gt4_vspec_string(unsigned number)
{
    if (number < kTexts)
        return nullptr;
    std::lock_guard guard(g_lock);
    if (number - kTexts >= g_texts.size())
        return nullptr;
    const std::string& s = g_texts[number - kTexts];
    return hal::GameBytes(s.data(), s.size()); // (its length first: it has 0s in it)
}
extern "C" void GT4_GAME_ABI gt4_vspec_table_copy(void* to)
{
    std::lock_guard guard(g_lock);
    memcpy(to, g_result.data(), g_result.size());
    Bytes().swap(g_result);
}

// A row as the game has just copied it from its table: the disc's own numbers go back in. For a replay from before the car
// changes (a licence's or the title's demo too): it re-runs the race from the controls, so it needs the cars it was driven with.
extern "C" void GT4_GAME_ABI gt4_vspec_disc_car_row(unsigned table, unsigned key, void* row)
{
    std::lock_guard guard(g_lock);
    if (const auto r = g_discCars.find(uint64_t(table) << 32 | key); r != g_discCars.end())
        for (const Set& x : r->second)
            memcpy(static_cast<char*>(row) + x.offset, &x.value, x.bytes);
}
uint32_t hal::VspecCarChanges()
{
    std::lock_guard guard(g_lock);
    static const uint32_t made = [] {
        uint32_t h = 2166136261u, n = 0;
        const auto add = [&](const void* p, size_t size) {
            for (size_t i = 0; i < size; i++)
                h = (h ^ static_cast<const uint8_t*>(p)[i]) * 16777619u;
        };
        for (const Edit& e : Get().edits)
        {
            if (!e.car)
                continue;
            n++;
            add(e.table.c_str(), e.table.size() + 1), add(e.name.c_str(), e.name.size() + 1);
            for (const Set& x : e.sets)
                add(&x.offset, 4), add(&x.bytes, 4), add(&x.value, 4);
        }
        return n ? h | 1 : 0;
    }();
    return made;
}
// whether races use the car changes at all
extern "C" int GT4_GAME_ABI gt4_vspec_cars(void)
{
    std::lock_guard guard(g_lock);
    const State& s = Get();
    return std::any_of(s.edits.begin(), s.edits.end(), [](const Edit& e) { return e.car; });
}

// CARS/ and RACES/ hold a file per row, named by its 64-bit id: a new row reads the file of the row it came from
extern "C" unsigned GT4_GAME_ABI gt4_vspec_file_key(unsigned table, unsigned key)
{
    if (key < 0x40000000 || key == 0xFFFFFFFF)
        return key;
    std::lock_guard guard(g_lock);
    const State& s = Get();
    const auto c = s.fileCopies.find(uint64_t(table) << 32 | key);
    return c == s.fileCopies.end() ? key : c->second;
}

// The parts that Vspec's shops sell for a car (GENERIC_CAR's key) beside the disc's own: the i-th one's table, row and
// stage, in order of the tables and stages; 0 past the last. Turbo kits and superchargers are vspec_super.h's. The bigger
// displacement, which GT4 has for the Skyline GT-Rs, some Civics and a few minis, is one row for them all: here for every car
// but the rotaries (and the game's side leaves out those whose engine cannot be tuned).
extern "C" int GT4_GAME_ABI gt4_vspec_part(unsigned car, int i, unsigned* table, unsigned* row, unsigned* stage)
{
    if (!hal::VspecOn())
        return 0;
    std::lock_guard guard(g_lock);
    struct Part
    {
        uint32_t table, row, stage;
    };
    static const std::map<uint32_t, std::vector<Part>> sold = [] {
        std::map<uint32_t, std::vector<Part>> m;
        const State& s = Get();
        const auto cars = s.names.find("GENERIC_CAR");
        if (cars == s.names.end())
            return m;
        std::map<std::string, Names> disc;
        const auto add = [&](const char* table, uint32_t number, const std::string& part, const char* car, uint32_t stage) {
            uint32_t row = 0;
            const auto ours = s.names.find(table);
            if (ours == s.names.end() && !disc.count(table)) // a table we do not edit
            {
                const Bytes d = hal::DiscVolumeFile((kDir + std::string(table) + ".idi").c_str());
                ReadNames(d.data(), d.size(), disc[table]);
            }
            const Names& t = ours == s.names.end() ? disc[table] : ours->second;
            if (const auto r = t.find(part); r != t.end())
                row = r->second;
            const auto c = cars->second.find(car);
            if (row && c != cars->second.end())
                m[c->second].push_back({ number, row, stage });
        };
        for (const TurboKit& t : kTurboKits)
            for (uint32_t stage = 1; stage <= 3 && hal::VspecFeature("turbo_kits"); stage++)
                add("TURBINEKIT", 14, std::string("tk_") + t.car + "_" + char('a' + stage), t.car, stage);
        for (const auto& [label, key] : cars->second)
        {
            const bool rotary = std::any_of(std::begin(kEngines), std::end(kEngines), [&](const CarEngine& e) {
                return (!strncmp(e.code, "13B", 3) || !strncmp(e.code, "08", 2) || !strncmp(e.code, "20B", 3) || !strncmp(e.code, "R26B", 4)) && Among(e.cars, label.c_str());
            });
            if (!rotary && hal::VspecFeature("displacement"))
                add("DISPLACEMENT", 17, "ds_civic_r_97_b", label.c_str(), 1);
        }
        for (const Supercharger& c : kSuperchargers)
            if (hal::VspecFeature("superchargers"))
                add("SUPERCHARGER", 28, std::string("sc_") + c.car + "_b", c.car, 1);
        // dirt and snow tyres for the road cars GT4 sells none for, and nitrous for its four newest: the NSX's, so that a
        // save with them loads without Vspec too
        for (const char* car : kDirtTyres)
            for (const auto& [end, stage] : { std::pair("_l", 11u), std::pair("_m", 12u) })
                if (hal::VspecFeature("missing_parts"))
                    add("FRONTTIRE", 25, std::string("ft_nsx_01") + end, car, stage), add("REARTIRE", 26, std::string("rt_nsx_01") + end, car, stage);
        for (const NaTune& n : kNaTunes)
            if (hal::VspecFeature("engine_stage3"))
                add("NATUNE", 13, std::string("nt_") + n.car + "_d", n.car, 3);
        for (const CloseGear& g : kNewCloseGears)
            if (hal::VspecFeature("gearboxes"))
                add("GEAR", 11, std::string("ge_") + g.car + "_b", g.car, 1);
        for (const CloseGear& g : kCloseGears)
            if (hal::VspecFeature("gearboxes"))
                add("GEAR", 11, std::string("ge_") + g.car + "_c", g.car, 2);
        for (const char* car : kNitrous)
            if (hal::VspecFeature("missing_parts"))
                add("NOS", 27, "no_nsx_01_b", car, 1);
        for (const char* car : kAwdSwaps)
            if (hal::VspecFeature("awd"))
                add("DRIVETRAIN", 10, std::string("dt_") + car + "_b", car, 1);
        // Spec II's, from the user's image (SpecIIParts): those ours have not listed already
        for (const auto& [name, row] : SpecIIParts())
        {
            static const struct { const char* table; uint32_t number; } kNumbers[] = { { "TURBINEKIT", 14 }, { "DRIVETRAIN", 10 }, { "SUPERCHARGER", 28 } };
            const std::string car = name.substr(3, name.size() - 5);
            const uint32_t stage = uint32_t(name.back() - 'a');
            for (const auto& k : kNumbers)
                if (row.first == k.table)
                {
                    const auto c = cars->second.find(car);
                    const auto t = s.names.find(k.table);
                    const auto r = t == s.names.end() ? Names::const_iterator() : t->second.find(name);
                    if (c == cars->second.end() || t == s.names.end() || r == t->second.end())
                        continue;
                    auto& list = m[c->second];
                    if (std::none_of(list.begin(), list.end(), [&](const Part& p) { return p.table == k.number && p.row == r->second; }))
                        list.push_back({ k.number, r->second, stage });
                }
        }
        for (const PartTwin& t : kPartTwins) {
            if (!hal::VspecFeature("missing_parts"))
                break;
            static const struct { const char* code; const char* table; unsigned number; unsigned stages; } kTables[] = {
                { "lw", "LIGHTWEIGHT", 8, 3 }, { "pp", "PORTPOLISH", 15, 1 }, { "eb", "ENGINEBALANCE", 16, 1 },
                { "co", "COMPUTER", 18, 1 },   { "cl", "CLUTCH", 21, 3 },     { "fw", "FLYWHEEL", 22, 3 },
                { "ls", "LSD", 24, 3 },        { "ps", "PROPELLERSHAFT", 23, 1 }, { "br", "BRAKE", 1, 1 }, { "ge", "GEAR", 11, 2 },
            };
            for (const auto& k : kTables)
                if (strstr(t.parts, k.code))
                    for (unsigned stage = 1; stage <= k.stages; stage++)
                        add(k.table, k.number, std::string(k.code) + "_" + t.twin + "_" + char('a' + stage), t.car, stage);
        }
        // the sports and racing intercoolers: for every car, the game's side picks those that can be boosted and have none
        for (const auto& [label, key] : cars->second)
            add("INTERCOOLER", 19, "ic_s4_03_b", label.c_str(), 1), add("INTERCOOLER", 19, "ic_s4_03_c", label.c_str(), 2);
        size_t parts = 0;
        for (const auto& [car, list] : m)
            parts += list.size();
        Log("vspec: %zu more parts to sell, for %zu cars", parts, m.size());
        return m;
    }();
    const auto at = sold.find(car);
    if (at == sold.end() || i < 0 || size_t(i) >= at->second.size())
        return 0;
    const Part& p = at->second[i];
    *table = p.table, *row = p.row, *stage = p.stage;
    return 1;
}

// A tyre row's key for another grade of the same car's tyres. table is 25 (front) or 26 (rear); the rows are named after
// the car and the grade: ft_civic_r_98_a is N1, then b N2, c N3, d to f S1 to S3, g to k the racing tyres, l dirt, m snow.
// 0 when the car has no such grade, or when from is not 0 and not the grade of key.
extern "C" unsigned GT4_GAME_ABI gt4_vspec_tyre(unsigned table, unsigned key, char from, char to)
{
    if (table != 25 && table != 26)
        return 0;
    struct Tyres
    {
        Names names;
        std::map<uint32_t, std::string> keys;
    };
    static const std::array<Tyres, 2> tyres = [] {
        std::array<Tyres, 2> t;
        for (int i = 0; i < 2; i++)
        {
            const Bytes d = hal::DiscVolumeFile((std::string(kDir) + (i ? "REARTIRE.idi" : "FRONTTIRE.idi")).c_str());
            if (!ReadNames(d.data(), d.size(), t[i].names))
                Log("vspec: no names for the tyres");
            for (const auto& n : t[i].names)
                t[i].keys.emplace(n.second, n.first);
        }
        return t;
    }();
    const Tyres& t = tyres[table - 25];
    const auto own = t.keys.find(key);
    if (own == t.keys.end() || own->second.size() < 2 || own->second[own->second.size() - 2] != '_' || (from && own->second.back() != from))
        return 0;
    std::string name = own->second;
    name.back() = to;
    const auto other = t.names.find(name);
    return other == t.names.end() ? 0 : other->second;
}
