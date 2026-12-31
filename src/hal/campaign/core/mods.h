#pragma once
// From GT4 Revisited: ModInfo and the mod scan of engine/gt3r/src/vfs/vfs.h, as far as campaigns need them. MIT, see
// ../LICENSE. This port has no "enabled" list: the launcher moves a switched-off mod to mods_off, so every folder of
// the mods folder is on.

#include "hal/campaign/core/base.h"

#include <string>
#include <vector>

namespace camp::gt3r {

struct ModInfo {
    std::string id; // the folder's name
    std::string name;
    std::string version;
    std::string author;
    std::string description;
    int priority = 0; // higher wins
    bool enabled = true;
    std::vector<std::string> discs; // mod.ini's discs: keys or serials, "!x" for not x; empty: every disc
    bool for_disc = true;
    bool active() const { return enabled && for_disc; }
    std::string root; // the folder, as given to scan_mods with the name after it
};

// Every folder of `mods_dir` (names starting '.' aside), by priority then id. `disc_key` "SCUS-97328",
// `serial` "SCUS_973.28".
std::vector<ModInfo> scan_mods(const std::string& mods_dir, const std::string& disc_key, const std::string& serial = {});

} // namespace camp::gt3r
