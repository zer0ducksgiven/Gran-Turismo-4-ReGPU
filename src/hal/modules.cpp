// The modules (modules.h): what gt4.ini says of each, and what became of its features.
#include "hal/modules.h"

#include <windows.h>

#include <algorithm>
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
const hal::ModuleInfo* Find(const char* id)
{
    for (const hal::ModuleInfo& m : hal::Modules())
        if (!strcmp(m.id, id))
            return &m;
    return nullptr;
}
}

std::span<const hal::ModuleInfo> hal::Modules()
{
    static const ModuleInfo list[] = {
        { "ztune", "Z-tune", "", "", "Our GT Mode overhaul.", ZTune(), {} },
        { rygar::kId, "Rygar Edition", "Rygar Nelson", "1.3.3", "Qualifying, penalties, higher payouts and the cups' own starts.", rygar::kFeatures, rygar::kOptions },
    };
    return list;
}

bool hal::ModuleOn(const char* id)
{
    if (!strcmp(id, "ztune"))
        return VspecOn();
    const std::string e = Env("GT4_RYGAR");
    return !strcmp(id, rygar::kId) && (e.empty() ? GetSettings().rygar : e[0] != '0');
}

bool hal::ModuleFeatureOn(const char* id, const char* key)
{
    if (!strcmp(id, "ztune"))
        return VspecFeature(key);
    if (!ModuleOn(id))
        return false;
    char v[2];
    const bool given = GetEnvironmentVariableA("GT4_RYGAR_OFF", v, sizeof v) || GetLastError() != ERROR_ENVVAR_NOT_FOUND; // (empty: none off)
    for (const std::string& off : IniList(given ? Env("GT4_RYGAR_OFF") : GetSettings().rygarOff))
        if (IniLower(off) == key)
            return false;
    const ModuleInfo* m = Find(id);
    return m && std::any_of(m->features.begin(), m->features.end(), [&](const ModuleFeature& f) { return !strcmp(f.key, key); });
}

double hal::ModuleOptionValue(const char* id, const char* key)
{
    const ModuleInfo* m = Find(id);
    for (const ModuleOption& o : m ? m->options : std::span<const ModuleOption>())
    {
        if (strcmp(o.key, key))
            continue;
        const std::string name = std::string(id) + "_" + key;
        std::string upper = "GT4_" + name;
        std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return char(toupper(c)); });
        std::string text = Env(upper);
        if (text.empty())
            if (const auto v = GetSettings().moduleValues.find(name); v != GetSettings().moduleValues.end())
                text = v->second;
        if (*o.choices)
        {
            const std::string words = o.choices;
            size_t at = 0;
            for (int i = 0; at <= words.size(); i++)
            {
                const size_t end = std::min(words.find('|', at), words.size());
                if (IniLower(text) == words.substr(at, end - at))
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
    return 0;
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
    return t + "\n}\n";
}

void hal::ModuleStatusWrite()
{
    static std::string last;
    const std::string now = ModuleStatusText();
    if (std::exchange(last, now) == now)
        return;
    const std::filesystem::path file = SettingsPath().parent_path() / "mods_status.json";
    if (IniRead(file) != now && !IniWrite(file, now, CREATE_ALWAYS))
        Log("modules: %s was not written", file.string().c_str());
}
