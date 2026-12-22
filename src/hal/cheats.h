#pragma once
#include <filesystem>

namespace hal
{
// the memory card's folder (iop_mc.cpp)
std::filesystem::path CardRoot();
// the card's cheats (cheats.cpp): the PC's own file, kept out of what the game sees on the card
inline constexpr const char* kCheatsFile = "cheats.ini";
// the card's own mix of used cars (used_lots.cpp), as private to the PC
inline constexpr const char* kUsedLotsFile = "usedcars.ini";
}
