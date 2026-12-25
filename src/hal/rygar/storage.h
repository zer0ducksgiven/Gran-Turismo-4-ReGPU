#pragma once
// What Rygar Edition keeps for a player: rygar.ini beside the memory cards, outside the game's own save. It is written when
// the game saves (iop_mc.cpp), so that it says what the save says: leave without saving and neither has changed. Extended
// Grid's championships (hal/champ_grid.cpp) use it too, with the mod on or off.
#include <map>
#include <string>

namespace hal::rygar
{
std::string Kept(const std::string& section, const std::string& key); // "": nothing kept
std::map<std::string, std::string> KeptSection(const std::string& section);
void Keep(const std::string& section, const std::string& key, const std::string& value); // "": forgets it
void KeepSection(const std::string& section, const std::map<std::string, std::string>& all); // in place of what it had
void SaveKept(); // the game saves its career
void LoadKept(); // it loaded one: back to what the file has
inline constexpr const char* kKeptFile = "rygar.ini";
}
