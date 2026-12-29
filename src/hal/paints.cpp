// Paint colours of your own for GT4's cars: each [paint] of the .ini files in the paints folder beside gt4pc.exe.
//
//   [paint]
//   name = Sunday Blue        (none: the colour)
//   cars = civic_r_97         or several, civic_*, as in a data patch
//   color = #1E3A8A
//   finish = 2                the car's paint (1: its first) it has the gloss and the texture of; none: the nearest in colour
//
// GT4 keeps a car's paints as patches over its body's model: material numbers, and the colours of its textures' palettes.
// A palette colour is some share of the paint on top of something that is not (panel gaps, shade, trim). The disc's own
// paints tell the two apart: over all of them, each palette colour is a line against the paint's colour, the one the menus
// show as its chip. So a new colour is the finish paint's patch with each palette colour moved along its line.
//
// The save keeps a car's paint by its number. The numbers follow the disc's paints, and numbers.txt in the folder holds
// which paint has which, with its colour: a file added or taken away leaves the paints of the cars you own as they are.
#include "hal/paints.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>

#include "hal/game_abi.h"
#include "hal/ini_text.h"
#include "hal/low_memory.h"
#include "hal/memory.h"
#include "hal/vspec.h"
#include "host/log.h"

#include "../game/include/paints.h"

namespace
{
constexpr int kMost = 32; // of a car: with the disc's (31 at most) inside what the game's lists and its save's 7 bits hold

struct Paint
{
    std::string id, name; // id: file/name, small letters
    uint32_t rgb = 0;     // 0x00BBGGRR
    int finish = 0;       // 1 the first; 0 the nearest
    bool here = false;    // its file is there
    uint32_t car = 0;     // variation key
};

std::filesystem::path g_dir;
std::vector<Paint> g_paints;
std::map<uint32_t, std::vector<int>> g_cars;   // by variation key: its paints in the order of their numbers
std::map<std::string, uint32_t> g_models;      // body file name: variation key
std::map<uint32_t, int> g_discPaints;         // how many the disc has
std::mutex g_lock;
std::map<const void*, uint32_t> g_menuModels;

bool Colour(const std::string& text, uint32_t& rgb)
{
    const std::string s = text.size() && text[0] == '#' ? text.substr(1) : text;
    if (s.size() != 6 || s.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
        return false;
    const uint32_t v = strtoul(s.c_str(), nullptr, 16);
    rgb = v >> 16 | (v & 0xFF00) | (v & 255) << 16;
    return true;
}
std::string Hex(uint32_t rgb)
{
    char b[16];
    snprintf(b, sizeof b, "#%02X%02X%02X", rgb & 255, rgb >> 8 & 255, rgb >> 16 & 255);
    return b;
}
bool Match(const char* p, const char* s) // * any letters
{
    if (*p == '*')
        return Match(p + 1, s) || (*s && Match(p, s + 1));
    return *p == *s && (!*p || Match(p + 1, s + 1));
}

void Read(const std::filesystem::path& path, const std::map<std::string, uint32_t>& cars)
{
    const std::string file = path.filename().string();
    const auto say = [&](const char* what, const std::string& which) { Log("paints: %s: %s \"%s\"", file.c_str(), what, which.c_str()); };
    for (const hal::IniSection& s : hal::IniParse(hal::IniRead(path)))
    {
        if (s.name != "paint")
        {
            say("left out, no such section:", s.name);
            continue;
        }
        Paint p;
        bool colour = false;
        std::set<uint32_t> on;
        for (const auto& k : s.keys)
        {
            if (k.first == "name")
                p.name = k.second.substr(0, 40);
            else if (k.first == "color" || k.first == "colour")
            {
                if (!(colour = Colour(k.second, p.rgb)))
                    say("not a #RRGGBB colour:", k.second);
            }
            else if (k.first == "finish")
                p.finish = std::max(0, atoi(k.second.c_str()));
            else if (k.first == "cars" || k.first == "car")
                for (const std::string& w : hal::IniList(hal::IniLower(k.second)))
                {
                    bool any = false, one = true;
                    for (const auto& c : cars)
                        if (Match(w.c_str(), c.first.c_str()))
                        {
                            any = true;
                            if (g_discPaints[c.second] > 1)
                                on.insert(c.second), one = false;
                        }
                    if (one)
                        say(any ? "it has one paint only, there is nothing to tell its paint by:" : "the disc has no car", w);
                }
            else
                say("unknown key", k.first);
        }
        if (!colour || on.empty())
        {
            say("left out, it needs cars and a color:", p.name);
            continue;
        }
        if (p.name.empty())
            p.name = Hex(p.rgb);
        for (char& c : p.name) // numbers.txt is lines of words between tabs; the menus' letters
            if (uint8_t(c) < 32 || uint8_t(c) > 126)
                c = '?';
        p.id = hal::IniLower(file + "/" + p.name);
        p.here = true;
        for (const uint32_t car : on)
        {
            std::vector<int>& of = g_cars[car];
            p.car = car;
            const auto old = std::find_if(of.begin(), of.end(), [&](int i) { return g_paints[i].id == p.id; });
            if (old != of.end())
                g_paints[*old] = p;
            else if (int(of.size()) < kMost)
                of.push_back(int(g_paints.size())), g_paints.push_back(p);
            else
                say("that is too many for one car:", p.name);
        }
    }
}

// The bytes of the words a car's paints change, as each of them has it
struct Words
{
    std::vector<uint32_t> at;                // offsets in the body set, 4 bytes each
    std::vector<std::vector<uint8_t>> paint; // by paint: 4 bytes a word
    std::vector<uint8_t> mine;               // by word: which of its bytes the paints change, a bit each
};

struct Block // of a relocated Pat0 (func_00458290)
{
    uint32_t to, size;
    uint8_t data[1];
};
template <typename F> void Blocks(const uint8_t* pat, int paint, F f)
{
    uint16_t n[2];
    memcpy(n, pat + 0x10, 4);
    for (int i = 0; i < n[1]; i++)
    {
        uint32_t at; // (the game's own 4-byte addresses, also in the 64-bit build)
        memcpy(&at, pat + 0x20 + 4 * (paint * n[1] + i), 4);
        if (at)
            f(*reinterpret_cast<const Block*>(hal::Ptr(at)));
    }
}

Words Collect(const uint8_t* pat, const uint8_t* body, int paints)
{
    Words w;
    std::map<uint32_t, uint8_t> words;
    Blocks(pat, 0, [&](const Block& b) {
        for (uint32_t i = 0; i < b.size; i++)
            words[(b.to + i) & ~3u] |= uint8_t(1 << ((b.to + i) & 3));
    });
    std::vector<uint8_t> now;
    for (const auto& x : words)
    {
        w.at.push_back(x.first), w.mine.push_back(x.second);
        now.insert(now.end(), body + x.first, body + x.first + 4);
    }
    w.paint.assign(paints, now);
    for (int p = 0; p < paints; p++)
        Blocks(pat, p, [&](const Block& b) {
            for (uint32_t i = 0; i < b.size; i++)
            {
                const auto at = std::lower_bound(w.at.begin(), w.at.end(), (b.to + i) & ~3u);
                if (at != w.at.end() && *at == ((b.to + i) & ~3u))
                    w.paint[p][(at - w.at.begin()) * 4 + ((b.to + i) & 3)] = b.data[i];
            }
        });
    return w;
}

uint32_t U32(const uint8_t* p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}
int Far(uint32_t a, uint32_t b) // how far apart two colours are
{
    int d = 0;
    for (int c = 0; c < 24; c += 8)
        d += (int(a >> c & 255) - int(b >> c & 255)) * (int(a >> c & 255) - int(b >> c & 255));
    return d;
}
// A paint's colour n of its chip (two-tone paints have more than one)
uint32_t Chip(const unsigned* chips, int paint, int n)
{
    const uint32_t c = chips[paint * 4 + n];
    return c >> 24 & 1 ? c : chips[paint * 4];
}
}

void hal::PaintsFolder(const std::filesystem::path& dir) { g_dir = dir; }

void hal::PaintsStart()
{
    const std::vector<std::filesystem::path> files = IniFiles(g_dir);
    const std::string numbers = g_dir.empty() ? std::string() : IniRead(g_dir / "numbers.txt");
    if (files.empty() && numbers.empty())
        return;
    std::map<std::string, uint32_t> cars, paints;
    std::map<uint32_t, std::vector<uint8_t>> rows;
    if (!VspecNames("CAR_VARIATION_american", cars) || !VspecRows("CAR_VARIATION_american", rows) || !VspecNames("VARIATIONamerican", paints) ||
        !VspecCounts("VARIATIONamerican", g_discPaints))
        return Log("paints: the disc's tables did not read, no paints");
    std::map<uint32_t, std::string> models;
    for (const auto& p : paints) // "<model>_<n>"
        g_models[p.first.substr(0, p.first.rfind('_'))] = p.second, models[p.second] = p.first.substr(0, p.first.rfind('_'));
    for (auto& c : cars)
        c.second = rows.count(c.second) ? U32(rows[c.second].data()) : 0;

    for (size_t i = 0; i < numbers.size();) // model, colour, finish, id, name
    {
        const size_t e = std::min(numbers.find('\n', i), numbers.size());
        std::vector<std::string> f;
        for (size_t a = i; a <= e;)
        {
            const size_t b = std::min(numbers.find('\t', a), e);
            f.push_back(IniTrim(numbers.substr(a, b - a)));
            a = b + 1;
        }
        i = e + 1;
        Paint p;
        if (f.size() != 5 || !g_models.count(f[0]) || !Colour(f[1], p.rgb) || int(g_cars[g_models[f[0]]].size()) >= kMost)
            continue;
        p.finish = atoi(f[2].c_str()), p.id = f[3], p.name = f[4], p.car = g_models[f[0]];
        g_cars[g_models[f[0]]].push_back(int(g_paints.size()));
        g_paints.push_back(p);
    }
    for (const auto& f : files)
        Read(f, cars);
    if (std::error_code ec; !std::filesystem::exists(g_dir / "cars.txt", ec))
    {
        std::string names = "The cars that can have paints of your own, and how many the disc gives them\r\n\r\n";
        for (const auto& c : cars)
            if (const int n = g_discPaints[c.second]; n > 1)
                names += c.first + std::string(c.first.size() < 40 ? 40 - c.first.size() : 1, ' ') + std::to_string(n) + "\r\n";
        IniWrite(g_dir / "cars.txt", names, CREATE_NEW);
    }

    std::string text;
    int here = 0;
    for (const auto& c : g_cars)
        for (const int i : c.second)
        {
            const Paint& p = g_paints[i];
            here += p.here;
            text += models[c.first] + "\t" + Hex(p.rgb) + "\t" + std::to_string(p.finish) + "\t" + p.id + "\t" + p.name + "\r\n";
        }
    if (text != numbers && !IniWrite(g_dir / "numbers.txt", text, CREATE_ALWAYS))
        Log("paints: numbers.txt could not be written: cars may change colour when the files change");
    Log("paints: %d on %d cars, %d more kept from files that are gone", here, int(g_cars.size()), int(g_paints.size()) - here);
}

extern "C" int GT4_GAME_ABI gt4_paint_count(unsigned variation)
{
    const auto at = g_cars.find(variation);
    return at == g_cars.end() ? 0 : int(at->second.size());
}
// GT4_PAINT=<n> (tests): every car in its paint number n, from 0 (one it does not have: as its model file has it)
extern "C" int GT4_GAME_ABI gt4_paint_test(int paint)
{
    static const int only = getenv("GT4_PAINT") ? atoi(getenv("GT4_PAINT")) : -1;
    return only >= 0 ? only : paint;
}
extern "C" int GT4_GAME_ABI gt4_paint_listed(unsigned variation)
{
    int n = gt4_paint_count(variation);
    while (n && !g_paints[g_cars[variation][n - 1]].here)
        n--;
    return n;
}
extern "C" int GT4_GAME_ABI gt4_paint_find(unsigned variation, int n)
{
    return n < 0 || n >= gt4_paint_count(variation) ? -1 : g_cars[variation][n];
}
extern "C" unsigned GT4_GAME_ABI gt4_paint_variation(int paint) { return g_paints[paint].car; }
extern "C" unsigned GT4_GAME_ABI gt4_paint_rgb(int paint) { return g_paints[paint].rgb; }
extern "C" const char* GT4_GAME_ABI gt4_paint_name(int paint) { return hal::GameString(g_paints[paint].name.c_str()); }

extern "C" int GT4_GAME_ABI gt4_paint_finish(int paint, const unsigned* chips, int paints)
{
    if (paint < 0 || paint >= int(g_paints.size()) || paints <= 0)
        return 0;
    if (const int f = g_paints[paint].finish; f > 0 && f <= paints)
        return f - 1;
    int best = 0;
    for (int i = 1; i < paints; i++)
        if (Far(chips[i * 4], g_paints[paint].rgb) < Far(chips[best * 4], g_paints[paint].rgb))
            best = i;
    return best;
}

extern "C" void GT4_GAME_ABI gt4_paint_put(int paint, const void* patches, void* to, const unsigned* chips, int paints)
{
    const uint8_t* pat = static_cast<const uint8_t*>(patches);
    uint8_t* body = static_cast<uint8_t*>(to);
    uint16_t head[2];
    memcpy(head, pat + 0x10, 4);
    paints = std::min(paints, int(head[0]));
    if (paint < 0 || paint >= int(g_paints.size()) || paints <= 0 || !head[1])
        return;
    const int finish = gt4_paint_finish(paint, chips, paints);
    const Words w = Collect(pat, body, paints);

    // where the set has its materials and its textures (docs/formats/model.md of GT4 Revisited); the rest is no colour
    const auto offset = [&](uint32_t at) {
        const uint32_t v = U32(body + at), base = hal::GuestAddr(body);
        return v >= base ? v - base : v;
    };
    uint16_t counts[4]; // materials, texture sets a list, lists
    memcpy(counts, body + 0x1A, 6);
    const uint32_t materials = offset(0x40), materialsEnd = materials + 0x50 * counts[0], textures = offset(0x44);
    int moved = 0;
    for (size_t i = 0; i < w.at.size(); i++)
    {
        const uint8_t* was = &w.paint[finish][i * 4];
        uint8_t out[4];
        memcpy(out, was, 4);
        const uint32_t at = w.at[i];
        const bool material = at >= materials && at < materialsEnd;
        if (material ? (at - materials) % 0x50 >= 0x10 && (at - materials) % 0x50 < 0x20 : at >= textures)
        {
            // the line of this colour against the paint's, for the chip colour it goes with best
            double slope = 0, left = 0;
            int chip = -1;
            for (int n = 0; n < 4; n++)
            {
                double sx = 0, sy = 0, xx = 0, xy = 0, yy = 0;
                for (int p = 0; p < paints; p++)
                    for (int c = 0; c < 3; c++)
                    {
                        const double x = Chip(chips, p, n) >> (8 * c) & 255, y = w.paint[p][i * 4 + c];
                        sx += x, sy += y, xx += x * x, xy += x * y, yy += y * y;
                    }
                const double k = paints * 3, vx = xx - sx * sx / k, vy = yy - sy * sy / k, vxy = xy - sx * sy / k;
                if (vx < 1 || vy < 1 || vxy <= 0 || vxy * vxy < 0.3 * vx * vy) // it does not go with the paint
                    continue;
                const double rest = vy - vxy * vxy / vx;
                if (chip < 0 || rest < 0.5 * left)
                    chip = n, slope = vxy / vx, left = rest;
            }
            if (chip == 0)
            {
                for (int c = 0; c < 3; c++)
                    if (w.mine[i] >> c & 1)
                        out[c] = uint8_t(std::clamp(std::lround(was[c] +
                            slope * (int(g_paints[paint].rgb >> (8 * c) & 255) - int(chips[finish * 4] >> (8 * c) & 255))), 0L, 255L));
                moved++;
            }
        }
        for (int c = 0; c < 4; c++)
            if (w.mine[i] >> c & 1)
                body[at + c] = out[c];
    }
    Log("paints: \"%s\" put on, %d of %d colours, finish of paint %d", g_paints[paint].name.c_str(), moved, int(w.at.size()), finish + 1);
}

extern "C" void GT4_GAME_ABI gt4_paint_model_file(const void* model, const char* path)
{
    if (g_paints.empty())
        return;
    const char* name = strrchr(path, '/');
    const auto at = g_models.find(name ? name + 1 : path);
    std::lock_guard lock(g_lock);
    g_menuModels[model] = at == g_models.end() ? 0 : at->second;
}
extern "C" unsigned GT4_GAME_ABI gt4_paint_model_variation(const void* model)
{
    std::lock_guard lock(g_lock);
    const auto at = g_menuModels.find(model);
    return at == g_menuModels.end() ? 0 : at->second;
}
