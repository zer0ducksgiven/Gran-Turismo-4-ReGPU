#pragma once

#include <cstdint>
#include <map>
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
// The disc's own table ("RACE"): its names' keys, its rows by key. False when it did not read
bool VspecNames(const char* table, std::map<std::string, uint32_t>& names);
bool VspecRows(const char* table, std::map<uint32_t, std::vector<uint8_t>>& rows);
// The key a new row of that name gets
uint32_t VspecNewKey(const std::string& name);
}
