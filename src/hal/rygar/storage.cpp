#include "hal/rygar/storage.h"

#include <mutex>

#include "hal/cheats.h"
#include "hal/ini_text.h"
#include "host/log.h"

namespace
{
using Sections = std::map<std::string, std::map<std::string, std::string>>;
std::mutex g_lock;
bool g_read = false;
Sections g_now, g_saved;

std::filesystem::path File() { return hal::CardRoot() / "rygar.ini"; }
Sections& Now()
{
    if (!g_read)
    {
        g_read = true;
        for (const hal::IniSection& s : hal::IniParse(hal::IniRead(File())))
            for (const auto& [k, v] : s.keys)
                g_now[s.name][k] = v;
        g_saved = g_now;
    }
    return g_now;
}
}

std::map<std::string, std::string> hal::rygar::KeptSection(const std::string& section)
{
    std::lock_guard guard(g_lock);
    const auto at = Now().find(section);
    return at == Now().end() ? std::map<std::string, std::string>() : at->second;
}
std::string hal::rygar::Kept(const std::string& section, const std::string& key)
{
    const auto all = KeptSection(section);
    const auto at = all.find(key);
    return at == all.end() ? std::string() : at->second;
}
void hal::rygar::Keep(const std::string& section, const std::string& key, const std::string& value)
{
    std::lock_guard guard(g_lock);
    if (value.empty())
        Now()[section].erase(key);
    else
        Now()[section][key] = value;
}
void hal::rygar::KeepSection(const std::string& section, const std::map<std::string, std::string>& all)
{
    std::lock_guard guard(g_lock);
    Now()[section] = all;
}
void hal::rygar::SaveKept()
{
    std::lock_guard guard(g_lock);
    if (!g_read || g_now == g_saved)
        return;
    std::string text = "; Gran Turismo 4 Rygar Edition: what goes with this memory card's save. Written when the game saves.\r\n";
    for (const auto& [section, keys] : g_now)
    {
        if (keys.empty())
            continue;
        text += "[" + section + "]\r\n";
        for (const auto& [k, v] : keys)
            text += k + "=" + v + "\r\n";
    }
    if (IniWrite(File(), text, CREATE_ALWAYS))
        g_saved = g_now;
    else
        Log("rygar: rygar.ini was not written (error %lu)", GetLastError());
}
