#pragma once
// The pictures of the cars on the dealer's and the Auction's cards (rygar_dealer_cars = picture): photos the game takes of
// each car itself, in the paint it is sold in. Those of the disc's cars come ready with it: car_photos.pak beside the exe, which
// the launcher downloads (Downloads.cs) and tools/car_photos.py makes with this. One that isn't there, a mod's car's for one,
// the game takes when a card first shows the car, and keeps in the car_photos folder. The disc's own pictures are 160x100, always in the catalogue's colour, and some 230 cars have none but the 56x30 one of the lists.
//
// A card without a photo loads its car as a live one would (dealer.cpp, auction_page.cpp). Its draw
// (mCarFace__virtual_70) then asks here, and draws the car between two marks (GsPrim::kMarkPhoto) over the whole
// picture; the renderer (renderer/car_photos.inl) has that go into a target nobody sees, as fine whatever the settings, once on black and once on white:
// what differs is what shows through. The cards' pictures are kCards textures told by their texels, for which the renderer
// draws whatever photo their card has now.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "hal/gs_tex.h"
#include "hal/rygar/volume.h"
struct PackImage; // host/texpack_load.h

namespace hal::rygar
{
constexpr int kPhotoW = 800, kPhotoH = 500; // the disc's framing, five times as large
constexpr int kPhotoPack = 1 << 24;         // GsPrim::pack / 4: this and the card's number

void PhotosFolder(const std::filesystem::path& dir, const std::filesystem::path& pack); // at the start
bool PhotosOn();                                     // else the cards have the disc's pictures
void PhotoFiles(std::vector<VolumeFile>& files);     // the cards' textures
std::string PhotoTexture(int card);                  // one's path

// The page: this card shows this car now. "have": its photo is there; "take": its car has to be loaded for one, "first": the
// first since the page opened; "": it can't be taken
std::string PhotoCard(int card, const std::string& label, int colour);
// ... and the page opens or closes: no card shows any
void PhotoCards();

// The GS's back thread: the card a texture belongs to, or -1
int PhotoCardOf(const GsTexture& texture);

// The renderer: the photo a card has now, -1: none yet; a photo's texels; one that can't be read is taken again
int PhotoOf(int card);
bool PhotoLoad(int photo, PackImage& out, const char*& why);
void PhotoBad(int photo);
// It has a photo's two pictures (RGBA8, the whole GS picture, w x h), or could not take it: again
void PhotoTaken(int shot, uint32_t w, uint32_t h, std::vector<uint8_t> black, std::vector<uint8_t> white);
void PhotoAgain(int shot);
bool PhotosTaking(); // the game asked for one a moment ago

// The two pictures made into one: cut out, in the disc's framing, RGBA8 kPhotoW x kPhotoH, its alpha the GS's (0x80: solid).
// Empty: no car in them
std::vector<uint8_t> DevelopPhoto(uint32_t w, uint32_t h, const uint8_t* black, const uint8_t* white);
}
