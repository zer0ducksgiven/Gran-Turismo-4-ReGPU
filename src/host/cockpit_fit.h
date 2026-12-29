// What a car's 3D cabin (cockpit_cabin.h) is fitted with: its street interior or a racing one, and either's steering wheel, roll cage,
// seats, gear lever and colours. For all cars, or a car's own. gt4.ini cockpit_interior, cockpit_interior_<car>; its page is part of the
// seat's (hal/cockpit_seat.h). docs/COCKPIT.md, "Racing interiors".
#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "cockpit_wheel.h"

namespace fit
{
// Each 0: as the interior has it
enum What { kInterior, kWheel, kCage, kSeats, kLever, kSeatColour, kBeltColour, kCageColour, kMetalColour, kDashColour, kGauge, kWhats };
enum { kStreet, kRacing };                                   // kInterior
enum { kOwnCage, kNoCage, kHalfCage, kFullCage };            // kCage
enum { kOwnSeats, kOneSeat, kTwoSeats };                     // kSeats: racing ones, the driver's alone or both
enum { kOwnLever, kPattern, kSequential };                   // kLever
enum { kGaugeWithKit, kGaugeAlways, kGaugeNever };            // kGauge: the boost gauge
constexpr int kBodyColour = 1;                               // of the colours: the car's own paint
struct Fit
{
    int of[kWhats] = {};
    bool operator==(const Fit& o) const { return std::equal(of, of + kWhats, o.of); }
    bool operator!=(const Fit& o) const { return !(*this == o); }
};
// The car's (its name's letters and figures alone, small)
Fit For(const std::string& car);
const float* Colour(int n); // red, green, blue, 0..1 as a picture has them; null: 0, or the body's

// GT4_SEAT_TOUR=1 (tests): once its cabin is there, the player's car seen from the seat a number of ways round, then again with the
// racing interior; a picture of each (frame_<n>.png, from 1, the racing ones from 101, and 1000 on for each race after the first).
// GT4_BODY_DUMP=file: its body with the first of them, and file.back with the one that looks back (GT4_BODY_DUMP_WAY=n: with that one)
bool TourView(float& turn, float& tilt, float& fov); // degrees added to the seat's own, and the field of view (0: its own); false: no tour
bool Aimed(); // the tour is of one place (GT4_SEAT_AIM)
int TourShot();                          // from the renderer, for each picture it shows: the one to keep this as, 0: none
const char* TourDump();                  // where the body goes now, once each; null: nowhere

int PageRows(ChasePageRow* rows, int max);
ownwheel::Did PageAdjust(int row, int dir); // dir -1 or 1; 0: Enter
ownwheel::Did PageReset(int row);

bool SettingsKey(const std::string& key, const std::string& value);
void SettingsWanted(std::vector<std::pair<std::string, std::string>>& want);
}
