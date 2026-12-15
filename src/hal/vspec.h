#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace hal
{
// gt4.ini vspec (GT4_VSPEC overrides it): the Vspec rules and tables, read once at the start
bool VspecOn();
// The script or layout at path with Vspec's changes in; false when it has none, or the file is not as expected
bool VspecFile(const char* path, std::string& text);
// Vspec's changes to the option screen's project, which src/hal/regpu_menu.cpp serves itself
void VspecOptions(std::string& text);
// Files of GT4.VOL with Vspec's changes in, for the disc's server to put in the old ones' place at the start; read gets
// a file as it is now. None with Vspec off.
struct VspecVolumeFile
{
    const char* path;
    std::vector<uint8_t> bytes;
};
std::vector<VspecVolumeFile> VspecVolume(const std::function<std::vector<uint8_t>(const char*)>& read);
}
