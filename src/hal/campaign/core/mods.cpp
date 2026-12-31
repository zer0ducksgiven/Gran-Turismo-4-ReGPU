// From GT4 Revisited: mod_for_disc and discover_mods of engine/gt3r/src/vfs/vfs.cpp. MIT, see ../LICENSE.
#include "hal/campaign/core/mods.h"

#include "hal/campaign/core/config.h"
#include "hal/campaign/core/file.h"

#include <algorithm>
#include <cstdlib>

namespace camp::gt3r {

namespace {
// "SCUS_973.28" -> "SCUS-97328"
std::string short_serial(std::string_view serial) {
    std::string s;
    for (char c : serial) {
        if (c == '_') s += '-';
        else if (c != '.') s += c;
    }
    return s;
}

bool mod_for_disc(const std::vector<std::string>& discs, std::string_view key, std::string_view serial) {
    const std::string k = to_lower(key), s = to_lower(serial), ss = to_lower(short_serial(serial));
    bool listed = false, any_listed = false;
    for (const std::string& d : discs) {
        std::string n = to_lower(trim(d));
        const bool exclude = !n.empty() && n[0] == '!';
        if (exclude) n = to_lower(trim(std::string_view(n).substr(1)));
        const bool match = n == k || (!s.empty() && (n == s || n == ss));
        if (exclude && match) return false;
        if (!exclude) any_listed = true, listed = listed || match;
    }
    return !any_listed || listed;
}
}

std::vector<ModInfo> scan_mods(const std::string& mods_dir, const std::string& disc_key, const std::string& serial) {
    std::vector<ModInfo> found;
    for (const std::string& id : list_host_dir(mods_dir)) {
        const std::string root = mods_dir + "/" + id;
        if (id.starts_with(".") || !host_is_directory(root)) continue;
        ModInfo mod;
        mod.id = mod.name = id;
        mod.root = root;
        if (auto ini = IniDocument::load(root + "/mod.ini")) {
            mod.name = ini->get("mod", "name").value_or(id);
            mod.version = ini->get("mod", "version").value_or("");
            mod.author = ini->get("mod", "author").value_or("");
            mod.description = ini->get("mod", "description").value_or("");
            mod.priority = std::atoi(ini->get("mod", "priority").value_or("0").c_str());
            const std::string discs = ini->get("mod", "discs").value_or("");
            for (std::string_view d : split(discs, ','))
                if (!trim(d).empty()) mod.discs.emplace_back(trim(d));
        }
        mod.for_disc = mod_for_disc(mod.discs, disc_key, serial);
        found.push_back(std::move(mod));
    }
    std::sort(found.begin(), found.end(), [](const ModInfo& a, const ModInfo& b) {
        return a.priority != b.priority ? a.priority < b.priority : a.id < b.id;
    });
    return found;
}

} // namespace camp::gt3r
