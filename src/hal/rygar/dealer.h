#pragma once
// The used car dealer (docs/RYGAR-EDITION-PLAN.md 5.7): GT4's three used car lots as one page, and Buy Used from an event
#include <string>
#include <vector>

#include "hal/rygar/volume.h"

namespace hal::rygar
{
bool DealerLayout(std::string& t);  // gtmode.mproject: the page
bool DealerScript(std::string& d);  // gtmode.adc: what it does
std::string DealerText(const char* what); // what the page asks (GetFormatString("@rygar", "dealer|..."))
void DealerFiles(const ReadVolume& read, std::vector<VolumeFile>& files); // the page's pictures (volume.h)
}
