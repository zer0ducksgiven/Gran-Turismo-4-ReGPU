// The cockpit view's 3D dashboards (cockpit_cabin.h): the folder looked through once, the player's car's model read.
#include "cockpit_cabin.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <numeric>
#include <sstream>
#include <thread>
#include <unordered_set>
#include <unordered_map>

#include "cabin_pack.h"
#include "hal/cockpit_seat.h"
#include "hal/mod_mesh.h"
#include "hal/modules.h"
#include "livery.h"
#include "log.h"
#include "settings.h"

namespace cabin
{
namespace
{
struct Note // an .ini's
{
    std::string name;
    std::filesystem::path model, openModel;
    std::vector<std::string> cars; // (Plain's)
    std::vector<Cabin::Hidden> hidden, openHidden, roof, outside, squash;
    std::vector<Cabin::Hidden> hiddenToo; // (a closed car's racing one: what goes besides the street one's. An open car's racing one has its own "hide")
    std::vector<uint32_t> hiddenTri, outsideTri;
    float squashLine[5] = { 0, 0, 1, 0, 0.05f };
    bool openAlways = false;
    uint64_t lever = 0, wheel = 0;
    Cabin::Place leverAt, wheelAt;
    Cabin::ArmsAt arms;
    std::string driver;
    bool leather = false; // (its seats)
    std::string made; // (what the car's own seats, dash, doors, pillars, roof and rim are made of: "seats:leather dash:vinyl")
    float eye[3] = {}, wheelTilt = 0; bool feet = false; // (Cabin's)
    float light[6] = { 0.80f, 0.78f, 0.66f, 0.9f, 0.9f, 0.9f }; // (Cabin::dialLight, needleLight)
    float dark[3] = { -1, -1, -1 }; // (dialDark)
    float gauge[4] = {}; // where a boost gauge stands (metres) and how far it is turned (degrees); all 0: nowhere
    int wheelStyle = 1; // (a racing one's: which of its steering wheels is its standard)
    uint64_t ownLever = 0, ownWheel = 0; // (an open car's racing one's: GT4's own, which the street one may have kept, and which go)
};
std::mutex g_lock;
std::vector<Note> g_notes;
std::unordered_map<std::string, Note> g_racing; // the racing interiors (the folder cabins/race), by the car's name; read once, with the others
std::string g_car; // the name Now() last looked for
std::shared_ptr<const Cabin> g_now;
std::atomic<int> g_boostKit{ 0 };
std::shared_ptr<const Cabin> g_read; // the last one read: kept, so a restart of the race need not read it again
std::atomic<bool> g_on{ true };
bool g_looked = false; // (the folder looked through: under g_lock)

// The folder the interiors are in: beside the exe. A file that is not there is looked for in cabins.pak
const std::filesystem::path& Folder()
{
    static const std::filesystem::path folder = [] {
        wchar_t exe[MAX_PATH * 4] = {};
        GetModuleFileNameW(nullptr, exe, DWORD(std::size(exe)) - 1);
        return std::filesystem::path(exe).parent_path() / L"cabins";
    }();
    return folder;
}

// A file's bytes; none: it could not be read
mods::Bytes FileOf(const std::filesystem::path& file)
{
    mods::Bytes b;
    if (std::ifstream in(file, std::ios::binary | std::ios::ate); in)
    {
        if (const std::streamoff size = in.tellg(); size > 0 && size < (256 << 20))
        {
            b.resize(size_t(size)), in.seekg(0);
            if (!in.read(reinterpret_cast<char*>(b.data()), size))
                b.clear();
        }
        return b;
    }
    const std::u8string name = file.lexically_relative(Folder()).generic_u8string();
    return cabinpack::Read(std::string(name.begin(), name.end()));
}
std::istringstream TextOf(const std::filesystem::path& file)
{
    const mods::Bytes b = FileOf(file);
    return std::istringstream(std::string(b.begin(), b.end()));
}

// letters and figures alone, small: a car's name in a file need not have GT4's own signs
std::string Plain(const std::string& s)
{
    std::string o;
    for (const char c : s)
        if (const char l = c >= 'A' && c <= 'Z' ? char(c + 32) : c; (l >= 'a' && l <= 'z') || (l >= '0' && l <= '9'))
            o += l;
    return o;
}
std::string Trim(std::string s)
{
    while (!s.empty() && isspace((unsigned char)s.back()))
        s.pop_back();
    s.erase(0, std::min(s.find_first_not_of(" \t"), s.size()));
    return s;
}

// "lever" and "wheel": the texture of GT4's own, or where ours is, three figures
void TextureOrPlace(const std::string& value, uint64_t& texture, Cabin::Place& place)
{
    std::istringstream v(value);
    float at[3];
    if (value.find(' ') != std::string::npos && v >> at[0] >> at[1] >> at[2])
        place.set = true, std::copy(at, at + 3, place.at);
    else
        texture = strtoull(value.c_str(), nullptr, 16);
}

// GT4's pieces an .ini names: <texture>[/<triangles>[/<points>]][@<x>,<y>,<z>][:<from>-<to>,<one>,...] and more
void HiddenOf(const std::string& value, std::vector<Cabin::Hidden>& into)
{
    std::istringstream v(value);
    for (std::string h; v >> h;)
    {
        char* e;
        const bool any = h[0] == '*'; // (whatever its texture)
        const uint64_t texture = any ? ~0ull : strtoull(h.c_str(), &e, 16);
        if (any)
            e = h.data() + 1;
        Cabin::Hidden& q = into.emplace_back();
        q.texture = texture;
        if (*e == '/')
            q.triangles = uint32_t(strtoul(e + 1, &e, 10));
        if (*e == '/')
            q.points = uint32_t(strtoul(e + 1, &e, 10));
        if (*e == '@')
            for (float& c : q.at)
                c = strtof(e + 1, &e), q.placed = true;
        while (*e == ':' || *e == ',')
        {
            const uint32_t a = uint32_t(strtoul(e + 1, &e, 10));
            q.only.push_back({ a, *e == '-' ? uint32_t(strtoul(e + 1, &e, 10)) : a });
        }
    }
}

// The door mirrors of ours (the folder cabins/mirrors: mirrors.txt says which car has which, and what of GT4's goes for them)
struct DoorMirrors { std::filesystem::path model; std::string hide, paint; };
std::unordered_map<std::string, DoorMirrors> g_doorMirrors;

void LookThroughMirrors(const std::filesystem::path& folder)
{
    std::istringstream in = TextOf(folder / L"mirrors.txt");
    for (std::string line; std::getline(in, line);) // <car's name> | <file> | <GT4's pieces> | <where their colour is: triangles/points@x,y,z,u,v>
    {
        const size_t a = line.find('|'), b = a == std::string::npos ? a : line.find('|', a + 1);
        if (line.empty() || line[0] == '#' || b == std::string::npos)
            continue;
        const std::string file = Trim(line.substr(a + 1, b - a - 1));
        if (file.empty() || file.find_first_of("/\\:") != std::string::npos || file == "..")
            continue;
        g_doorMirrors[Plain(line.substr(0, a))] = { folder / std::filesystem::path(file), Trim(line.substr(b + 1, std::min(line.find('|', b + 1), line.size()) - b - 1)), {} };
        if (const size_t d = line.find('|', b + 1); d != std::string::npos)
            g_doorMirrors[Plain(line.substr(0, a))].paint = Trim(line.substr(d + 1));
    }
    if (!g_doorMirrors.empty())
        Log("cabins: door mirrors for %zu cars", g_doorMirrors.size());
}

void LookThrough(const std::filesystem::path& folder, std::vector<Note>& notes)
{
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    for (const auto& e : std::filesystem::directory_iterator(folder, ec))
        if (std::error_code e2; e.is_regular_file(e2) && _wcsicmp(e.path().extension().c_str(), L".ini") == 0)
            files.push_back(e.path());
    const std::u8string inside = folder == Folder() ? std::u8string() : folder.lexically_relative(Folder()).generic_u8string();
    for (const std::string& name : cabinpack::Names(std::string(inside.begin(), inside.end()))) // (the folder's own go before the pack's)
        if (const std::filesystem::path f = folder / std::filesystem::path(name).filename(); f.extension() == L".ini" && !std::filesystem::exists(f, ec))
            files.push_back(f);
    for (const std::filesystem::path& file : files)
    {
        Note n;
        for (const wchar_t c : file.stem().wstring())
            n.name += c < 128 ? char(c) : '?';
        std::istringstream in = TextOf(file);
        for (std::string line; std::getline(in, line);)
        {
            const size_t eq = line.find('=');
            if (line.empty() || line[0] == '#' || line[0] == ';' || eq == std::string::npos)
                continue;
            const std::string key = Plain(line.substr(0, eq)), value = Trim(line.substr(eq + 1));
            if (key == "model" && value.find_first_of("/\\:") == std::string::npos && value != "..") // (beside it, not elsewhere)
                n.model = folder / std::filesystem::path(value);
            else if (key == "car" || key == "cars")
            {
                std::istringstream v(value);
                for (std::string car; std::getline(v, car, ';');)
                    if (!Plain(car).empty())
                        n.cars.push_back(Plain(car));
            }
            else if (key == "lever")
                TextureOrPlace(value, n.lever, n.leverAt);
            else if (key == "wheel")
                TextureOrPlace(value, n.wheel, n.wheelAt);
            else if (key == "arms")
            {
                std::istringstream v(value);
                if (Plain(value) == "off")
                    n.arms.off = true;
                else if (v >> n.arms.shift[0] >> n.arms.shift[1] >> n.arms.shift[2] && !(v >> n.arms.scale))
                    n.arms.scale = 1;
            }
            else if (key == "gauge")
            {
                std::istringstream v(value);
                for (float& q : n.gauge)
                    v >> q;
            }
            else if (key == "diallight")
            {
                std::istringstream v(value);
                for (float& q : n.light)
                    if (float x = 0; v >> x)
                        q = std::clamp(x, 0.0f, 1.0f);
            }
            else if (key == "dialdark")
            {
                std::istringstream v(value);
                for (float& q : n.dark)
                    v >> q;
            }
            else if (key == "eye")
            {
                std::istringstream v(value);
                for (float& q : n.eye)
                    if (float x = 0; v >> x)
                        q = std::clamp(x, -0.3f, 0.3f);
            }
            else if (key == "feet") // (on: a cabin without pedals in its model has the driver's legs and feet all the same)
                n.feet = Plain(value) == "on";
            else if (key == "wheeltilt")
                n.wheelTilt = std::clamp(float(atof(value.c_str())), -40.0f, 40.0f);
            else if (key == "wheelstyle")
                n.wheelStyle = std::clamp(atoi(value.c_str()), 1, 5);
            else if (key == "ownwheel" || key == "ownlever")
                (key == "ownwheel" ? n.ownWheel : n.ownLever) = strtoull(value.c_str(), nullptr, 16);
            else if (key == "driver")
                n.driver = Plain(value);
            else if (key == "made")
                n.made = value;
            else if (key == "seats") // ("leather"; else cloth)
                n.leather = Plain(value) == "leather";
            else if (key == "suit")
            {
                std::istringstream v(value);
                v >> n.arms.suit[0] >> n.arms.suit[1] >> n.arms.suit[2];
            }
            else if (key == "openmodel" && value.find_first_of("/\\:") == std::string::npos && value != "..")
                n.openModel = folder / std::filesystem::path(value);
            else if (key == "open")
                n.openAlways = Plain(value) == "always";
            else if (key == "squashline")
            {
                std::istringstream v(value);
                for (float& q : n.squashLine)
                    v >> q;
            }
            else if (key == "hidetri" || key == "outsidetri")
            {
                std::vector<uint32_t>& into = key == "hidetri" ? n.hiddenTri : n.outsideTri;
                std::istringstream v(value);
                for (std::string h; v >> h;)
                    into.push_back(uint32_t(strtoul(h.c_str(), nullptr, 16)));
                std::sort(into.begin(), into.end());
            }
            else if (key == "hide" || key == "hidetoo" || key == "openhide" || key == "roof" || key == "outsidehide" || key == "squash")
            {
                std::vector<Cabin::Hidden>& into = key == "hide" ? n.hidden : key == "hidetoo" ? n.hiddenToo : key == "roof" ? n.roof : key == "outsidehide" ? n.outside : key == "squash" ? n.squash : n.openHidden;
                HiddenOf(value, into);
            }
        }
        if (n.model.empty() || n.cars.empty())
            Log("cabin: %s.ini needs model = and car =", n.name.c_str());
        else
            notes.push_back(std::move(n));
    }
}
void LookThrough()
{
    const std::filesystem::path& cabins = Folder();
    LookThrough(cabins, g_notes);
    std::vector<Note> racing;
    LookThrough(cabins / L"race", racing);
    for (const Note& n : racing)
        for (const std::string& car : n.cars)
            g_racing[car] = n;
    if (!racing.empty())
        Log("cabins: racing interiors: %zu, for %zu cars", racing.size(), g_racing.size());
    LookThroughMirrors(cabins / L"mirrors");
    if (!g_notes.empty())
        Log("cabins: %zu", g_notes.size());
}

// What a piece is made of, by its material's name (tools/kit.py): vinyl is as it was, leather and satin plastic catch the light,
// cloth and carpet do not, metal shines
void FinishOf(const std::string& material, Live& l)
{
    static const struct { const char* name; float tone, shine; } all[] = {
        { "wheel:rim", 0.80f, 3.2f }, { "wheel:hub", 0.86f, 2.2f }, { "wheel:suede", 1, 0.2f }, { "wheel:dark", 1, 2 }, { "wheel:satin", 1, 3.5f }, { "wheel:bright", 1, 9 },
        { "wheel:metal", 1, 7 }, { "wheel:spoke", 1, 5 }, { "wheel:plate", 1, 4 }, { "wheel:qr", 1, 6 }, { "plastic", 0.88f, 2.6f }, { "satin", 0.80f, 1.0f }, { "black", 1, 1.8f }, { "key", 1, 1.6f }, { "wheel:key", 1, 1.6f }, { "dark", 0.95f, 2 },
        { "bright", 1.1f, 10 }, { "chrome", 1, 9 }, { "brass", 1, 8 }, { "seal", 0.8f, 0.8f }, { "alu", 0.9f, 1.5f }, { "mark", 1, 1 }, { "leather", 0.92f, 2.8f }, { "boot", 1, 2.2f }, { "knob", 0.95f, 2.2f }, { "grab", 0.95f, 2.4f }, { "headrest", 1, 0.4f },
        { "seat", 1, 0.4f }, { "cushion", 1, 0.3f }, { "rearseat", 1, 0.3f }, { "carpet", 0.9f, 0 }, { "shelf", 0.9f, 0 }, { "lining", 0.94f, 2.0f } /* the pillars and the rails over the doors; the roof itself is lining2 */, { "visor", 0.96f, 0.3f }, { "belt", 1, 0.5f }, { "strap", 1, 0.5f },
        { "cage", 1, 3 }, { "cagebar", 1, 3 }, { "pad", 1, 0.4f }, { "panel_wood", 1.05f, 6 }, { "panel_carbon", 1, 6 }, { "panel_x", 1, 3 }, { "lever:rod", 1, 10 }, { "lever:bright", 1.05f, 9 }, { "lever:satin", 1, 2.5f },
        { "lever:knob", 1, 4.5f }, { "lever:black", 1, 4 }, { "lever:wood", 1, 6 }, { "lever:leather", 1, 2.8f }, { "lever:boot", 1, 2.4f }, { "lever:dark", 1, 2.4f }, { "doorskin", 1, 2 }, { "tub", 1, 2.2f } };
    const size_t part = std::min({ material.find(":head"), material.find(":arm"), material.find('~') }); // (a mirror's: what it is made of, before that)
    const std::string name = material.substr(0, part);
    for (const auto& f : all)
        if (name == f.name)
            l.tone = f.tone, l.shine = f.shine;
    static const struct { const char* names; Live::Stuff stuff; } made[] = {
        { " leather wheel:rim wheel:sage grab boot lever:boot lever:leather armrest ", Live::kLeather },
        { " seat cushion rearseat headrest shellback belt strap tub:strap pad hb:grip ", Live::kCloth },
        { " plastic grain card dark satin black wheel:hub wheel:dark wheel:key hood pit pillar tower tunnel panelled doorskin lid sill rubber foot shell lining satin scuttle tub:side tub:rim stone tubwall tubdeck ", Live::kPlastic },
        { " carpet mat floor ", Live::kCarpet },
        { " wheel:suede ", Live::kSuede },
        { " lining2 visor shelf ", Live::kLining },
        { " panel_wood panel_carbon panel_x panel_black gloss knob lever:knob lever:black lever:wood lever:white wheel:wood key lamp:lens cage cagebar tub ", Live::kGlossy },
        { " bright alu wheel:bright wheel:metal wheel:spoke wheel:satin wheel:plate wheel:qr lever:rod lever:bright lever:satin lever:shaft lever:collar silver metal ringmetal chrome alloy panel_metal ringsilver sw:metal bezel ventring ", Live::kMetal } };
    std::string bare = name.compare(0, 4, "belt") == 0 ? "belt" : name.compare(0, 4, "ext:") == 0 ? name.substr(4) : name; // (belt150_20_18: a belt of that colour)
    while (!bare.empty() && bare.back() >= '0' && bare.back() <= '9')
        bare.pop_back();
    for (const auto& f : made)
        if (std::string(f.names).find(" " + (bare == "lining" ? name : bare) + " ") != std::string::npos)
            l.stuff = f.stuff;
    if (l.glow || l.paint)
        l.stuff = Live::kBare;
}
// The same as the car really has it, by its .ini: made = seats:leather dash:vinyl doors:cloth pillars:plastic roof:cloth rim:leather
void MadeOf(const std::string& made, const std::string& material, Live& l)
{
    if (l.glow || l.paint || material.find('~') != std::string::npos) // (an option's is its own)
        return;
    static const struct { const char *part, *names; } parts[] = {
        { "seats", " seat cushion rearseat headrest " }, { "dash", " shell grain hood lid " }, { "doors", " card " }, { "pillars", " lining pillar " },
        { "roof", " roof lining2 visor " }, { "rim", " wheel:rim " } };
    static const struct { const char* word; Live::Stuff stuff; float shine; } words[] = {
        { "plastic", Live::kPlastic, 2.2f }, { "vinyl", Live::kVinyl, 2.4f }, { "leather", Live::kLeather, 2.8f }, { "suede", Live::kSuede, 0.2f },
        { "cloth", Live::kCloth, 0.3f }, { "metal", Live::kGlossy, 1.6f }, { "wood", Live::kGlossy, 2.2f }, { "carbon", Live::kGlossy, 2.2f } };
    std::string bare = material;
    while (bare != "lining2" && !bare.empty() && bare.back() >= '0' && bare.back() <= '9')
        bare.pop_back();
    std::istringstream in(made);
    for (std::string one; in >> one;)
        for (const auto& p : parts)
            if (const size_t colon = one.find(':'); colon != std::string::npos && one.compare(0, colon, p.part) == 0 && std::string(p.names).find(" " + bare + " ") != std::string::npos)
                for (const auto& w : words)
                    if (one.compare(colon + 1, std::string::npos, w.word) == 0)
                    {
                        const bool above = p.names[1] == 'l' || p.names[1] == 'r'; // (pillars and roof: their cloth is the flat knit)
                        l.stuff = above && w.stuff == Live::kCloth ? Live::kLining : w.stuff, l.shine = w.shine;
                    }
}
// A trim panel ("panel_x", whatever the car has there) of a light grey: brushed metal
bool Silver(const ownwheel::Model& m, const ownwheel::Piece& p)
{
    if (p.material.compare(0, 7, "panel_x") != 0 && p.material != "panelled")
        return false;
    double sum[3] = {};
    if (p.picture >= 0 && size_t(p.picture) < m.pictures.size() && m.pictures[size_t(p.picture)] && !m.pictures[size_t(p.picture)]->pixels.empty())
    {
        const std::vector<uint32_t>& q = m.pictures[size_t(p.picture)]->pixels;
        const size_t step = q.size() / 1024 + 1;
        size_t n = 0;
        for (size_t i = 0; i < q.size(); i += step, n++)
            for (int c = 0; c < 3; c++)
                sum[c] += q[i] >> (c * 8) & 0xFF;
        for (double& s : sum)
            s /= double(n) * 255;
    }
    else
        for (int c = 0; c < 3; c++)
            sum[c] = std::pow(double(p.color[c]), 1 / 2.2);
    const auto [low, high] = std::minmax({ sum[0], sum[1], sum[2] });
    return low > 0.28 && high - low < 0.06;
}
Live LiveOf(const std::string& whole)
{
    const std::string material = whole.substr(0, whole.find('~')); // (an option's: TagOf)
    std::vector<std::string> w;
    std::istringstream in(material);
    for (std::string s; std::getline(in, s, ':');)
        w.push_back(s);
    Live l;
    if (w.size() >= 3 && w[1] == "head" && !w[2].empty())
        l.head = w[2][0];
    if (!w.empty() && w[0] == "mirror")
        l.head = w.size() >= 2 && !w[1].empty() ? w[1][0] : 'i';
    l.glow = !w.empty() && w[0] == "glow", l.lever = !w.empty() && w[0] == "lever", l.wheel = !w.empty() && w[0] == "wheel";
    l.paint = !w.empty() && w[0] == "paint";
    if (w.size() >= 4 && w[1] == "revs")
        l.kind = Live::kRevs, l.from = float(atof(w[2].c_str())), l.to = float(atof(w[3].c_str()));
    else if (w.size() >= 4 && w[1] == "speed")
        l.kind = Live::kSpeed, l.place = atoi(w[2].c_str()), l.figure = atoi(w[3].c_str());
    else if (w.size() >= 11 && w[1] == "needle")
    {
        const auto n = [&](size_t i) { return float(atof(w[i].c_str())); };
        l.kind = Live::kNeedle, l.shows = w[2] == "revs" ? Live::kOfRevs : w[2] == "mph" ? Live::kOfMph : w[2] == "boost" ? Live::kOfBoost : Live::kOfKmh;
        l.from = n(3), l.to = n(4), l.angle[0] = n(5), l.angle[1] = n(6), l.at[0] = n(7), l.at[1] = n(8), l.at[2] = n(9), l.lean = n(10);
    }
    else if (w.size() >= 3 && w[1] == "gear")
        l.kind = Live::kGear, l.figure = atoi(w[2].c_str());
    else if (w.size() >= 3 && w[1] == "unit")
        l.kind = Live::kUnit, l.figure = w[2] == "mph";
    else if (w.size() >= 6 && w[0] == "water")
    {
        for (int k = 0; k < 3; k++)
            l.at[k] = float(atof(w[1 + k].c_str()));
        l.kind = Live::kWater, l.lean = std::max(float(atof(w[4].c_str())), 0.005f), l.from = std::max(float(atof(w[5].c_str())), 0.0f);
    }
    return l;
}

// the roof down: when it has a model without one, and gt4.ini wants convertibles open
bool Open(const Note& n) { return !n.openModel.empty() && (n.openAlways || GetSettings().roofsDown); }

// a car's driver: up to 1974 (the year its name ends with) in a leather jacket; else in a race suit
bool Vintage(const Note& n)
{
    if (n.driver == "modern" || n.driver == "vintage")
        return n.driver == "vintage";
    const std::string& car = n.cars[0];
    const int year = car.size() > 2 && isdigit((unsigned char)car[car.size() - 1]) && isdigit((unsigned char)car[car.size() - 2]) ? atoi(car.c_str() + car.size() - 2) : 90;
    return year >= 15 && year <= 74; // (00 to 14: a car of this century)
}

// --- fittings (cockpit_fit.h). A racing interior's options are all in its one model, each piece's told by what is after a ~ in its
// material's name (interiors/tools/racespec.py): w1-w5 steering wheels, s1 the driver's seat, p1 the passenger's, b1 the bar their
// belts hang on, c1 half a cage, c2 the rest of it, l1 a sequential lever, l2 an H pattern's
std::string TagOf(const std::string& material)
{
    const size_t at = material.find('~');
    return at == std::string::npos ? std::string() : material.substr(at + 1);
}
// What of a street cabin goes when another is fitted
enum class Group { None, Wheel, Lever, Seats, Belt, Cage, Metal, Dash };
Group GroupOf(const std::string& material)
{
    std::string m = material.substr(0, material.find('~'));
    while (!m.empty() && isdigit((unsigned char)m.back()))
        m.pop_back();
    const auto in = [&](const char* names) { return std::string(names).find(" " + m + " ") != std::string::npos; };
    if (m.rfind("wheel:", 0) == 0)
        return Group::Wheel;
    if (m.rfind("lever:", 0) == 0 || m == "boot")
        return Group::Lever;
    return in(" seat cushion shellback headrest rearseat ") ? Group::Seats : in(" belt ") ? Group::Belt : in(" cage cagebar ") ? Group::Cage :
        in(" floor carpet metal doorskin shelf lining ") ? Group::Metal : in(" grain plastic shell hood ") ? Group::Dash : Group::None;
}
// A piece in another colour: its picture's light and shade are kept, its own colour goes
void Recolour(ownwheel::Model& m, size_t piece, Live& live, int colour, std::map<std::pair<int, int>, int>& done)
{
    ownwheel::Piece& p = m.pieces[piece];
    const float* to = fit::Colour(colour);
    const bool body = colour == fit::kBodyColour;
    if (!to && !body)
        return;
    static const float white[3] = { 0.80f, 0.80f, 0.80f }; // (under the body's own colour)
    if (body)
        live.paint = live.body = true, to = white;
    if (p.picture < 0 || size_t(p.picture) >= m.pictures.size() || !m.pictures[size_t(p.picture)])
    {
        for (int c = 0; c < 3; c++)
            p.color[c] = body ? 1.0f : std::pow(to[c], 2.2f);
        return;
    }
    const auto [at, fresh] = done.emplace(std::pair{ p.picture, colour }, 0);
    if (fresh)
    {
        const hal::GsTexture& from = *m.pictures[size_t(p.picture)];
        auto t = std::make_shared<hal::GsTexture>(from);
        std::vector<uint32_t> many(256);
        const auto light = [](uint32_t q) { return ((q & 0xFF) * 77 + (q >> 8 & 0xFF) * 150 + (q >> 16 & 0xFF) * 29) >> 8; };
        for (const uint32_t q : from.pixels)
            many[light(q)]++;
        size_t seen = 0;
        int mid = 0; // (its three quarters' light is the new colour as it is)
        while (mid < 255 && (seen += many[size_t(mid)]) < from.pixels.size() * 3 / 4)
            mid++;
        const float by = 1.0f / float(std::max(mid, 6));
        for (uint32_t& q : t->pixels)
        {
            const float l = std::min(float(light(q)) * by, 1.35f);
            uint32_t o = q & 0xFF000000;
            for (int c = 0; c < 3; c++)
                o |= uint32_t(std::clamp(to[c] * l * 255.0f, 0.0f, 255.0f)) << (8 * c);
            q = o;
        }
        t->hash = from.hash * 1099511628211ull ^ uint64_t(colour + 1) * 0x9E3779B97F4A7C15ull;
        at->second = int(m.pictures.size());
        m.pictures.push_back(std::move(t));
    }
    p.picture = at->second;
    std::fill(p.color, p.color + 3, 1.0f);
}
// A closed car's racing door skin comes up through the sill over it here and there, bright metal in the black: its top edge goes
// a little lower wherever there is a sill (5 cm at a time along the car, each side). The painted pillars stood on the sill with
// ragged feet: they go down into it, less and less towards its front end, where the windscreen's frame goes on without it
void TuckUnderSills(ownwheel::Model& m)
{
    constexpr float step = 0.05f, down = 0.032f, band = 0.10f;
    constexpr int many = 160; // (4 m to the front, 4 m to the back)
    std::vector<float> sill(2 * many, -9.0f), top(2 * many, -9.0f), strip(2 * many, -9.0f), inner(2 * many, 9.0f);
    float front[2] = { 9, 9 }; // (strip, inner, front: the sill's own piece, its top, its inner edge and where it begins)
    const auto named = [](const std::string& material, const char* names) {
        std::string n = material.substr(0, material.find('~'));
        while (!n.empty() && isdigit((unsigned char)n.back()))
            n.pop_back();
        return std::string(names).find(" " + n + " ") != std::string::npos;
    };
    const auto place = [&](float z) { return std::clamp(int(std::floor(z / step)) + many / 2, 0, many - 1); };
    for (const ownwheel::Piece& p : m.pieces)
    {
        const bool skin = named(p.material, " doorskin ");
        if (!skin && !named(p.material, " plastic dark leather grain shell "))
            continue;
        for (size_t t = 0; t + 2 < p.indices.size(); t += 3)
        {
            const float *q[3] = { p.vertices[p.indices[t]].p, p.vertices[p.indices[t + 1]].p, p.vertices[p.indices[t + 2]].p };
            if (!skin && std::min({ std::fabs(q[0][0]), std::fabs(q[1][0]), std::fabs(q[2][0]) }) < 0.5f)
                continue;
            const float high = std::max({ q[0][1], q[1][1], q[2][1] });
            const float from = std::min({ q[0][2], q[1][2], q[2][2] }), to = std::max({ q[0][2], q[1][2], q[2][2] });
            const bool rail = !skin && to - from >= 0.05f && named(p.material, " plastic ");
            const int side = q[0][0] > 0;
            if (rail)
                front[side] = std::min(front[side], from);
            for (int k = place(from), last = place(to); k <= last; k++)
            {
                const size_t at = size_t(side * many + k);
                float& of = (skin ? top : sill)[at];
                of = std::max(of, high);
                if (rail)
                    strip[at] = std::max(strip[at], high), inner[at] = std::min({ inner[at], std::fabs(q[0][0]), std::fabs(q[1][0]), std::fabs(q[2][0]) });
            }
        }
    }
    for (ownwheel::Piece& p : m.pieces)
        if (named(p.material, " doorskin "))
            for (auto& v : p.vertices)
            {
                const int side = (v.p[0] > 0) * many, k = place(v.p[2]);
                bool under = false; // (or just ahead of where it begins)
                for (int a = std::max(k - 1, 0); a < std::min(k + 8, many) && !under; a++)
                    under = top[size_t(side + a)] > -9 && sill[size_t(side + a)] > top[size_t(side + a)] - 0.05f;
                const float in = v.p[1] - (top[size_t(side + k)] - band);
                if (under && in > 0)
                    v.p[1] -= down * std::min(in / (band * 0.6f), 1.0f);
            }
        else if (named(p.material, " lining "))
            for (auto& v : p.vertices)
            {
                const size_t side = v.p[0] > 0, at = side * many + size_t(place(v.p[2]));
                const float above = strip[at] + 0.07f - v.p[1], behind = v.p[2] - front[side];
                if (strip[at] > -9 && above > 0 && behind > 0 && std::fabs(v.p[0]) > std::max(inner[at] - 0.02f, 0.5f))
                    v.p[1] -= 0.05f * std::min(above / 0.04f, 1.0f) * std::min(behind / 0.12f, 1.0f);
            }
}
// The cabin's model with what is chosen: the racing one with one of each option, or the street one with some of the racing one's
// pieces in place of its own
void Fitted(Cabin& c, const Note* racing, const fit::Fit& f)
{
    c.fit = f;
    using namespace fit;
    if (racing)
    {
        const bool race = f.of[kInterior] == kRacing && !c.open;
        const int wheel = f.of[kWheel] ? f.of[kWheel] : race ? racing->wheelStyle : 0;
        const int cage = f.of[kCage] ? f.of[kCage] : race ? int(kFullCage) : int(kNoCage);
        int seats = f.of[kSeats] ? f.of[kSeats] : race ? int(kOneSeat) : int(kOwnSeats);
        if (!race && !racing->hidden.empty() && std::none_of(c.model.pieces.begin(), c.model.pieces.end(), [](const ownwheel::Piece& p) { return GroupOf(p.material) == Group::Seats; }))
            seats = kOwnSeats; // (an open car whose street seats are GT4's: they cannot go by themselves)
        const int lever = f.of[kLever] ? f.of[kLever] : race ? int(kSequential) : int(kOwnLever);
        ownwheel::Model other;
        std::string error = "its model could not be read";
        const mods::Bytes b = race || wheel || cage >= kHalfCage || seats || lever == kSequential ? FileOf(racing->model) : mods::Bytes();
        if (!b.empty() && ownwheel::FromGlb(b, racing->name, other, error))
        {
            if (race && racing->hidden.empty()) // (an open car's is the door's own top)
                TuckUnderSills(other);
            const auto fits = [&](const std::string& t) {
                return t.empty() ? race : t[0] == 'w' ? atoi(t.c_str() + 1) == wheel : t == "c1" ? cage >= kHalfCage : t == "c2" ? cage == kFullCage : t == "s1" ? seats != kOwnSeats :
                    t == "p1" ? seats == kTwoSeats : t == "b1" ? seats != kOwnSeats && cage < kHalfCage : t == "l1" ? lever == kSequential : t == "l2" ? race && lever == kPattern : false;
            };
            std::vector<ownwheel::Piece> keep;
            if (!race)
                for (ownwheel::Piece& p : c.model.pieces)
                    if (const Group g = GroupOf(p.material); !(g == Group::Wheel && wheel) && !(g == Group::Lever && lever == kSequential) && !(g == Group::Seats && seats && p.material != "rearseat"))
                        keep.push_back(std::move(p));
            const int base = race ? 0 : int(c.model.pictures.size());
            if (race)
                c.model.pictures.clear();
            c.model.pictures.insert(c.model.pictures.end(), other.pictures.begin(), other.pictures.end());
            for (ownwheel::Piece& p : other.pieces)
                if (fits(TagOf(p.material)))
                {
                    p.picture += p.picture >= 0 ? base : 0;
                    keep.push_back(std::move(p));
                }
            c.model.pieces = std::move(keep);
            c.sequential = lever == kSequential;
            if (race || c.sequential)
                c.leverAt = racing->leverAt;
            if (race || wheel)
                c.wheelAt = racing->wheelAt;
            if ((race || c.sequential) && racing->ownLever)
                c.lever = racing->ownLever;
            if ((race || wheel) && racing->ownWheel)
                c.wheel = racing->ownWheel;
            c.stripped = race;
            if (race)
            {
                c.hidden.insert(c.hidden.end(), racing->hiddenToo.begin(), racing->hiddenToo.end());
                c.hiddenTri.insert(c.hiddenTri.end(), racing->hiddenTri.begin(), racing->hiddenTri.end());
                std::sort(c.hiddenTri.begin(), c.hiddenTri.end());
            }
            if (race && !racing->hidden.empty())
            {
                c.hidden.insert(c.hidden.end(), racing->hidden.begin(), racing->hidden.end());
                if (!c.outside.empty() && !c.closed) // (an open car's of ours by hand: what of GT4's goes is one list)
                    c.outside.insert(c.outside.end(), racing->hidden.begin(), racing->hidden.end());
            }
        }
        else if (!b.empty() || race)
            Log("cabin: %s cannot be fitted: %s", racing->name.c_str(), error.c_str());
    }
}
void Colours(Cabin& c)
{
    using namespace fit;
    std::map<std::pair<int, int>, int> done;
    for (size_t i = 0; i < c.model.pieces.size(); i++)
    {
        const Group g = GroupOf(c.model.pieces[i].material);
        const int n = g == Group::Seats ? kSeatColour : g == Group::Belt ? kBeltColour : g == Group::Cage ? kCageColour : g == Group::Metal ? kMetalColour : g == Group::Dash ? kDashColour : -1;
        // (a stripped interior's bare metal is the body's own: painted as the car is, until another colour is chosen)
        const int colour = n < 0 ? 0 : c.fit.of[n] ? c.fit.of[n] : n == kMetalColour && c.stripped ? kBodyColour : 0;
        if (colour)
            Recolour(c.model, i, c.live[i], colour, done);
    }
}

// The pedals' own triangles become pieces of their own, so that they can move. Every cabin has them alike, from the wheel's middle
// (tools of its author's): pads 11 cm left, 2 cm and 12.5 cm right of it, 43 cm ahead; only how low they are differs
constexpr float kPedalX[3] = { -0.110f, 0.020f, 0.125f }, kPedalZ = -0.430f;
void SplitPedals(Cabin& c)
{
    if (!c.wheelIs.set)
        return;
    const float* w = c.wheelIs.at;
    const auto fixed = [&](size_t i) { const Live& l = c.live[i]; return !l.wheel && !l.lever && !l.head && l.kind == Live::kAlways && !l.glow; };
    const auto pad = [&](float x, float z, float y[1]) { // the height the most points of a pad there have in the middle
        std::vector<float> ys;
        for (size_t i = 0; i < c.model.pieces.size(); i++)
            if (fixed(i))
                for (const auto& v : c.model.pieces[i].vertices)
                    if (std::fabs(v.p[0] - w[0] - x) < 0.0305f && std::fabs(v.p[2] - w[2] - z) < 0.018f && v.p[1] < w[1] - 0.15f)
                        ys.push_back(v.p[1]);
        if (ys.size() < 40)
            return false;
        std::nth_element(ys.begin(), ys.begin() + ptrdiff_t(ys.size() / 2), ys.end());
        return y[0] = ys[ys.size() / 2], true;
    };
    bool have[3];
    for (int k = 0; k < 3; k++)
        have[k] = pad(kPedalX[k], kPedalZ, &c.pedals.at[k][1]), c.pedals.at[k][0] = w[0] + kPedalX[k], c.pedals.at[k][2] = w[2] + kPedalZ;
    const bool model = have[1] && have[2];
    if (!model && c.wheelAt.set && !c.feet)
        return;
    for (int k = 0; k < 3 && !model; k++) // (an open car whose footwell is dark: his feet are where pedals would be)
        c.pedals.at[k][1] = w[1] - 0.385f, have[k] = true;
    c.pedals.any = true, c.pedals.clutch = have[0], c.pedals.floor = c.pedals.at[2][1] - 0.142f;
    // (an automatic's brake is wider, to the left)
    for (int k = have[0] ? 0 : 1; k < 3 && model; k++)
    {
        const float* at = c.pedals.at[k];
        const float left = !have[0] && k == 1 ? 0.095f : 0.0315f;
        for (size_t i = 0, all = c.model.pieces.size(); i < all; i++)
        {
            if (!fixed(i) || c.live[i].pedal)
                continue;
            ownwheel::Piece& p = c.model.pieces[i];
            const auto in = [&](uint16_t n) {
                const float* q = p.vertices[n].p;
                return q[0] > at[0] - left && q[0] < at[0] + 0.0315f && q[2] > at[2] - 0.072f && q[2] < at[2] + 0.045f && q[1] > at[1] - 0.062f && q[1] < at[1] + 0.235f;
            };
            ownwheel::Piece own;
            std::vector<uint16_t> stay;
            std::vector<int> to(p.vertices.size(), -1);
            for (size_t t = 0; t + 2 < p.indices.size(); t += 3)
            {
                const bool mine = in(p.indices[t]) && in(p.indices[t + 1]) && in(p.indices[t + 2]);
                for (size_t q = t; q < t + 3; q++)
                    if (!mine)
                        stay.push_back(p.indices[q]);
                    else
                    {
                        int& n = to[p.indices[q]];
                        if (n < 0)
                            n = int(own.vertices.size()), own.vertices.push_back(p.vertices[p.indices[q]]);
                        own.indices.push_back(uint16_t(n));
                    }
            }
            if (own.indices.empty())
                continue;
            own.picture = p.picture, own.blend = p.blend, own.cut = p.cut, own.repeat = p.repeat, own.flat = p.flat, own.material = p.material;
            std::copy_n(p.color, 3, own.color);
            p.indices = std::move(stay);
            Live l = c.live[i];
            l.pedal = "cbt"[k];
            c.model.pieces.push_back(std::move(own)), c.live.push_back(l); // (p is no longer valid)
        }
    }
    // the seat's cushion where the thighs lie, between its raised sides
    std::vector<float> ys;
    for (size_t i = 0; i < c.model.pieces.size(); i++)
        if (fixed(i) && !c.live[i].pedal)
            for (const auto& v : c.model.pieces[i].vertices)
                if (std::fabs(v.p[0] - w[0]) < 0.14f && v.p[2] > w[2] + 0.14f && v.p[2] < w[2] + 0.42f && v.p[1] > c.pedals.floor + 0.04f && v.p[1] < w[1] - 0.24f)
                    ys.push_back(v.p[1]);
    if (ys.size() >= 12)
    {
        std::nth_element(ys.begin(), ys.begin() + ptrdiff_t(ys.size() * 9 / 10), ys.end());
        c.pedals.seat = ys[ys.size() * 9 / 10];
    }
    // the left foot's rest, beside the clutch
    float y = 0;
    if (pad(-0.192f, -0.485f, &y))
        c.pedals.rest = true, c.pedals.restAt[0] = w[0] - 0.192f, c.pedals.restAt[1] = y, c.pedals.restAt[2] = w[2] - 0.485f;
    Log("cabin: %s: pedals: %s, throttle at %.3f %.3f %.3f, the seat %.3f below the wheel%s", c.name.c_str(), have[0] ? "three" : "two", c.pedals.at[2][0], c.pedals.at[2][1], c.pedals.at[2][2], c.pedals.seat ? w[1] - c.pedals.seat : 0.0f, c.pedals.rest ? ", a foot rest" : "");
}
// The back of the driver's seat, its headrest and its harness, as pieces of their own: the eye is a hand's breadth ahead of them, so
// with the head turned they were most of what there was to see
void SplitSeat(Cabin& c)
{
    if (!c.wheelIs.set)
        return;
    const float* w = c.wheelIs.at;
    const float over = (c.pedals.seat ? c.pedals.seat : w[1] - 0.27f) + 0.10f;
    size_t moved = 0;
    // (first the parts that are his seat's alone; only a seat joined to its neighbour is cut out of a box)
    for (int pass = 0; pass < 2 && !moved; pass++)
    for (size_t i = 0, all = c.model.pieces.size(); i < all; i++)
    {
        const std::string& m = c.model.pieces[i].material;
        const Live& live = c.live[i];
        if (live.mine || live.door || live.wheel || live.lever || live.pedal || live.head)
            continue;
        // (of the metal parts the headrest's two posts alone: they stood in the air behind him)
        const bool posts = m == "bright" || m == "satin" || m == "dark" || m == "gloss";
        if (posts ? pass != 0 : GroupOf(m) != Group::Seats && m.find("strap") == std::string::npos && m.find("pad") == std::string::npos)
            continue;
        ownwheel::Piece own;
        {
            ownwheel::Piece& p = c.model.pieces[i];
            // (whole parts, their points joined by place: a seat's bolsters reach farther out than the box they are found with, and
            // torn edges were left of them beside the door)
            const size_t n = p.vertices.size();
            std::vector<uint32_t> up(n);
            std::iota(up.begin(), up.end(), 0u);
            const auto root = [&](uint32_t k) {
                while (up[k] != k)
                    k = up[k] = up[up[k]];
                return k;
            };
            std::map<std::array<int, 3>, uint32_t> places;
            for (uint32_t k = 0; k < n; k++)
            {
                const float* q = p.vertices[k].p;
                const auto [it, added] = places.try_emplace({ int(std::lround(q[0] * 2000)), int(std::lround(q[1] * 2000)), int(std::lround(q[2] * 2000)) }, k);
                if (!added)
                    up[root(k)] = root(it->second);
            }
            for (size_t t = 0; t + 2 < p.indices.size(); t += 3)
                up[root(p.indices[t])] = root(p.indices[t + 1]), up[root(p.indices[t + 1])] = root(p.indices[t + 2]);
            struct Part { float low = 9, high = -9, foot = 9, head = -9, front = 9, back = -9; bool in = false; };
            std::map<uint32_t, Part> parts;
            const auto behind = [&](const float* q) { return q[1] > over && q[2] > w[2] + 0.20f && q[2] < w[2] + 1.00f; };
            for (uint32_t k = 0; k < n; k++)
            {
                const float* q = p.vertices[k].p;
                Part& a = parts[root(k)];
                a.foot = std::min(a.foot, q[1]), a.head = std::max(a.head, q[1]), a.front = std::min(a.front, q[2]), a.back = std::max(a.back, q[2]);
                a.low = std::min(a.low, q[0]), a.high = std::max(a.high, q[0]), a.in |= behind(q) && std::fabs(q[0] - w[0]) < 0.34f;
            }
            const auto its = [&](uint32_t k) { // (his: in the middle behind the wheel, no wider than a seat)
                const Part& a = parts[root(k)];
                // (or a flat badge on the headrest: a black disc hung in the air behind him)
                const bool badge = a.back - a.front < 0.02f && a.high - a.low < 0.12f && a.head - a.foot < 0.12f && a.foot > over + 0.10f && a.head < w[1] + 0.40f;
                if (posts && !badge && (a.high - a.low > 0.03f || a.back - a.front > 0.06f || a.head - a.foot < 0.04f || a.head - a.foot > 0.20f))
                    return false;
                return a.in && std::fabs((a.low + a.high) / 2 - w[0]) < 0.16f && a.high - a.low < 0.80f;
            };
            std::vector<uint16_t> stay;
            std::map<std::pair<uint16_t, uint16_t>, uint16_t> cuts; // (new points on an edge at the cushion's height)
            const auto cut = [&](uint16_t a, uint16_t b) {
                const auto key = std::minmax(a, b);
                const auto at = cuts.find({ key.first, key.second });
                if (at != cuts.end())
                    return at->second;
                ownwheel::Vertex v = p.vertices[a];
                const ownwheel::Vertex u = p.vertices[b];
                const float f = (over - v.p[1]) / (u.p[1] - v.p[1]);
                for (int k = 0; k < 3; k++)
                    v.p[k] += (u.p[k] - v.p[k]) * f, v.n[k] += (u.n[k] - v.n[k]) * f;
                for (int k = 0; k < 2; k++)
                    v.uv[k] += (u.uv[k] - v.uv[k]) * f;
                p.vertices.push_back(v);
                return cuts[{ key.first, key.second }] = uint16_t(p.vertices.size() - 1);
            };
            std::vector<uint16_t> out;
            const std::vector<uint16_t> all = p.indices;
            for (size_t t = 0; t + 2 < all.size(); t += 3)
            {
                const uint16_t* q = &all[t];
                float mid[3] = {};
                for (int e = 0; e < 3; e++)
                    for (int k = 0; k < 3; k++)
                        mid[k] += p.vertices[q[e]].p[k] / 3;
                const bool whole = its(q[0]);
                if (mid[2] <= w[2] + 0.20f || mid[2] >= w[2] + 1.00f || (!whole && (pass == 0 || std::fabs(mid[0] - w[0]) >= 0.34f)))
                {
                    stay.insert(stay.end(), q, q + 3);
                    continue;
                }
                const bool above[3] = { p.vertices[q[0]].p[1] > over, p.vertices[q[1]].p[1] > over, p.vertices[q[2]].p[1] > over };
                const int count = above[0] + above[1] + above[2];
                if (count == 0 || count == 3 || p.vertices.size() > 65000)
                {
                    std::vector<uint16_t>& to = mid[1] > over ? out : stay;
                    to.insert(to.end(), q, q + 3);
                    continue;
                }
                int one = 0; // (the point alone on its side)
                while (above[one] != (count == 1))
                    one++;
                const uint16_t a = q[one], b = q[(one + 1) % 3], d = q[(one + 2) % 3], ab = cut(a, b), ad = cut(a, d);
                std::vector<uint16_t>& tip = count == 1 ? out : stay;
                std::vector<uint16_t>& rest = count == 1 ? stay : out;
                tip.insert(tip.end(), { a, ab, ad });
                rest.insert(rest.end(), { ab, b, d, ab, d, ad });
            }
            std::vector<int> to(p.vertices.size(), -1);
            for (const uint16_t q : out)
            {
                if (to[q] < 0)
                    to[q] = int(own.vertices.size()), own.vertices.push_back(p.vertices[q]);
                own.indices.push_back(uint16_t(to[q]));
            }
            if (own.indices.empty())
                continue;
            moved += posts ? 0 : own.indices.size() / 3;
            own.picture = p.picture, own.blend = p.blend, own.cut = p.cut, own.repeat = p.repeat, own.flat = p.flat, own.material = p.material;
            std::copy_n(p.color, 3, own.color);
            if (stay.empty())
            {
                c.live[i].mine = true;
                continue;
            }
            p.indices = std::move(stay);
        }
        Live l = c.live[i];
        l.mine = true;
        c.model.pieces.push_back(std::move(own)), c.live.push_back(l);
    }
    Log("cabin: %s: the driver's seat's back: %zu triangles", c.name.c_str(), moved);
}
// Its lever's knob: the middle of its top four centimetres
void FindKnob(Cabin& c)
{
    float top = -1;
    for (size_t i = 0; i < c.model.pieces.size(); i++)
        if (c.live[i].lever)
            for (const auto& v : c.model.pieces[i].vertices)
                top = std::max(top, v.p[1]);
    if (top < 0.04f)
        return;
    float lo[3] = { 1, 1, 1 }, hi[3] = { -1, -1, -1 };
    for (size_t i = 0; i < c.model.pieces.size(); i++)
        if (c.live[i].lever)
            for (const auto& v : c.model.pieces[i].vertices)
                if (v.p[1] > top - 0.040f)
                    for (int k = 0; k < 3; k++)
                        lo[k] = std::min(lo[k], v.p[k]), hi[k] = std::max(hi[k], v.p[k]);
    for (int k = 0; k < 3; k++)
        c.knob[k] = (lo[k] + hi[k]) / 2;
    c.knobHalf = std::clamp((hi[0] - lo[0] + hi[2] - lo[2]) / 4, 0.012f, 0.034f);
    Log("cabin: %s: gear knob %.3f above its foot, %.0f mm wide%s", c.name.c_str(), c.knob[1], c.knobHalf * 2000, c.sequential ? ", sequential" : "");
}

// Its wheel's rim, which the driver holds: the outermost of the wheel's points round its middle, less half the rim's thickness
void MeasureWheel(Cabin& c)
{
    if (!c.wheelIs.set)
        return;
    float most = 0;
    for (size_t i = 0; i < c.model.pieces.size(); i++)
        if (c.live[i].wheel)
            for (const auto& v : c.model.pieces[i].vertices)
                if (std::fabs(v.p[2]) < 0.08f)
                    most = std::max(most, std::sqrt(v.p[0] * v.p[0] + v.p[1] * v.p[1]));
    float lo = 1, hi = -1;
    for (size_t i = 0; i < c.model.pieces.size(); i++)
        if (c.live[i].wheel)
            for (const auto& v : c.model.pieces[i].vertices)
                if (std::fabs(v.p[2]) < 0.08f && std::sqrt(v.p[0] * v.p[0] + v.p[1] * v.p[1]) > most - 0.025f)
                    lo = std::min(lo, v.p[2]), hi = std::max(hi, v.p[2]);
    const float half = hi > lo ? std::clamp((hi - lo) / 2, 0.008f, 0.025f) : 0.015f;
    c.rim = most > 0.08f ? most - half : 0, c.rimAt = hi > lo ? (hi + lo) / 2 : 0, c.rimHalf = half;
    // round it: where each way's outermost triangle edge crosses it (a flat part has corners at its ends alone)
    for (size_t i = 0; i < c.model.pieces.size() && c.rim > 0; i++)
        if (const auto& p = c.model.pieces[i]; c.live[i].wheel)
            for (size_t t = 0; t < p.indices.size(); t++)
            {
                const float* a = p.vertices[p.indices[t]].p;
                const float* b = p.vertices[p.indices[t % 3 == 2 ? t - 2 : t + 1]].p;
                if (std::fabs(a[2]) > 0.08f || std::fabs(b[2]) > 0.08f)
                    continue;
                for (int k = 0; k < 72; k++)
                {
                    const float w = float(k) * 5 * 3.14159265f / 180, dx = -std::sin(w), dy = std::cos(w);
                    const float sa = a[0] * dy - a[1] * dx, sb = b[0] * dy - b[1] * dx; // (which side of the way each end is)
                    if ((sa > 0) == (sb > 0))
                        continue;
                    const float q = sa / (sa - sb), out = (a[0] + (b[0] - a[0]) * q) * dx + (a[1] + (b[1] - a[1]) * q) * dy;
                    c.rimBy[k] = std::max(c.rimBy[k], out - half);
                }
            }
    // (a GT wheel's flat bottom is at 0.76 to 0.85 of its radius, a prototype's further in; a road car's merely flattened one at 0.90 up)
    static const bool allRound = [] { const char* v = std::getenv("GT4_GT_WHEEL"); return v && *v == '0'; }(); // (tests: as it was)
    c.shaped = c.rim > 0 && !allRound && (*std::min_element(std::begin(c.rimBy), std::end(c.rimBy)) + half) / most < 0.87f;
    for (float& r : c.rimBy) // (nothing there, or a spoke alone: as if it were round)
        r = r > c.rim * 0.6f ? r : c.rim;
    if (c.rim > 0)
    {
        const auto nearby = std::make_shared<grip::Field>();
        nearby->Begin(c.rim, c.rimAt);
        for (size_t i = 0; i < c.model.pieces.size(); i++)
            if (const auto& p = c.model.pieces[i]; c.live[i].wheel)
                for (size_t t = 0; t + 2 < p.indices.size(); t += 3)
                    nearby->Triangle(p.vertices[p.indices[t]].p, p.vertices[p.indices[t + 1]].p, p.vertices[p.indices[t + 2]].p);
        nearby->End();
        c.wheelNear = nearby;
    }
    Log("cabin: %s: wheel rim %.3f m (outer %.3f)%s", c.name.c_str(), c.rim, most, c.shaped ? ", a GT wheel: 240 degrees" : "");
}

// What shines of an instrument by night: its bright ink, or its white face with the figures dark on it; a grey plate or a dark dial does not
void LitPictures(Cabin& c)
{
    std::unordered_map<int, int> made;
    const size_t many = c.model.pieces.size();
    for (size_t i = 0; i < many; i++)
    {
        const ownwheel::Piece& p = c.model.pieces[i];
        Live& l = c.live[i];
        if (!l.glow || l.kind == Live::kNeedle)
            continue;
        const auto is = [&](const char* name) { return p.material.rfind(name, 0) == 0; };
        const bool dial = is("glow:dials") || is("glow:gauge"), panel = is("glow:keys") || is("glow:radio") || is("glow:clock") || is("glow:screen");
        if (is("glow:hub")) // (a needle's cap)
            l.litPicture = -2;
        if ((!dial && !panel) || p.picture < 0 || size_t(p.picture) >= c.model.pictures.size() || !c.model.pictures[size_t(p.picture)])
            continue;
        const auto [at, fresh] = made.try_emplace(p.picture, -2);
        if (fresh)
        {
            auto t = std::make_shared<hal::GsTexture>(*c.model.pictures[size_t(p.picture)]);
            size_t bright = 0;
            for (uint32_t& q : t->pixels)
            {
                const uint32_t most = std::max({ q & 255, q >> 8 & 255, q >> 16 & 255 });
                const float x = std::clamp((float(most) / 255 - 0.42f) / 0.30f, 0.0f, 1.0f);
                float s = x * x * (3 - 2 * x);
                if (c.dialDark[0] >= 0)
                {
                    float off = 0;
                    for (int k = 0; k < 3; k++)
                        off = std::max(off, std::fabs(float(q >> k * 8 & 255) - c.dialDark[k]));
                    s *= std::clamp((off - 14) / 14, 0.0f, 1.0f);
                }
                // in the lamps' colour; what has a colour of its own, a red zone, keeps that
                const uint32_t least = std::min({ q & 255, q >> 8 & 255, q >> 16 & 255 });
                const float own = most ? std::clamp((float(most - least) / float(most) - 0.25f) / 0.45f, 0.0f, 1.0f) : 0;
                uint32_t to = q & 0xFF000000;
                for (int k = 0; k < 3; k++)
                    to |= uint32_t(float(q >> k * 8 & 255) * s * (dial || is("glow:keys") ? c.dialLight[k] + (0.75f - c.dialLight[k]) * own : 0.5f)) << k * 8;
                q = to;
                bright += s > 0.5f && q >> 24 > 128;
            }
            t->hash = (t->hash ^ 0x4C4954ull) * 0x100000001B3ull;
            if (dial || bright < t->pixels.size() * 2 / 5) // (a radio with a silver front is lit by nothing)
                at->second = int(c.model.pictures.size()), c.model.pictures.push_back(std::move(t));
        }
        l.litPicture = at->second;
    }
}
std::shared_ptr<const Cabin> Read(const Note& n, const Note* racing = nullptr, const fit::Fit& f = {})
{
    const ULONGLONG t0 = GetTickCount64();
    auto c = std::make_shared<Cabin>();
    c->open = Open(n);
    c->name = n.name, c->hidden = c->open && !n.openHidden.empty() ? n.openHidden : n.hidden, c->lever = n.lever, c->wheel = n.wheel;
    if (c->open)
    {
        c->roof = n.roof, c->squash = n.squash;
        std::copy(n.squashLine, n.squashLine + 5, c->squashLine);
    }
    c->outside = n.outside;
    if (!c->open)
        c->hiddenTri = n.hiddenTri, c->outsideTri = n.outsideTri;
    if (c->outside.empty() && !n.leverAt.set && !n.wheelAt.set) // (an open car's own list, made before "outside_hide": GT4's dashboard alone)
        c->outside = n.hidden;
    c->leverAt = n.leverAt, c->wheelAt = n.wheelAt, c->closed = n.leverAt.set || n.wheelAt.set;
    std::copy(n.light, n.light + 3, c->dialLight), std::copy(n.light + 3, n.light + 6, c->needleLight), std::copy(n.dark, n.dark + 3, c->dialDark);
    c->arms = n.arms, c->wheelTilt = n.wheelTilt, c->feet = n.feet;
    std::copy(n.eye, n.eye + 3, c->eye);
    c->vintage = Vintage(n);
    std::string error;
    try
    {
        const mods::Bytes b = FileOf(c->open ? n.openModel : n.model);
        if (b.empty())
            error = "its model could not be read";
        else if (ownwheel::FromGlb(b, n.name, c->model, error))
        {
            Fitted(*c, racing, f);
            c->wheelIs = c->wheelAt; // (an open car's racing wheel has a place too, which its street one has not)
            const bool tub = std::any_of(c->model.pieces.begin(), c->model.pieces.end(), [](const ownwheel::Piece& p) { return p.material == "tub:side"; });
            const bool caged = std::any_of(c->model.pieces.begin(), c->model.pieces.end(), [](const ownwheel::Piece& p) { return p.material == "cage" || p.material == "tub:side"; });
            for (const ownwheel::Piece& p : c->model.pieces)
            {
                c->live.push_back(LiveOf(p.material)), FinishOf(p.material, c->live.back());
                if (n.leather && c->live.back().stuff == Live::kCloth && p.material.find("belt") == std::string::npos && p.material.find("strap") == std::string::npos)
                    c->live.back().stuff = Live::kLeather, c->live.back().shine = 2.8f;
                if (!n.made.empty())
                    MadeOf(n.made, p.material, c->live.back());
                if (const Live::Stuff was = c->live.back().stuff; caged && (was == Live::kCarpet || p.material == "shelf") && p.material.compare(0, 3, "mat") != 0)
                    c->live.back().stuff = Live::kGlossy, c->live.back().shine = 0.9f; // (a race car's floor is bare or painted metal)
                if (tub && p.material == "leather" && c->live.back().stuff == Live::kLeather)
                    c->live.back().stuff = Live::kPlastic, c->live.back().shine = 1.6f; // (the walls about a racing prototype's seat)
                if (Silver(c->model, p))
                    c->live.back().stuff = Live::kMetal, c->live.back().shine = 4;
            }
            Colours(*c);
            if (hal::ModuleFeatureOn("rygar", "weather"))
                LitPictures(*c);
        }
    }
    catch (const std::exception& e) // (a broken file's sizes)
    {
        error = e.what();
    }
    if (c->live.empty())
    {
        Log("cabin: %s cannot be used: %s", n.name.c_str(), error.c_str());
        return nullptr;
    }
    size_t triangles = 0;
    for (size_t i = 0; i < c->model.pieces.size(); i++)
    {
        ownwheel::Piece& p = c->model.pieces[i];
        triangles += p.indices.size() / 3, p.flat = c->live[i].glow;
    }
    Shade(*c);
    SplitPedals(*c), SplitSeat(*c), FindKnob(*c);
    MeasureWheel(*c);
    Log("cabin: %s: %zu pieces, %zu triangles, %zu pictures, read in %llu ms", n.name.c_str(), c->model.pieces.size(), triangles, c->model.pictures.size(), GetTickCount64() - t0);
    return c;
}
}

// (needs the .ini files read; takes no lock: g_doorMirrors stays as it is then)
static std::shared_ptr<const Cabin> WithMirrors(const std::shared_ptr<const Cabin>& cabin, const std::string& car)
{
    const auto at = g_doorMirrors.find(car);
    if (!cabin || at == g_doorMirrors.end())
        return cabin;
    ownwheel::Model m;
    std::string error = "it could not be read";
    try
    {
        const mods::Bytes b = FileOf(at->second.model);
        if (b.empty() || !ownwheel::FromGlb(b, "mirrors", m, error))
            m.pieces.clear();
    }
    catch (const std::exception& e)
    {
        error = e.what(), m.pieces.clear();
    }
    if (m.pieces.empty())
    {
        Log("cabin: door mirrors: %s", error.c_str());
        return cabin;
    }
    auto c = std::make_shared<Cabin>(*cabin);
    for (ownwheel::Piece& p : m.pieces)
    {
        // (the '64 GTO's chrome has a plate of its quarter light too, loose by the windscreen: a white square)
        if (at->second.model.filename() == L"pontiac_gto_389_348_64.glb")
        {
            std::vector<std::remove_cvref_t<decltype(p.indices[0])>> kept;
            for (size_t t = 0; t + 2 < p.indices.size(); t += 3)
                if (std::any_of(&p.indices[t], &p.indices[t] + 3, [&](const auto i) { return std::fabs(p.vertices[i].p[0]) > 0.80f; }))
                    kept.insert(kept.end(), &p.indices[t], &p.indices[t] + 3);
            p.indices.assign(kept.begin(), kept.end());
        }
        p.picture = -1;
        c->live.push_back(LiveOf(p.material)), FinishOf(p.material, c->live.back()), c->live.back().door = true;
        c->model.pieces.push_back(std::move(p));
    }
    HiddenOf(at->second.hide, c->doorMirrors);
    if (int n = 0; sscanf(at->second.paint.c_str(), "%u/%u@%f,%f,%f%n", &c->paintAt.triangles, &c->paintAt.points, &c->paintAt.at[0], &c->paintAt.at[1], &c->paintAt.at[2], &n) == 5)
        for (int more = 0; c->paintAt.many < 7 && sscanf(at->second.paint.c_str() + n, ",%f,%f%n", &c->paintAt.uv[c->paintAt.many][0], &c->paintAt.uv[c->paintAt.many][1], &more) == 2; n += more)
            c->paintAt.many++;
    return c;
}

std::shared_ptr<const Cabin> Seated(const std::shared_ptr<const Cabin>& cabin, const float wheel[3], float radius)
{
    auto c = std::make_shared<Cabin>(*cabin);
    c->wheelIs.set = true, std::copy(wheel, wheel + 3, c->wheelIs.at);
    SplitPedals(*c), SplitSeat(*c), FindKnob(*c);
    c->gt4s = std::none_of(c->live.begin(), c->live.end(), [](const Live& l) { return l.wheel; });
    if (!c->gt4s)
        MeasureWheel(*c);
    else // (GT4's own, round: its radius is all there is)
    {
        c->rimHalf = 0.014f, c->rim = std::clamp(radius, 0.14f, 0.24f) - c->rimHalf;
        std::fill(std::begin(c->rimBy), std::end(c->rimBy), c->rim);
        Log("cabin: %s: GT4's own wheel, %.3f m", c->name.c_str(), radius);
    }
    if (c->rim < 0.11f) // (nothing two hands can hold: a tiller, handlebars)
        c->rim = 0;
    return c;
}

void SetBoostKit(int kit) { g_boostKit = kit; }
static bool Gauged(const fit::Fit& f) { return f.of[fit::kGauge] == fit::kGaugeAlways || (f.of[fit::kGauge] == fit::kGaugeWithKit && g_boostKit.load()); }
// and with a boost gauge on its dashboard: one model for all cars, its foot at 0, its dial to +z
static std::shared_ptr<const Cabin> WithGauge(const std::shared_ptr<const Cabin>& cabin, const Note& n)
{
    if (!cabin || std::all_of(n.gauge, n.gauge + 4, [](float q) { return q == 0; }))
        return cabin;
    ownwheel::Model m;
    std::string error = "it could not be read";
    const mods::Bytes b = FileOf(Folder() / L"gauge" / L"boost.glb");
    try
    {
        if (b.empty() || !ownwheel::FromGlb(b, "gauge", m, error))
            m.pieces.clear();
    }
    catch (const std::exception& e)
    {
        error = e.what(), m.pieces.clear();
    }
    if (m.pieces.empty())
    {
        Log("cabin: boost gauge: %s", error.c_str());
        return cabin;
    }
    auto c = std::make_shared<Cabin>(*cabin);
    const float yaw = n.gauge[3] * 3.14159265f / 180, s = std::sin(yaw), q = std::cos(yaw);
    const auto turn = [&](float* p) { const float x = p[0], z = p[2]; p[0] = q * x + s * z, p[2] = q * z - s * x; };
    const int base = int(c->model.pictures.size());
    c->model.pictures.insert(c->model.pictures.end(), m.pictures.begin(), m.pictures.end());
    for (ownwheel::Piece& p : m.pieces)
    {
        Live l = LiveOf(p.material);
        FinishOf(p.material, l);
        if (l.kind == Live::kNeedle)
        {
            turn(l.at), l.yaw = yaw; // (its points are from its middle)
            for (int k = 0; k < 3; k++)
                l.at[k] += n.gauge[k];
        }
        else
            for (auto& v : p.vertices)
            {
                turn(v.p), turn(v.n);
                for (int k = 0; k < 3; k++)
                    v.p[k] += n.gauge[k];
            }
        p.picture += p.picture >= 0 ? base : 0, p.flat = l.glow;
        c->live.push_back(l);
        c->model.pieces.push_back(std::move(p));
    }
    Log("cabin: %s: boost gauge at %.3f %.3f %.3f", c->name.c_str(), n.gauge[0], n.gauge[1], n.gauge[2]);
    return c;
}

bool ModelPicture(uint64_t texture)
{
    std::lock_guard lock(g_lock);
    if (!g_looked)
        g_looked = true, LookThrough();
    // (all of them in one set: asked of every picture of a race as it starts, going through the lists each time held it up 150 ms)
    static const std::unordered_set<uint64_t> pictures = [] {
        std::unordered_set<uint64_t> all;
        for (const Note& n : g_notes)
            for (const Cabin::Hidden& h : n.hidden)
                all.insert(h.texture);
        return all;
    }();
    return texture && pictures.contains(texture);
}

int ModelOf(uint64_t texture, uint32_t triangles, uint32_t points)
{
    static std::unordered_map<uint64_t, int> by; // (texture, triangles, points) mixed: the note's index
    static bool made = false;
    std::lock_guard lock(g_lock);
    if (!made)
    {
        if (!g_looked)
            g_looked = true, LookThrough();
        made = true;
        for (size_t n = 0; n < g_notes.size(); n++)
            for (const Cabin::Hidden& h : g_notes[n].hidden)
                if (h.texture && h.triangles && h.points)
                {
                    const uint64_t key = h.texture ^ (uint64_t(h.triangles) << 40) ^ (uint64_t(h.points) << 52);
                    by.emplace(key, int(n)); // (a car's trims share their pieces: the first's cabin stands for them)
                }
    }
    if (!texture)
        return -1;
    const auto at = by.find(texture ^ (uint64_t(triangles) << 40) ^ (uint64_t(points) << 52));
    return at == by.end() || at->second < 0 ? -1 : at->second;
}

std::shared_ptr<const Cabin> Model(int model)
{
    struct Kept { int model; bool open; std::shared_ptr<const Cabin> c; bool reading; ULONGLONG used; };
    static std::vector<Kept> kept;
    std::unique_lock lock(g_lock);
    if (model < 0 || size_t(model) >= g_notes.size())
        return nullptr;
    const Note& n = g_notes[size_t(model)];
    const bool open = Open(n);
    const auto at = std::find_if(kept.begin(), kept.end(), [&](const Kept& k) { return k.model == model && k.open == open; });
    if (at != kept.end())
    {
        at->used = GetTickCount64();
        return at->c;
    }
    if (std::count_if(kept.begin(), kept.end(), [](const Kept& k) { return k.reading; }) >= 2) // (two at a time)
        return nullptr;
    if (kept.size() >= 8) // (the longest unused goes)
        kept.erase(std::min_element(kept.begin(), kept.end(), [](const Kept& a, const Kept& b) { return a.used < b.used; }));
    kept.push_back({ model, open, nullptr, true, GetTickCount64() });
    std::thread([note = n, model, open] {
        const auto c = Read(note);
        std::lock_guard lock2(g_lock);
        for (Kept& k : kept)
            if (k.model == model && k.open == open)
                k.c = c, k.reading = false;
    }).detach();
    return nullptr;
}

const std::vector<Opened>& AlwaysOpen()
{
    static std::vector<Opened> roofs;
    static bool made = false;
    std::lock_guard lock(g_lock);
    if (!made)
    {
        if (!g_looked)
            g_looked = true, LookThrough();
        made = true;
        for (const Note& n : g_notes)
            if (n.openAlways && !n.openModel.empty() && (!n.roof.empty() || !n.squash.empty()))
            {
                Opened o{ n.roof, n.squash, {} };
                std::copy(n.squashLine, n.squashLine + 5, o.line);
                roofs.push_back(std::move(o));
            }
    }
    return roofs;
}

void LookAhead()
{
    std::lock_guard lock(g_lock);
    if (!g_looked)
        g_looked = true, LookThrough();
}
bool On() { return g_on.load() && Cockpits(); }
void SetOn(bool on) { g_on = on; }
bool SettingsKey(const std::string& key, const std::string& value)
{
    if (key != "cockpit_cabins")
        return false;
    g_on = value != "off" && value != "false" && value != "0" && value != "no";
    return true;
}

std::shared_ptr<const Cabin> Now()
{
    if (!g_on.load())
        return nullptr;
    std::lock_guard lock(g_lock);
    if (!g_looked)
        g_looked = true, LookThrough();
    if (g_notes.empty())
        return nullptr;
    const std::string car = Plain(livery::PlayerCar());
    const auto n0 = std::find_if(g_notes.begin(), g_notes.end(), [&](const Note& x) { return std::find(x.cars.begin(), x.cars.end(), car) != x.cars.end(); });
    const fit::Fit want = fit::For(car);
    const bool gauge = Gauged(want);
    static bool gauged = false;
    static fit::Fit asked; // (what the one shown or being read is fitted with)
    if (car == g_car && want == asked && gauge == gauged && (!g_now || n0 == g_notes.end() || g_now->open == Open(*n0)))
        return g_now;
    const auto before = car == g_car ? g_now : nullptr; // (another fitting: as it was till that is read)
    g_car = car, g_now = nullptr, asked = want, gauged = gauge;
    if (static const bool log = getenv("GT4_INSIDE_LOG") != nullptr; log) // (the name an .ini wants)
        Log("cabin: the car is %s", livery::PlayerCar().c_str());
    const auto n = std::find_if(g_notes.begin(), g_notes.end(), [&](const Note& x) { return std::find(x.cars.begin(), x.cars.end(), car) != x.cars.end(); });
    if (n == g_notes.end())
        return nullptr;
    if (g_read && g_read->name == n->name && g_read->open == Open(*n) && g_read->fit == want)
        return g_now = gauge ? WithGauge(WithMirrors(g_read, car), *n) : WithMirrors(g_read, car);
    const auto r = g_racing.find(car);
    std::thread([note = *n, racing = r == g_racing.end() ? std::shared_ptr<Note>() : std::make_shared<Note>(r->second), want, car, gauge] {
        const auto c = Read(note, racing.get(), want), with = gauge ? WithGauge(WithMirrors(c, car), note) : WithMirrors(c, car);
        std::lock_guard lock2(g_lock);
        if (c)
            g_read = c;
        if (g_car == car && asked == want && gauged == gauge)
            g_now = with;
    }).detach();
    return g_now = before && before->open == Open(*n) ? before : nullptr;
}
}
