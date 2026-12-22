// The installed mods' own data patches and events (data_mods.h).
#include "hal/data_mods.h"

#include <algorithm>
#include <cstdlib>
#include <mutex>

#include "hal/disc_volume.h"
#include "hal/ini_text.h"
#include "hal/mod_cars.h"
#include "hal/mod_switches.h"
#include "hal/modules.h"
#include "host/log.h"
#include "host/settings.h"

namespace
{
std::vector<hal::ModText> g_patches, g_events;
std::string Utf8(const std::filesystem::path& p)
{
    const std::u8string s = p.generic_u8string();
    return { s.begin(), s.end() };
}
struct Mod
{
    std::filesystem::path dir;
    std::string folder;
    int priority = 0;
    hal::ModDescription says;
    hal::ModChoices chosen;
};

void Files(const Mod& m, const hal::ModFeature& f, const std::string& path, std::vector<hal::ModText>& to)
{
    if (path.empty())
        return;
    std::error_code ec;
    const std::filesystem::path at = m.dir / std::filesystem::path(std::u8string(path.begin(), path.end()));
    const std::vector<std::filesystem::path> files = std::filesystem::is_directory(at, ec) ? hal::IniFiles(at)
        : std::filesystem::is_regular_file(at, ec)                                         ? std::vector{ at }
                                                                                           : std::vector<std::filesystem::path>();
    if (files.empty())
    {
        Log("mods: %s: %s names %s, which isn't there", m.folder.c_str(), f.key.c_str(), path.c_str());
        hal::DataModSaid({ m.folder, f.key }, path + " isn't in the mod");
    }
    for (const auto& file : files)
        to.push_back({ m.folder, f.key, m.folder + "/" + Utf8(file.filename()), Utf8(file.stem()), hal::ModFill(hal::IniRead(file), m.says, f, m.chosen) });
}

void Start()
{
    std::error_code ec;
    const std::filesystem::path root = hal::DiscModsFolder();
    if (root.empty() || !std::filesystem::is_directory(root, ec))
        return;
    std::vector<Mod> mods;
    for (const auto& e : std::filesystem::directory_iterator(root, ec))
    {
        const std::string folder = Utf8(e.path().filename());
        if (folder[0] == '.' || !e.is_directory(ec) || !std::filesystem::exists(e.path() / "mod.ini", ec))
            continue;
        Mod m{ e.path(), folder };
        m.says = hal::ModRead(hal::IniRead(e.path() / "mod.ini"));
        for (const std::string& odd : m.says.odd)
            Log("mods: %s: %s", folder.c_str(), odd.c_str());
        const mods::ModInfo info = mods::ReadModInfo(e.path());
        if (!info.ours)
            continue;
        m.priority = info.priority;
        mods.push_back(std::move(m)); // (one without switches too: another can name it in its [conflicts])
    }
    std::sort(mods.begin(), mods.end(), [](const Mod& a, const Mod& b) {
        return a.priority != b.priority ? a.priority < b.priority : hal::IniLower(a.folder) < hal::IniLower(b.folder);
    });
    std::vector<hal::ModName> names;
    for (const Mod& m : mods)
        names.push_back({ m.folder, m.says.name, m.says.conflicts, !m.says.features.empty() });
    const std::map<size_t, size_t> lost = hal::ModConflicts(names);
    const char* e = getenv("GT4_MODS_OPTIONS"); // test runs: another file of choices
    const std::string choices = hal::IniRead(e && *e ? std::filesystem::path(e) : SettingsPath().parent_path() / "mods_options.ini");
    for (size_t i = 0; i < mods.size(); i++)
    {
        Mod& m = mods[i];
        if (m.says.features.empty())
            continue;
        if (const auto by = lost.find(i); by != lost.end())
        {
            const std::string other = mods[by->second].says.name.empty() ? mods[by->second].folder : mods[by->second].says.name;
            Log("mods: %s: its switches are left out: it can't be used with %s, which is", m.folder.c_str(), other.c_str());
            for (const hal::ModFeature& f : m.says.features)
                hal::DataModSaid({ m.folder, f.key }, "it can't be used together with " + other);
            continue;
        }
        m.chosen = hal::ModChosen(choices, m.folder);
        std::string on, off; // for the log: "laps (bonus = 150%), events"
        for (const hal::ModFeature& f : m.says.features)
        {
            const bool yes = hal::ModFeatureOn(f, m.chosen);
            std::string& to = yes ? on : off;
            to += (to.empty() ? "" : ", ") + f.key;
            if (!yes)
                continue;
            std::string set;
            for (const hal::ModOption& o : m.says.options)
                if (o.feature == f.key)
                    set += (set.empty() ? "" : ", ") + o.key + " = " + hal::ModOptionWord(o, m.chosen);
            if (!set.empty())
                on += " (" + set + ")";
            Files(m, f, f.patches, g_patches), Files(m, f, f.events, g_events);
        }
        Log("mods: %s: on: %s; off: %s", m.folder.c_str(), on.empty() ? "none" : on.c_str(), off.empty() ? "none" : off.c_str());
    }
}
void Once()
{
    static std::once_flag once;
    std::call_once(once, Start);
}
}

const std::vector<hal::ModText>& hal::DataModPatches() { return Once(), g_patches; }
const std::vector<hal::ModText>& hal::DataModEvents() { return Once(), g_events; }
void hal::DataModSaid(const ModText& from, const std::string& why)
{
    if (!from.mod.empty())
        ModuleNotApplied(("mod:" + from.mod).c_str(), from.feature.c_str(), why);
}
