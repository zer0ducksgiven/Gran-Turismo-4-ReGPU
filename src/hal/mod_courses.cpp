// New tracks (mod_courses.h). A mod's course is a recipe, GT4 Revisited's: a course of the disc to start from, and parts of
// it taken from other courses or from the mod's own course files. The slots of a course file and which of them belong
// together are described in docs/formats/course.md there (MIT, src/hal/gt4r/LICENSE).
#include "hal/mod_courses.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <windows.h>

#include "hal/game_abi.h"
#include "hal/gt4r/compat.h"
#include "hal/memory.h"
#include "hal/mod_car4.h"
#include "hal/mod_scenery.h"
#include "host/log.h"

namespace
{
using namespace mods;
constexpr int kSlots = 64, kScenery = 1, kEnvironment = 32, kMap = 33, kLogo = 49, kRoad = 55;

template <class T> T Get(const Bytes& d, size_t at)
{
    T v{};
    if (at + sizeof v <= d.size()) memcpy(&v, &d[at], sizeof v);
    return v;
}
std::string Utf8(const std::filesystem::path& p) { const auto s = p.generic_u8string(); return std::string(s.begin(), s.end()); }

struct Part
{
    const char* name;
    std::vector<int> slots;
};
const std::vector<Part>& Parts()
{
    static const std::vector<Part> parts = {
        { "scenery", { 1, 2, 3, 4, 7, 8, 29, 37, 43 } }, { "reflection_scenery", { 5, 6 } }, { "road_reflection", { 9, 10, 13, 14, 50 } },
        { "after_cars", { 17, 18, 19, 20 } }, { "sky", { 21, 23, 24 } }, { "backdrop", { 22 } }, { "smoke", { 26, 42 } },
        { "road", { 27, 33, 44, 45, 46, 47, 48, 49, 51, 52, 53, kRoad } }, { "billboards", { 30 } }, { "environment", { kEnvironment } },
        { "ambience", { 35 } }, { "effects", { 38, 39, 40 } }
    };
    return parts;
}
// Of the road part, what every course of the disc has and the game's race starts from without asking: the cameras round the
// car (45, 46: not used) and the camera's own motions (52, 53: the same on most courses). A road without them has the base's
constexpr int kKeptWithoutOwn[] = { 45, 46, 52, 53 };

using Sections = std::map<int, Bytes>;
bool ReadSections(const Bytes& d, Sections& out, std::string& error)
{
    if (d.size() < kSlots * 4) return error = "is not a course file", false;
    std::vector<uint32_t> at;
    for (int s = 1; s < kSlots; s++)
        if (const uint32_t v = Get<uint32_t>(d, s * 4)) at.push_back(v);
    std::sort(at.begin(), at.end());
    if (at.empty() || at.front() != kSlots * 4 || at.back() >= d.size()) return error = at.empty() || at.front() != 192 ? "is not a course file" : "is a course of GT4 Prologue, which can't be used here", false;
    for (int s = 1; s < kSlots; s++)
        if (const uint32_t v = Get<uint32_t>(d, s * 4))
        {
            const auto next = std::upper_bound(at.begin(), at.end(), v);
            out[s].assign(d.begin() + v, next == at.end() ? d.end() : d.begin() + *next);
        }
    return true;
}

// a file of the mod's, never one outside its folder
bool Inside(const std::string& p) { return !p.empty() && p.find("..") == p.npos && p.find(':') == p.npos && p[0] != '/' && p[0] != '\\'; }
bool IsFile(const std::string& v) { return v.find('/') != v.npos || v.find('.') != v.npos; }

bool SetWet(Bytes& road, bool wet)
{
    const size_t n = Get<uint16_t>(road, 0x48), at = Get<uint32_t>(road, 0x78);
    if (at + n * 12 > road.size()) return false;
    for (size_t i = 0; i < n; i++) road[at + i * 12 + 7] = uint8_t(wet ? road[at + i * 12 + 7] | 2 : road[at + i * 12 + 7] & ~2);
    return true;
}

// The road's own numbers all inside its section: a file cut short must not be walked past its end
bool RoadIsWhole(const Bytes& r)
{
    if (r.size() < 0xA0 || memcmp(r.data(), "RNW4", 4)) return false;
    const auto fits = [&](size_t count, size_t pointer, size_t each, bool wide = false) {
        const size_t n = wide ? Get<uint32_t>(r, count) : Get<uint16_t>(r, count);
        return !n || Get<uint32_t>(r, pointer) + n * each <= r.size();
    };
    if (!fits(0x3A, 0x5C, 16) || !fits(0x3C, 0x60, 0x28) || !fits(0x3E, 0x64, 2) || !fits(0x44, 0x70, 0x20) || !fits(0x46, 0x74, 16) ||
        !fits(0x48, 0x78, 12) || !fits(0x4A, 0x7C, 16) || !fits(0x4E, 0x84, 16) || !fits(0x88, 0x8C, 2, true) || !fits(0x52, 0x90, 16) || !fits(0x54, 0x9C, 0x20))
        return false;
    const size_t vertices = Get<uint16_t>(r, 0x46), triangles = Get<uint16_t>(r, 0x48), at = Get<uint32_t>(r, 0x78);
    for (size_t i = 0; i < triangles; i++)
        for (int k = 0; k < 3; k++)
            if (Get<uint16_t>(r, at + i * 12 + k * 2) >= vertices) return false;
    for (size_t i = 0, n = Get<uint16_t>(r, 0x4A), c = Get<uint32_t>(r, 0x7C); i < n; i++)
        if (Get<uint32_t>(r, c + i * 16 + 12) + size_t(Get<uint16_t>(r, c + i * 16)) * 2 > r.size()) return false;
    return Get<uint16_t>(r, 0x3A) > 0 && Get<uint16_t>(r, 0x3C) > 1 && vertices && triangles;
}

// The race display's map as the disc has them, 16 colours. GT4 Revisited's own are whole colours and don't say how much video
// memory they take: the game kept no place for one, and showed what was there
void SmallMap(Bytes& b)
{
    const uint32_t w = Get<uint16_t>(b, 0x10), h = Get<uint16_t>(b, 0x14), tex = Get<uint32_t>(b, 0x28);
    if (b.size() < tex + 0x80 || memcmp(b.data(), "GTCM", 4) || !w || !h || w > 512 || h > 512 || Get<uint16_t>(b, tex + 0x16) != 1) return;
    const uint32_t upload = tex + Get<uint32_t>(b, tex + 0x1C), pixels = tex + Get<uint32_t>(b, upload);
    if (upload + 12 > b.size() || Get<uint8_t>(b, upload + 7) != 0 || Get<uint16_t>(b, upload + 8) != w || Get<uint16_t>(b, upload + 10) != h ||
        pixels + size_t(w) * h * 4 > b.size())
        return; // (not one of those)
    Image image{ (w + 7) / 8 * 8, h, {} };
    image.rgba.resize(size_t(image.w) * h * 4);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w * 4; x++)
        {
            const uint8_t v = b[pixels + (size_t(y) * w) * 4 + x];
            image.rgba[size_t(y) * image.w * 4 + x] = x % 4 == 3 ? uint8_t(std::min(255, v * 255 / 128)) : v;
        }
    const Bytes small = MakePicture(image, image.w, h, 16);
    if (small.empty()) return;
    b.resize(tex);
    b.insert(b.end(), small.begin(), small.end());
    const uint32_t size = uint32_t(b.size());
    memcpy(&b[0x30], &size, 4);
}

std::vector<std::pair<std::string, std::filesystem::path>> g_files;
uint64_t g_room = 0xBC8000; // the disc's courses'
}

std::optional<Course> mods::ReadCourse(const std::filesystem::path& file, std::string& error)
{
    Course c;
    c.label = Utf8(file.stem()), c.name = c.label, c.root = file.parent_path().parent_path();
    const auto text = gt3r::read_host_file(Utf8(file));
    if (!text) return error = "it can't be read", std::nullopt;
    if (!gt3r::valid_wheel_label(c.label)) return error = "its file's name is 1 to 32 of a-z, 0-9 and _", std::nullopt;
    bool based = false;
    const gt3r::IniDocument ini = gt3r::IniDocument::parse(std::string_view(reinterpret_cast<const char*>(text->data()), text->size()));
    for (const auto& s : ini.sections())
        for (const auto& [key, raw] : s.entries)
        {
            const std::string v(gt3r::trim(raw.substr(0, raw.find(" ;")))), low = gt3r::to_lower(v);
            if (s.name == "course")
            {
                if (key == "name" && !v.empty()) c.name = v;
                if (key == "base" && !v.empty()) based = true, (IsFile(v) ? c.own : c.base) = v, c.hasBase = !IsFile(v);
                if (key == "surface")
                {
                    if (low != "tarmac" && low != "dirt" && low != "snow") return error = "surface is tarmac, dirt or snow", std::nullopt;
                    c.surface = uint8_t(low == "tarmac" ? 0 : low == "dirt" ? 2 : 3);
                }
                if (key == "cars") c.cars = std::clamp(atoi(v.c_str()), 1, 6);
            }
            if (s.name == "parts" && !v.empty())
            {
                if (std::none_of(Parts().begin(), Parts().end(), [&](const Part& p) { return key == p.name; })) return error = "there is no part \"" + key + "\"", std::nullopt;
                c.parts.emplace_back(key, v);
            }
            if (s.name == "conditions")
            {
                if (key == "road" && (low == "wet" || low == "dry")) c.wet = low == "wet";
                if (key == "like") c.like = v;
            }
            if (s.name == "menu")
            {
                if (key == "category") c.category = low;
                if (key == "description") c.text = v;
                if (key == "photo") c.photo = v;
                if (key == "map") c.map = v;
                if (key == "logo") c.logo = v;
                if (key == "thumb") c.thumb = v;
                if (key == "film") c.film = v;
                if (key == "length") c.length = strtof(v.c_str(), nullptr);
                if (key == "height") c.height = strtof(v.c_str(), nullptr);
            }
            if (s.name == "weather" && low != "off" && low != "0") Log("mods: track %s: %s isn't supported here yet", c.label.c_str(), key.c_str());
        }
    if (!based) c.own = "files/crs/" + c.label;
    if (c.wet && *c.wet)
    {
        if (c.surface && *c.surface >= 2) return error = "a dirt or snow track can't be wet too", std::nullopt;
        c.surface = uint8_t(1);
    }
    return c;
}

MadeCourse mods::MakeCourse(const Course& c, const Bytes& logo, const Reader& read, const std::filesystem::path& cache, uint64_t most, std::string& error)
{
    MadeCourse m;
    // made already? what it is made from, by name, size and time (hashing 200 MB at every start would be felt)
    uint64_t key = 14695981039346656037ull;
    const auto mix = [&](const void* p, size_t n) { for (size_t i = 0; i < n; i++) key = (key ^ static_cast<const uint8_t*>(p)[i]) * 1099511628211ull; key = (key ^ n) * 1099511628211ull; };
    const auto say = [&](const std::string& s) { mix(s.data(), s.size()); };
    say("made tracks 9"), say(c.label), say(c.base), say(c.own), say(c.like), say(c.wet ? *c.wet ? "wet" : "dry" : "");
    const auto stamp = [&](const std::string& f) {
        std::error_code ec;
        const auto p = c.root / std::filesystem::path(std::u8string(f.begin(), f.end()));
        const uint64_t v[2] = { uint64_t(std::filesystem::file_size(p, ec)), uint64_t(std::filesystem::last_write_time(p, ec).time_since_epoch().count()) };
        mix(v, sizeof v);
    };
    if (!c.own.empty()) stamp(c.own);
    mix(logo.data(), logo.size());
    for (const auto& [part, from] : c.parts)
    {
        say(part), say(from);
        if (IsFile(from)) stamp(from);
    }

    std::map<std::string, Bytes> opened;
    const auto file = [&](const std::string& from) -> const Bytes& {
        const auto [it, fresh] = opened.try_emplace(from);
        if (fresh && IsFile(from))
        {
            if (Inside(from))
                if (auto b = gt3r::read_host_file(Utf8(c.root / std::filesystem::path(std::u8string(from.begin(), from.end()))))) it->second = std::move(*b);
        }
        else if (fresh)
            it->second = read("crs/" + from);
        return it->second;
    };
    const auto drivers = [&](const std::string& from) {
        if (!IsFile(from)) return read("crs/" + from + ".ad");
        const std::string ad = from + ".ad";
        auto b = Inside(from) ? gt3r::read_host_file(Utf8(c.root / std::filesystem::path(std::u8string(ad.begin(), ad.end())))) : std::nullopt;
        return b ? std::move(*b) : Bytes{};
    };
    std::string way = c.own.empty() ? c.base : c.own;
    for (const auto& [part, from] : c.parts)
        if (part == "road") way = from;
    m.drivers = drivers(way);
    if (m.drivers.size() < 0x100) return error = "its drivers' file (" + way + ".ad) isn't there", m;
    mix(m.drivers.data(), m.drivers.size());
    // the main line's points
    const uint32_t lines = Get<uint32_t>(m.drivers, 4);
    if (lines + 0x30 <= m.drivers.size() && !memcmp(&m.drivers[lines], "ADLN", 4) && Get<uint32_t>(m.drivers, lines + 0x14) > 6)
        if (const uint32_t at = Get<uint32_t>(m.drivers, lines + Get<uint32_t>(m.drivers, lines + 0x18) + 6 * 4))
            for (uint32_t i = 0, n = Get<uint32_t>(m.drivers, lines + at); i < n && lines + at + 0x40 * (i + 2) <= m.drivers.size(); i++)
                m.line.push_back({ Get<float>(m.drivers, lines + at + 0x44 + i * 0x40), Get<float>(m.drivers, lines + at + 0x48 + i * 0x40) });

    char name[32];
    snprintf(name, sizeof name, "track_%016llx.crs", (unsigned long long)key);
    m.file = cache / name;
    const auto numbers = [&](const Bytes& road) {
        m.lap = Get<float>(road, 0x14), m.climb = Get<float>(road, 0x30) - Get<float>(road, 0x24);
    };
    std::error_code ec;
    if (const uint64_t there = std::filesystem::file_size(m.file, ec); !ec && there > kSlots * 4)
    {
        // (written whole under another name first: one that is there is complete)
        const HANDLE h = CreateFileW(m.file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        Bytes head(kSlots * 4), road(0xA0);
        DWORD got = 0;
        bool good = h != INVALID_HANDLE_VALUE && ReadFile(h, head.data(), DWORD(head.size()), &got, nullptr) && got == head.size();
        if (good)
        {
            LARGE_INTEGER to;
            to.QuadPart = Get<uint32_t>(head, kRoad * 4);
            good = SetFilePointerEx(h, to, nullptr, FILE_BEGIN) && ReadFile(h, road.data(), DWORD(road.size()), &got, nullptr) && got == road.size() && !memcmp(road.data(), "RNW4", 4);
        }
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        if (good && there <= most) return m.size = there, numbers(road), m;
    }

    std::map<std::string, Sections> split;
    const auto sections = [&](const std::string& from) -> const Sections* {
        const auto [it, fresh] = split.try_emplace(from);
        if (fresh)
        {
            const Bytes& b = file(from);
            std::string why = "isn't there";
            if (b.size() >= 4 && !memcmp(b.data(), "glTF", 4)) why = "is a .glb, which tracks can't be made from here yet";
            if (b.empty() || why[0] == 'i' && why[3] == 'a' && why[5] == '.' || !ReadSections(b, it->second, why)) return error = from + " " + why, nullptr;
            opened[from] = {};
        }
        return it->second.empty() ? nullptr : &it->second;
    };
    const Sections* start = sections(c.own.empty() ? c.base : c.own);
    if (!start) return m;
    Sections s = *start;
    for (const auto& [part, from] : c.parts)
    {
        const Sections* other = sections(from);
        if (!other) return m;
        const auto p = std::find_if(Parts().begin(), Parts().end(), [&, &part = part](const Part& p) { return part == p.name; });
        for (const int slot : p->slots)
            if (const auto it = other->find(slot); it != other->end()) s[slot] = it->second;
            else if (std::find(std::begin(kKeptWithoutOwn), std::end(kKeptWithoutOwn), slot) == std::end(kKeptWithoutOwn)) s.erase(slot);
    }
    split.clear();
    if (!s.count(kScenery) || !s.count(kEnvironment)) return error = "it has no scenery or no light", m;
    if (!RoadIsWhole(s[kRoad])) return error = "its road isn't as expected", m;
    if (c.wet) SetWet(s[kRoad], *c.wet);
    if (!c.like.empty())
    {
        const Sections* other = sections(c.like);
        if (!other) return m;
        const auto it = other->find(kEnvironment);
        Bytes& own = s[kEnvironment];
        if (it == other->end() || it->second.size() < 0xE80 || own.size() < 0xE80) return error = c.like + " has no light to be like", m;
        const uint32_t flags = (Get<uint32_t>(own, 0x10) & ~0x30000u) | (Get<uint32_t>(it->second, 0x10) & 0x30000u);
        memcpy(&own[0x10], &flags, 4);
        for (const auto& [from, to] : { std::pair<size_t, size_t>{ 0x624, 0x668 }, { 0x914, 0x920 }, { 0xC10, 0xC58 }, { 0xE60, 0xE80 } })
            memcpy(&own[from], &it->second[from], to - from);
    }
    numbers(s[kRoad]);
    // models as GT4 Revisited's own programs write them: as the disc has them, which is also far smaller
    for (auto& [slot, b] : s)
    {
        if (b.size() < 0x80 || memcmp(b.data(), "MDLS", 4) || Get<uint32_t>(b, 8)) continue;
        std::string why;
        const size_t was = b.size();
        const ULONGLONG since = GetTickCount64();
        if (Bytes packed = PackScenery(b.data(), was, why); !packed.empty())
        {
            b = std::move(packed);
            if (was > 8u << 20) Log("mods: track %s: its scenery made smaller, %zu to %zu KB, in %llu ms", c.label.c_str(), was / 1024, b.size() / 1024, GetTickCount64() - since);
        }
        else
            Log("mods: track %s: part %d stays as it is: %s", c.label.c_str(), slot, why.c_str());
    }
    for (auto& [slot, b] : s)
    {
        if (b.size() < 4 || memcmp(b.data(), "MDLS", 4)) continue;
        if (slot == 1 && !Get<uint32_t>(b, 8) && !OrderScenery(b)) Log("mods: track %s: its scenery is drawn in its own order", c.label.c_str());
        if (!CompleteSet(b)) return error = "its models (part " + std::to_string(slot) + ") aren't as expected", m;
    }
    if (const auto map = s.find(kMap); map != s.end()) SmallMap(map->second);
    // the replay's title: it was the logo of the course it starts from
    if (!logo.empty() && s.count(kLogo) && (!c.logo.empty() || c.own.empty())) s[kLogo] = logo;
    // the file: where each section is, then the sections, the scenery first
    uint32_t table[kSlots] = {};
    uint64_t end = sizeof table;
    for (auto& [slot, b] : s)
    {
        b.resize((b.size() + 127) / 128 * 128);
        table[slot] = uint32_t(end), end += b.size();
    }
    if (end > most) return error = "it needs " + std::to_string(end >> 20) + " MB, and there is room for " + std::to_string(most >> 20), m;
    // (table[0] stays 0: where the game has moved the file's addresses to)
    std::filesystem::create_directories(cache, ec);
    const std::filesystem::path temp = m.file.wstring() + L".new";
    const HANDLE h = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD put = 0;
    bool good = h != INVALID_HANDLE_VALUE && WriteFile(h, table, sizeof table, &put, nullptr) && put == sizeof table;
    for (const auto& [slot, b] : s) good = good && WriteFile(h, b.data(), DWORD(b.size()), &put, nullptr) && put == b.size();
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (!good || !MoveFileExW(temp.c_str(), m.file.c_str(), MOVEFILE_REPLACE_EXISTING))
    {
        DeleteFileW(temp.c_str());
        return error = "it can't be written to mod_cache (" + std::to_string(end >> 20) + " MB: is the disk full?)", m;
    }
    m.size = end;
    return m;
}

bool mods::SharpRunUp(const std::vector<std::array<float, 2>>& line)
{
    std::vector<std::array<float, 2>> way; // from the line backwards, every 10 m or more
    float gone = 0;
    for (size_t i = 0; i < line.size() && gone < 420; i++)
    {
        const std::array<float, 2>& p = line[(line.size() - i) % line.size()];
        const float step = way.empty() ? 0 : std::hypot(p[0] - way.back()[0], p[1] - way.back()[1]);
        if (!way.empty() && step < 10) continue;
        gone += step, way.push_back(p);
    }
    for (size_t i = 0; i + 1 < way.size(); i++) // more than 75 degrees within 50 m
    {
        float on = 0;
        for (size_t j = i + 1; j + 1 < way.size() && on < 50; j++)
        {
            const float ax = way[i + 1][0] - way[i][0], ay = way[i + 1][1] - way[i][1], bx = way[j + 1][0] - way[j][0], by = way[j + 1][1] - way[j][1];
            if (ax * bx + ay * by < 0.26f * std::hypot(ax, ay) * std::hypot(bx, by)) return true;
            on += std::hypot(bx, by);
        }
    }
    return false;
}

Image mods::DrawMap(const std::vector<std::array<float, 2>>& line, uint32_t w, uint32_t h)
{
    Image out{ w, h, Bytes(size_t(w) * h * 4, 255) };
    if (line.size() < 2)
    {
        for (size_t i = 3; i < out.rgba.size(); i += 4) out.rgba[i] = 0;
        return out;
    }
    std::vector<float> away(size_t(w) * h, 1e30f); // how far a pixel is from the line
    float low[2] = { 1e30f, 1e30f }, high[2] = { -1e30f, -1e30f };
    for (const auto& p : line)
        for (int k = 0; k < 2; k++) low[k] = std::min(low[k], p[k]), high[k] = std::max(high[k], p[k]);
    const float thick = std::max(1.0f, float(std::min(w, h)) / 120), dark = thick * 1.6f, dot = thick * 2.7f, ring = thick * 6.4f, edge = ring + 1;
    const float scale = std::min((w - 2 * edge) / std::max(1.0f, high[0] - low[0]), (h - 2 * edge) / std::max(1.0f, high[1] - low[1]));
    const auto at = [&](size_t i, float (&p)[2]) {
        // (the drivers' frame is the course's turned half round, and its y grows towards the bottom of the disc's maps)
        p[0] = w / 2.0f - (line[i][0] - (low[0] + high[0]) / 2) * scale, p[1] = h / 2.0f + (line[i][1] - (low[1] + high[1]) / 2) * scale;
    };
    const auto draw = [&](size_t i, size_t j) {
        float a[2], b[2];
        at(i, a), at(j, b);
        const float dx = b[0] - a[0], dy = b[1] - a[1], len = dx * dx + dy * dy;
        for (int y = std::max(0, int(std::min(a[1], b[1]) - thick - dark - 1)); y <= std::min(int(h) - 1, int(std::max(a[1], b[1]) + thick + dark + 1)); y++)
            for (int x = std::max(0, int(std::min(a[0], b[0]) - thick - dark - 1)); x <= std::min(int(w) - 1, int(std::max(a[0], b[0]) + thick + dark + 1)); x++)
            {
                const float t = len > 0 ? std::clamp(((x + 0.5f - a[0]) * dx + (y + 0.5f - a[1]) * dy) / len, 0.0f, 1.0f) : 0;
                const float d = std::hypot(x + 0.5f - a[0] - t * dx, y + 0.5f - a[1] - t * dy);
                away[size_t(y) * w + x] = std::min(away[size_t(y) * w + x], d);
            }
    };
    for (size_t i = 1; i < line.size(); i++) draw(i - 1, i);
    if (std::hypot(line.front()[0] - line.back()[0], line.front()[1] - line.back()[1]) < 250) draw(line.size() - 1, 0);
    // as the disc's maps: a light line with a dark edge, and a red dot in a dark ring where it starts
    float start[2];
    at(0, start);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++)
        {
            float colour[3] = {}, alpha = 0;
            const auto over = [&](float r, float g, float b, float a) {
                a = std::clamp(a, 0.0f, 1.0f);
                const float sum = a + alpha * (1 - a), from[3] = { r, g, b };
                if (sum <= 0) return;
                for (int k = 0; k < 3; k++) colour[k] = (from[k] * a + colour[k] * alpha * (1 - a)) / sum;
                alpha = sum;
            };
            const float d = away[size_t(y) * w + x], s = std::hypot(x + 0.5f - start[0], y + 0.5f - start[1]);
            over(30, 32, 36, 0.6f * std::clamp((thick + dark + 0.5f - d) / dark, 0.0f, 1.0f));
            over(176, 176, 180, thick + 0.5f - d);
            over(20, 20, 22, 0.72f * std::clamp(ring + 0.5f - s, 0.0f, 1.0f));
            over(222, 30, 10, dot + 0.5f - s);
            uint8_t* p = &out.rgba[(size_t(y) * w + x) * 4];
            for (int k = 0; k < 3; k++) p[k] = uint8_t(colour[k] + 0.5f);
            p[3] = uint8_t(alpha * 255 + 0.5f);
        }
    return out;
}

const std::vector<std::pair<std::string, std::filesystem::path>>& mods::CourseFiles() { return g_files; }
void mods::AddCourseFile(const std::string& path, const std::filesystem::path& file, uint64_t size)
{
    g_files.emplace_back(path, file);
    g_room = std::max(g_room, (size + 0x100000 + 0xFFFF) & ~uint64_t(0xFFFF)); // (some courses' driving line is loaded before them: 1 MB)
}

// how big the game's place for a course has to be (func_0044CA98, func_00394ED8)
extern "C" int GT4_GAME_ABI gt4_course_room(void) { return int(g_room); }
