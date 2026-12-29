#pragma once
// The port's own mods, each a "module": Z-tune (src/hal/vspec*.cpp) and Rygar Edition (src/hal/rygar). A module is a list of
// features, each with its own switch, and options that belong to a feature. This one definition is what gt4.ini, the
// launcher (tools/module_features.py), the game's own pages (src/hal/regpu_menu.cpp) and the tests read.
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace hal
{
struct ModuleFeature
{
    const char *key, *group, *name, *about;
    const char* when = "start"; // a change applies: "race" (the next one), "start" (the game's next start)
    bool normal = true;         // as shipped: on with its module; false: off until the player switches it on (<module>_on)
};
// A number of a feature's: gt4.ini <module>_<key>. choices: "low|medium|high" for one of a few words (0, 1, 2)
struct ModuleOption
{
    const char *key, *feature, *name, *about, *unit;
    double least, most, step, normal;
    const char* choices = "";
};
struct ModuleInfo
{
    const char *id, *name, *author, *version, *about;
    std::span<const ModuleFeature> features;
    std::span<const ModuleOption> options;
};
std::span<const ModuleInfo> Modules();

// What a module's switches say (gt4.ini, or the test runs' environment), read once at the start
bool ModuleOn(const char* id);
bool ModuleFeatureOn(const char* id, const char* key); // the module is on and the feature is
double ModuleOptionValue(const char* id, const char* key);
std::string ModuleOptionWord(const char* id, const char* key); // one of a few words, as shown: "High"
// The game's own pages (regpu_menu.cpp): what the player has chosen of Rygar Edition, which for a switch that waits for the
// next start is not what runs. key "": the module's own switch. Choosing gives gt4.ini's line: { key, value }
bool ModuleChosen(const char* key);
std::pair<std::string, std::string> ModuleChoose(const char* key, bool on);
std::pair<std::string, std::string> ModuleOptionChoose(const char* key, const std::string& value);

// What became of a feature, for the launcher ("Not applied: ..."): the first reason given stays. Written to
// mods_status.json beside gt4.ini as the game reads its menus
void ModuleNotApplied(const char* id, const char* key, const std::string& why);
std::string ModuleStatusText(); // the file's text
void ModuleStatusWrite();
}
