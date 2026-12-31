#pragma once
// A campaign career's own file beside its saves (campaign.save in the card folder): which campaign the card belongs to, and
// the results, titles, prizes given and used offers sold, each one word under a stable key ("round:<event>/<round>",
// "title:<event>", "prize:<event>", "reward:<id>", "award:<id>", "sold:<week>:<slot>"). Written only when the game writes
// its own save, so a career that was not saved is not half remembered (runtime.h).
#include <cstdint>
#include <filesystem>
#include <string>

namespace hal::campaign
{
inline constexpr const char* kRecordsFile = "campaign.save";
inline constexpr uint32_t kNoResult = 0xFFF0; // a race never run (func_00430958)

// At boot: reads the card folder's file and refuses (Fatal) a card of another campaign or save_version, or a save without one
void LoadRecords(const std::filesystem::path& card, const std::string& id, int saveVersion, const std::string& fingerprint);
// The word of a key, made as kNoResult when there is none; it stays where it is, below 2 GB (the game reads and writes it)
uint32_t* Word(const std::string& key);
uint32_t Get(const std::string& key); // kNoResult without one (nothing is made)
void Set(const std::string& key, uint32_t value);
bool Has(const std::string& key); // a key with a word other than kNoResult
// The game has written its save: the file is written too (atomically), when it differs from what is there
void CommitRecords();
}
