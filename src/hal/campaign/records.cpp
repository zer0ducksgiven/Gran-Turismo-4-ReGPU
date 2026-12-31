// records.h
#include "hal/campaign/records.h"

#include <windows.h>

#include <map>
#include <mutex>

#include "hal/ini_text.h"
#include "hal/low_memory.h"
#include "host/log.h"

namespace
{
std::mutex g_lock;
std::map<std::string, uint32_t*> g_words; // (the words never move)
std::filesystem::path g_file;
std::string g_head, g_written; // [campaign] as it is to be, and the file as last read or written
bool g_loaded = false;

uint32_t* Make(const std::string& name, uint32_t value)
{
    const std::string key = hal::IniLower(name); // (the file's keys are read in small letters)
    const auto at = g_words.find(key);
    if (at != g_words.end())
        return at->second;
#if defined(_M_X64) || defined(__aarch64__)
    static uint32_t* block = nullptr;
    static unsigned left = 0;
    if (!left)
        block = static_cast<uint32_t*>(hal::LowAlloc(1024 * sizeof(uint32_t))), left = 1024;
    if (!block)
        Fatal("campaign: no memory for the results");
    uint32_t* w = block++;
    left--;
#else
    uint32_t* w = new uint32_t;
#endif
    *w = value;
    return g_words.emplace(key, w).first->second;
}

std::string Text() // under g_lock
{
    std::string text = g_head + "[words]\r\n";
    for (const auto& [key, word] : g_words)
        if (*word != hal::campaign::kNoResult)
        {
            char b[16];
            snprintf(b, sizeof b, "=%08X\r\n", *word);
            text += key + b;
        }
    return text;
}

bool HasSave(const std::filesystem::path& card)
{
    std::error_code ec;
    for (const auto& d : std::filesystem::directory_iterator(card, ec))
        if (d.is_directory(ec) && d.path().filename().string().ends_with("GAMEDATA"))
            for (const auto& f : std::filesystem::directory_iterator(d.path(), ec))
                if (f.is_regular_file(ec) && f.file_size(ec) > 100000) // (the save itself, not the icon)
                    return true;
    return false;
}
}

void hal::campaign::LoadRecords(const std::filesystem::path& card, const std::string& id, int saveVersion, const std::string& fingerprint)
{
    std::lock_guard guard(g_lock);
    g_file = card / kRecordsFile;
    g_head = "; A campaign career (ReGPU). Written with the game's saves.\r\n[campaign]\r\nid=" + id + "\r\nsave_version=" +
        std::to_string(saveVersion) + "\r\nfingerprint=" + fingerprint + "\r\n";
    std::error_code ec;
    const bool saved = HasSave(card);
    if (!saved && std::filesystem::exists(g_file, ec))
    { // no saved game: a new career, which must not start with another's wins and prizes
        std::filesystem::path old = g_file;
        old += ".old";
        if (!MoveFileExW(g_file.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING))
            Fatal("campaign: %s has no saved game beside it and cannot be set aside (error %lu)", kRecordsFile, GetLastError());
        Log("campaign: %s had no saved game beside it: set aside, a new career", kRecordsFile);
    }
    const std::string file = hal::IniRead(g_file);
    if (file.empty())
    {
        if (std::filesystem::exists(g_file, ec))
            Fatal("campaign: %s cannot be read", kRecordsFile);
        if (saved)
            Fatal("campaign: this save is not of campaign %s (there is a saved game without %s). Choose another save or start a new one.",
                id.c_str(), kRecordsFile);
        g_loaded = true;
        return;
    }
    std::map<std::string, std::string> head;
    for (const hal::IniSection& s : hal::IniParse(file))
        for (const auto& [key, value] : s.keys)
            if (s.name == "campaign")
                head[key] = value;
            else if (s.name == "words")
                Make(key, uint32_t(strtoul(value.c_str(), nullptr, 16)));
    if (head["id"] != id)
        Fatal("campaign: this save belongs to campaign %s, not %s", head["id"].empty() ? "(unknown)" : head["id"].c_str(), id.c_str());
    if (head["save_version"] != std::to_string(saveVersion))
        Fatal("campaign: this save needs version %s of %s's saves; the installed campaign writes version %d", head["save_version"].c_str(),
            id.c_str(), saveVersion);
    if (head["fingerprint"] != fingerprint)
        Log("campaign: %s has changed since this save was made", id.c_str());
    g_written = file;
    g_loaded = true;
    Log("campaign: %u results and marks read from %s", unsigned(g_words.size()), kRecordsFile);
}

uint32_t* hal::campaign::Word(const std::string& key)
{
    std::lock_guard guard(g_lock);
    return Make(key, kNoResult);
}
uint32_t hal::campaign::Get(const std::string& key)
{
    std::lock_guard guard(g_lock);
    const auto at = g_words.find(hal::IniLower(key));
    return at == g_words.end() ? kNoResult : *at->second;
}
void hal::campaign::Set(const std::string& key, uint32_t value)
{
    std::lock_guard guard(g_lock);
    *Make(key, kNoResult) = value;
}
bool hal::campaign::Has(const std::string& key) { return Get(key) != kNoResult; }

void hal::campaign::CommitRecords()
{
    std::lock_guard guard(g_lock);
    if (!g_loaded)
        return;
    const std::string text = Text();
    if (text == g_written)
        return;
    std::filesystem::path part = g_file;
    part += ".new";
    if (!hal::IniWrite(part, text, CREATE_ALWAYS) || !MoveFileExW(part.c_str(), g_file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return Log("campaign: %s was not written (error %lu)", kRecordsFile, GetLastError());
    g_written = text;
    Log("campaign: %s written with the save", kRecordsFile);
}
