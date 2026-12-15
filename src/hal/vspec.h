#pragma once

#include <string>

namespace hal
{
// gt4.ini vspec (GT4_VSPEC overrides it): the Vspec rules and tables, read once at the start
bool VspecOn();
// The script or layout at path with Vspec's changes in; false when it has none, or the file is not as expected
bool VspecFile(const char* path, std::string& text);
// Vspec's changes to the option screen's project, which src/hal/regpu_menu.cpp serves itself
void VspecOptions(std::string& text);
}
