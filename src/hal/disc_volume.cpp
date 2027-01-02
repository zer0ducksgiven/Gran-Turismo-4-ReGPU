// GT4.VOL: a RoFS volume (the Gran Turismo Modding Hub's "PS2 GT4 Volume"; the launcher's DiscSound.cs
// reads it too). Its table of contents is at page 0x2159, 0x800 bytes a page:
//   +0x00 ~"RoFS"; +0x0C pages before the files; +0x12 contents pages;
//   +0x40 where each contents page starts, XOR (i + 1) * 0x14AC327A
// A contents page is raw deflate, then every byte XOR 0x55. Those with a 0 first hold
//   { parent folder, big endian; name, with zeros to a multiple of 4 }, then 0 { folder } or 1 { page, time, size }
//   or 2 { page, time, size, unpacked size }: a packed file, "C5 EE F7 FF", minus its unpacked size, raw deflate
#include "hal/challenge.h"
#include "hal/disc_volume.h"
#include "hal/engine_bank.h"
#include "hal/garage_snap.h"
#include "hal/mod_events.h"
#include "hal/mod_script.h"
#include "hal/option_tiles.h"
#include "hal/pause_menu.h"
#include "hal/rygar/volume.h"
#include "hal/script_patch.h"
#include "hal/vspec.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>

#include <zlib.h>

#include "hal/coop.h"
#include "hal/map_icon.h"
#include "hal/game_abi.h"
#include "hal/iop.h"
#include "hal/mod_cars.h"
#include "hal/mod_courses.h"
#include "hal/texpack.h"
#include "host/log.h"

namespace
{
constexpr uint32_t kMagic = 0xACB990AD, kKey = 0x14AC327A, kPage = 0x800, kContents = 0x2159;

struct Volume
{
    uint64_t at = 0, files = 0; // the volume's start, and its first file page, in the image
    std::vector<std::vector<uint8_t>> pages; // contents pages, unpacked
    std::vector<std::pair<uint32_t, uint32_t>> slots; // each one's packed bytes in the volume: from, to
};

uint32_t U32(const uint8_t* p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

std::vector<uint8_t> Inflate(const std::vector<uint8_t>& packed, size_t most = 1 << 20)
{
    std::vector<uint8_t> out;
    z_stream z{};
    if (inflateInit2(&z, -15) != Z_OK)
        return out;
    z.next_in = const_cast<Bytef*>(packed.data());
    z.avail_in = uInt(packed.size());
    uint8_t part[4096];
    int rc;
    do
    {
        z.next_out = part, z.avail_out = sizeof part;
        rc = inflate(&z, Z_NO_FLUSH);
        out.insert(out.end(), part, part + (sizeof part - z.avail_out));
    } while (rc == Z_OK && out.size() < most);
    inflateEnd(&z);
    if (rc != Z_STREAM_END && rc != Z_BUF_ERROR && rc != Z_OK) // the pages stop without deflate's end mark
        out.clear();
    return out;
}

using Reader = bool (*)(uint64_t offset, void* out, uint32_t bytes);
std::optional<Volume> ReadVolume(Reader read, uint64_t vol);
std::optional<Volume> Open()
{
    uint64_t vol = 0, size = 0;
    if (!hal::DiscLocate("GT4.VOL", kContents * (kPage / 2048), 0, vol, size))
        return std::nullopt;
    return ReadVolume([](uint64_t at, void* out, uint32_t bytes) { return hal::DiscRead(at, out, bytes); }, vol);
}
// a volume's contents, its table at vol (in the image read)
std::optional<Volume> ReadVolume(Reader read, uint64_t vol)
{
    uint8_t head[0x40];
    if (!read(vol, head, sizeof head) || U32(head) != kMagic)
        return std::nullopt;
    Volume v;
    v.at = vol;
    v.files = vol + uint64_t(U32(head + 0x0C)) * kPage;
    const uint32_t count = U32(head + 0x10) >> 16;
    std::vector<uint8_t> table((count + 1) * 4);
    if (!read(vol + 0x40, table.data(), uint32_t(table.size())))
        return std::nullopt;
    const auto start = [&](uint32_t i) { return U32(&table[i * 4]) ^ (i + 1) * kKey; };
    for (uint32_t i = 0; i < count; i++)
    {
        const uint32_t from = start(i), to = start(i + 1);
        if (to <= from || to - from > 0x10000)
            return std::nullopt;
        std::vector<uint8_t> packed(to - from);
        if (!read(vol + from, packed.data(), uint32_t(packed.size())))
            return std::nullopt;
        std::vector<uint8_t> page = Inflate(packed);
        for (uint8_t& b : page)
            b ^= 0x55;
        if (page.size() > 16 && !page[0] && !page[1])
            v.pages.push_back(std::move(page)), v.slots.emplace_back(from, to);
    }
    return v;
}
}

namespace
{
std::mutex g_volumeLock; // the volume below
std::optional<Volume> g_volume;

Volume* TheVolume() // under g_volumeLock
{
    if (!g_volume)
        g_volume = Open();
    return g_volume ? &*g_volume : nullptr;
}

// A file's entry { 1 or 2, page, time, size... } in its contents page (*page = which), or null.
uint8_t* FindNode(Volume& volume, const char* path, size_t* page = nullptr)
{
    uint32_t parent = 1; // the root folder
    for (const char* name = path; *name;)
    {
        const char* end = strchr(name, '/');
        const size_t length = end ? size_t(end - name) : strlen(name);
        std::string key{ char(parent >> 24), char(parent >> 16), char(parent >> 8), char(parent) };
        key.append(name, length).resize((4 + length + 3) & ~size_t(3));
        uint8_t* node = nullptr;
        for (size_t i = 0; i < volume.pages.size() && !node; i++)
        {
            std::vector<uint8_t>& p = volume.pages[i];
            // (entries start 4-aligned: four bytes at a time. Byte by byte a file took 0.6 ms to find, and the used
            // car lots' hundred lists 64 as they first opened.)
            uint32_t first;
            memcpy(&first, key.data(), 4);
            for (size_t at = 0; at + key.size() <= p.size() && !node; at += 4)
            {
                uint32_t here;
                memcpy(&here, &p[at], 4);
                if (here != first || memcmp(&p[at], key.data(), key.size()))
                    continue;
                const size_t off = at + key.size();
                if (off + (end ? 5 : 13) <= p.size() && (end || p[off] != 2 || off + 17 <= p.size()))
                {
                    node = &p[off];
                    if (page)
                        *page = i;
                }
            }
        }
        if (!node || (end ? node[0] != 0 : node[0] != 1 && node[0] != 2))
            return nullptr;
        if (!end)
            return node;
        parent = U32(node + 1);
        name = end + 1;
    }
    return nullptr;
}
}

namespace
{
std::string Lower(std::string s)
{
    for (char& c : s)
        c = char(tolower((unsigned char)c));
    return s;
}

// Every file's path. A contents page ends with its entries' places, the first one last: { key at, key length,
// node at, node length }, u16 each; their count * 2 is at +2. The key is the parent folder, big endian, and the name.
std::vector<std::string> AllPaths(const Volume& volume)
{
    std::map<uint32_t, std::pair<uint32_t, std::string>> folders;
    std::vector<std::pair<uint32_t, std::string>> files;
    for (const std::vector<uint8_t>& p : volume.pages)
    {
        const auto u16 = [&](size_t at) { return size_t(p[at] | p[at + 1] << 8); };
        const size_t count = u16(2) / 2;
        for (size_t i = 0; i < count && (i + 1) * 8 <= p.size(); i++)
        {
            const size_t at = p.size() - (i + 1) * 8, key = u16(at), length = u16(at + 2), node = u16(at + 4);
            if (length <= 4 || key + length > p.size() || node + 5 > p.size())
                continue;
            const uint32_t parent = uint32_t(p[key]) << 24 | p[key + 1] << 16 | p[key + 2] << 8 | p[key + 3];
            std::string name(p.begin() + key + 4, p.begin() + key + length);
            if (p[node] == 0)
                folders[U32(&p[node + 1])] = { parent, std::move(name) };
            else if (p[node] == 1 || p[node] == 2)
                files.emplace_back(parent, std::move(name));
        }
    }
    std::vector<std::string> out;
    for (auto& [parent, name] : files)
    {
        std::string path = name;
        uint32_t id = parent;
        for (int depth = 0; id != 1 && depth < 16; depth++)
        {
            const auto f = folders.find(id);
            if (f == folders.end())
                break;
            path = f->second.second + "/" + path, id = f->second.first;
        }
        if (id == 1)
            out.push_back(std::move(path));
    }
    std::sort(out.begin(), out.end());
    return out;
}
}

std::vector<std::string> hal::DiscVolumeList()
{
    std::lock_guard guard(g_volumeLock);
    const Volume* volume = TheVolume();
    return volume ? AllPaths(*volume) : std::vector<std::string>{};
}

int hal::DiscVolumeCopyOut(const std::string& wanted, const std::filesystem::path& outDir)
{
    std::string want = Lower(wanted);
    std::replace(want.begin(), want.end(), '\\', '/');
    while (!want.empty() && want.back() == '/')
        want.pop_back();
    int made = 0;
    for (const std::string& path : DiscVolumeList())
    {
        const std::string lower = Lower(path);
        if (lower != want && !(lower.size() > want.size() && lower.compare(0, want.size(), want) == 0 && lower[want.size()] == '/'))
            continue;
        uint64_t at = 0;
        uint32_t size = 0;
        bool packed = false;
        {
            std::lock_guard guard(g_volumeLock);
            const uint8_t* node = FindNode(*g_volume, path.c_str());
            if (!node)
                return -1;
            at = g_volume->files + uint64_t(U32(node + 1)) * kPage, size = U32(node + 9), packed = node[0] == 2;
        }
        const std::filesystem::path file = outDir / std::filesystem::path(path);
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(), ec);
        const HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
        {
            Log("disc: %s cannot be written (error %lu)", path.c_str(), GetLastError());
            return -1;
        }
        bool good = true;
        DWORD put = 0;
        if (packed) // "C5 EE F7 FF", minus the unpacked size, raw deflate
        {
            std::vector<uint8_t> in(size);
            good = size >= 8 && DiscRead(at, in.data(), size);
            std::vector<uint8_t> out(good ? 0u - U32(&in[4]) : 0);
            z_stream z{};
            if (good && !out.empty())
            {
                good = inflateInit2(&z, -15) == Z_OK;
                z.next_in = in.data() + 8, z.avail_in = uInt(in.size() - 8);
                z.next_out = out.data(), z.avail_out = uInt(out.size());
                good = good && inflate(&z, Z_FINISH) == Z_STREAM_END && z.avail_out == 0;
                inflateEnd(&z);
            }
            good = good && WriteFile(h, out.data(), DWORD(out.size()), &put, nullptr) && put == out.size();
        }
        else
        {
            std::vector<uint8_t> part(std::min<uint32_t>(size, 4u << 20));
            for (uint32_t done = 0; good && done < size;)
            {
                const uint32_t n = std::min<uint32_t>(size - done, uint32_t(part.size()));
                good = DiscRead(at + done, part.data(), n) && WriteFile(h, part.data(), n, &put, nullptr) && put == n;
                done += n;
            }
        }
        CloseHandle(h);
        if (!good)
        {
            Log("disc: %s could not be copied out", path.c_str());
            return -1;
        }
        made++;
    }
    return made;
}

extern "C" int GT4_GAME_ABI gt4_mod_file(const char* path, unsigned* page, unsigned* size); // below

bool hal::DiscVolumeWhere(const char* path, uint64_t& at, uint32_t& bytes)
{
    std::lock_guard guard(g_volumeLock);
    Volume* volume = TheVolume();
    unsigned page = 0, size = 0;
    if (volume && gt4_mod_file(path, &page, &size)) // a mod's, as the game finds it
    {
        at = volume->files + uint64_t(page) * kPage, bytes = size;
        return true;
    }
    const uint8_t* node = volume ? FindNode(*volume, path) : nullptr;
    if (!node)
        return false;
    at = volume->files + uint64_t(U32(node + 1)) * kPage, bytes = U32(node + 9);
    return true;
}

std::vector<uint8_t> hal::DiscVolumeFile(const char* path)
{
    uint64_t at = 0;
    uint32_t size = 0;
    if (!DiscVolumeWhere(path, at, size))
        return {};
    std::vector<uint8_t> d(size <= 16u << 20 ? size : 0);
    if (d.empty() || !hal::DiscRead(at, d.data(), size))
        return {};
    // a packed file comes out unpacked: C5 EE F7 FF, the size it unpacks to as a negative number, raw deflate
    if (d.size() > 8 && U32(d.data()) == 0xFFF7EEC5)
        return Inflate({ d.begin() + 8, d.end() }, size_t(0 - U32(&d[4])));
    return d;
}

// ---- mods: files of your own in place of the volume's (the mods folder, as the volume's own paths, each mod in a
// folder of its own or not: mods/My mod/projects/slide/slide.adc). Each one's bytes go past the end of the disc image, where nothing reads but
// this, and its entry in the contents is changed to point there with its own size; the contents pages that
// changed are packed again into the room the old ones had. The game then finds and reads the files itself.
namespace
{
struct Made // a file made when it is first read
{
    std::function<std::vector<uint8_t>()> make;
    std::vector<uint8_t> bytes;
    std::once_flag once;
};
struct Patch
{
    uint64_t at;
    std::vector<uint8_t> bytes; // these, or
    HANDLE file = nullptr; // the file's own, read when asked for (big files stay on disk)
    uint64_t size = 0;
    uint64_t from = 0; // where in that file (the Spec II image's files)
    std::shared_ptr<Made> made; // or this
};
std::vector<Patch> g_patches; // set before the game reads, then only read
std::filesystem::path g_modsDir;
std::vector<std::pair<std::string, std::vector<uint8_t>>> g_made; // the port's own, before the user's mods

void Overlay(uint64_t offset, void* out, size_t size)
{
    for (const Patch& p : g_patches)
    {
        const uint64_t from = std::max(offset, p.at), to = std::min(offset + size, p.at + p.size);
        if (from >= to)
            continue;
        uint8_t* dst = static_cast<uint8_t*>(out) + (from - offset);
        if (p.made)
        {
            std::call_once(p.made->once, [&] { p.made->bytes = p.made->make(), p.made->bytes.resize(size_t(p.size)); });
            memcpy(dst, p.made->bytes.data() + (from - p.at), size_t(to - from));
            continue;
        }
        if (!p.file)
        {
            memcpy(dst, p.bytes.data() + (from - p.at), size_t(to - from));
            continue;
        }
        OVERLAPPED at = {}; // an offset of its own with every read: any thread may read
        const uint64_t in = p.from + (from - p.at);
        at.Offset = DWORD(in), at.OffsetHigh = DWORD(in >> 32);
        DWORD got = 0;
        if (!ReadFile(p.file, dst, DWORD(to - from), &got, &at) || got != to - from)
            Log("mods: reading a mod file failed (%lu of %llu bytes)", got, (unsigned long long)(to - from));
    }
}

std::vector<uint8_t> Deflate(const std::vector<uint8_t>& plain)
{
    std::vector<uint8_t> out(compressBound(uLong(plain.size())) + 64);
    z_stream z{};
    if (deflateInit2(&z, Z_BEST_COMPRESSION, Z_DEFLATED, -15, 9, Z_DEFAULT_STRATEGY) != Z_OK)
        return {};
    z.next_in = const_cast<Bytef*>(plain.data()), z.avail_in = uInt(plain.size());
    z.next_out = out.data(), z.avail_out = uInt(out.size());
    const int rc = deflate(&z, Z_FINISH);
    out.resize(z.total_out);
    deflateEnd(&z);
    return rc == Z_STREAM_END ? out : std::vector<uint8_t>{};
}
}

std::vector<uint8_t> hal::DiscVolumeUnpacked(const char* path)
{
    std::vector<uint8_t> d = DiscVolumeFile(path);
    static const uint8_t kPacked[4] = { 0xC5, 0xEE, 0xF7, 0xFF };
    return d.size() >= 8 && !memcmp(d.data(), kPacked, 4) ? Inflate({ d.begin() + 8, d.end() }) : d;
}

void hal::DiscModsMade(const char* path, std::vector<uint8_t> bytes) { g_made.emplace_back(path, std::move(bytes)); }

void hal::DiscModsFolder(const std::filesystem::path& dir) { g_modsDir = dir; }
const std::filesystem::path& hal::DiscModsFolder() { return g_modsDir; }

namespace
{
// Files the game asks for that are made here, or are a mod's and not on the disc at all: where each one is, in the
// volume's pages. The game's own lookup asks here first (gt4_mod_file), so the disc's contents need no room for them.
struct Place
{
    uint32_t page, size;
};
std::map<std::string, Place> g_added; // by path in lower case; set before the game reads, then only read
uint32_t g_nextPage = 0;              // the first page past the image, and past what was put there

void AddFile(const Volume& volume, const std::string& path, Patch p)
{
    p.at = volume.files + uint64_t(g_nextPage) * kPage;
    g_added[Lower(path)] = { g_nextPage, uint32_t(p.size) };
    g_nextPage += uint32_t((p.size + kPage - 1) / kPage) + 1;
    g_patches.push_back(std::move(p));
}

std::vector<uint8_t> Unpacked(std::vector<uint8_t> d)
{
    static const uint8_t kPacked[4] = { 0xC5, 0xEE, 0xF7, 0xFF }; // then minus the unpacked size, raw deflate
    if (d.size() < 8 || memcmp(d.data(), kPacked, 4) || 0u - U32(&d[4]) > 64u << 20)
        return d;
    std::vector<uint8_t> out(0u - U32(&d[4]));
    z_stream z{};
    if (inflateInit2(&z, -15) != Z_OK)
        return {};
    z.next_in = d.data() + 8, z.avail_in = uInt(d.size() - 8);
    z.next_out = out.data(), z.avail_out = uInt(out.size());
    const int rc = inflate(&z, Z_FINISH);
    const bool good = z.avail_out == 0 && (rc == Z_STREAM_END || rc == Z_OK || rc == Z_BUF_ERROR);
    inflateEnd(&z);
    return good ? out : std::vector<uint8_t>{};
}

void PlaceFiles();
void PlaceMods();
void ArcadeCarPictures();
}

// Is path (as the game asks for it) a file of the mods'? Where it is, from the volume's first file page, and its size.
extern "C" int GT4_GAME_ABI gt4_mod_file(const char* path, unsigned* page, unsigned* size)
{
    static const bool logged = getenv("GT4_VOL_LOG") != nullptr; // test runs: every volume file the game looks up
    if (logged)
        Log("vol: %s", path);
    if (g_added.empty())
        return 0;
    while (*path == '/') path++;
    const auto it = g_added.find(Lower(path));
    if (it == g_added.end())
        return 0;
    *page = it->second.page, *size = it->second.size;
    return 1;
}

std::vector<uint8_t> hal::DiscUnpacked(std::vector<uint8_t> file) { return Unpacked(std::move(file)); }

void hal::DiscModsStart()
{
#ifdef GT4_SPECII
    PackMods({});
#else
    struct Told { ~Told() { hal::PackMods(mods::PictureDirs()); } } told; // (however this ends)
#endif
    PlaceFiles();
    PlaceMods();
    if (!hal::GarageMode())
        ArcadeCarPictures();
}

namespace
{
// The mods' new cars, makers, rims and tracks
void PlaceMods()
{
    std::error_code ec;
    if (g_modsDir.empty() || !std::filesystem::is_directory(g_modsDir, ec))
        return;
#ifndef GT4_SPECII
    const std::map<std::string, std::vector<uint8_t>> made =
        mods::BuildCars(g_modsDir, [](const std::string& path) { return Unpacked(hal::DiscVolumeFile(path.c_str())); }, g_modsDir.parent_path() / "mod_cache");
    if (made.empty())
        return;
    std::lock_guard guard(g_volumeLock);
    const Volume* volume = TheVolume();
    if (!volume)
        return;
    for (const auto& [path, bytes] : made)
        AddFile(*volume, path, { 0, bytes, nullptr, bytes.size() });
    for (const auto& [path, file] : mods::CourseFiles()) // (read from where they are kept: they are big)
    {
        const HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER size = {};
        if (h != INVALID_HANDLE_VALUE && GetFileSizeEx(h, &size))
            AddFile(*volume, path, { 0, {}, h, uint64_t(size.QuadPart) });
    }
    hal::DiscSetOverlay(Overlay);
#endif
}

// Arcade shows a car's small picture and its nameplate out of its maker's pack, which has those of the cars the disc lists there:
// a car more in the list (Z-tune's hidden ones, Spec II's, the mods') had an empty place and no name. They come from the car's own
// files, which the rest of the game shows
void ArcadeCarPictures()
{
#ifndef GT4_SPECII
    constexpr char kList[] = "projects/arcade/US_carlist.adc";
    std::string text;
    if (!hal::VspecFile(kList, text)) // (as the game will have it)
    {
        if (!g_added.count(Lower(kList))) // GT4's own list: its packs are left alone
            return;
        const std::vector<uint8_t> d = hal::DiscVolumeFile(kList);
        text.assign(d.begin(), d.end());
    }
    const mods::Bytes file(text.begin(), text.end());
    const mods::Script script(file);
    const auto cars = script.good ? script.Module("CarData") : mods::Script::Range{};
    const std::string ending = "_carlist";
    size_t added = 0, makers = 0;
    for (const std::string& list : cars ? script.Statics(cars, ending) : std::vector<std::string>{})
    {
        const std::string path = "projects/arcade/US/" + list.substr(0, list.size() - ending.size()) + ".gpb";
        const std::vector<uint8_t> raw = hal::DiscVolumeFile(path.c_str());
        if (raw.size() < 16 || memcmp(raw.data(), "gpb2", 4))
            continue;
        std::vector<hal::script::Picture> pack = hal::script::Unpack(raw);
        if (pack.empty() && U32(raw.data() + 12)) // empty gpb2 (e.g. vauxhall.gpb on the US disc) is valid
            continue;
        std::set<std::string> has;
        for (const hal::script::Picture& p : pack)
            has.insert(p.name);
        const size_t before = pack.size();
        for (const std::string& car : script.Strings(cars, list))
            for (const char* folder : { "piece/car_mini/", "piece/car_logo2/" })
                if (const std::string name = std::string("image/") + folder + car + ".png"; has.insert(name).second)
                    if (std::vector<uint8_t> d = hal::DiscVolumeFile((folder + car + ".img").c_str()); !d.empty())
                        hal::script::Put(pack, { name, std::move(d) });
        if (pack.size() == before)
            continue;
        added += pack.size() - before, makers++;
        std::vector<uint8_t> made = hal::script::Pack(pack);
        const size_t bytes = made.size();
        std::lock_guard guard(g_volumeLock);
        if (const Volume* volume = TheVolume())
            AddFile(*volume, path, { 0, std::move(made), nullptr, bytes });
    }
    if (added)
    {
        hal::DiscSetOverlay(Overlay);
        Log("arcade: %zu pictures of added cars in %zu makers' packs", added, makers);
    }
#endif
}
}

std::vector<std::string> hal::DiscModsCopyOut(const std::filesystem::path& outDir)
{
    std::vector<std::string> made;
    for (const auto& [path, place] : g_added)
    {
        std::vector<uint8_t> b(place.size);
        const std::filesystem::path file = outDir / std::filesystem::path(path);
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(), ec);
        const HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        DWORD put = 0;
        if (h == INVALID_HANDLE_VALUE)
            continue;
        if (b.empty() || (DiscRead(g_volume->files + uint64_t(place.page) * kPage, b.data(), uint32_t(b.size())) && WriteFile(h, b.data(), DWORD(b.size()), &put, nullptr)))
            made.push_back(path);
        CloseHandle(h);
    }
    return made;
}

// ---- Spec II's own image (docs/SPECII-ASSETS.md): optional, the user's. A second volume, only read: its files the
// game is to have (Valencia, ...) are put past the end of the retail disc's, as the mods' new files are. Its table is
// retail's own kind, at page 8887 of its VOL.
namespace
{
std::filesystem::path g_specIIPath;
HANDLE g_specIIFile = INVALID_HANDLE_VALUE;
std::optional<Volume> g_specII;
bool g_specIITried = false;
constexpr uint32_t kSpecIIContents = 8887;
constexpr size_t kSpecIIFiles = 26891; // Spec II v1.10's

bool SpecIIRead(uint64_t at, void* out, uint32_t bytes)
{
    OVERLAPPED o = {}; // an offset of its own with every read
    o.Offset = DWORD(at), o.OffsetHigh = DWORD(at >> 32);
    DWORD got = 0;
    return g_specIIFile != INVALID_HANDLE_VALUE && ReadFile(g_specIIFile, out, bytes, &got, &o) && got == bytes;
}
// a file in an ISO 9660 image's root folder: its byte offset, or 0
uint64_t IsoRootFile(Reader read, const char* name, uint64_t& size)
{
    uint8_t pvd[2048];
    if (!read(16 * 2048, pvd, sizeof pvd) || memcmp(pvd + 1, "CD001", 5))
        return 0;
    const uint32_t lba = U32(pvd + 156 + 2), bytes = U32(pvd + 156 + 10);
    if (!bytes || bytes > (1u << 20))
        return 0;
    std::vector<uint8_t> dir(bytes);
    if (!read(uint64_t(lba) * 2048, dir.data(), bytes))
        return 0;
    for (size_t p = 0; p < dir.size();)
    {
        const uint8_t n = dir[p];
        if (!n)
        {
            p = (p / 2048 + 1) * 2048;
            continue;
        }
        if (n < 34 || p + n > dir.size())
            break;
        std::string found(reinterpret_cast<const char*>(&dir[p + 33]), std::min<size_t>(dir[p + 32], n - 33));
        found = found.substr(0, found.find(';'));
        if (Lower(found) == Lower(name))
        {
            size = U32(&dir[p + 10]);
            return uint64_t(U32(&dir[p + 2])) * 2048;
        }
        p += n;
    }
    return 0;
}
std::unordered_map<std::string, uint8_t*> g_specIINodes; // every file's entry by its path: one walk, not a search of every page per file
void IndexNodes(Volume& volume, std::unordered_map<std::string, uint8_t*>& out)
{
    std::unordered_map<uint32_t, std::pair<uint32_t, std::string>> folders;
    std::vector<std::tuple<uint32_t, std::string, uint8_t*>> files;
    for (std::vector<uint8_t>& p : volume.pages)
    {
        const auto u16 = [&](size_t at) { return size_t(p[at] | p[at + 1] << 8); };
        const size_t count = u16(2) / 2;
        for (size_t i = 0; i < count && (i + 1) * 8 <= p.size(); i++)
        {
            const size_t at = p.size() - (i + 1) * 8, key = u16(at), length = u16(at + 2), node = u16(at + 4);
            if (length <= 4 || key + length > p.size() || node + 5 > p.size())
                continue;
            const uint32_t parent = uint32_t(p[key]) << 24 | p[key + 1] << 16 | p[key + 2] << 8 | p[key + 3];
            std::string name(p.begin() + key + 4, p.begin() + key + length);
            name.resize(strnlen(name.c_str(), name.size())); // (padded with zeros)
            if (p[node] == 0)
                folders[U32(&p[node + 1])] = { parent, std::move(name) };
            else if ((p[node] == 1 || p[node] == 2) && node + 13 <= p.size())
                files.emplace_back(parent, std::move(name), &p[node]);
        }
    }
    for (auto& [parent, name, node] : files)
    {
        std::string path = name;
        uint32_t id = parent;
        for (int depth = 0; id != 1 && depth < 16; depth++)
        {
            const auto f = folders.find(id);
            if (f == folders.end())
                break;
            path = f->second.second + "/" + path, id = f->second.first;
        }
        if (id == 1)
            out[std::move(path)] = node;
    }
}
uint8_t* SpecIINode(const char* path) // under g_volumeLock, after SpecII()
{
    const auto f = g_specIINodes.find(path);
    return f == g_specIINodes.end() ? nullptr : f->second;
}
Volume* SpecII() // under g_volumeLock
{
    if (g_specIITried)
        return g_specII ? &*g_specII : nullptr;
    g_specIITried = true;
    if (g_specIIPath.empty())
        return nullptr;
    g_specIIFile = CreateFileW(g_specIIPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    uint64_t size = 0;
    const uint64_t vol = IsoRootFile(SpecIIRead, "GT4.VOL", size);
    if (vol)
        g_specII = ReadVolume(SpecIIRead, vol + uint64_t(kSpecIIContents) * 2048);
    const size_t files = g_specII ? AllPaths(*g_specII).size() : 0;
    if (files != kSpecIIFiles)
    {
        Log("Spec II image: %ls is not Spec II v1.10 (%s): not used", g_specIIPath.c_str(),
            g_specIIFile == INVALID_HANDLE_VALUE ? "it does not open" : !vol ? "no GT4.VOL" : (std::to_string(files) + " files").c_str());
        g_specII.reset();
        if (g_specIIFile != INVALID_HANDLE_VALUE)
            CloseHandle(g_specIIFile), g_specIIFile = INVALID_HANDLE_VALUE;
        return nullptr;
    }
    IndexNodes(*g_specII, g_specIINodes);
    Log("Spec II image: %ls, %zu files", g_specIIPath.c_str(), files);
    return &*g_specII;
}
std::vector<uint8_t> SpecIIFileLocked(const char* path) // under g_volumeLock
{
    Volume* v = SpecII();
    uint8_t* node = v ? SpecIINode(path) : nullptr;
    if (!node || (node[0] != 1 && node[0] != 2))
        return {};
    const uint32_t size = U32(node + 9);
    std::vector<uint8_t> d(size);
    if (size >= (64u << 20) || !SpecIIRead(v->files + uint64_t(U32(node + 1)) * kPage, d.data(), size))
        return {};
    return Unpacked(std::move(d));
}
// the Spec II files the game is to have, new to it: { path, the pack of pictures it is in instead, its name there }
struct Served
{
    const char *path, *pack, *inPack;
};
constexpr Served kSpecIIServed[] = {
    { "crs/tt_valencia" }, { "crs/tt_valencia.ad" }, { "piece/crs_logo/tt_valencia.img" },
    { "piece/crs_map/tt_valencia.img", "projects/arcade/US/CourseRoot.gpb", "image/piece/crs_map/tt_valencia.png" },
    { "piece/crs_mini/tt_valencia.img", "projects/arcade/US/CourseRoot.gpb", "image/piece/crs_mini/tt_valencia.png" },
    { "piece/car_logo2/fpv_gt_no_stripe_04.img", "projects/arcade/US/fpv.gpb", "image/piece/car_logo2/fpv_gt_no_stripe_04.png" },
};
// one picture out of a pack ("gpb2": how many at +12, then { name, data, size, 0 } each); empty when not there
std::vector<uint8_t> FromPack(const std::vector<uint8_t>& d, const char* name)
{
    if (d.size() < 16 || memcmp(d.data(), "gpb2", 4))
        return {};
    for (uint32_t i = 0, n = std::min<uint32_t>(U32(&d[12]), uint32_t((d.size() - 16) / 16)); i < n; i++)
    {
        const uint32_t at = U32(&d[16 + 16 * i]), data = U32(&d[20 + 16 * i]), size = U32(&d[24 + 16 * i]);
        if (at < d.size() && !strncmp(reinterpret_cast<const char*>(&d[at]), name, d.size() - at) && data <= d.size() && size <= d.size() - data)
            return std::vector<uint8_t>(d.begin() + data, d.begin() + data + size);
    }
    return {};
}
}

void hal::SpecIIImage(const std::filesystem::path& image) { g_specIIPath = image; }
bool hal::SpecIIOn()
{
    std::lock_guard guard(g_volumeLock);
    return SpecII() != nullptr;
}
std::vector<uint8_t> hal::SpecIIFile(const char* path)
{
    std::lock_guard guard(g_volumeLock);
    return SpecIIFileLocked(path);
}

// ---- The European disc's music: the user's own image of it (SCES-51719), optional and only read. The game asks for all its
// music in /bgm/us (the races' and the Jukebox's songs, the jingles, the table that lists them) and /music/us (the menus'
// songs); the European disc has the same files, in the same form, in /bgm/uk and /music/uk, with songs the American one
// hasn't. Each is put past the end of the disc under its American name, and read from that image when the game asks.
namespace
{
std::filesystem::path g_europePath;
HANDLE g_europeFile = INVALID_HANDLE_VALUE; // open as long as the game runs

bool EuropeRead(uint64_t at, void* out, uint32_t bytes)
{
    OVERLAPPED o = {}; // an offset of its own with every read
    o.Offset = DWORD(at), o.OffsetHigh = DWORD(at >> 32);
    DWORD got = 0;
    return g_europeFile != INVALID_HANDLE_VALUE && ReadFile(g_europeFile, out, bytes, &got, &o) && got == bytes;
}

// has: whether a mod has its own file for a path, which stays
void PlaceEuropeMusic(const Volume& volume, const std::function<bool(const std::string&)>& has)
{
    if (g_europePath.empty())
        return;
    g_europeFile = CreateFileW(g_europePath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    LARGE_INTEGER length = {};
    uint64_t size = 0;
    const char* why = nullptr;
    std::optional<Volume> europe;
    std::vector<std::pair<std::string, Patch>> files;
    if (g_europeFile == INVALID_HANDLE_VALUE || !GetFileSizeEx(g_europeFile, &length))
        why = "it does not open";
    else if (const uint64_t vol = IsoRootFile(EuropeRead, "GT4.VOL", size); !vol)
        why = "no GT4.VOL";
    else if (europe = ReadVolume(EuropeRead, vol + uint64_t(kContents) * kPage); !europe)
        why = "its GT4.VOL can't be read";
    else
    {
        std::unordered_map<std::string, uint8_t*> nodes;
        IndexNodes(*europe, nodes);
        if (!nodes.count("bgm/uk/ads.inf") || !nodes.count("music/uk/mid.inf"))
            why = "it is not the European disc";
        for (const auto& [path, node] : nodes)
        {
            if (why)
                break;
            const bool song = !path.compare(0, 7, "bgm/uk/"), menu = !path.compare(0, 9, "music/uk/");
            if ((!song && !menu) || node[0] != 1) // (none of them is packed)
                continue;
            Patch p{ 0, {}, g_europeFile, U32(node + 9), europe->files + uint64_t(U32(node + 1)) * kPage };
            if (p.from + p.size > uint64_t(length.QuadPart))
                why = "it is cut short";
            files.emplace_back(song ? "bgm/us/" + path.substr(7) : "music/us/" + path.substr(9), std::move(p));
        }
    }
    if (why) // all of it or none: the table names songs only that disc has
    {
        Log("European disc: %ls is not used for the music: %s", g_europePath.c_str(), why);
        if (g_europeFile != INVALID_HANDLE_VALUE)
            CloseHandle(g_europeFile), g_europeFile = INVALID_HANDLE_VALUE;
        return;
    }
    size_t placed = 0;
    for (auto& [path, p] : files)
        if (!has(path))
            AddFile(volume, path, std::move(p)), placed++;
    Log("European disc: %zu music files from %ls", placed, g_europePath.c_str());
}
}

void hal::EuropeImage(const std::filesystem::path& image) { g_europePath = image; }

namespace
{
// Whether a mod's file for this path is one the game can use, as far as is known: a car's engine sound that isn't crashes the race
bool Playable(const std::string& path, const std::filesystem::path& file)
{
    if (!hal::EngineBankPath(path))
        return true;
    const HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    std::vector<uint8_t> start(hal::kEngineTableMost);
    LARGE_INTEGER size = {};
    DWORD got = 0;
    hal::EngineBank bank;
    const bool good = GetFileSizeEx(h, &size) && ReadFile(h, start.data(), DWORD(start.size()), &got, nullptr) &&
                      hal::ReadEngineBank(start.data(), got, uint64_t(size.QuadPart), bank);
    CloseHandle(h);
    return good;
}

void PlaceFiles()
{
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    if (!g_modsDir.empty() && std::filesystem::is_directory(g_modsDir, ec))
    for (auto it = std::filesystem::recursive_directory_iterator(g_modsDir, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec))
            files.push_back(it->path());
    std::sort(files.begin(), files.end());

    std::unique_lock guard(g_volumeLock);
    Volume* volume = TheVolume();
    if (!volume)
    {
        Log("mods: the disc has no GT4.VOL to put mods in");
        return;
    }
    const uint64_t end = hal::DiscSize();
    uint32_t& next = g_nextPage;
    next = uint32_t((std::max(end, volume->files) - volume->files + kPage - 1) / kPage) + 1;
    std::vector<std::vector<uint8_t>> before = volume->pages; // (with no mods and Z-tune off too: the Ultracam's page, and Spec II's
                                                              // cars kept in specii_cars.bin for a save that has one)
    std::vector<Patch> data;
    std::vector<std::string> names;
    std::vector<size_t> pageOf;
    static const uint8_t kPacked[4] = { 0xC5, 0xEE, 0xF7, 0xFF };
    // p's data in the place of the file at node. plain: its size unpacked
    const auto put = [&](Patch p, uint8_t* node, size_t page, const std::string& path, bool packed, uint32_t plain) {
        if (node[0] == 2 && !packed) // the game unpacks this one: pack it as the disc does
        {
            const uint32_t minus = 0u - plain;
            std::vector<uint8_t> body = Deflate(p.bytes), head(kPacked, kPacked + 4);
            head.insert(head.end(), reinterpret_cast<const uint8_t*>(&minus), reinterpret_cast<const uint8_t*>(&minus) + 4);
            head.insert(head.end(), body.begin(), body.end());
            p.bytes = std::move(head);
        }
        if (!p.file)
            p.size = p.bytes.size();
        const uint32_t was = U32(node + 9), place = next, bytes = uint32_t(p.size);
        memcpy(node + 1, &place, 4);
        memcpy(node + 9, &bytes, 4);
        if (node[0] == 2) // its unpacked size
            memcpy(node + 13, &plain, 4);
        next += uint32_t((p.size + kPage - 1) / kPage) + 1;
        data.push_back(std::move(p));
        names.push_back(path + " (" + std::to_string(plain) + " bytes" + (node[0] == 2 ? ", packed " + std::to_string(bytes) : std::string()) +
                        "; the disc's " + std::to_string(was) + ")");
        pageOf.push_back(page);
    };
    for (auto& [path, bytes] : g_made)
    {
        size_t page = 0;
        uint8_t* node = FindNode(*volume, path.c_str(), &page);
        if (!node)
        {
            Log("mods: the port's %s has no place on this disc", path.c_str());
            continue;
        }
        const uint32_t plain = uint32_t(bytes.size());
        put(Patch{ volume->files + uint64_t(next) * kPage, std::move(bytes), nullptr, 0 }, node, page, path, false, plain);
    }
    g_made.clear();

    // Which of the volume's files each one is for. The folders above its path there (the mod's own, and any its
    // download came with) are passed over. Of two for one file the later mod's stays.
    std::map<std::string, std::string> known; // in lower case: as it is
    for (std::string& path : AllPaths(*volume))
        known.emplace(Lower(path), path);
    struct Wanted
    {
        std::filesystem::path file;
        std::string mod, rel; // the mod's folder (empty: straight in mods), and the path in mods for the log
        int priority = 0;     // its mod.ini's
        bool operator>(const Wanted& o) const { return mod.empty() != o.mod.empty() ? mod.empty() : priority != o.priority ? priority > o.priority : mod > o.mod; }
    };
    std::map<std::string, Wanted> wanted, added; // in place of the volume's, and beside them
    std::map<std::string, mods::ModInfo> infos;
    for (const std::filesystem::path& file : files)
    {
        const std::u8string u8 = file.lexically_relative(g_modsDir).generic_u8string();
        const std::string rel(u8.begin(), u8.end()), lower = Lower(rel);
        auto it = known.find(lower);
        for (size_t at = lower.find('/'); it == known.end() && at != std::string::npos; at = lower.find('/', at + 1))
            it = known.find(lower.substr(at + 1));
        const size_t first = lower.find('/');
        mods::ModInfo info;
        if (first != std::string::npos)
        {
            const auto [at, fresh] = infos.try_emplace(lower.substr(0, first));
            if (fresh)
                at->second = mods::ReadModInfo(g_modsDir / std::filesystem::path(u8.substr(0, first)));
            info = at->second;
        }
        if (!info.ours)
            continue;
        const size_t in = lower.find("/files/");
        if (!Playable(it != known.end() ? it->first : in != std::string::npos ? lower.substr(in + 7) : lower, file))
        {
            Log("mods: %s is left out: it is not an engine sound the game can play", rel.c_str());
            continue;
        }
        if (it == known.end())
        {
            // a mod's files folder (GT4 Revisited's): what the volume doesn't have is one more file
            if (in != std::string::npos && in + 7 < lower.size())
            {
                const Wanted w{ file, lower.substr(0, first), rel, info.priority };
                const auto [have, fresh] = added.emplace(lower.substr(in + 7), w);
                if (!fresh && w > have->second)
                    have->second = w;
                continue;
            }
            if (info.any) // its cars, rims, pictures and the rest: mod_cars.cpp
                continue;
            // a mod's own mod.ini and read-me
            const std::u8string e8 = file.extension().generic_u8string();
            const std::string ext = Lower(std::string(e8.begin(), e8.end()));
            if (ext != ".ini" && ext != ".txt" && ext != ".md")
                Log("mods: %s is not a file in GT4.VOL: left out", rel.c_str());
            continue;
        }
        Wanted w{ file, it->first.size() == lower.size() ? std::string() : lower.substr(0, first), rel, info.priority };
        const auto [have, fresh] = wanted.emplace(it->second, w);
        if (fresh)
            continue;
        const bool wins = w > have->second;
        Log("mods: %s is left out: %s is used for the same file", (wins ? have->second.rel : rel).c_str(), (wins ? rel : have->second.rel).c_str());
        if (wins)
            have->second = w;
    }
    for (const auto& [path, w] : added)
    {
        const uintmax_t size = std::filesystem::file_size(w.file, ec);
        const HANDLE h = ec || size >= 0xFFFFFFFFu ? INVALID_HANDLE_VALUE : CreateFileW(w.file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
        {
            Log("mods: %s cannot be read, or is 4 GB or more: left out", w.rel.c_str());
            continue;
        }
        AddFile(*volume, path, { 0, {}, h, uint64_t(size) });
        Log("mods: %s, a new file (%llu bytes)", w.rel.c_str(), (unsigned long long)size);
    }
    PlaceEuropeMusic(*volume, [&](const std::string& path) { return wanted.count(path) || g_added.count(Lower(path)); });
    if (hal::VspecOn() && SpecII())
        for (const Served& f : kSpecIIServed)
            if (const char* path = f.path; !known.count(Lower(path)) && !g_added.count(Lower(path)))
            {
                std::vector<uint8_t> d = f.pack ? FromPack(SpecIIFileLocked(f.pack), f.inPack) : SpecIIFileLocked(path);
                if (d.empty())
                {
                    Log("Spec II image: %s is not in it", path);
                    continue;
                }
                const size_t bytes = d.size();
                AddFile(*volume, path, { 0, std::move(d), nullptr, bytes });
                Log("Spec II image: %s (%zu bytes)", path, bytes);
            }
    if (!g_patches.empty())
        hal::DiscSetOverlay(Overlay);
    const size_t before_ = g_patches.size();
    // Vspec's, made from the disc's own, or from the mod's where there is one
    guard.unlock(); // (it reads the volume's files)
    const auto read = [&](const char* path) {
        const auto mod = wanted.find(path);
        HANDLE h = mod == wanted.end() ? INVALID_HANDLE_VALUE : CreateFileW(mod->second.file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return hal::DiscVolumeFile(path);
        std::vector<uint8_t> d;
        LARGE_INTEGER size = {};
        DWORD got = 0;
        if (GetFileSizeEx(h, &size) && size.QuadPart < (64 << 20))
            d.resize(size_t(size.QuadPart));
        if (!ReadFile(h, d.data(), DWORD(d.size()), &got, nullptr) || got != d.size())
            d.clear();
        CloseHandle(h);
        return Unpacked(std::move(d));
    };
    std::vector<hal::VspecVolumeFile> own;
    std::vector<hal::rygar::VolumeFile> later;
    if (!hal::GarageMode()) // launcher garage snap only opens HomeRoot: skip building shop/dealer/circuit/pause packs
    {
        own = hal::VspecVolume(read);
        const auto ours = [&](const std::string& path) { return std::find_if(own.begin(), own.end(), [&](const hal::VspecVolumeFile& f) { return f.path == path; }); };
        const auto readNow = [&](const char* path) { // (as Z-tune leaves it: both can add to one file, the World Map's icons)
            const auto at = ours(path);
            return at == own.end() ? read(path) : at->bytes;
        };
        for (hal::rygar::VolumeFile& f : hal::rygar::VolumeFiles(readNow))
            if (f.make)
                later.push_back(std::move(f));
            else if (const auto at = ours(f.path); at != own.end())
                at->bytes = std::move(f.bytes);
            else
                own.push_back({ f.path, std::move(f.bytes) });
        for (hal::VspecVolumeFile& f : hal::RunVolume(readNow))
            if (ours(f.path) == own.end())
                own.push_back(std::move(f));
#ifndef GT4_SPECII
        if (std::vector<uint8_t> map = CoopMapPack(readNow(hal::kMapPack)); !map.empty())
        {
            if (const auto at = ours(hal::kMapPack); at != own.end())
                at->bytes = std::move(map);
            else
                own.push_back({ hal::kMapPack, std::move(map) });
        }
#endif
        if (std::vector<uint8_t> tiles = hal::OptionIcons(readNow(hal::kOptionPack)); !tiles.empty()) // the ReGPU tiles' pictures
        {
            if (const auto at = ours(hal::kOptionPack); at != own.end())
                at->bytes = std::move(tiles);
            else
                own.push_back({ hal::kOptionPack, std::move(tiles) });
        }
        if (std::vector<uint8_t> pause = hal::PauseCameraMenu(read("menu/common/pause.strb")); !pause.empty()) // the Ultracam's page
            own.push_back({ "menu/common/pause.strb", std::move(pause) });
    }
    if (hal::VspecOn() && hal::SpecIIOn())
        hal::ModEventsStart(); // (first: Spec II's files make the tables, and its own races and the Synthesizer's must be in them)
    const std::vector<std::pair<std::string, std::string>> specIICars = hal::VspecOn() && hal::SpecIIOn() ? hal::VspecSpecIIFiles() :
        std::vector<std::pair<std::string, std::string>>{};
    std::vector<std::pair<std::string, std::vector<uint8_t>>> keptCars = hal::VspecSpecIICachedFiles(); // (none with the image)
    guard.lock();
    unsigned carFiles = 0;
    decltype(own) repainted;
    for (const auto& [path, theirs] : specIICars) // Spec II's cars (vspec.cpp): what the disc has stays, but their CARS/ files
    {
        const bool own = !path.compare(0, 23, "specdb/GT4_US2560/CARS/") || !path.compare(0, 6, "sound/"); // (Spec II's take the place of the disc's)
        if (g_added.count(Lower(path)))
            continue;
        if (!own && known.count(Lower(path)))
        {
            if (hal::VspecSpecIIReplaces(path)) // (a car with more paints there: the model that has them)
                if (std::vector<uint8_t> d = SpecIIFileLocked(theirs.c_str()); !d.empty())
                    repainted.push_back({ path, std::move(d) });
            continue;
        }
        Volume* v = SpecII();
        const uint8_t* node = v ? SpecIINode(theirs.c_str()) : nullptr;
        if (node && node[0] == 1) // a plain file: read from the image when the game asks for it
        {
            AddFile(*volume, path, { 0, {}, g_specIIFile, U32(node + 9), v->files + uint64_t(U32(node + 1)) * kPage });
            carFiles++;
            continue;
        }
        std::vector<uint8_t> d = SpecIIFileLocked(theirs.c_str());
        if (d.empty())
            continue;
        const size_t bytes = d.size();
        AddFile(*volume, path, { 0, std::move(d), nullptr, bytes });
        carFiles++;
    }
    if (!specIICars.empty())
        Log("Spec II image: %u files for its cars, %zu in the place of the disc's", carFiles, repainted.size());
    std::move(repainted.begin(), repainted.end(), std::back_inserter(own));
    for (auto& [path, d] : keptCars) // without the image: its cars' files from specii_cars.bin (vspec.cpp), for saves with them
    {
        const bool own = !path.compare(0, 23, "specdb/GT4_US2560/CARS/");
        if (g_added.count(Lower(path)) || (!own && known.count(Lower(path))) || d.empty())
            continue;
        const size_t bytes = d.size();
        AddFile(*volume, path, { 0, std::move(d), nullptr, bytes });
    }
    for (hal::rygar::VolumeFile& f : later)
        if (!g_added.count(Lower(f.path)) && !known.count(Lower(f.path)))
        {
            Patch p{ 0, {}, nullptr, f.size };
            p.made = std::make_shared<Made>();
            p.made->make = std::move(f.make);
            AddFile(*volume, f.path, std::move(p));
        }
    if (wanted.empty() && own.empty())
        return;
    for (const auto& [path, w] : wanted)
    {
        const std::filesystem::path& file = w.file;
        size_t page = 0;
        uint8_t* node = FindNode(*volume, path.c_str(), &page);
        if (!node)
            continue;
        const uintmax_t size = std::filesystem::file_size(file, ec);
        HANDLE h = ec || size >= 0xFFFFFFFFu ? INVALID_HANDLE_VALUE : CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
        {
            Log("mods: %s cannot be read, or is 4 GB or more: left out", path.c_str());
            continue;
        }
        uint8_t first[8] = {};
        DWORD got = 0;
        OVERLAPPED zero = {};
        const bool packed = size >= 8 && ReadFile(h, first, 8, &got, &zero) && got == 8 && !memcmp(first, kPacked, 4);
        Patch p{ volume->files + uint64_t(next) * kPage, {}, h, uint64_t(size) };
        if (node[0] == 2) // packed files the game unpacks are small: held here
        {
            p.bytes.resize(size_t(size));
            OVERLAPPED start = {};
            const bool read = size == 0 || (ReadFile(h, p.bytes.data(), DWORD(size), &got, &start) && got == size);
            CloseHandle(h), p.file = nullptr;
            if (!read || size >= (64u << 20))
            {
                Log("mods: %s cannot be read, or is 64 MB or more: left out", path.c_str());
                continue;
            }
        }
        const std::string from = w.mod.empty() ? path : path + " from " + w.rel.substr(0, w.rel.find('/'));
        put(std::move(p), node, page, from, packed, packed ? 0u - U32(first + 4) : uint32_t(size));
    }

    for (const hal::VspecVolumeFile& f : own)
    {
        size_t page = 0;
        uint8_t* node = FindNode(*volume, f.path.c_str(), &page);
        if (!node && !g_added.count(Lower(f.path)) && !f.bytes.empty()) // a file the disc has not (Spec II's dealers' event pictures)
        {
            const size_t bytes = f.bytes.size();
            AddFile(*volume, f.path, { 0, f.bytes, nullptr, bytes });
            continue;
        }
        if (!node || node[0] != 2)
            continue;
        const uint32_t size = uint32_t(f.bytes.size()), minus = 0u - size;
        Patch p{ volume->files + uint64_t(next) * kPage, { 0xC5, 0xEE, 0xF7, 0xFF } };
        p.bytes.insert(p.bytes.end(), reinterpret_cast<const uint8_t*>(&minus), reinterpret_cast<const uint8_t*>(&minus) + 4);
        const std::vector<uint8_t> body = Deflate(f.bytes);
        p.bytes.insert(p.bytes.end(), body.begin(), body.end());
        p.size = p.bytes.size();
        const uint32_t place = next, bytes = uint32_t(p.size);
        memcpy(node + 1, &place, 4);
        memcpy(node + 9, &bytes, 4);
        memcpy(node + 13, &size, 4);
        next += uint32_t((p.size + kPage - 1) / kPage) + 1;
        data.push_back(std::move(p));
        names.push_back(std::string(f.path) + " (the port's, " + std::to_string(size) + " bytes)");
        pageOf.push_back(page);
    }

    // The contents pages, packed again. The disc's are packed as tightly as ours come out, so a changed page has no
    // room of its own to grow into: all of them move up against each other, and share the few bytes each one saves.
    // The game finds a page by the table of their starts; the whole keeps the size it had.
    std::vector<Patch> contents;
    std::vector<bool> fits(volume->pages.size(), true);
    uint8_t head[0x40] = {};
    hal::DiscRead(volume->at, head, sizeof head);
    const uint32_t count = U32(head + 0x10) >> 16;
    std::vector<uint8_t> table((count + 1) * 4);
    hal::DiscRead(volume->at + 0x40, table.data(), uint32_t(table.size()));
    const auto start = [&](uint32_t i) { return U32(&table[i * 4]) ^ (i + 1) * kKey; };
    const uint32_t first = start(0), room = start(count) - first;
    std::vector<uint8_t> disc(room);
    hal::DiscRead(volume->at + first, disc.data(), room);
    const auto pack = [](const std::vector<uint8_t>& page) {
        std::vector<uint8_t> plain = page;
        for (uint8_t& b : plain)
            b ^= 0x55;
        return Deflate(plain);
    };
    std::vector<std::vector<uint8_t>> packed(count);
    std::vector<size_t> slotOf(volume->pages.size());
    size_t total = 0;
    for (uint32_t i = 0, k = 0; i < count; i++)
    {
        packed[i].assign(disc.begin() + (start(i) - first), disc.begin() + (start(i + 1) - first));
        if (k < volume->pages.size() && volume->slots[k].first == start(i))
        {
            std::vector<uint8_t> again = pack(volume->pages[k]);
            if (volume->pages[k] != before[k] || (!again.empty() && again.size() < packed[i].size()))
                packed[i] = std::move(again);
            slotOf[k++] = i;
        }
        total += packed[i].size();
    }
    for (size_t k = volume->pages.size(); total > room && k-- > 0;) // too much changed: the last pages stay the disc's
    {
        if (volume->pages[k] == before[k])
            continue;
        total -= packed[slotOf[k]].size();
        fits[k] = false;
        volume->pages[k] = before[k];
        packed[slotOf[k]] = pack(before[k]);
        total += packed[slotOf[k]].size();
    }
    std::vector<uint8_t> all;
    for (uint32_t i = 0; i < count; i++)
    {
        const uint32_t v = (first + uint32_t(all.size())) ^ (i + 1) * kKey;
        memcpy(&table[i * 4], &v, 4);
        all.insert(all.end(), packed[i].begin(), packed[i].end());
    }
    Log("mods: the contents pages take %zu of %u bytes", all.size(), room);
    all.resize(room, 0);
    contents.push_back({ volume->at + 0x40, std::move(table) });
    contents.push_back({ volume->at + first, std::move(all) });
    for (Patch& p : contents)
        p.size = p.bytes.size();
    for (size_t k = 0; k < data.size(); k++)
    {
        if (!fits[pageOf[k]])
        {
            if (data[k].file)
                CloseHandle(data[k].file);
            Log("mods: %s: too many files are changed for the disc's contents pages: left out", names[k].c_str());
            continue;
        }
        Log("mods: %s", names[k].c_str());
        g_patches.push_back(std::move(data[k]));
    }
    if (g_patches.size() == before_)
        return;
    const size_t placed = g_patches.size() - before_;
    for (Patch& p : contents)
        g_patches.push_back(std::move(p));
    hal::DiscSetOverlay(Overlay);
    Log("mods: %zu file(s) in place of the disc's", placed);
}
}

// For the game: what a car's engine sound file takes (engine_bank.h), or 0 when it can't play it
extern "C" int GT4_GAME_ABI gt4_engine_bank(const char* path, unsigned* table, unsigned* samples)
{
    uint64_t at = 0;
    uint32_t bytes = 0;
    std::vector<uint8_t> start(hal::kEngineTableMost);
    hal::EngineBank bank;
    if (!hal::DiscVolumeWhere(*path == '/' ? path + 1 : path, at, bytes))
        return 0;
    start.resize(std::min<size_t>(start.size(), bytes));
    if (!hal::DiscRead(at, start.data(), uint32_t(start.size())) || !hal::ReadEngineBank(start.data(), start.size(), bytes, bank))
        return 0;
    *table = bank.table, *samples = bank.samples;
    return 1;
}

// For the game: whether a path is a file in GT4.VOL (the disc's or a mod's)
extern "C" int GT4_GAME_ABI gt4_disc_has(const char* path)
{
    uint64_t at = 0;
    uint32_t bytes = 0;
    return hal::DiscVolumeWhere(*path == '/' ? path + 1 : path, at, bytes) ? 1 : 0;
}
