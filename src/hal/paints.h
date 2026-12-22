#pragma once
// Paint colours of your own for GT4's cars, from the .ini files of the paints folder beside gt4pc.exe (src/hal/paints.cpp
// has the format). Nothing here does anything without a file there.
#include <filesystem>

namespace hal
{
// The folder (at the start), and the reading of it (once the disc is open)
void PaintsFolder(const std::filesystem::path& dir);
void PaintsStart();
}
