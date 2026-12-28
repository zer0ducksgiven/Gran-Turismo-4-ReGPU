// The cockpit view's interiors in one file, cabins.pak beside the game's exe (tools/cabin_pack.py makes it): read where it lies.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace cabinpack
{
std::vector<std::string> Names(const std::string& folder); // the files right in a folder of it: "" or "race"
std::vector<uint8_t> Read(const std::string& name);         // "race/x.glb"; empty: not there, or broken
}
