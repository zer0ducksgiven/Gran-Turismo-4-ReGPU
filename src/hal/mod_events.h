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
void ModEventsStart();
bool ModEventsAny();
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
