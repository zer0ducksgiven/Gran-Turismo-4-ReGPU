#pragma once
// Mod events: GT Mode races and championships of your own, one .ini each in the events folder beside gt4pc.exe
// (src/hal/mod_events.cpp has the format). Nothing here does anything without a file there.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace hal
{
// The folder (at the start), and the reading of it (once the disc is open)
void ModEventsFolder(const std::filesystem::path& dir);
void ModEventsStart(); // once, whoever asks first
void ModEventsStartOnce();
// An event of Vspec's own (the Event Synthesizer): series as a mod event's code (am_zzsynthx), its single race's row
// series_0001 in edits (a copy of base's), at the end of the script's list
void ModEventsOwn(const std::string& series, const std::string& title, const std::string& about, const std::string& base, const std::string& list,
    const std::string& edits, const std::string& entry = "_0000");
bool ModEventsAny();
// The results of a series of ours forgotten (the Championship Builder's new season)
void ModEventsForget(const std::string& series);
std::vector<std::pair<std::string, uint32_t>> ModEventsTake(const std::string& series); // the results of a series' races
void ModEventsPut(const std::string& code, uint32_t word);
// Their rows as Vspec table edits (src/hal/vspec.cpp)
const std::string& ModEventsEdits();
// The events of a list of the GT Mode script's EventData ("BeginnerHallEvents"): the codes it gets
struct ModEventList
{
    std::string list;
    std::vector<std::string> codes;
};
const std::vector<ModEventList>& ModEventsLists();
// The results changed since the last time are written beside the card's saves (the game is writing a save)
void ModEventsSave();
inline constexpr const char* kModEventsFile = "modevents.ini";
}
