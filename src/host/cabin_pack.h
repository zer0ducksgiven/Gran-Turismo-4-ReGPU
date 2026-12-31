// The cockpit view's interiors in one file, cabins.pak beside the game's exe (tools/cabin_pack.py makes it): read where it lies.
// The cars' photos come the same way, car_photos.pak (tools/car_photos.py).
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace cabinpack
{
std::vector<std::string> Names(const std::string& folder); // the files right in a folder of it: "" or "race"
std::vector<uint8_t> Read(const std::string& name);         // "race/x.glb"; empty: not there, or broken
// The same of another pack
std::vector<std::string> Names(const std::filesystem::path& pack, const std::string& folder);
std::vector<uint8_t> Read(const std::filesystem::path& pack, const std::string& name);
}
