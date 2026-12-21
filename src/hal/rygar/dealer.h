#pragma once
// The used car dealer (docs/RYGAR-EDITION-PLAN.md 5.7): GT4's three used car lots as one page, and Buy Used from an event
#include <functional>
#include <string>
#include <vector>

#include "hal/script_patch.h"

namespace hal::rygar
{
bool DealerLayout(std::string& t);  // gtmode.mproject: the page
bool DealerScript(std::string& d);  // gtmode.adc: what it does
std::string DealerText(const char* what); // what the page asks (GetFormatString("@rygar", "dealer|..."))
struct VolumeFile
{
    std::string path;
    std::vector<uint8_t> bytes;
};
// Files of GT4.VOL for the disc's server to put in the old ones' place, or add (src/hal/disc_volume.cpp): the page's
// pictures, and the icons. read gets a file as it is now
std::vector<VolumeFile> VolumeFiles(const std::function<std::vector<uint8_t>(const char*)>& read);
}
