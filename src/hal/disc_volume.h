#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace hal
{
// A file out of GT4.VOL, the disc's big archive ("music/us/map.ins"), unpacked; empty when it is not there.
// For the port's own reading: the game has its own way in. Safe from any thread.
std::vector<uint8_t> DiscVolumeFile(const char* path);
std::vector<uint8_t> DiscUnpacked(std::vector<uint8_t> file); // one of its files, or a part of one, as it is packed there
// Where that file is: its byte offset in the disc image, and its size. False when it is not there.
bool DiscVolumeWhere(const char* path, uint64_t& at, uint32_t& bytes);

// Every file's path in it, sorted.
std::vector<std::string> DiscVolumeList();
// A file (or every file of a folder) copied out to outDir/<its path>, unpacked: what a mod starts from. How many;
// -1 when one could not be written.
int DiscVolumeCopyOut(const std::string& path, const std::filesystem::path& outDir);

// Mods (docs/MODS.md): files in this folder, by the volume's own paths, take the place of the volume's files of
// those names, at any size: mods/<a mod's folder>/projects/slide/slide.adc, or mods/projects/slide/slide.adc. Two
// mods with the same file: the higher priority in their mod.ini wins, then the folder later in the alphabet, and files
// straight in mods win over all. New cars, makers and rims: hal/mod_cars.h. Set the folder at start-up; the disc's
// server puts them in place once the image is open (DiscModsStart), before the game reads.
void DiscModsFolder(const std::filesystem::path& dir);
const std::filesystem::path& DiscModsFolder();
void DiscModsStart();
// Spec II's own image (docs/SPECII-ASSETS.md), the user's, optional: set at start-up, before DiscModsStart. Its files
// the game is to have are put in place with the mods'. Whether an image of Spec II v1.10 is open; one of its files,
// unpacked (empty when it is not there or there is no image).
void SpecIIImage(const std::filesystem::path& image);
bool SpecIIOn();
std::vector<uint8_t> SpecIIFile(const char* path);
// The European GT4 disc's own image (SCES-51719), the user's, optional: set at start-up, before DiscModsStart. Its
// music, the menus' and the races', plays in the place of the disc's; the user's mods win over it.
void EuropeImage(const std::filesystem::path& image);

// The files the mods add to the volume (new cars' and so on) written to a folder, to look at. Their paths.
std::vector<std::string> DiscModsCopyOut(const std::filesystem::path& outDir);
// The same file unpacked, if it is one the game unpacks (its menus' widgets and pictures).
std::vector<uint8_t> DiscVolumeUnpacked(const char* path);
// A file of the port's own making in the place of one of the volume's: before DiscModsStart. The user's mods win.
void DiscModsMade(const char* path, std::vector<uint8_t> bytes);
}
