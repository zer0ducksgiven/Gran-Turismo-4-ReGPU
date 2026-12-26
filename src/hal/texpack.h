// Texture packs made for PCSX2 (the textures folder beside the exe): the pictures found there, and which
// of them replaces a texture the game draws. PCSX2 names a picture by hashes of the GS memory the texture
// is read from, so the same names are worked out here, on the GS back thread, where that memory is at hand.
// The naming follows GT3 Revisited's reading of it (MIT, third_party/gt3-revisited/LICENSE).
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "hal/gs_tex.h"

namespace hal
{
// Looks through dir (any depth, "dumps" folders apart) on a thread of its own.
void PackStart(const std::filesystem::path& dir);
// The pictures of the car mods in use (mod_cars.cpp), each in a folder of its car's: looked through with the others, after
// them. Called once, when the mods are read, with none too: the search waits for it.
void PackMods(std::vector<std::filesystem::path> dirs);
// The name of a texture of 256 colours as the game will have it in GS memory (w, h: powers of two from 16; palette: as the
// GS has it), and behind it the alpha its picture is to have all over (+a7f), for a file name in such a folder.
std::string PackName(const uint8_t* pixels, uint32_t w, uint32_t h, const uint32_t palette[256], uint32_t alpha);
// The player's car (GT4's name for it): pictures named <texture>@<car> go before the others while it is driven
void PackCar(const char* name);
// true once pictures were found
bool PackOn();
int PackCount();
std::filesystem::path PackFile(int picture);
int PackAlpha(int picture); // the alpha it has all over, or -1: the file's own

// Back thread: the picture for the texture a primitive draws, with this
// TEX0 and CLAMP: its number * 4 + the axes CLAMP cuts a part out of the texture along (1 U, 2 V; the picture
// is of that part alone), or -1.
int PackFind(const uint8_t* mem, const GsClut& clut, uint64_t tex0, uint64_t clamp, const GsTexture& tex, void (*settle)(uint32_t page));
}
