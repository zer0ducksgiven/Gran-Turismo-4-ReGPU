#pragma once
// The car database as the campaign code asks for it, in place of GT4 Revisited's db::SpecDb
// (src/gt4r/formats/db/specdb.h, MIT, see ../LICENSE). The catalog piece implements it over the disc; the tests over a
// hand-made one. A file that is included by ported editor code keeps GT4R's names.

#include "hal/campaign/core/base.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace camp::gt4r::db {

// A table's rows by id (.dbt). `keys` ascending; bytes[i] is the row of keys[i].
struct Table {
    size_t width = 0;
    std::vector<u32> keys;
    std::vector<Bytes> bytes;

    size_t size() const { return keys.size(); }
    size_t row_size() const { return width; }
    const std::vector<u32>& ids() const { return keys; }
    ByteSpan row_at(size_t i) const { return i < bytes.size() ? ByteSpan(bytes[i]) : ByteSpan(); }
    // How many rows have the id (a car's paint rows share theirs), from index `first`.
    size_t rows(u32 id, size_t& first) const;
    ByteSpan row(u32 id) const; // the first with that id; empty when there is none
    void add(u32 id, Bytes row); // kept in id order
};

// A table's labels (.idi): one per row id.
struct Labels {
    std::vector<std::pair<std::string, u32>> entries;
    std::optional<u32> id(std::string_view label) const;
    const std::string* label(u32 id) const;
};

// A car as the car lists need it.
struct CarEntry {
    u32 id = 0;         // GENERIC_CAR row
    std::string label;  // "_117_coupe_68"
    std::string name;   // in the disc's language
    std::string model;  // "isuz0001": car/lod/<model>
    u32 paints = 0;     // its rows of the paint table; 0: unknown (any number is taken)
};
struct CourseEntry {
    u32 id = 0;
    std::string label; // "capri": crs/<label>
    std::string name;  // "Amalfi"
};

// What the enabled mods add. The defaults are empty: a catalog without mods fills nothing.
struct ModMakerDef {
    std::string key, name, mod;
};
struct ModMakers {
    std::vector<ModMakerDef> list;
    const std::vector<ModMakerDef>& makers() const { return list; }
    const ModMakerDef* by_key(std::string_view key) const;
};
struct ModCarDef {
    std::string label, mod;
};
struct ModCars {
    std::vector<ModCarDef> list;
    const ModCarDef* def(std::string_view label) const;
};
struct ModCourse {
    std::string label, name, mod;
    u32 id = 0; // its COURSE row; 0: left out
};
// The player's ordinary add-on events, which a campaign never takes its races or opponents from.
struct ModEvents {
    std::vector<std::string> series, opponents; // RACE labels and ENEMY_CARS labels that are generated ones
    bool series_of(std::string_view code) const;
    bool adds_opponent(std::string_view label) const;
};

class SpecDb {
public:
    using Reader = std::function<std::optional<Bytes>(const std::string& path)>;
    virtual ~SpecDb() = default;

    // Asked for: "RACE", "ENEMY_CARS", "COURSE", "ALLOW_ENTRY" (only row()/row_size() of these). Null when there is none.
    virtual const Table* table(const std::string& name) = 0;
    // Asked for: "RACE", "ENEMY_CARS", "COURSE", "GENERIC_CAR", "DEFAULT_PARTS", "DEFAULT_PARAM".
    virtual const Labels* labels(const std::string& name) = 0;
    virtual std::vector<CarEntry> cars() = 0;       // every car, the mods' included
    virtual std::vector<CourseEntry> courses() = 0; // every course, the mods' included
    // specdb/<set>/CARS/<16 hex digits of the GENERIC_CAR row id>: the parts that fit a car (tune checks).
    virtual std::optional<Bytes> car_file(u64 code) = 0;
    // specdb/<set>/RACES/<35, the RACE row>: a race's pool of opponents.
    virtual std::optional<Bytes> race_file(u32 race_row) = 0;

    virtual const ModMakers& mod_makers();
    virtual const ModCars& mod_cars();
    virtual const std::vector<ModCourse>& mod_courses();
    virtual const ModEvents& mod_events();

    bool prologue() const { return false; }
    // The label of row `id` of a table; empty when it has none.
    std::string label_of(const std::string& table, u32 id);
};

} // namespace camp::gt4r::db
