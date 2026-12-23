#pragma once
// A mod's switches and options (docs/MODS.md, "Switches and options"): what its mod.ini says of them, and what the player
// chose. Data only: a feature is a file or a folder of the kinds src/hal/data_patches.cpp and src/hal/mod_events.cpp read,
// an option a word put into those files. The launcher reads the same files (launcher/GT4Launcher/ModSwitches.cs).
//
//   format = 2                 without it a mod.ini is as it always was: a name, an author, a priority
//   [feature:laps]             name, about, default (on, off), patches (a file, or a folder of them), events (the same)
//   [option:bonus]             name, about, feature, choices (100%, 150%, 200%), default: {bonus} in the feature's files
//   [conflicts]                mods = names of the mods it can't be used with
//
// What the player chose is in mods_options.ini beside gt4.ini, not in the mod's folder, so that an update leaves it:
//
//   [longer sundays]           the mod's folder
//   on = ..., off = ...        the features that are not as the mod has them
//   option.bonus = 150%
#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "hal/ini_parse.h"

namespace hal
{
constexpr int kModFormat = 2; // the newest this port knows

struct ModFeature
{
    std::string key, name, about, patches, events; // patches, events: paths in the mod's folder
    bool on = true;                                // as the mod has it
};
struct ModOption
{
    std::string key, name, about, feature;
    std::vector<std::string> choices;
    size_t normal = 0;
};
struct ModDescription
{
    std::string name;
    int format = 1;
    std::vector<ModFeature> features;
    std::vector<ModOption> options;
    std::vector<std::string> conflicts;
    std::vector<std::string> odd; // what of it can't be used, and why
};
struct ModChoices
{
    std::map<std::string, bool> features;
    std::map<std::string, std::string> options;
};

// A path a mod may name: inside its own folder, with / between. Empty when it is none
inline std::string ModPath(std::string path)
{
    std::replace(path.begin(), path.end(), '\\', '/');
    while (!path.empty() && path.back() == '/')
        path.pop_back();
    for (size_t i = 0; i <= path.size();)
    {
        const size_t e = std::min(path.find('/', i), path.size());
        const std::string part = path.substr(i, e - i);
        if (part.find_first_not_of(". ") == std::string::npos || part.find_first_of(":*?\"<>|") != std::string::npos)
            return {};
        i = e + 1;
    }
    return path;
}
inline bool ModKeyGood(const std::string& key)
{
    return !key.empty() && key.size() <= 40 && key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos;
}
// A folder's name as a section of mods_options.ini
inline std::string ModSection(std::string folder)
{
    folder = IniLower(folder);
    for (char& c : folder)
        if (c == ']' || c == '[' || c == ';' || c == '"')
            c = '_';
    return IniTrim(folder);
}

inline ModDescription ModRead(const std::string& text)
{
    ModDescription m;
    std::vector<IniSection> sections = IniParse("[mod]\n" + text);
    for (const IniSection& s : sections)
        for (const auto& [key, value] : s.keys)
            if (s.name == "mod" && key == "name")
                m.name = value;
            else if (s.name == "mod" && key == "format")
                m.format = atoi(value.c_str());
    if (m.format < 2)
        return m;
    if (m.format > kModFormat)
    {
        m.odd.push_back("format = " + std::to_string(m.format) + " is of a newer version of the port: its switches and options are left out");
        return m;
    }
    const auto get = [](const IniSection& s, const char* key) {
        std::string v;
        for (const auto& k : s.keys)
            if (k.first == key)
                v = k.second;
        return v;
    };
    for (const IniSection& s : sections)
    {
        const size_t colon = s.name.find(':');
        const std::string kind = IniTrim(s.name.substr(0, colon)), key = colon == std::string::npos ? std::string() : IniTrim(s.name.substr(colon + 1));
        if (kind == "conflicts")
            for (const std::string& name : IniList(get(s, "mods")))
                m.conflicts.push_back(name);
        if (kind != "feature" && kind != "option")
            continue;
        const auto odd = [&](const std::string& why) { m.odd.push_back("[" + s.name + "] " + why); };
        if (!ModKeyGood(key))
        {
            odd("needs a key of letters, digits, - and _ after the colon: left out");
            continue;
        }
        if (kind == "feature")
        {
            ModFeature f{ key, get(s, "name"), get(s, "about") };
            if (std::any_of(m.features.begin(), m.features.end(), [&](const ModFeature& o) { return o.key == key; }))
            {
                odd("is there twice: the first is used");
                continue;
            }
            for (const auto& [word, to] : { std::pair("patches", &f.patches), std::pair("events", &f.events) })
                if (const std::string path = get(s, word); !path.empty() && (*to = ModPath(path)).empty())
                    odd(std::string(word) + " = " + path + " is not a path in the mod's folder");
            if (f.patches.empty() && f.events.empty())
            {
                odd("has no patches and no events: left out");
                continue;
            }
            if (f.name.empty())
                f.name = key;
            const std::string normal = IniLower(get(s, "default"));
            f.on = !(normal == "off" || normal == "no" || normal == "0" || normal == "false");
            m.features.push_back(f);
        }
        else
        {
            ModOption o{ key, get(s, "name"), get(s, "about"), IniLower(get(s, "feature")), IniList(get(s, "choices")) };
            if (std::any_of(m.options.begin(), m.options.end(), [&](const ModOption& other) { return other.key == key; }))
            {
                odd("is there twice: the first is used");
                continue;
            }
            if (o.choices.empty())
            {
                odd("has no choices: left out");
                continue;
            }
            if (o.name.empty())
                o.name = key;
            if (const std::string normal = get(s, "default"); !normal.empty())
            {
                const auto at = std::find(o.choices.begin(), o.choices.end(), normal);
                if (at == o.choices.end())
                    odd("default = " + normal + " is not one of its choices: " + o.choices[0] + " is used");
                else
                    o.normal = size_t(at - o.choices.begin());
            }
            m.options.push_back(o);
        }
    }
    std::erase_if(m.options, [&](const ModOption& o) { // (a feature can stand below its options)
        const bool lost = std::none_of(m.features.begin(), m.features.end(), [&](const ModFeature& f) { return f.key == o.feature; });
        if (lost)
            m.odd.push_back("[option:" + o.key + "] " + (o.feature.empty() ? "names no feature" : "is for the feature " + o.feature + ", which isn't there") + ": left out");
        return lost;
    });
    return m;
}

// What mods_options.ini has for the mod in this folder
inline ModChoices ModChosen(const std::string& text, const std::string& folder)
{
    ModChoices c;
    const std::string section = ModSection(folder);
    for (const IniSection& s : IniParse(text))
        if (s.name == section)
            for (const auto& [key, value] : s.keys)
            {
                if (key == "on" || key == "off")
                    for (const std::string& f : IniList(IniLower(value)))
                        c.features[f] = key == "on";
                if (!key.compare(0, 7, "option."))
                    c.options[key.substr(7)] = value;
            }
    return c;
}
inline bool ModFeatureOn(const ModFeature& f, const ModChoices& c)
{
    const auto at = c.features.find(f.key);
    return at == c.features.end() ? f.on : at->second;
}
inline const std::string& ModOptionWord(const ModOption& o, const ModChoices& c) // (one the mod no longer has: its own)
{
    const auto at = c.options.find(o.key);
    return at != c.options.end() && std::find(o.choices.begin(), o.choices.end(), at->second) != o.choices.end() ? at->second : o.choices[o.normal];
}
// A file of the feature's, with the options' words in it
inline std::string ModFill(std::string text, const ModDescription& m, const ModFeature& f, const ModChoices& c)
{
    for (const ModOption& o : m.options)
        if (o.feature == f.key)
        {
            const std::string mark = "{" + o.key + "}", &word = ModOptionWord(o, c);
            for (size_t at = 0; (at = text.find(mark, at)) != std::string::npos; at += word.size())
                text.replace(at, mark.size(), word);
        }
    return text;
}

// The mods whose switches lose to a conflict, by their places in the list. The list is in the game's order, where the later
// one's files are used (docs/MODS.md, "When two mods change the same file"): so is the later one here. A mod without
// switches has nothing that could be left out, so it is the other's that are
struct ModName
{
    std::string folder, name;
    std::vector<std::string> conflicts;
    bool switches = true;
};
inline std::map<size_t, size_t> ModConflicts(const std::vector<ModName>& mods) // who: because of whom
{
    std::map<size_t, size_t> lost;
    const auto names = [&](const ModName& a, const ModName& b) {
        return std::any_of(a.conflicts.begin(), a.conflicts.end(),
            [&](const std::string& c) { return IniLower(c) == IniLower(b.name) || IniLower(c) == IniLower(b.folder); });
    };
    for (size_t late = mods.size(); late-- > 0;)
        for (size_t early = 0; early < late && !lost.count(late); early++)
            if (!lost.count(early) && (names(mods[late], mods[early]) || names(mods[early], mods[late])))
                mods[early].switches ? lost[early] = late : lost[late] = early;
    return lost;
}
}
