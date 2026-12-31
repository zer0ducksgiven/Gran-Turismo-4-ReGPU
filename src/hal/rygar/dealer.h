#pragma once
// The used car dealer (docs/RYGAR-EDITION-PLAN.md 5.7): GT4's three used car lots as one page, and Buy Used from an event
#include <string>
#include <vector>

#include "hal/rygar/volume.h"
#include "hal/script_patch.h"

namespace hal::rygar
{
bool DealerLayout(std::string& t);  // gtmode.mproject: the page
bool DealerScript(std::string& d);  // gtmode.adc: what it does
std::string DealerText(const char* what); // what the page asks (GetFormatString("@rygar", "dealer|..."))
// A car's card, two a row and three rows, which the Auction's page has too (auction_page.cpp)
constexpr int kCards = 6, kAim = 16; // the cursor's tip is at the left of what has it: a card begins this much in, so that the arrow is on its paint
std::string CarFace(const std::string& t); // the car in it, from the showroom's page in gtmode.mproject; "": not as expected
std::string Card(const char* name, int c, const std::string& face, const script::Lines& marks);
std::string Badge(const char* name, const char* word, const std::string& colour, int x, int y = 80, int w = 50); // of Z-tune's random lots
std::string Stamp(const char* name, const std::string& colour, const std::string& more);
std::string Mark(const char* name, const std::string& rect, const char* picture);
bool DealerPictures(); // true: static car pictures instead of live 3D cars (rygar_dealer_cars)
std::string CarPicture(const std::string& label); // "p|piece/car_pict/..." or "m|piece/car_mini/..." fallback
// The picture a card shows of a car (rygarPicture's info): its photo, "t|" when that is still to be taken ("n|": the card's first), else the disc's own
std::string CardPicture(int card, const std::string& label, int colour);
void DealerFiles(const ReadVolume& read, std::vector<VolumeFile>& files); // the page's pictures (volume.h)
}
