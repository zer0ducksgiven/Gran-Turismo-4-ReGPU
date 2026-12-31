#pragma once
// A campaign being played (GT4_CAMPAIGN=<id>): loaded and resolved at boot with the shared library (core/), then put on the
// game as race rows (mod_events.cpp asks), menu scripts (menu_scripts.cpp asks), records (records.h) and the race's own
// numbers. With no campaign every call here answers "nothing" after one check. The dealers (dealers.cpp) and the progress
// rules (progress_play.cpp) build on what is declared here.
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace camp::gt4r::campaign { struct Resolved; struct Dealer; }

namespace hal::campaign
{
extern bool g_active;
extern int g_playerGrid; // the player's own Extended Grid (game.cpp)
inline bool Active() { return g_active; }

// At boot, before the game: GT4_CAMPAIGN's campaign from the mods folder and the disc. Without the variable, nothing.
// A campaign that cannot be played ends the program with a FATAL line in gt4.log, which the launcher shows: never the disc's career.
void Start(const std::filesystem::path& disc, const std::filesystem::path& mods);
// The resolved campaign (Active() only)
const camp::gt4r::campaign::Resolved& Career();

// ---- rows (mod_events.cpp, once the disc's tables read) ----
// The campaign's RACE, ENEMY_CARS, DEFAULT_PARTS and ALLOW_ENTRY rows as Vspec table edits
std::string TableEdits();
// A campaign race's own opponents (a RACES file, as gt4_modevent_pool); 0: not ours, or the row's source's file
int Pool(uint32_t raceKey, void* to);
// The most cars any of its races asks for; 0 when none is past GT4's six
int MaxField();

// ---- codes ----
bool Generated(const char* code);               // a race or series code made for this campaign (not the disc's)
uint32_t* RecordWord(const char* code);         // the campaign's word for a race or title code; null: the save's own
const char* Text(const char* section, const char* key); // "EventName"/"EventInfo" of a generated series, or null
const char* Alias(const char* key);             // a generated series whose disc series has the texts, or null
std::string Path(const std::string& path);      // a file named after a generated series: the one it takes the art of
// The progress piece calls this for the series codes whose prize row the disc's script (or the progress piece's) handles:
// their last result stays where the script looks for it. Every other single race's place is moved on here.
void ScriptCarries(const std::string& series);

// ---- the menus (menu_scripts.cpp) ----
bool MenuScript(const char* path, std::string& text);
bool HallScript(std::string& gtmode);                    // halls.cpp
bool ChampionshipScript(std::string& quickChampionship); // halls.cpp
std::vector<std::string> MenuScriptFiles();
// The scripts' bridge: main::menu::MUtility::GetFormatString("@campaign", "<piece>:<command>")
const char* Ask(const char* command);


// ---- the pieces to come: each has an init (after the campaign is resolved, records loaded), a script patch (every read of a
// menu script, after the halls are in: path as the game asks, text the script so far; true when changed), the files it
// patches, and an answer to Ask("dealers:...") / Ask("progress:...") ----
namespace dealers
{
void Init();
std::vector<std::string> Files();
bool Script(const char* path, std::string& text);
std::string Ask(const std::string& command);
const camp::gt4r::campaign::Dealer* Counter(); // the campaign counter whose purchase page is up, or null
}
namespace progress_play
{
void Init();
std::vector<std::string> Files();
bool Script(const char* path, std::string& text);
std::string Ask(const std::string& command);
}
}
