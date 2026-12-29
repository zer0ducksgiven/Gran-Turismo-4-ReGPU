#pragma once
// The real gearboxes' side in the menus (gearbox.cpp): GT Auto fits a new clutch
#include <string>

namespace hal::rygar
{
std::string ClutchText(const std::string& what); // what its page asks: "@rygar" with "clutch|..." (scripts.cpp)
bool ClutchLayout(std::string& layout);
bool ClutchScript(std::string& script);
}
