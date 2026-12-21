#pragma once
// Rygar Edition's changes to the menus' scripts and layouts
#include <string>
#include <vector>

namespace hal::rygar
{
bool MenuFile(const char* path, std::string& text); // puts them on text (the disc's file when it is empty); false: none
std::vector<std::string> MenuFiles();
}
