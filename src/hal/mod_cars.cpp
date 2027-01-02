// New cars, makers and rims (mod_cars.h). The rows of GT4's tables are worked out by GT4 Revisited's own code
// (gt4r/), so a car is the same car in both; this file does the rest: rims, models, pictures, and the menus' lists.
#include "hal/mod_cars.h"

#ifndef GT4_SPECII

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <thread>

#include "hal/gt4r/compat.h"
#include "hal/gt4r/mod_cars.h"
#include "hal/gt4r/mod_makers.h"
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include "hal/memory.h"
#include "hal/mod_car4.h"
#include "hal/mod_courses.h"
#include "hal/mod_mesh.h"
#include "hal/mod_script.h"
#include "hal/rygar/circuit_map.h"
#include "host/log.h"

extern "C" int GT4_GAME_ABI gt4_grid_cars_host(void); // game.cpp

namespace
{
using namespace mods;
using gt3r::IniDocument;
using gt4r::db::model_code;

std::string Utf8(const std::filesystem::path& p)
{
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}
std::string Text(const std::string& path)
{
    const auto b = gt3r::read_host_file(path);
    return b ? std::string(b->begin(), b->end()) : std::string();
}

// ---- the program's lists of makers, tuners and countries: { number, name } to an empty name
struct Entry
{
    uint32_t number, name;
};
bool Named(const Entry& e) { return e.number < 0x100 && e.name >= 0x00100000 && e.name < 0x02000000 && *hal::Ptr(e.name); }
constexpr uint32_t kMakers = 0x006A7310, kTuners = 0x006A7658, kCountries = 0x006A79C0;

std::map<int, std::string> Names(uint32_t table)
{
    std::map<int, std::string> out;
    const Entry* e = reinterpret_cast<const Entry*>(hal::Ptr(table));
    for (int i = 0; i < 0x100 && Named(e[i]); i++)
        out.emplace(int(e[i].number), reinterpret_cast<const char*>(hal::Ptr(e[i].name)));
    return out;
}

// the mods' makers, for the game's lists and texts (below)
std::vector<gt4r::db::ModMakerDef> g_makers;
std::map<std::string, std::string> g_donors; // by the new car's label
std::vector<Entry> g_lists[2]; // makers, tuners

// What the game is given has to be where its 4-byte pointers reach (docs/X64.md): in the 64-bit build a copy that stays.
const void* ForGame(const void* p, size_t n)
{
#if GT4_X64
    void* low = hal::LowAlloc(n);
    return low ? memcpy(low, p, n) : nullptr;
#else
    (void)n;
    return p;
#endif
}
const char* ForGame(const std::string& s)
{
#if GT4_X64
    static std::map<std::string, const char*> given; // the makers' few names, each copied once
    static std::mutex lock;
    const std::lock_guard guard(lock);
    const auto [at, fresh] = given.try_emplace(s);
    if (fresh) at->second = static_cast<const char*>(ForGame(s.c_str(), s.size() + 1));
    return at->second;
#else
    return s.c_str();
#endif
}
const void* g_given[2]; // the lists, as the game sees them

void LongerLists()
{
    for (int l = 0; l < 2; l++)
    {
        const Entry* e = reinterpret_cast<const Entry*>(hal::Ptr(l ? kTuners : kMakers));
        std::vector<Entry>& list = g_lists[l];
        list.clear();
        for (int i = 0; i < 0x100 && Named(e[i]); i++) list.push_back(e[i]);
        for (const auto& m : g_makers) list.push_back({ uint32_t(l ? m.tuner : m.maker), hal::GuestAddr(ForGame(m.key)) });
        list.push_back({ 0, hal::GuestAddr(ForGame(std::string())) });
        list.push_back({ 0, 0 });
        g_given[l] = ForGame(list.data(), list.size() * sizeof(Entry));
    }
}

// ---- pictures
Image Picture(const std::string& path)
{
    if (path.empty()) return {};
    const auto b = gt3r::read_host_file(path);
    Image i = b ? ReadImage(b->data(), b->size()) : Image{};
    if (i.empty()) Log("mods: the picture %s cannot be read (PNG or JPEG)", path.c_str());
    return i;
}
// a name written out, for what has no picture
Image Words(const std::string& text, int w, int h)
{
#if GT4_MACOS
    (void)text, (void)w, (void)h; // (CoreText to come: the picture stays out for now)
    return {};
#else
    std::wstring wide(size_t(MultiByteToWideChar(CP_UTF8, 0, text.c_str(), int(text.size()), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), int(text.size()), wide.data(), int(wide.size()));
    BITMAPINFO info = {};
    info.bmiHeader = { sizeof info.bmiHeader, w, -h, 1, 32, BI_RGB };
    void* bits = nullptr;
    const HDC dc = CreateCompatibleDC(nullptr);
    const HBITMAP map = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!map) return DeleteDC(dc), Image{};
    const HGDIOBJ was = SelectObject(dc, map);
    SetBkMode(dc, TRANSPARENT), SetTextColor(dc, RGB(255, 255, 255));
    for (int size = h * 7 / 10; size > 4; size--)
    {
        const HFONT font = CreateFontW(-size, 0, 0, 0, FW_BOLD, TRUE, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
        const HGDIOBJ old = SelectObject(dc, font);
        SIZE s = {};
        GetTextExtentPoint32W(dc, wide.c_str(), int(wide.size()), &s);
        const bool fits = s.cx + size / 4 <= w && s.cy <= h;
        if (fits) TextOutW(dc, (w - s.cx) / 2, (h - s.cy) / 2, wide.c_str(), int(wide.size()));
        SelectObject(dc, old), DeleteObject(font);
        if (fits) break;
    }
    GdiFlush();
    Image out{ uint32_t(w), uint32_t(h), Bytes(size_t(w) * h * 4, 255) };
    for (size_t i = 0; i < size_t(w) * h; i++) out.rgba[i * 4 + 3] = static_cast<const uint8_t*>(bits)[i * 4];
    SelectObject(dc, was), DeleteObject(map), DeleteDC(dc);
    return out;
#endif
}

// ---- rims (wheels/*.ini)
struct Rim
{
    std::string label, brand, race, menu, picture, code;
    bool forSale = true;
    float depth = 1, dish = 0, lip = 1;
};
bool OfDisc(const std::string& file) { return file.rfind("disc:", 0) == 0; }

std::optional<Rim> ReadRim(const std::string& file)
{
    Rim r;
    const size_t slash = file.rfind('/'), up = file.rfind('/', slash - 1);
    const std::string root = file.substr(0, up + 1);
    r.label = gt3r::to_lower(file.substr(slash + 1, file.size() - slash - 5));
    std::string all;
    const auto no = [](const std::string& v) { const std::string l = gt3r::to_lower(v); return l == "no" || l == "false" || l == "0" || l == "off"; };
    const IniDocument ini = IniDocument::parse(Text(file));
    for (const auto& s : ini.sections())
        for (const auto& [key, raw] : s.entries)
        {
            const std::string v(gt3r::trim(raw.substr(0, raw.find(" ;"))));
            const auto path = [&] { return v.empty() || OfDisc(v) ? v : root + v; };
            const auto number = [&](float least, float most) { return std::clamp(strtof(v.c_str(), nullptr), least, most); };
            if (s.name == "shape")
            {
                if (key == "depth") r.depth = number(0.25f, 4);
                if (key == "dish") r.dish = number(-0.5f, 0.5f);
                if (key == "lip") r.lip = number(0.25f, 4);
            }
            if (s.name != "wheel") continue;
            if (key == "label") r.label = v;
            if (key == "brand") r.brand = v;
            if (key == "model") all = path();
            if (key == "menu") r.menu = path();
            if (key == "race") r.race = path();
            if (key == "picture") r.picture = path();
            if (key == "for_sale") r.forSale = !no(v);
        }
    if (r.menu.empty()) r.menu = !all.empty() ? all : r.race;
    if (r.race.empty()) r.race = !all.empty() ? all : r.menu;
    if (!gt3r::valid_wheel_label(r.label) || r.menu.empty())
    {
        Log("mods: rim %s: %s", file.c_str(), r.menu.empty() ? "[wheel] model is needed" : "its label is 1 to 32 of a-z, 0-9 and _");
        return std::nullopt;
    }
    if ((r.depth != 1 || r.dish != 0 || r.lip != 1) && OfDisc(r.menu)) Log("mods: rim %s: the disc's own rims can't be reshaped here: it keeps its shape", r.label.c_str());
    r.code = model_code(r.label);
    return r;
}

void Reshape(Model& m, const Rim& r)
{
    if (r.depth == 1 && r.dish == 0 && r.lip == 1) return;
    float own = 0;
    for (const Mesh& mesh : m.meshes)
        for (const Vertex& v : mesh.vertices) own = std::max(own, std::hypot(v.p[1], v.p[2]));
    if (own <= 0) return;
    const float inner = 1 - std::min(0.15f * r.lip, 0.9f); // where the lip starts; it was at 0.85
    for (Mesh& mesh : m.meshes)
        for (Vertex& v : mesh.vertices)
        {
            const float from = std::hypot(v.p[1], v.p[2]) / own, to = from <= 0.85f ? from * inner / 0.85f : 1 - (1 - from) * (1 - inner) / 0.15f;
            if (from > 0) v.p[1] *= to / from, v.p[2] *= to / from;
            const float t = std::clamp(to, 0.0f, 1.0f);
            v.p[0] = v.p[0] * r.depth - r.dish * own * (1 - t * t * (3 - 2 * t));
        }
}

// ---- models, made side by side, and kept for the next start
uint64_t Hash(const Bytes& b, uint64_t h)
{
    for (uint8_t c : b) h = (h ^ c) * 1099511628211ull;
    return (h ^ b.size()) * 1099511628211ull;
}
Bytes Plain(const std::string& s) { return Bytes(s.begin(), s.end()); }
uint64_t Hashed(std::initializer_list<const Bytes*> parts)
{
    uint64_t h = Hash(Plain("made models 26"), 14695981039346656037ull); // another number when the conversion changes
    for (const Bytes* p : parts) h = Hash(*p, h);
    return h;
}

struct Made // a car's or a rim's files
{
    Bytes lod, menu, pat;
    std::string error;
    std::vector<FullPicture> full;
};
std::mutex g_pictureLock;
std::vector<std::filesystem::path> g_pictureDirs; // PictureDirs
// (Windows' own calls: a C++ stream ends in the game's fclose, which leaves the file empty)
bool WriteAll(const std::filesystem::path& file, std::initializer_list<std::pair<const void*, uint32_t>> parts)
{
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool good = true;
    for (const auto& [data, size] : parts)
    {
        DWORD put = 0;
        good = good && WriteFile(h, data, size, &put, nullptr) && put == size;
    }
    CloseHandle(h);
    return good;
}
Made Kept(const std::filesystem::path& cache, uint64_t key, const std::function<Made()>& make)
{
    char name[24];
    snprintf(name, sizeof name, "%016llx.bin", (unsigned long long)key);
    const std::filesystem::path file = cache / name;
    Made m;
    // (its pictures in a folder beside it, there before the file is)
    std::filesystem::path pictures = cache / name;
    pictures.replace_extension(".pictures");
    struct Told { const std::filesystem::path& dir; ~Told() { std::error_code ec; if (std::filesystem::is_directory(dir, ec)) { std::lock_guard g(g_pictureLock); g_pictureDirs.push_back(dir); } } } told{ pictures };
    if (const auto b = cache.empty() ? std::nullopt : gt3r::read_host_file(Utf8(file)); b && b->size() > 12)
    {
        uint32_t n[3];
        memcpy(n, b->data(), 12);
        if (uint64_t(n[0]) + n[1] + n[2] + 12 == b->size())
        {
            const auto p = b->begin() + 12;
            m.lod.assign(p, p + n[0]), m.menu.assign(p + n[0], p + n[0] + n[1]), m.pat.assign(p + n[0] + n[1], b->end());
            return m;
        }
    }
    m = make();
    if (!m.error.empty() || cache.empty()) return m;
    std::error_code ec;
    std::filesystem::create_directories(cache, ec);
    if (!m.full.empty()) std::filesystem::create_directories(pictures, ec);
    for (const FullPicture& f : m.full)
        if (!WriteAll(pictures / (f.name + ".png"), { { f.file.data(), uint32_t(f.file.size()) } })) Log("mods: a picture could not be kept for the renderer");
    m.full.clear();
    const uint32_t n[3] = { uint32_t(m.lod.size()), uint32_t(m.menu.size()), uint32_t(m.pat.size()) };
    const bool good = WriteAll(file, { { n, 12 }, { m.lod.data(), n[0] }, { m.menu.data(), n[1] }, { m.pat.data(), n[2] } }); // (one cut short doesn't have the size its start says)
    if (!good) Log("mods: a made model could not be kept for the next start");
    return m;
}

Made MakeRim(const Rim& r, const Bytes& discRace, const Bytes& discMenu, const Bytes& race, const Bytes& menu)
{
    Made m;
    const auto one = [&](const Bytes& file, const Bytes& disc) {
        if (file.size() > 4 && !memcmp(file.data(), "MDLS", 4)) return file; // GT4's own kind
        Model model;
        if (!ReadGlb(file, model, m.error)) return Bytes{};
        Reshape(model, r);
        SeeCar(model);
        return MakeWheel(disc, model, m.error, &m.full);
    };
    m.lod = one(race, discRace);
    if (m.error.empty()) m.menu = one(menu, discMenu);
    if (m.error.empty() && (m.lod.empty() || m.menu.empty())) m.error = "its model is not there";
    NameWheel(m.lod, r.code), NameWheel(m.menu, r.code);
    return m;
}

std::vector<Lamp> Lamps(const gt3r::race::ModLamps& l, size_t list)
{
    std::vector<Lamp> out;
    if (l.lists[list])
        for (const auto& s : *l.lists[list]) out.push_back({ { s.pos[0], s.pos[1], s.pos[2] }, s.scale ? (*s.scale)[0] : 1 });
    return out;
}

// How big a car's race file may be: each car of a race has a place as big as the biggest one's. 3 MB where the memory GuestRamSizeInit
// (memory.cpp) made for them has it, else down to 2: with more than 46 cars, and beside a mod's track, which takes what is free.
// (Measured on four of the disc's tracks with 6 to 64 cars: nine places and a bit more than the cars, 1 MB more a car, and 22 MB.
// fits in src/game/runtime/grid_ext.c counts the same.)
uint32_t CarFileMost(bool tracks)
{
    constexpr uint32_t kMB = 1 << 20;
    const uint32_t ram = hal::GuestRamSize(), cars = uint32_t(std::max(gt4_grid_cars_host(), 6)), rest = (28 + cars) * kMB;
    if (ram <= 32 * kMB) return 0x96000;
    return tracks || ram <= rest ? 2 * kMB : std::clamp((ram - rest) / (2 * cars + 19) * 2 & ~0xFFFu, 2 * kMB, 3 * kMB);
}

// a car's model files from its donor's
Made MakeBody(const gt4r::db::ModCarDef& d, Made donor, const Bytes& rimRace, const Bytes& rimMenu, const std::filesystem::path& cache, uint32_t most)
{
    if (donor.lod.empty() || donor.menu.empty()) return donor.error = "its donor's files are not read", donor;
    if (!rimRace.empty())
    {
        Bytes a = WithWheel(donor.lod, rimRace), b = WithWheel(donor.menu, rimMenu);
        if (!a.empty() && !b.empty()) donor.lod = std::move(a), donor.menu = std::move(b);
    }
    if (!d.own_body()) return donor;
    const std::string raceFile = d.model_path(false, 0), menuFile = d.model_path(true, 0);
    const auto race = gt3r::read_host_file(raceFile), menu = gt3r::read_host_file(menuFile);
    if (!race || !menu) return donor.error = "cannot read " + (race ? menuFile : raceFile), donor;
    const bool roomy = hal::GuestRamSize() > 0x2000000; // (memory.cpp)
    const Bytes ini = Plain(Text(d.file) + " lift " + std::to_string(d.model_lift_mm()) + " most " + std::to_string(most));
    return Kept(cache, Hashed({ &donor.lod, &donor.menu, &*race, &*menu, &ini }), [&] {
        Made m;
        BodyOptions o;
        o.full = &m.full;
        o.roomy = roomy, o.most = most;
        o.lift = d.model_lift_mm() * 0.001f;
        for (const auto& [name, rgb] : d.paints)
        {
            const std::string n = gt3r::to_lower(name);
            o.paints.push_back({ rgb, n.find("metallic") != n.npos || n.find("silver") != n.npos || n.find("pearl") != n.npos || n.find("mica") != n.npos });
        }
        for (const auto& s : d.materials) o.materials.push_back({ gt3r::to_lower(s.name), s.ambient, s.diffuse, s.specular, s.emission, s.shininess, s.reflection });
        o.head = Lamps(d.lamps, 0), o.tail = Lamps(d.lamps, 1), o.brake = Lamps(d.lamps, 2);
        o.seat = d.seat, o.wheel = d.steering_wheel, o.wheelRadius = d.steering_wheel_mm.value_or(0) * 0.0005f;
        o.size[0] = d.width_mm.value_or(0) * 0.001f, o.size[1] = d.height_mm.value_or(0) * 0.001f, o.size[2] = d.length_mm.value_or(0) * 0.001f;
        if (roomy && d.model_race_pictures > 0) o.side = uint32_t(std::clamp(d.model_race_pictures, 64, 512));
        Model model;
        if (!ReadGlb(*race, model, m.error, d.parts)) return m;
        SeeCar(model);
        m.lod = MakeCar(donor.lod, model, o, m.pat, m.error);
        if (!m.error.empty()) return m;
        if (menuFile != raceFile)
        {
            model = {};
            if (!ReadGlb(*menu, model, m.error, d.parts)) return m;
            SeeCar(model);
        }
        Bytes inside;
        o.menu = true, o.side = 0, o.most = roomy ? 0x500000 : 0xB4000;
        m.menu = MakeCar(donor.menu, model, o, inside, m.error);
        return m;
    });
}

// ---- the menus' packs of pictures (.gpb, "gpb2"): { name, data, size, 0 } sorted by name, the names, the data
void AddToPack(Bytes& pack, std::map<std::string, Bytes> add)
{
    const auto u32 = [&](size_t at) { uint32_t v = 0; if (at + 4 <= pack.size()) memcpy(&v, &pack[at], 4); return v; };
    if (pack.size() < 16 || memcmp(pack.data(), "gpb2", 4)) return;
    const uint32_t n = u32(12);
    std::vector<std::pair<std::string, Bytes>> all;
    for (uint32_t i = 0; i < n; i++)
    {
        const size_t name = u32(16 + i * 16), at = u32(20 + i * 16), size = u32(24 + i * 16);
        if (name >= pack.size() || at + size > pack.size()) return;
        const char* text = reinterpret_cast<const char*>(&pack[name]);
        std::string s(text, strnlen(text, pack.size() - name));
        Bytes b(pack.begin() + at, pack.begin() + at + size);
        if (const auto it = add.find(s); it != add.end()) b = it->second, add.erase(it);
        all.emplace_back(std::move(s), std::move(b));
    }
    for (auto& a : add) all.push_back(a);
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    Bytes out(pack.begin(), pack.begin() + 16);
    const auto set = [&](size_t at, uint32_t v) { memcpy(&out[at], &v, 4); };
    out.resize(16 + all.size() * 16);
    set(12, uint32_t(all.size()));
    for (size_t i = 0; i < all.size(); i++)
    {
        set(16 + i * 16, uint32_t(out.size()));
        out.insert(out.end(), all[i].first.begin(), all[i].first.end());
        out.push_back(0);
    }
    for (size_t i = 0; i < all.size(); i++)
    {
        out.resize((out.size() + 15) & ~size_t(15));
        set(20 + i * 16, uint32_t(out.size())), set(24 + i * 16, uint32_t(all[i].second.size()));
        out.insert(out.end(), all[i].second.begin(), all[i].second.end());
    }
    out.resize((out.size() + 15) & ~size_t(15));
    pack = std::move(out);
}

std::set<uint32_t> g_courseIds; // their rows
std::vector<std::pair<std::string, std::filesystem::path>> g_films; // tracks' films: { label, file }
std::set<std::string> g_courseStands; // those whose races start from the grid
std::map<std::string, std::pair<std::string, std::string>> g_courses; // the mods' tracks: { name, the menus' line }
int g_room[2] = { 0x96000, 0xB4000 }; // gt4_car_room

// ---- one start's work
struct TextFile
{
    int priority;
    std::string mod, path, kind;
};

class Builder
{
public:
    Builder(const Reader& r, const std::filesystem::path& c, const std::filesystem::path& k) : read(r), cache(c), known(k) {}
    std::map<std::string, Bytes> out;

    void Run(const std::vector<TextFile>& files)
    {
        std::string list;
        for (const TextFile& f : files) list += f.mod + "\t" + f.path + "\n";
        static const char* const kMore[] = { "COURSE", "RACE", "DEFAULT_PARTS", "DEFAULT_PARAM", "ENEMY_CARS", "ARCADEINFO_NORMAL", "ARCADEINFO_TUNED", "ALLOW_ENTRY", "TUNER_LIST" };
        for (uint32_t t = 0; t < 34; t++) tables.push_back(gt4r::db::part_table_name(t));
        for (const char* t : kMore) tables.push_back(t);
        for (const char* l : { "american", "big5", "british", "french", "german", "italian", "japanese", "korean", "spanish" })
            for (const char* t : { "CAR_NAME_", "CAR_VARIATION_", "COURSE_NAME_", "VARIATION" }) tables.push_back(std::string(t) + l);

        SpecDb db(read, tables, tuners);
        newMakers = gt4r::db::ModMakers::read(list, makers, tuners, countries);
        for (const auto& s : newMakers.statuses())
        {
            if (!s.error.empty()) Log("mods: maker %s: %s", s.key.c_str(), s.error.c_str());
            for (const std::string& w : s.warnings) Log("mods: maker %s: %s", s.key.c_str(), w.c_str());
        }
        db.use(&newMakers);
        cars = gt4r::db::ModCars::build(db, list, makers);
        if (const std::string more = StandIns("cars", [&](const std::string& label) { return cars.def(label) != nullptr; }); !more.empty())
            cars = gt4r::db::ModCars::build(db, list + more, makers);
        for (const auto& s : cars.statuses())
        {
            if (standIns.count("cars/" + s.label) && s.file.rfind(Utf8(known), 0) == 0)
            {
                Log(s.loaded() ? "mods: car %s: its mod isn't there (or can't be used): a stand-in keeps the saves that have it working" : "mods: car %s: its mod isn't there, and no stand-in can be made: %s", s.label.c_str(), s.error.c_str());
                continue;
            }
            if (!s.loaded()) Log("mods: car %s is left out: %s (%s)", s.label.c_str(), s.error.c_str(), s.file.c_str());
            for (const std::string& w : s.warnings) Log("mods: car %s: %s", s.label.c_str(), w.c_str());
        }
        labels = cars.labels();
        for (const std::string& label : labels) g_donors[label] = cars.def(label)->donor;
        const gt4r::db::Labels* wheelLabels = db.labels("WHEEL");
        for (const TextFile& f : files)
            if (f.kind == "wheels")
                if (auto r = ReadRim(f.path))
                {
                    if (wheelLabels && wheelLabels->id(r->label)) Log("mods: rim %s is left out: the disc has a wheel of that label", r->label.c_str());
                    else rims[r->label] = *r;
                }
        std::istringstream more(StandIns("wheels", [&](const std::string& label) { return rims.count(label) != 0; }));
        for (std::string line; std::getline(more, line);)
            if (auto r = ReadRim(line.substr(line.find('\t') + 1)))
            {
                rims[r->label] = *r;
                Log("mods: rim %s: its mod isn't there: a stand-in keeps the saves that have it working", r->label.c_str());
            }
        Models(wheelLabels, std::any_of(files.begin(), files.end(), [](const TextFile& f) { return f.kind == "courses"; }));
        Tables(db);
        CarPictures();
        CarLists(db);
        std::map<std::string, Bytes> buttons, tiles;
        for (const auto& m : newMakers.makers()) Maker(db, m, buttons);
        for (const auto& [label, r] : rims) RimShop(r, tiles);
        Courses(db, files);
        for (const auto& [path, s] : scripts)
            if (s->good && s->changed) out[path] = s->Write();
        for (const char* path : { "projects/gtmode/US/NationRoot.gpb", "projects/arcade/US/MakerRoot.gpb", "projects/arcade/US/CarRoot.gpb" }) Pack(path, buttons);
        Pack("projects/gtmode/US/WheelShopRoot.gpb", tiles);

        g_makers = newMakers.makers();
        if (!g_makers.empty()) LongerLists();
        Remember();
        for (const std::string& label : labels)
            if (!standIns.count("cars/" + label)) Log("mods: new car: %s (%s)", cars.def(label)->name.c_str(), label.c_str());
        for (const auto& m : g_makers) Log("mods: new maker: %s", m.name.c_str());
        for (const auto& [label, r] : rims)
            if (!standIns.count("wheels/" + label)) Log("mods: new rim: %s%s", label.c_str(), r.forSale ? "" : " (not for sale)");
        std::vector<std::string> rimLabels;
        for (const auto& [label, r] : rims) rimLabels.push_back(label);
        const auto made = [&](const char* kind, const std::vector<std::string>& all) { return size_t(std::count_if(all.begin(), all.end(), [&](const std::string& l) { return !standIns.count(kind + l); })); };
        Log("mods: %zu new car(s), %zu new maker(s), %zu new rim(s), %zu new track(s)", made("cars/", labels), g_makers.size(), made("wheels/", rimLabels), courses);
    }

    const std::map<int, std::string> makers = Names(kMakers), tuners = Names(kTuners), countries = Names(kCountries);

private:
    using SpecDb = gt4r::db::SpecDb;
    const Reader& read;
    const std::filesystem::path& cache;
    const std::filesystem::path& known; // what the mods here before had: the game can't load a save with a car or rim it doesn't know
    std::set<std::string> standIns;     // "cars/<label>", "wheels/<label>": of those, the ones whose mod isn't there now
    std::vector<std::string> tables, labels;
    gt4r::db::ModMakers newMakers;
    gt4r::db::ModCars cars;
    std::map<std::string, Rim> rims; // by label
    size_t courses = 0;
    std::map<std::string, std::pair<Bytes, std::unique_ptr<Script>>> opened;
    std::map<std::string, Script*> scripts;

    // the files of the cars or rims known from before that no mod here has, as lines of a list
    std::string StandIns(const char* kind, const std::function<bool(const std::string&)>& here)
    {
        std::string list;
        std::error_code ec;
        for (auto it = std::filesystem::directory_iterator(known / kind, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec))
        {
            const std::string label = Utf8(it->path().stem());
            if (it->path().extension() != ".ini" || here(label)) continue;
            standIns.insert(std::string(kind) + "/" + label);
            list += "\t" + Utf8(known) + "/" + kind + "/" + label + ".ini\n";
        }
        return list;
    }
    // each car and rim of the mods kept, for the day its mod is gone: the same identity, name and figures, a disc car's looks
    void Remember()
    {
        const auto keep = [&](const char* kind, const std::string& label, const std::string& text) {
            const std::filesystem::path file = known / kind / (label + ".ini");
            if (Text(Utf8(file)) == text) return;
            std::error_code ec;
            std::filesystem::create_directories(file.parent_path(), ec);
            if (!WriteAll(file, { { text.data(), uint32_t(text.size()) } })) Log("mods: what saves need of %s could not be kept", label.c_str());
        };
        for (const auto& s : cars.statuses())
        {
            if (!s.loaded() || standIns.count("cars/" + s.label)) continue;
            std::string text = "; kept by the game: saves with this car load without its mod\n[car]\nlabel = " + s.label + "\n";
            bool in = true;
            std::istringstream lines(Text(s.file));
            for (std::string line; std::getline(lines, line);)
            {
                const std::string t(gt3r::trim(line));
                if (!t.empty() && t[0] == '[')
                {
                    const std::string section = gt3r::to_lower(t.substr(1, t.find(']') - 1));
                    in = section == "car" || section == "body" || section == "powertrain" || section == "drivetrain" || section == "tires" || section.rfind("raw.", 0) == 0;
                }
                if (in && !t.empty() && t[0] != ';' && t[0] != '#' && (unsigned char)t[0] != 0xEF) text += t + "\n";
            }
            keep("cars", s.label, text + "[dealer]\nfor_sale = no\n");
        }
        for (const auto& [label, r] : rims)
            if (!standIns.count("wheels/" + label)) keep("wheels", label, "; kept by the game: saves with this rim load without its mod\n[wheel]\nlabel = " + label + "\nmodel = disc:ruf_0003\nfor_sale = no\n");
    }

    Script& Open(const std::string& path)
    {
        if (const auto it = scripts.find(path); it != scripts.end()) return *it->second;
        auto& o = opened[path];
        o.first = read(path);
        o.second = std::make_unique<Script>(o.first);
        if (!o.second->good) Log("mods: %s isn't as expected: the menus' lists in it stay the disc's", path.c_str());
        return *(scripts[path] = o.second.get());
    }
    void AddPicture(const std::string& path, const Image& image, uint32_t w, uint32_t h, uint32_t colours)
    {
        if (!image.empty()) out[path] = MakePicture(image, w, h, colours);
    }
    void Pack(const char* path, const std::map<std::string, Bytes>& add)
    {
        if (add.empty()) return;
        if (Bytes b = read(path); !b.empty()) AddToPack(b, add), out[path] = std::move(b);
    }

    void Models(const gt4r::db::Labels* wheelLabels, bool tracks)
    {
        const Bytes wheelRace = read("wheel/lod/ruf_0003"), wheelMenu = read("wheel/menu/ruf_0003"); // what a rim's file starts from
        const auto file = [&](const std::string& from, const char* folder) {
            if (OfDisc(from)) return read(std::string(folder) + from.substr(5));
            auto b = gt3r::read_host_file(from);
            return b ? std::move(*b) : Bytes{};
        };
        std::map<std::string, Made> madeRims;
        std::vector<std::pair<std::string, std::future<Made>>> jobs;
        for (const auto& [label, r] : rims)
            jobs.emplace_back(label, std::async(std::launch::async, [&, r = r] {
                const Bytes race = file(r.race, "wheel/lod/"), menu = file(r.menu, "wheel/menu/");
                const Bytes shape = Plain(r.code + " " + std::to_string(r.depth) + " " + std::to_string(r.dish) + " " + std::to_string(r.lip));
                return Kept(cache, Hashed({ &wheelRace, &wheelMenu, &race, &menu, &shape }), [&] { return MakeRim(r, wheelRace, wheelMenu, race, menu); });
            }));
        for (auto& [label, job] : jobs)
        {
            Made m = job.get();
            if (!m.error.empty())
            {
                Log("mods: rim %s is left out: %s", label.c_str(), m.error.c_str());
                rims.erase(label);
                continue;
            }
            out["wheel/lod/" + rims[label].code] = m.lod, out["wheel/menu/" + rims[label].code] = m.menu;
            madeRims[label] = std::move(m);
        }
        jobs.clear();

        const auto finish = [&](size_t keep) {
            while (jobs.size() > keep)
            {
                const std::string label = jobs.front().first, code = model_code(label), disc = cars.disc_model(label);
                Made m = jobs.front().second.get();
                jobs.erase(jobs.begin());
                if (!m.error.empty()) // its donor's body then, under the name its rows have
                {
                    Log("mods: car %s: its own model can't be used: %s. It has %s's body", label.c_str(), m.error.c_str(), disc.c_str());
                    m.lod = read(RaceFile(disc)), m.menu = read("car/menu/" + disc), m.pat = read(RaceFile(disc) + ".pat");
                }
                if (RaceFile(disc) != "car/lod/" + disc) out["car/open/" + code] = m.lod, out["car/open/" + code + ".pat"] = m.pat;
                out["car/lod/" + code] = std::move(m.lod), out["car/menu/" + code] = std::move(m.menu), out["car/lod/" + code + ".pat"] = std::move(m.pat);
            }
        };
        const uint32_t most = CarFileMost(tracks);
        const size_t atOnce = std::clamp(std::thread::hardware_concurrency(), 2u, 8u);
        for (const std::string& label : labels)
        {
            const gt4r::db::ModCarDef d = *cars.def(label);
            if (!d.own_model()) continue;
            const std::string disc = cars.disc_model(label), code = model_code(label);
            Bytes rimRace, rimMenu; // in place of the donor's
            if (!d.wheel.empty())
            {
                if (const auto it = madeRims.find(d.wheel); it != madeRims.end()) rimRace = it->second.lod, rimMenu = it->second.menu;
                else if (wheelLabels && wheelLabels->id(d.wheel)) rimRace = read("wheel/lod/" + d.wheel), rimMenu = read("wheel/menu/" + d.wheel);
                if (rimRace.empty() || rimMenu.empty()) Log("mods: car %s: there is no rim \"%s\" (is its mod installed?): its donor's are kept", label.c_str(), d.wheel.c_str()), rimRace.clear();
                else
                {
                    // the rim a car comes on has its model's name, in its own files and beside them
                    NameWheel(rimRace, code), NameWheel(rimMenu, code);
                    out["wheel/lod/" + code] = rimRace, out["wheel/menu/" + code] = rimMenu;
                }
            }
            finish(atOnce - 1);
            // (an open car's race file, with its roof down and its seats, is in a folder of its own, and the race reads that one)
            const std::string race = RaceFile(disc);
            Made donor{ read(race), read("car/menu/" + disc), read(race + ".pat"), {} };
            jobs.emplace_back(label, std::async(std::launch::async, [this, d, most, donor = std::move(donor), rimRace, rimMenu] { return MakeBody(d, donor, rimRace, rimMenu, cache, most); }));
        }
        finish(0);
    }

    std::string RaceFile(const std::string& disc) { return (read("car/open/" + disc).empty() ? "car/lod/" : "car/open/") + disc; }

    static uint32_t RimRow(const std::string& label) { return gt4r::db::mod_row_id(label, "WHEEL", 0); }
    void Tables(SpecDb& db)
    {
        for (const std::string& name : tables)
        {
            const bool variation = name.rfind("VARIATION", 0) == 0, wheels = name == "WHEEL" && !rims.empty();
            const std::string path = SpecDb::kFolder + name;
            if ((cars.rows().count(name) || (variation && !labels.empty()) || wheels) && db.table(name))
            {
                gt4r::db::Table t = *db.table(name);
                cars.extend(name, t);
                if (wheels)
                {
                    std::vector<std::pair<uint32_t, Bytes>> rows;
                    for (const auto& [label, r] : rims) rows.emplace_back(RimRow(label), Bytes(t.width, 0));
                    t.add_rows(std::move(rows));
                }
                out[path + ".dbt"] = SpecDb::write(t);
            }
            if ((cars.label_lists().count(name) || wheels) && db.labels(name))
            {
                gt4r::db::Labels l = *db.labels(name);
                cars.extend(name, l);
                if (wheels)
                    for (const auto& [label, r] : rims) l.entries.emplace_back(r.code, RimRow(label));
                out[path + ".idi"] = SpecDb::write(std::move(l));
            }
        }
        for (const auto& [pool, added] : cars.pools())
            if (const gt4r::db::Strings* s = db.strings(pool); s && !added.empty())
            {
                gt4r::db::Strings all = *s;
                cars.extend(pool, all);
                out[SpecDb::kFolder + pool + ".sdb"] = SpecDb::write(all);
            }
        for (const auto& [code, b] : cars.car_files()) out[SpecDb::file_name("CARS", code)] = b;
        for (const auto& [row, b] : cars.race_files()) out[SpecDb::file_name("RACES", uint64_t(35) << 32 | row)] = b;
    }

    void CarPictures()
    {
        for (const std::string& label : labels)
        {
            const gt4r::db::ModCarDef& d = *cars.def(label);
            const std::string root = d.folder(), donor = d.body.empty() ? d.donor : d.body;
            const auto own = [&](const std::string& p) { return p.empty() ? Image{} : Picture(root + p); };
            const Image big = own(d.picture), thumb = own(d.thumb), logo = own(d.logo);
            const auto add = [&](const std::string& folder, const Image& image, uint32_t w, uint32_t h, uint32_t colours) {
                AddPicture(folder + label + ".img", image, w, h, colours);
                if (image.empty())
                    if (Bytes b = read(folder + donor + ".img"); !b.empty()) out[folder + label + ".img"] = std::move(b);
            };
            add("piece/car_pict/", big, 160, 100, 256);
            add("piece/car_mini/", thumb.empty() ? big : thumb, 56, 30, 16);
            AddPicture("piece/car_logo/" + label + ".img", logo.empty() ? Words(d.name, 640, 80) : logo, 640, 80, 16);
            AddPicture("piece/car_logo2/" + label + ".img", logo.empty() ? Words(d.name, 256, 90) : logo, 256, 90, 16);
        }
    }

    // the cars on the dealers' pages (those for sale) and on Arcade's (all)
    void CarLists(SpecDb& db)
    {
        if (labels.empty() || !db.table("GENERIC_CAR") || !db.labels("GENERIC_CAR")) return;
        Script &dealers = Open("projects/gtmode/US_carlist.adc"), &arcade = Open("projects/arcade/US_carlist.adc");
        const auto has = [](const Script& s, const char* module, const std::string& key) { const auto r = s.Module(module); return r && s.Static(r, key + "_carlist").has_value(); };
        const auto put = [&](Script& s, const char* module, const std::string& key, const std::string& label) { s.Count(module, key + "_carnum"), s.Put(module, key + "_carlist", label); };
        gt4r::db::Table all = *db.table("GENERIC_CAR");
        cars.extend("GENERIC_CAR", all);
        gt4r::db::Labels ids = *db.labels("GENERIC_CAR");
        cars.extend("GENERIC_CAR", ids);
        for (const std::string& label : labels)
        {
            if (standIns.count("cars/" + label)) continue;
            const auto id = ids.id(label);
            const gt4r::db::ByteSpan row = id ? all.row(*id) : gt4r::db::ByteSpan();
            if (row.size() < 0x18) continue;
            std::string brand, maker;
            if (const auto it = tuners.find(row[0x10]); it != tuners.end()) brand = it->second;
            if (const auto it = makers.find(row[0x0F]); it != makers.end()) maker = it->second;
            for (const auto& m : newMakers.makers())
                if (m.tuner == row[0x10]) brand = m.key;
            if (arcade.good)
                if (const std::string key = has(arcade, "CarData", brand) || maker.empty() ? brand : maker; !key.empty()) put(arcade, "CarData", key, label);
            const gt4r::db::ModCarDef& d = *cars.def(label);
            if (!d.for_sale || !dealers.good) continue;
            // the brand's dealer; a tuner's complete cars; else the maker's
            const bool sells = has(dealers, "NewCarData", brand) || has(dealers, "LegendCarData", brand);
            if (!sells && has(dealers, "CompleteCarData", brand))
            {
                put(dealers, "CompleteCarData", brand, label);
                continue;
            }
            const std::string key = sells || maker.empty() ? brand : maker;
            if (key.empty()) continue;
            if (d.list_new) put(dealers, "NewCarData", key, label);
            if (d.list_legendary) put(dealers, "LegendCarData", key, label);
        }
    }

    // a maker on its country's pages, with its pictures
    void Maker(SpecDb& db, const gt4r::db::ModMakerDef& m, std::map<std::string, Bytes>& buttons)
    {
        Script &mode = Open("projects/gtmode/gtmode.adc"), &arcade = Open("projects/arcade/arcade.adc");
        if (mode.good)
        {
            const auto r = mode.Module("NationData");
            std::string nation;
            for (const std::string& s : mode.Statics(r, "2")) // german2 = "DE", beside german_dealers
                if (const auto v = mode.Strings(r, s); v.size() == 1 && v[0] == m.country && mode.Static(r, s.substr(0, s.size() - 1) + "_dealers")) nation = s.substr(0, s.size() - 1);
            if (nation.empty()) Log("mods: maker %s: GT Mode has no country page for %s", m.key.c_str(), m.country.c_str());
            else
            {
                mode.Put("NationData", nation + "_dealers", m.key);
                mode.Same("NationData", m.key, nation + "_hall");
                mode.Nil("DealerData", m.key + "_subtuner");
            }
        }
        if (arcade.good)
        {
            const auto page = arcade.Module("MakerRoot");
            for (const std::string& s : arcade.Statics(page, "_nation_list2"))
            {
                const auto codes = arcade.Strings(page, s), nations = arcade.Strings(page, s.substr(0, s.size() - 1));
                for (size_t i = 0; i < codes.size() && i < nations.size(); i++)
                    if (codes[i] == m.country) arcade.Put("MakerData", nations[i] + "_makers", m.key);
            }
        }
        // what its pages have beside its pictures: those of a maker of the same country
        std::string like = "ruf";
        if (const gt4r::db::Table* t = db.table("GENERIC_CAR"))
            for (size_t i = 0; i < t->size(); i++)
            {
                const auto row = t->row_at(i);
                const auto key = row.size() >= 0x18 && row[0x0E] == uint32_t(m.country_number) ? tuners.find(row[0x10]) : tuners.end();
                if (key == tuners.end() || read("projects/gtmode/US/" + key->second + ".gpb").empty() || read("piece/tuner_screen/" + key->second + ".strb").empty()) continue;
                like = key->second;
                break;
            }
        for (const auto& [folder, ending] : { std::pair{ "projects/gtmode/US/", ".gpb" }, { "projects/arcade/US/", ".gpb" }, { "piece/tuner_screen/", ".strb" }, { "piece/tuneshop_left/", ".img" } })
            if (Bytes b = read(std::string(folder) + like + ending); !b.empty()) out[std::string(folder) + m.key + ending] = std::move(b);
        const std::string root = m.folder();
        // the two pictures across its dealer page (they fade into each other), in the places of the other maker's
        if (const auto it = out.find("piece/tuner_screen/" + m.key + ".strb"); it != out.end() && !m.banner.empty())
        {
            const Image first = Picture(root + m.banner), second = m.banner2.empty() ? first : Picture(root + m.banner2);
            Bytes& page = it->second;
            uint32_t n = 0;
            for (size_t at = 0; at + 0x80 < page.size(); at += 16)
            {
                uint32_t size, dims;
                memcpy(&size, &page[at + 12], 4), memcpy(&dims, &page[at + 0x60], 4);
                if (memcmp(&page[at], "Tex1", 4) || at + size > page.size()) continue;
                const Image& own = n++ ? second : first;
                Bytes made = own.empty() || dims != (182u << 16 | 640u) ? Bytes{} : MakePicture(own, 640, 182, 256);
                if (made.size() > size && std::all_of(made.begin() + size, made.end(), [](uint8_t v) { return !v; })) // (only its padding is longer)
                    made.resize(size), memcpy(&made[12], &size, 4);
                if (!made.empty() && made.size() <= size) std::copy(made.begin(), made.end(), page.begin() + at);
                else Log("mods: maker %s: its page's picture %u is another maker's (%zu, %u bytes)", m.key.c_str(), n, made.size(), size);
                at += size - 16;
            }
        }
        Image logo = m.logo.empty() ? Image{} : Picture(root + m.logo), icon = m.icon.empty() ? logo : Picture(root + m.icon);
        if (logo.empty()) logo = Words(m.name, 378, 135);
        if (icon.empty()) icon = Words(m.name, 128, 64);
        AddPicture("piece/tuner_logo/" + m.key + ".img", logo, 378, 135, 256);
        AddPicture("piece/tuneshop_logo/" + m.key + ".img", logo, 378, 135, 256);
        AddPicture("piece/tuner_logo2/" + m.key + ".img", icon, 128, 64, 256);
        buttons["image/piece/tuner_logo2/" + m.key + ".png"] = out["piece/tuner_logo2/" + m.key + ".img"];
    }

    // ---- new tracks (mod_courses.h)
    void Courses(SpecDb& db, const std::vector<TextFile>& files)
    {
        const gt4r::db::Table* rows = db.table("COURSE");
        const gt4r::db::Labels* ids = db.labels("COURSE");
        const gt4r::db::Strings* texts = db.strings("UnistrDB");
        if (!rows || !ids || !texts) return;
        std::map<std::string, Course> all; // (the highest priority's is the last of a label, and stays)
        const auto take = [&](const std::string& path) {
            std::string error;
            const std::filesystem::path file(std::u8string(path.begin(), path.end()));
            auto c = ReadCourse(file, error);
            if (c && ids->id(c->label)) error = "the disc has a track of that label";
            else if (c && !ids->id(c->base)) error = "there is no track \"" + c->base + "\" on the disc";
            if (!error.empty()) Log("mods: track %s is left out: %s", Utf8(file.stem()).c_str(), error.c_str());
            else all[c->label] = std::move(*c);
        };
        for (const TextFile& f : files)
            if (f.kind == "courses") take(f.path);
        std::istringstream more(StandIns("courses", [&](const std::string& label) { return all.count(label) != 0; }));
        for (std::string line; std::getline(more, line);) take(line.substr(line.find('\t') + 1));
        if (all.empty()) return;

        gt4r::db::Table table = *rows;
        gt4r::db::Labels list = *ids;
        gt4r::db::Strings names = *texts;
        cars.extend("UnistrDB", names);
        std::set<uint32_t> used;
        for (const auto& e : ids->entries) used.insert(e.second);
        std::map<std::string, std::map<std::string, Bytes>> packs;
        const uint64_t ram = hal::GuestRamSize(), most = ram > (72u << 20) ? ram - (56u << 20) : 0xAC8000; // what the rest of the game needs stays free
        for (const auto& [label, c] : all)
        {
            const bool gone = standIns.count("courses/" + label) != 0;
            std::string error;
            const MadeCourse m = MakeCourse(c, MakePicture(CourseLogo(c, 152, 49), 152, 49, 256), read, cache, most, error);
            if (!error.empty())
            {
                Log("mods: track %s is left out: %s", label.c_str(), error.c_str());
                continue;
            }
            const auto like = table.row(*ids->id(c.hasBase ? c.base : "tsukuba"));
            Bytes row(like.begin(), like.end());
            if (row.size() < 0x14) return;
            if (c.surface) row[0x10] = *c.surface;
            if (c.cars) row[0x11] = uint8_t(c.cars);
            else if (!c.hasBase) row[0x11] = 6;
            uint32_t id = gt4r::db::mod_row_id(label, "COURSE", 0);
            while (!used.insert(id).second) id = 0x40000000u | ((id + 1) & 0x3FFFFFFFu);
            const uint8_t surface = row[0x10];
            const uint32_t text = uint32_t(names.strings.size()); // the row starts with its label's place among the texts: its files' name
            names.strings.push_back(label);
            memcpy(row.data(), &text, 4);
            table.add_rows({ { id, std::move(row) } });
            list.entries.emplace_back(label, id);
            AddCourseFile("crs/" + label, m.file, m.size);
            out["crs/" + label + ".ad"] = m.drivers;
            g_courses[label] = { c.name, c.text };
            if (!c.film.empty() && !gone)
            {
                std::error_code none;
                const auto film = c.root / std::filesystem::path(std::u8string(c.film.begin(), c.film.end()));
                if (c.film.find("..") == c.film.npos && std::filesystem::file_size(film, none) > 0 && !none) g_films.emplace_back(label, film);
                else Log("mods: track %s: its film %s can't be read", label.c_str(), c.film.c_str());
            }
            if (SharpRunUp(m.line)) g_courseStands.insert(label), Log("mods: track %s: a sharp turn before the line: races and time trials start from the grid", label.c_str());
            g_courseIds.insert(gt4r::db::mod_row_id(label, "COURSE", 0));
            CoursePictures(c, m, surface, packs, gone);
            if (gone)
            {
                Log("mods: track %s: its mod isn't there: a stand-in keeps the saves that have it working", label.c_str());
                continue;
            }
            courses++;
            Log("mods: new track: %s (%s), %.1f km, %llu MB", c.name.c_str(), label.c_str(), m.lap / 1000, (unsigned long long)(m.size >> 20));
            const std::string kept = "; kept by the game: saves with this track load without its mod\n[course]\nname = " + c.name + "\nbase = " + c.base + "\n";
            const std::filesystem::path file = known / "courses" / (label + ".ini");
            std::error_code ec;
            if (Text(Utf8(file)) == kept) continue;
            std::filesystem::create_directories(file.parent_path(), ec);
            if (!WriteAll(file, { { kept.data(), uint32_t(kept.size()) } })) Log("mods: what saves need of %s could not be kept", label.c_str());
        }
        out[SpecDb::kFolder + std::string("UnistrDB.sdb")] = SpecDb::write(names);
        out[SpecDb::kFolder + std::string("COURSE.dbt")] = SpecDb::write(table);
        out[SpecDb::kFolder + std::string("COURSE.idi")] = SpecDb::write(std::move(list));
        for (const auto& [path, pictures] : packs) Pack(path.c_str(), pictures);
    }
    static Image CourseLogo(const Course& c, int w, int h)
    {
        const Image own = c.logo.empty() || c.logo.find("..") != c.logo.npos ? Image{} : Picture(Utf8(c.root) + "/" + c.logo);
        return own.empty() ? Words(c.name, w, h) : own;
    }
    // The race's road sign as the disc's tracks have it, from a track of the same kind: the mod's photograph and logo on it
    Bytes CourseSign(const std::string& kind, const Image& photo, const Image& logo)
    {
        const char* like = kind == "world" ? "motegi" : kind == "city" ? "capri" : kind == "dirt" ? "icerace" : "autumn";
        const Bytes file = read(std::string("piece/crs_pict/") + like + ".img");
        Image sign = hal::rygar::ReadPicture(file);
        if (sign.w != 456 || sign.h != 235) return {}; // (another disc's)
        constexpr uint32_t kX = 21, kY = 58, kW = 408, kH = 116; // the photograph's place
        // as much of the photograph as has the place's shape, from its middle
        Image part = photo;
        const uint32_t w = std::min(photo.w, uint32_t(uint64_t(photo.h) * kW / kH)), h = std::min(photo.h, uint32_t(uint64_t(photo.w) * kH / kW));
        part = Resize(hal::rygar::Crop(photo, (photo.w - w) / 2, (photo.h - h) / 2, w, h), kW, kH);
        const double fit = std::min({ 1.0, 172.0 / logo.w, 92.0 / logo.h });
        const Image name = Resize(logo, uint32_t(logo.w * fit), uint32_t(logo.h * fit));
        const uint32_t x0 = kX + kW - 12 - name.w, y0 = kY + (kH - name.h) / 2 + 6;
        for (uint32_t y = 0; y < kH; y++)
            for (uint32_t x = 0; x < kW; x++)
            {
                uint8_t* p = &sign.rgba[(size_t(y + kY) * sign.w + x + kX) * 4];
                memcpy(p, &part.rgba[(size_t(y) * kW + x) * 4], 3), p[3] = 255;
            }
        for (uint32_t y = 0; y < name.h; y++)
            for (uint32_t x = 0; x < name.w; x++)
            {
                uint8_t* p = &sign.rgba[(size_t(y + y0) * sign.w + x + x0) * 4];
                const uint8_t* n = &name.rgba[(size_t(y) * name.w + x) * 4];
                for (int k = 0; k < 3; k++) p[k] = uint8_t((n[k] * n[3] + p[k] * (255 - n[3])) / 255);
            }
        return MakePicture(sign, sign.w, sign.h, 256);
    }
    void CoursePictures(const Course& c, const MadeCourse& m, uint8_t surface, std::map<std::string, std::map<std::string, Bytes>>& packs, bool gone)
    {
        struct Page { const char *kind, *arcade, *mode, *pack; };
        static const Page kPages[] = { { "world", "real_crslist", "RealCircuitList", "RealCircuit" }, { "city", "city_crslist", "CityCourseList", "CityCourse" },
            { "dirt", "dirt_crslist", "DirtAndSnowList", "DirtAndSnow" }, { "original", "road_crslist", "RoadTrackList", "RoadTrack" } };
        const std::string kind = c.category.empty() ? surface >= 2 ? "dirt" : "original" : c.category;
        const Page* page = std::find_if(std::begin(kPages), std::end(kPages) - 1, [&](const Page& p) { return kind == p.kind; });

        const auto own = [&](const std::string& p) { return p.empty() || p.find("..") != p.npos ? Image{} : Picture(Utf8(c.root) + "/" + p); };
        const Image logo = own(c.logo), map = own(c.map), photo = own(c.photo), thumb = own(c.thumb);
        const auto drawn = [&](const Image& mine, uint32_t w, uint32_t h, uint32_t colours) { return MakePicture(mine.empty() ? DrawMap(m.line, w, h) : mine, w, h, colours); };
        const auto name = [&](uint32_t w, uint32_t h) { return logo.empty() ? Words(c.name, int(w), int(h)) : logo; };
        // without a photograph: the way round on a dark ground
        const auto view = [&](const Image& mine, uint32_t w, uint32_t h) {
            if (!mine.empty()) return mine;
            Image i = DrawMap(m.line, w, h);
            for (size_t k = 0; k + 3 < i.rgba.size(); k += 4)
            {
                const int a = i.rgba[k + 3], y = int(k / 4 / w);
                const int ground[3] = { 22 + 14 * y / int(h), 30 + 18 * y / int(h), 44 + 26 * y / int(h) };
                for (int n = 0; n < 3; n++) i.rgba[k + n] = uint8_t((i.rgba[k + n] * a + ground[n] * (255 - a)) / 255);
                i.rgba[k + 3] = 255;
            }
            return i;
        };
        const std::string& l = c.label;
        // a logo as big as it is, as the disc's are (up to 176 by 96; the widths in eights): it was squeezed into the smallest one's shape
        const double fit = logo.empty() ? 1 : std::min({ 1.0, 176.0 / logo.w, 96.0 / logo.h });
        const uint32_t lw = logo.empty() ? 152 : std::max(8u, (uint32_t(std::lround(logo.w * fit)) + 7) / 8 * 8), lh = logo.empty() ? 49 : std::max(8u, uint32_t(std::lround(logo.h * fit)));
        const Bytes small = MakePicture(name(lw, lh), lw, lh, logo.empty() ? 16 : 256), mini = MakePicture(view(thumb.empty() ? photo : thumb, 88, 44), 88, 44, 256), way = drawn(map, 184, 180, 16);
        out["piece/crs_logo/" + l + ".img"] = small, out["piece/crs_mini/" + l + ".img"] = mini, out["piece/crs_map/" + l + ".img"] = way;
        // (a photograph with see-through parts is a whole sign already)
        bool whole = photo.empty();
        for (size_t i = 3; i < photo.rgba.size() && !whole; i += 4 * 64) whole = photo.rgba[i] < 128;
        if (const Bytes sign = whole ? Bytes{} : CourseSign(page->kind, photo, name(152, 49)); !sign.empty()) out["piece/crs_pict/" + l + ".img"] = sign;
        else if (const Bytes b = read("piece/crs_pict/autumn.img"); b.size() > 0x80)
        {
            uint32_t at = 0;
            uint16_t size[2] = {};
            memcpy(&at, &b[0x1C], 4);
            if (at + 12 <= b.size()) memcpy(size, &b[at + 8], 4);
            if (size[0] && size[1] && size[0] <= 1024 && size[1] <= 1024) out["piece/crs_pict/" + l + ".img"] = MakePicture(view(photo, size[0], size[1]), size[0], size[1], 256);
        }
        if (gone) return;
        auto& arcade = packs["projects/arcade/US/CourseRoot.gpb"];
        arcade["image/piece/crs_logo/" + l + ".png"] = small, arcade["image/piece/crs_mini/" + l + ".png"] = mini, arcade["image/piece/crs_map/" + l + ".png"] = way;
        auto& mode = packs["projects/gtmode/US/" + std::string(page->pack) + ".gpb"];
        mode["image/piece/crs_logo/" + l + ".png"] = small, mode["image/piece/crs_map_l/" + l + ".png"] = drawn(map, 400, 300, 16);
        mode["image/gtmode/course/img_" + l + ".png"] = MakePicture(view(photo, 584, 180), 584, 180, 256);

        const float length = c.length > 0 ? c.length : m.lap, height = c.height > 0 ? c.height : m.climb;
        for (const char* project : { "projects/arcade/arcade.adc", "projects/gtmode/gtmode.adc" })
        {
            Script& s = Open(project);
            if (s.good && !s.PutCourse("CourseData", page->arcade, "akasaka", l, length, height)) Log("mods: track %s could not be put in the lists of %s", l.c_str(), project);
        }
        Script& career = Open("projects/gtmode/gtmode.adc");
        if (career.good && !career.PutCoursePage("EventData", page->mode, "CourseEvents", "autumn", l)) Log("mods: track %s could not be put on GT Mode's page", l.c_str());
    }

    // a rim on its maker's page of GT Auto's rim shop
    void RimShop(const Rim& r, std::map<std::string, Bytes>& tiles)
    {
        const Image image = r.picture.empty() || OfDisc(r.picture) ? Image{} : Picture(r.picture);
        Bytes tile;
        if (image.empty() && OfDisc(r.menu)) tile = read("piece/wheel_mini/" + r.menu.substr(5) + ".img");
        if (tile.empty()) tile = MakePicture(image.empty() ? Words(r.label, 64, 64) : image, 64, 64, 256);
        out["piece/wheel_mini/" + r.code + ".img"] = tile;
        if (!r.forSale) return;
        Script& mode = Open("projects/gtmode/gtmode.adc");
        if (!mode.good) return;
        const std::string want = gt3r::data::maker_match_key(r.brand);
        std::string key, first;
        for (std::string s : mode.Statics(mode.Module("WheelData"), "_carlist"))
        {
            s.resize(s.size() - 8);
            if (s.rfind("used", 0) == 0) continue; // (the used rims, by the week)
            if (first.empty()) first = s;
            if (s.size() >= 2 && !want.empty() && (want.compare(0, s.size(), s) == 0 || s.compare(0, want.size(), want) == 0)) key = s;
        }
        if (key.empty())
        {
            key = first;
            Log("mods: rim %s: the rim shop has no page for \"%s\": it is sold on %s's", r.label.c_str(), r.brand.c_str(), key.c_str());
        }
        if (key.empty()) return;
        tiles["image/piece/wheel_mini/" + r.code + ".png"] = tile;
        mode.Put("WheelData", key + "_carlist", r.code);
    }
};
}

ModInfo mods::ReadModInfo(const std::filesystem::path& folder)
{
    ModInfo info;
    const std::string text = Text(Utf8(folder / "mod.ini"));
    info.any = !text.empty();
    const IniDocument ini = IniDocument::parse(text);
    for (const auto& s : ini.sections())
        for (const auto& [key, raw] : s.entries)
        {
            if (s.name != "mod" && !s.name.empty()) continue; // (the [mod] line can be left out: docs/MODS.md)
            const std::string v(gt3r::trim(raw.substr(0, raw.find(';'))));
            if (key == "priority") info.priority = atoi(v.c_str());
            if (key != "discs" || v.empty()) continue;
            bool named = false, only = false, without = false; // "us, SCUS-97328" or "!eu"
            for (size_t at = 0; at <= v.size();)
            {
                const size_t end = std::min(v.find(',', at), v.size());
                std::string one;
                bool no = false;
                for (char c : v.substr(at, end - at))
                    if (c == '!') no = true;
                    else if (isalnum((unsigned char)c)) one.push_back(char(tolower(c)));
                if (!one.empty() && !no) only = true;
                if (one == "us" || one == "scus97328") (no ? without : named) = true;
                at = end + 1;
            }
            info.ours = !without && (!only || named);
        }
    return info;
}

std::string mods::DonorOf(const std::string& label)
{
    const auto it = g_donors.find(label);
    return it == g_donors.end() ? "" : it->second;
}

std::vector<std::filesystem::path> mods::PictureDirs()
{
    std::lock_guard g(g_pictureLock);
    return g_pictureDirs;
}

std::map<std::string, Bytes> mods::BuildCars(const std::filesystem::path& dir, const Reader& read, const std::filesystem::path& cache)
{
    std::vector<TextFile> files;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(dir, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
    {
        const std::string kind = gt3r::to_lower(Utf8(it->path().parent_path().filename()));
        if (!it->is_regular_file(ec) || gt3r::to_lower(Utf8(it->path().extension())) != ".ini" || (kind != "cars" && kind != "makers" && kind != "wheels" && kind != "courses")) continue;
        const std::filesystem::path root = it->path().parent_path().parent_path();
        const ModInfo info = ReadModInfo(root);
        const std::string mod = gt3r::to_lower(Utf8(root.lexically_relative(dir)));
        if (info.ours) files.push_back({ info.priority, mod, Utf8(root) + "/" + kind + "/" + Utf8(it->path().filename()), kind });
        else Log("mods: %s is for other discs: left out", Utf8(it->path().lexically_relative(dir)).c_str());
    }
    const std::filesystem::path known = cache.parent_path() / "mods_known";
    if (files.empty() && !std::filesystem::is_directory(known, ec)) return {};
    // the highest priority's last: it wins
    std::stable_sort(files.begin(), files.end(), [](const TextFile& a, const TextFile& b) { return a.priority != b.priority ? a.priority < b.priority : a.mod != b.mod ? a.mod < b.mod : a.path < b.path; });
    const ULONGLONG started = GetTickCount64();
    Builder b(read, cache, known);
    if (b.makers.empty() || b.tuners.empty())
    {
        Log("mods: the game's list of makers is not there: no new cars");
        return {};
    }
    try
    {
        b.Run(files);
    }
    catch (const std::exception& e)
    {
        Log("mods: the new cars are left out: %s", e.what());
        g_makers.clear();
        return {};
    }
    size_t bytes = 0;
    for (const auto& [path, f] : b.out)
    {
        bytes += f.size();
        for (int menu = 0; menu < 2; menu++)
            if ((path.rfind(menu ? "car/menu/" : "car/lod/", 0) == 0 || (!menu && path.rfind("car/open/", 0) == 0)) && !path.ends_with(".pat")) g_room[menu] = std::max(g_room[menu], int((f.size() + 0xFFF) & ~size_t(0xFFF)));
    }
    if (const char* dump = getenv("GT4_MADE_DUMP")) // (tests: a folder to write the made files to)
        for (const auto& [path, f] : b.out)
        {
            std::error_code ec;
            const auto to = std::filesystem::path(dump) / path;
            std::filesystem::create_directories(to.parent_path(), ec);
            std::ofstream(to, std::ios::binary).write(reinterpret_cast<const char*>(f.data()), std::streamsize(f.size()));
        }
    Log("mods: %zu files made for them (%zu KB) in %llu ms", b.out.size(), bytes / 1024, GetTickCount64() - started);
    return std::move(b.out);
}

// how big a car's file may be, in a race (0) or the menus (1): the size of the places the game keeps them in
extern "C" int GT4_GAME_ABI gt4_car_room(int menu) { return g_room[menu != 0]; }

// how far a car's pop-up headlamps are up, 0 to 1 (src/game/runtime/model_render.c): they take kRaise seconds to follow
// its lights. A car not seen for a while, or for the first time, has them where they belong. (car: its model's address)
extern "C" float GT4_GAME_ABI gt4_popup_open(int car, int on)
{
    using Clock = std::chrono::steady_clock;
    struct State { Clock::time_point seen; float open; };
    constexpr float kRaise = 0.7f, kForget = 1.0f;
    static std::mutex lock;
    static std::map<int, State> states;
    const auto now = Clock::now();
    static const bool cycle = getenv("GT4_POPUP_TEST") != nullptr; // (to see them move: two seconds up, two down)
    if (cycle) on = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count() / 2 & 1;
    const float to = on ? 1.0f : 0.0f;
    std::lock_guard g(lock);
    const auto [it, fresh] = states.try_emplace(car, State{ now, to });
    State& s = it->second;
    const float passed = std::chrono::duration<float>(now - s.seen).count();
    s.seen = now;
    if (fresh || passed > kForget) s.open = to;
    else s.open = to > s.open ? std::min(to, s.open + passed / kRaise) : std::max(to, s.open - passed / kRaise);
    return s.open * s.open * (3 - 2 * s.open);
}

// ---- the game's side (src/game/override/race/unit_004271E8, ui/mProject/func_00229D40.cpp)
// the program's list of makers (0) or tuners (1) with the mods' at its end, or null: no more than the disc's
extern "C" const void* GT4_GAME_ABI gt4_mod_makers(int which, int* count)
{
    if (g_makers.empty() || !g_given[which]) return nullptr;
    if (count) *count = int(g_lists[which].size()) - 2;
    return g_given[which];
}
// a mod maker's name and its page's line, or null
extern "C" const char* GT4_GAME_ABI gt4_mod_text(const char* table, const char* key)
{
    const bool doc = !strcmp(table, "TunerDoc");
    if (doc || !strcmp(table, "TunerName"))
        for (const auto& m : g_makers)
            if (m.key == key) return ForGame(doc && !m.description.empty() ? m.description : m.name);
    if (!g_courses.empty())
    {
        const bool info = !strncmp(key, "CRSINFO|", 8);
        if (info || !strncmp(table, "CourseName", 10))
            if (const auto it = g_courses.find(info ? key + 8 : key); it != g_courses.end()) return ForGame(info ? it->second.second : it->second.first);
    }
    return nullptr;
}
#endif

// a mod's track, by either half of its key in the game's list of what a save has opened (func_0042EA80)
extern "C" int GT4_GAME_ABI gt4_mod_course(unsigned low, unsigned high) { return g_courseIds.count(low) || g_courseIds.count(high); }
bool mods::CourseStands(const char* label) { return label && g_courseStands.count(label); }
// a mod's film, by the game's path for it ("/mpeg/preview/<track>"): a place past any disc's end, and its size
constexpr uint32_t kFilms = 0x60000000;
extern "C" int GT4_GAME_ABI gt4_mod_film(const char* path, int* sector, int* size)
{
    if (!path || g_films.empty()) return 0;
    std::string name = path;
    name.erase(0, name.find_last_of("/\\") + 1);
    name.resize(std::min(name.size(), name.find('.')));
    for (size_t i = 0; i < g_films.size(); i++)
        if (g_films[i].first == name)
        {
            std::error_code ec;
            const uint64_t bytes = std::filesystem::file_size(g_films[i].second, ec);
            if (ec || !bytes || bytes > (256u << 20)) return 0;
            *sector = int(kFilms + i), *size = int(bytes);
            return 1;
        }
    return 0;
}
const std::filesystem::path* mods::FilmFile(uint32_t sector) { return sector >= kFilms && sector - kFilms < g_films.size() ? &g_films[sector - kFilms].second : nullptr; }
bool mods::AnyCourse() { return !g_courses.empty(); }
// a mod's track, by its label: without a film for Arcade's page of tracks it gets a plain ground
extern "C" int GT4_GAME_ABI gt4_mod_course_label(const char* label, int length) { return length > 0 && g_courses.count(std::string(label, size_t(length))); }
