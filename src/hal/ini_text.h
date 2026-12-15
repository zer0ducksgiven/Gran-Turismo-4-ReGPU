#pragma once
// The player's small .ini files (src/hal/mod_events.cpp, src/hal/data_patches.cpp): reading and writing them
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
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

inline std::string IniRead(const std::filesystem::path& p)
{
    std::string text;
    const HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return text;
    char buf[4096];
    for (DWORD got = 0; text.size() < (1u << 20) && ReadFile(f, buf, sizeof buf, &got, nullptr) && got;)
        text.append(buf, got);
    CloseHandle(f);
    if (!text.compare(0, 3, "\xEF\xBB\xBF"))
        text.erase(0, 3);
    return text;
}
// how: CREATE_NEW or CREATE_ALWAYS
inline bool IniWrite(const std::filesystem::path& p, const std::string& text, DWORD how)
{
    const HANDLE f = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, how, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    DWORD done = 0;
    const bool ok = WriteFile(f, text.data(), DWORD(text.size()), &done, nullptr) && done == text.size();
    CloseHandle(f);
    return ok;
}
// A folder's .ini files, by name
inline std::vector<std::filesystem::path> IniFiles(const std::filesystem::path& dir)
{
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    if (!dir.empty())
        for (const auto& e : std::filesystem::directory_iterator(dir, ec))
            if (IniLower(e.path().extension().string()) == ".ini")
                files.push_back(e.path());
    std::sort(files.begin(), files.end());
    return files;
}

// The rules of an event that are words: their byte in its RACE row, and the words for 0, 1, ...
struct EventWord
{
    const char* key;
    int at;
    std::vector<const char*> words;
};
inline const std::vector<EventWord>& EventWords()
{
    static const std::vector<EventWord> words = {
        { "license", 0x45, { "none", "b", "a", "ib", "ia", "s" } },
        { "drivetrain", 0x46, { "any", "fr", "ff", "4wd", "mr", "rr" } },
        { "aspiration", 0x48, { "any", "na", "turbo" } },
        { "cars", 0x49, { "any", "stock", "race" } },
        { "tires", 0x4A, { "any", "standard", "sports", "dirt", "snow" } },
        { "country", 0x96, { "any", "japan", "usa", "uk", "italy", "france", "germany", "europe" } },
    };
    return words;
}
inline int IniWord(const std::string& v, const std::vector<const char*>& words) // its place, or -1
{
    for (size_t i = 0; i < words.size(); i++)
        if (IniLower(v) == words[i])
            return int(i);
    return -1;
}
}
