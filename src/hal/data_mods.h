#pragma once
// The installed mods' own data patches and events (src/hal/mod_switches.h has the format of their switches): the files of
// the features that are on, with the player's choices in them.
#include <filesystem>
#include <string>
#include <vector>

namespace hal
{
struct ModText
{
    std::string mod, feature; // the mod's folder, and the feature's key: for DataModSaid
    std::string label, stem;  // "Longer Sundays/laps.ini" for the log, and the file's name without .ini
    std::string text;
};
// (read once, at the first call) In the order they are used: the later one has the last word
const std::vector<ModText>& DataModPatches();
const std::vector<ModText>& DataModEvents();
// Something of a feature could not be used: the launcher shows it beside the switch
void DataModSaid(const ModText& from, const std::string& why);
}
