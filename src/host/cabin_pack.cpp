// cabins.pak (cabin_pack.h). Little-endian, as tools/cabin_pack.py writes it:
//   "GT4CABIN", u32 version (1), the index's size packed and unpacked, 0; the index; the blocks, one after another
//   the index: u32 blocks, u32 files; a block: u64 place, u32 size packed, u32 size, u8 way (1 LZMA), u8 made (below), u8 columns, 0
//   a file: u16 its name's length, u32 runs, the name (UTF-8, /); a run: u32 block, u32 from, u32 bytes
#include "cabin_pack.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>

#include "LzmaDec.h"
#include "log.h"

namespace cabinpack
{
namespace
{
struct Block { uint64_t at; uint32_t packed, size; uint8_t way, made, columns; };
struct Run { uint32_t block, from, bytes; };
struct Pack
{
    std::filesystem::path path;
    uint64_t body = 0;
    std::vector<Block> blocks;
    std::map<std::string, std::vector<Run>> files;
};
constexpr uint32_t kMost = 256u << 20; // (no block or file of ours is near it)

bool Unpack(const std::vector<uint8_t>& in, std::vector<uint8_t>& out)
{
    static ISzAlloc alloc = { [](ISzAllocPtr, size_t n) { return malloc(n); }, [](ISzAllocPtr, void* p) { free(p); } };
    constexpr Byte props[5] = { 3, 0, 0, 0x40, 0 }; // lc 3, lp 0, pb 0; 4 MB behind
    SizeT size = out.size(), from = in.size();
    ELzmaStatus status;
    return LzmaDecode(out.data(), &size, in.data(), &from, props, 5, LZMA_FINISH_ANY, &status, &alloc) == SZ_OK && size == out.size();
}

// The bytes as they were: 32-bit words had theirs sorted (all the first ones, all the second ones ..), and each was what it adds
// to the one before in its column (made 1), or in the row of all, its sign in the lowest bit (made 2)
bool Unmake(const Block& b, std::vector<uint8_t>& d)
{
    if (!b.made)
        return true;
    const size_t n = d.size() / 4, columns = b.made == 1 ? b.columns : 1;
    if (d.size() % 4 || !columns || n % columns || b.made > 2)
        return false;
    std::vector<uint8_t> o(d.size());
    const size_t rows = n / columns;
    for (size_t c = 0, i = 0; c < columns; c++)
    {
        uint32_t sum = 0;
        for (size_t r = 0; r < rows; r++, i++)
        {
            const uint32_t w = d[i] | uint32_t(d[n + i]) << 8 | uint32_t(d[2 * n + i]) << 16 | uint32_t(d[3 * n + i]) << 24;
            sum += b.made == 1 ? w : (w >> 1) ^ (0u - (w & 1));
            memcpy(&o[(r * columns + c) * 4], &sum, 4);
        }
    }
    d = std::move(o);
    return true;
}

const std::filesystem::path& Cabins()
{
    static const std::filesystem::path path = [] {
        wchar_t exe[MAX_PATH * 4] = {};
        GetModuleFileNameW(nullptr, exe, DWORD(std::size(exe)) - 1);
        return std::filesystem::path(exe).parent_path() / L"cabins.pak";
    }();
    return path;
}

const Pack& Opened(const std::filesystem::path& path)
{
    static std::mutex lock;
    static std::map<std::filesystem::path, Pack> packs;
    std::lock_guard hold(lock);
    if (const auto it = packs.find(path); it != packs.end())
        return it->second;
    return packs[path] = [&] {
        Pack p;
        const std::string called = path.filename().string();
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in)
            return p;
        const uint64_t whole = uint64_t(in.tellg());
        char magic[8];
        uint32_t h[4];
        in.seekg(0);
        if (!in.read(magic, 8) || memcmp(magic, "GT4CABIN", 8) || !in.read(reinterpret_cast<char*>(h), 16) || h[0] != 1 || h[1] > kMost || h[2] > kMost || h[1] + 24ull > whole)
        {
            Log("%s: not a file this version can read", called.c_str());
            return p;
        }
        std::vector<uint8_t> small(h[1]), d(h[2]);
        size_t at = 0;
        bool ok = bool(in.read(reinterpret_cast<char*>(small.data()), std::streamsize(small.size()))) && Unpack(small, d);
        const auto take = [&](auto& v) { ok = ok && d.size() - at >= sizeof v; if (ok) memcpy(&v, &d[at], sizeof v), at += sizeof v; };
        uint32_t blocks = 0, files = 0;
        take(blocks), take(files);
        const uint64_t body = 24ull + h[1];
        for (uint32_t i = 0; ok && i < blocks; i++)
        {
            Block b{};
            uint8_t none;
            take(b.at), take(b.packed), take(b.size), take(b.way), take(b.made), take(b.columns), take(none);
            ok = ok && b.way <= 1 && b.size <= kMost && b.packed <= kMost && b.at <= whole && body + b.at + b.packed <= whole && (b.way || b.packed == b.size);
            p.blocks.push_back(b);
        }
        for (uint32_t i = 0; ok && i < files; i++)
        {
            uint16_t length = 0;
            uint32_t runs = 0;
            take(length), take(runs);
            if (!(ok = ok && d.size() - at >= length))
                break;
            std::vector<Run>& f = p.files[std::string(reinterpret_cast<const char*>(&d[at]), length)];
            at += length;
            for (uint64_t r = 0, sum = 0; ok && r < runs; r++)
            {
                Run q{};
                take(q.block), take(q.from), take(q.bytes);
                ok = ok && q.block < blocks && uint64_t(q.from) + q.bytes <= p.blocks[q.block].size && (sum += q.bytes) <= kMost;
                f.push_back(q);
            }
        }
        if (!ok)
        {
            Log("%s: it is damaged", called.c_str());
            return Pack{};
        }
        p.path = path, p.body = body;
        Log("%s: %zu files, %llu MB", called.c_str(), p.files.size(), whole >> 20);
        return p;
    }();
}
}

std::vector<std::string> Names(const std::string& folder) { return Names(Cabins(), folder); }
std::vector<uint8_t> Read(const std::string& name) { return Read(Cabins(), name); }

std::vector<std::string> Names(const std::filesystem::path& pack, const std::string& folder)
{
    std::vector<std::string> out;
    for (const auto& [name, runs] : Opened(pack).files)
        if (const size_t at = name.rfind('/'); folder == (at == std::string::npos ? "" : name.substr(0, at)))
            out.push_back(name);
    return out;
}

std::vector<uint8_t> Read(const std::filesystem::path& pack, const std::string& name)
{
    // (the blocks last read: the .ini files, all in one, are asked for one after another)
    static std::mutex lock;
    static uint32_t kept = ~0u;
    static const Pack* keptOf = nullptr;
    static std::vector<uint8_t> keptBytes;
    const Pack& p = Opened(pack);
    const auto f = p.files.find(name);
    if (f == p.files.end())
        return {};
    std::map<uint32_t, std::vector<uint8_t>> open;
    std::vector<uint8_t> out;
    std::ifstream in;
    std::lock_guard hold(lock);
    for (const Run& r : f->second)
    {
        const std::vector<uint8_t>* d = r.block == kept && keptOf == &p ? &keptBytes : nullptr;
        if (const auto o = open.find(r.block); !d && o != open.end())
            d = &o->second;
        if (!d)
        {
            const Block& b = p.blocks[r.block];
            std::vector<uint8_t> small(b.packed), whole;
            if (!in.is_open())
                in.open(p.path, std::ios::binary);
            in.seekg(std::streamoff(p.body + b.at));
            bool ok = bool(in.read(reinterpret_cast<char*>(small.data()), std::streamsize(small.size())));
            if (b.way)
                whole.resize(b.size), ok = ok && Unpack(small, whole) && Unmake(b, whole);
            else
                whole = std::move(small);
            if (!ok)
            {
                Log("%s: %s could not be read", pack.filename().string().c_str(), name.c_str());
                return {};
            }
            d = &(open[r.block] = std::move(whole));
        }
        out.insert(out.end(), d->begin() + r.from, d->begin() + r.from + r.bytes);
    }
    if (f->second.size() == 1 && (f->second[0].block != kept || keptOf != &p) && p.blocks[f->second[0].block].way)
        kept = f->second[0].block, keptOf = &p, keptBytes = std::move(open[kept]);
    return out;
}
}
