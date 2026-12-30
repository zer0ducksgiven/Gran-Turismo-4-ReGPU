// The modules (modules.h): what gt4.ini says of each, and what became of its features.
#include "hal/modules.h"
#include "hal/garage_snap.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <utility>

#include "hal/ini_text.h"
#include "hal/rygar/features.h"
#include "hal/vspec.h"
#include "host/log.h"
#include "host/settings.h"

namespace
{
std::string Env(const std::string& name)
{
    char v[256];
    const DWORD n = GetEnvironmentVariableA(name.c_str(), v, sizeof v);
    return n && n < sizeof v ? std::string(v, n) : std::string();
}
const std::vector<hal::ModuleFeature>& ZTune() // Z-tune's own list, in the registry's words
{
    static const std::vector<hal::ModuleFeature> list = [] {
        std::vector<hal::ModuleFeature> v;
        for (const VspecFeatureInfo& f : kVspecFeatures)
            v.push_back({ f.key, f.group, f.name, f.about });
        return v;
    }();
    return list;
}
std::mutex g_lock;
std::map<std::string, std::string> g_notApplied; // "rygar/penalties": why
std::string JsonText(const std::string& s)
{
    std::string t = "\"";
    for (const char c : s)
    {
        if (c == '"' || c == '\\')
            t += '\\';
        t += uint8_t(c) < 32 ? ' ' : c;
    }
    return t + "\"";
}
}

std::span<const hal::ModuleInfo> hal::Modules()
{
    static const ModuleInfo list[] = {
        { "ztune", "Z-tune", "", "", "Our GT Mode overhaul.", ZTune(), {} },
        { rygar::kId, "Rygar Edition", "Rygar Nelson", "1.3.3", "Time of day and weather that change as you race, qualifying, penalties, higher payouts, a used car dealer and the Circuit Experience.", rygar::kFeatures, rygar::kOptions },
    };
    return list;
}

namespace
{
// Rygar Edition's switches and numbers as they are now. Read by any thread, changed by the game's own option pages
struct Live
{
    std::atomic<bool> chosen{ false }; // the module's own switch
    bool on = false;                   // ... as it was at the start
    std::atomic<bool> features[std::size(hal::rygar::kFeatures)]{}; // chosen
    bool atStart[std::size(hal::rygar::kFeatures)]{};
    std::atomic<double> options[std::size(hal::rygar::kOptions)]{};
};
double Number(const hal::ModuleOption& o, const std::string& text) // what gt4.ini has for it, as one it may be
{
    if (*o.choices)
    {
        const std::string words = o.choices;
        size_t at = 0;
        for (int i = 0; at <= words.size(); i++)
        {
            const size_t end = std::min(words.find('|', at), words.size());
            if (hal::IniLower(text) == words.substr(at, end - at))
                return i;
            at = end + 1;
        }
        return o.normal;
    }
    char* end = nullptr;
    const double v = strtod(text.c_str(), &end);
    if (text.empty() || end == text.c_str() || !std::isfinite(v))
        return o.normal;
    return std::clamp(o.least + std::round((v - o.least) / o.step) * o.step, o.least, o.most);
}
Live& Rygar()
{
    static Live live;
    static const bool read = [] {
        const std::string e = Env("GT4_RYGAR");
#if GT4_SPECII // the legacy Spec II program is another game, with none of its code
        live.on = live.chosen = false;
#else
        live.on = live.chosen = e.empty() ? GetSettings().rygar : e[0] != '0';
#endif
        char v[2];
        const bool given = GetEnvironmentVariableA("GT4_RYGAR_OFF", v, sizeof v) || GetLastError() != ERROR_ENVVAR_NOT_FOUND; // (empty: none off)
        std::vector<std::string> off = hal::IniList(given ? Env("GT4_RYGAR_OFF") : GetSettings().rygarOff);
        for (std::string& key : off)
            key = hal::IniLower(key);
        std::vector<std::string> asked = hal::IniList(Env("GT4_RYGAR_ON").empty() ? GetSettings().rygarOn : Env("GT4_RYGAR_ON"));
        for (std::string& key : asked)
            key = hal::IniLower(key);
        for (size_t i = 0; i < std::size(hal::rygar::kFeatures); i++)
        {
            const hal::ModuleFeature& f = hal::rygar::kFeatures[i];
            live.features[i] = live.atStart[i] = std::find(off.begin(), off.end(), f.key) == off.end() && (f.normal || std::find(asked.begin(), asked.end(), f.key) != asked.end());
        }
        for (std::string& key : off)
            if (!key.empty() && std::none_of(std::begin(hal::rygar::kFeatures), std::end(hal::rygar::kFeatures), [&](const hal::ModuleFeature& f) { return key == f.key; }))
                Log("rygar: rygar_off names \"%.40s\", which is no feature of it", key.c_str());
        for (size_t i = 0; i < std::size(hal::rygar::kOptions); i++)
        {
            const hal::ModuleOption& o = hal::rygar::kOptions[i];
            const std::string name = std::string(hal::rygar::kId) + "_" + o.key;
            std::string upper = "GT4_" + name;
            std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return char(toupper(c)); });
            std::string text = Env(upper);
            if (text.empty())
                if (const auto at = GetSettings().moduleValues.find(name); at != GetSettings().moduleValues.end())
                    text = at->second;
            live.options[i] = Number(o, text);
        }
        if (live.on) // the reports server labels a report by this line (server/reports)
        {
            std::string without;
            for (size_t i = 0; i < std::size(hal::rygar::kFeatures); i++)
                if (!live.atStart[i] && hal::rygar::kFeatures[i].normal)
                    without += (without.empty() ? ", without " : ", ") + std::string(hal::rygar::kFeatures[i].key);
            bool with = false;
            for (size_t i = 0; i < std::size(hal::rygar::kFeatures); i++)
                if (live.atStart[i] && !hal::rygar::kFeatures[i].normal)
                    without += (with ? ", " : ", with ") + std::string(hal::rygar::kFeatures[i].key), with = true;
            Log("rygar: Rygar Edition is on%s", without.c_str());
        }
        return true;
    }();
    (void)read;
    return live;
}
int FeatureAt(const char* key)
{
    for (size_t i = 0; i < std::size(hal::rygar::kFeatures); i++)
        if (!strcmp(hal::rygar::kFeatures[i].key, key))
            return int(i);
    return -1;
}
int OptionAt(const char* key)
{
    for (size_t i = 0; i < std::size(hal::rygar::kOptions); i++)
        if (!strcmp(hal::rygar::kOptions[i].key, key))
            return int(i);
    return -1;
}
}

bool hal::ModuleOn(const char* id)
{
    return !strcmp(id, "ztune") ? VspecOn() : !strcmp(id, rygar::kId) && Rygar().on;
}

bool hal::ModuleFeatureOn(const char* id, const char* key)
{
    if (!strcmp(id, "ztune"))
        return VspecFeature(key);
    const int i = strcmp(id, rygar::kId) || !Rygar().on ? -1 : FeatureAt(key);
    return i >= 0 && (strcmp(rygar::kFeatures[i].when, "race") ? Rygar().atStart[i] : Rygar().features[i].load());
}

double hal::ModuleOptionValue(const char* id, const char* key)
{
    const int i = strcmp(id, rygar::kId) ? -1 : OptionAt(key);
    return i >= 0 ? Rygar().options[i].load() : 0;
}

bool hal::ModuleChosen(const char* key)
{
    const int i = FeatureAt(key);
    return i < 0 ? Rygar().chosen : Rygar().features[i];
}

std::pair<std::string, std::string> hal::ModuleChoose(const char* key, bool on)
{
    const int i = FeatureAt(key);
    if (i < 0)
    {
        Rygar().chosen = GetSettings().rygar = on;
        return { rygar::kId, on ? "true" : "false" };
    }
    Rygar().features[i] = on;
    // (rygar_off: those switched off; rygar_on: those that are off as shipped and switched on)
    const bool normal = rygar::kFeatures[i].normal;
    std::string list;
    for (size_t k = 0; k < std::size(rygar::kFeatures); k++)
        if (rygar::kFeatures[k].normal == normal && Rygar().features[k] != normal)
            list += (list.empty() ? "" : ", ") + std::string(rygar::kFeatures[k].key);
    (normal ? GetSettings().rygarOff : GetSettings().rygarOn) = list;
    return { std::string(rygar::kId) + (normal ? "_off" : "_on"), list };
}

std::pair<std::string, std::string> hal::ModuleOptionChoose(const char* key, const std::string& value)
{
    const int i = OptionAt(key);
    if (i >= 0)
        Rygar().options[i] = Number(rygar::kOptions[i], value);
    return { std::string(rygar::kId) + "_" + key, value };
}

std::string hal::ModuleOptionWord(const char* id, const char* key)
{
    for (const ModuleInfo& m : Modules())
        for (const ModuleOption& o : m.options)
            if (!strcmp(m.id, id) && !strcmp(o.key, key))
            {
                const std::string words = o.choices;
                size_t at = 0;
                for (int i = int(ModuleOptionValue(id, key)); i > 0 && at < words.size(); i--)
                    at = std::min(words.find('|', at), words.size() - 1) + 1;
                std::string word = words.substr(at, words.find('|', at) - at);
                if (!word.empty())
                    word[0] = char(toupper(uint8_t(word[0])));
                return word;
            }
    return {};
}

void hal::ModuleNotApplied(const char* id, const char* key, const std::string& why)
{
    std::lock_guard guard(g_lock);
    if (g_notApplied.emplace(std::string(id) + "/" + key, why).second)
        Log("%s: %s not applied: %s", id, key, why.c_str());
}

std::string hal::ModuleStatusText()
{
    std::string t = "{\n";
    std::lock_guard guard(g_lock);
    for (const ModuleInfo& m : Modules())
    {
        const bool on = ModuleOn(m.id);
        t += (t.size() > 2 ? ",\n" : "") + std::string("  ") + JsonText(m.id) + ": { \"on\": " + (on ? "true" : "false") + ", \"notApplied\": {";
        bool first = true;
        for (const auto& [k, why] : g_notApplied)
            if (!k.compare(0, strlen(m.id) + 1, std::string(m.id) + "/"))
                t += (first ? " " : ", ") + JsonText(k.substr(strlen(m.id) + 1)) + ": " + JsonText(why), first = false;
        t += first ? "} }" : " } }";
    }
    std::string mod; // and the installed mods' (data_mods.cpp): "mod:<folder>", those with something to say
    for (const auto& [k, why] : g_notApplied)
        if (const size_t end = k.rfind('/'); !k.compare(0, 4, "mod:") && end != std::string::npos)
        {
            const std::string now = k.substr(0, end);
            t += (now == mod ? ", " : (mod.empty() ? "" : " } }") + std::string(",\n  ") + JsonText(now) + ": { \"on\": true, \"notApplied\": { ") + JsonText(k.substr(end + 1)) + ": " + JsonText(why);
            mod = now;
        }
    if (!mod.empty())
        t += " } }";
    return t + "\n}\n";
}

void hal::ModuleStatusWrite()
{
    if (GarageMode())
        return;
    static std::string last;
    const std::string now = ModuleStatusText();
    if (std::exchange(last, now) == now)
        return;
    const std::filesystem::path file = SettingsPath().parent_path() / "mods_status.json";
    if (IniRead(file) != now && !IniWrite(file, now, CREATE_ALWAYS))
        Log("modules: %s was not written", file.string().c_str());
}
