#pragma once
// The challenge run (docs/CHALLENGE-RUN.md): a mode of its own on the title menu, with a career, a card folder and rules of
// its own. The player's own career waits in memory while one is played, and is put back at the title menu.
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace hal
{
bool RunOn(); // a run is being played
std::filesystem::path RunFolder(); // its folder
// The scripts' side, MUtility::GetFormatString("@synth", "run:..."): see challenge.cpp
const char* RunCommand(const std::string& what);
void RunPlace(int place); // a race's end wrote a place (from 1) to its record

bool RunMenuFile(const char* path, std::string& text); // the menus' changes (challenge_pages.cpp)
std::vector<std::string> RunMenuFiles();
struct VspecVolumeFile;
// Its pictures, as files of GT4.VOL: the map's pack, the pop-ups' scenes, the courses' photos (Z-tune on or off); read gets a file as it is now
std::vector<VspecVolumeFile> RunVolume(const std::function<std::vector<uint8_t>(const char*)>& read);

// The card's folder (iop_mc.cpp) for as long as a run is on; {}: the player's own again
void CardUse(const std::filesystem::path& folder);
std::filesystem::path CardOwn();
// What the parts of the port keep in memory for the card: put aside (true) for a run's folder, or taken back (false)
void ModEventsCard(bool aside);
void XpCard();
void ChampCard();
void SynthCard();
namespace rygar { void KeptCard(bool aside); }
}
