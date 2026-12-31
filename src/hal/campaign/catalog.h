#pragma once
// What the campaign editor reads from the disc. campaign::Catalog::read (core/campaign.h) is the clean disc: no mods.
// GameDb is the database with the enabled mods' cars, makers and tracks in it, for the resolver (db::SpecDb) and the
// pickers. Neither runs the menus or the game.

#include "hal/campaign/core/campaign.h"
#include "hal/campaign/core/specdb.h"

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace camp::gt4r::campaign {

struct CarPaint {
    std::string name;            // "Color 2" when the disc names none
    std::array<gt3r::u8, 3> rgb{};
};

struct CarInfo {
    std::string label, name;
    std::string maker, maker_key; // "Toyota", "toyota"; "" when there is none
    std::string country;          // the program's code: "JP"
    std::string mod;              // the mod's folder; "" for a car of the disc
    int year = 0;
    u32 price = 0;
    bool for_sale = true;
};

class GameDb : public db::SpecDb {
public:
    // `mods_dir` may be empty or missing. Throws FormatError with a message for the player.
    static std::unique_ptr<GameDb> open(const std::string& disc_image, const std::string& mods_dir);

    // Every car, the mods' included, in the database's order (GENERIC_CAR).
    virtual const std::vector<CarInfo>& car_info() = 0;
    // The colours the menus list for a car, in pick order (paint index 0 first); at least one.
    virtual std::vector<CarPaint> paints(const std::string& label) = 0;
    // A course's name as the menus show it; its label when there is none.
    virtual std::string course_name(const std::string& label) = 0;
    // The menus' course lists by name ("RealCircuitList" ... "DrivingParkList", "PowerAndSpeedList",
    // "PhotoStageList") with their labels in order, then "Mods" when mods add tracks.
    virtual const std::vector<std::pair<std::string, std::vector<std::string>>>& course_lists() = 0;
    // What a mod's own files could not add, for the log.
    virtual const std::vector<std::string>& problems() const = 0;
};

} // namespace camp::gt4r::campaign
