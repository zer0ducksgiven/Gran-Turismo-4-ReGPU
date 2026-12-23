#pragma once
// The menu scripts and layouts of GT4.VOL as the game reads them, with every mod's changes in. Each mod built in keeps a
// table of its own changes (hal::script::Patch, script_patch.h); this puts them on the disc's file one mod after another,
// so that one finds what the one before it left.
#include <string>
#include <vector>

namespace hal
{
// The file at path (as the game asks for it) with the mods' changes; false when it has none
bool MenuScript(const char* path, std::string& text);
// Every file some mod has a change for, by its path in GT4.VOL
std::vector<std::string> MenuScriptFiles();
}
