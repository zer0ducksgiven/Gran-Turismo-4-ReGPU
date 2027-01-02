#include "hal/challenge.h"
#include "hal/rygar/circuit.h"
#include "hal/rygar/storage.h"

#include <mutex>

#include "hal/cheats.h"
#include "hal/ini_text.h"
#include "host/log.h"

namespace
{
using Sections = std::map<std::string, std::map<std::string, std::string>>;
std::mutex g_lock;
bool g_read = false, g_loaded = false; // the file read; a career loaded (until then a new one is played, whose file is empty)
Sections g_now, g_saved;

std::filesystem::path File() { return hal::CardRoot() / hal::rygar::kKeptFile; }
Sections& Now()
{
    if (!g_read)
    {
        g_read = true;
        for (const hal::IniSection& s : hal::IniParse(hal::IniRead(File())))
            for (const auto& [k, v] : s.keys)
                g_saved[s.name][k] = v;
        if (g_loaded)
            g_now = g_saved;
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
void hal::rygar::LoadKept()
{
    {
        std::lock_guard guard(g_lock);
        g_read = false, g_loaded = true;
        g_now.clear(), g_saved.clear();
    }
    CircuitForget();
}
void hal::rygar::KeptCard(bool aside)
{
    static Sections now, saved;
    static bool read = false, loaded = false;
    {
        std::lock_guard guard(g_lock);
        if (aside)
            now = g_now, saved = g_saved, read = g_read, loaded = g_loaded;
        g_now = aside ? Sections() : now, g_saved = aside ? Sections() : saved;
        g_read = !aside && read, g_loaded = !aside && loaded;
    }
    CircuitForget();
}
void hal::rygar::SaveKept()
{
    CircuitKeep();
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
