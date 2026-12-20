#pragma once
// Data patches: the numbers of the game's cars and events, changed by the .ini files of the patches folder beside
// gt4pc.exe (src/hal/data_patches.cpp has the format). Nothing here does anything without a file there.
#include <filesystem>
#include <string>

namespace hal
{
// The folder (at the start), and the reading of it (once the disc is open)
void DataPatchesFolder(const std::filesystem::path& dir);
void DataPatchesStart();
// The changed bytes as Vspec table edits (src/hal/vspec.cpp)
const std::string& DataPatchesEdits();
}
