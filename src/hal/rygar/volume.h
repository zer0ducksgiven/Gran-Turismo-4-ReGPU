#pragma once
// Files of GT4.VOL that Rygar Edition changes or adds: its pages' pictures (src/hal/disc_volume.cpp serves them)
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace hal::rygar
{
using ReadVolume = std::function<std::vector<uint8_t>(const char*)>; // a file as it is now: the disc's, or a mod's
struct VolumeFile
{
    std::string path; // put in the place of the old one, or added
    std::vector<uint8_t> bytes;
    // or one made only when the game reads it, and how many bytes it has (a new file, not one the disc has)
    uint32_t size = 0;
    std::function<std::vector<uint8_t>()> make;
};
std::vector<VolumeFile> VolumeFiles(const ReadVolume& read);
}
