#pragma once
// The player's small .ini files (src/hal/mod_events.cpp, src/hal/data_patches.cpp): the text of one. Nothing of the system's
// is used here, so the tests read it as it is (tests/rygar); the files themselves are ini_text.h's.
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace hal
{
inline std::string IniTrim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n\""), b = s.find_last_not_of(" \t\r\n\"");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
inline std::string IniLower(std::string s)
{
    for (char& c : s)
        c = char(tolower(uint8_t(c)));
    return s;
}
// "a, b, c", without the empty ones
inline std::vector<std::string> IniList(const std::string& s)
{
    std::vector<std::string> v;
    for (size_t i = 0; i < s.size();)
    {
        const size_t e = std::min(s.find(',', i), s.size());
        if (const std::string w = IniTrim(s.substr(i, e - i)); !w.empty())
            v.push_back(w);
        i = e + 1;
    }
    return v;
}

// The sections and their keys, in the file's order; section names and keys in small letters
struct IniSection
{
    std::string name;
    std::vector<std::pair<std::string, std::string>> keys;
};
inline std::vector<IniSection> IniParse(const std::string& text)
{
    std::vector<IniSection> s;
    for (size_t i = 0; i < text.size();)
    {
        const size_t e = std::min(text.find('\n', i), text.size());
        std::string line = text.substr(i, e - i);
        i = e + 1;
        line = IniTrim(line.substr(0, line.find(';')));
        if (line.empty() || line[0] == '#')
            continue;
        if (line[0] == '[')
            s.push_back({ IniLower(IniTrim(line.substr(1, line.find(']') - 1))), {} });
        else if (const size_t eq = line.find('='); eq != std::string::npos && !s.empty())
            s.back().keys.emplace_back(IniLower(IniTrim(line.substr(0, eq))), IniTrim(line.substr(eq + 1)));
    }
    return s;
}
}
