#pragma once
// From GT4 Revisited: the hall names, series codes, tune parts, pictures and file helpers of
// src/gt4r/formats/db/mod_events.h, without the rows it adds to the database (and mod_row_id of mod_cars.h).
// MIT, see ../LICENSE.

#include "hal/campaign/core/event_paints.h"
#include "hal/campaign/core/specdb.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace camp::gt4r::db {

// Event Creator saves this preset as ordinary [event] points. An empty list uses the disc's table.
inline const std::vector<int> kTopTenPoints{25, 18, 15, 12, 10, 8, 6, 4, 2, 1};

enum class ModEventHall { Beginner, Professional, Extreme, Japanese, American, European, Endurance, Rally, Dealer };
ModEventHall mod_event_hall(const std::string& league);
// Where the event is listed, as the menus name it ("European Events"; a dealer's "One-make: Ford" with `maker`, the maker's name
// as the disc gives it, else its key).
std::string mod_event_destination(const std::string& league, const std::string& maker = {});
std::string mod_event_list(const std::string& league);
// A one-make league's dealer key, lower-case ("dealer:Ford": "ford"); "" for any other league.
std::string mod_event_dealer(const std::string& league);
// The series stem for a mod event: `<prefix>_x_<mod>_<id>` capped at 26 chars (with `_e`/`_n`/`_h` preserved when `level` is easy/normal/hard).
std::string series_stem(const std::string& league, const std::string& mod, const std::string& id, const std::string& level = {});

// A mod row's id: FNV-1a over the label, the table and a number, under 0x40000000.
u32 mod_row_id(std::string_view car_label, std::string_view table, u32 n);

// What the Event creator (app/screen_event_creator.cpp) writes and offers.

// For Dealer append the dealer key to "dealer:".
const char* mod_event_league(ModEventHall h);
// The opponents a race may draw: 31 for both; `cars` unset stays five.
int mod_race_opponent_room(bool championship);
// The opponents its RACE row records: `cars` clamped to the room; unset (-1) is five (ModEventDef::kDefaultOpponents).
int mod_race_opponent_count(const gt3r::data::ModEventRace& r, bool championship);
// A file name made from a title: lower-case letters, digits and '_', at most 32 ("event" for none).
std::string mod_event_id(const std::string& title);

// The tune shops' parts a tune may name, by category in the shops' order: each item ("nat_2", "tir_r3") and its stage's name.
struct ModTuneCategory {
    std::string name;                                       // "NA tuning"
    std::vector<std::pair<std::string, std::string>> items; // item, stage ("Stage 2", "Racing R3")
};
const std::vector<ModTuneCategory>& mod_tune_categories();
// Whether car `car` (a GENERIC_CAR label) has the part the item names (its CARS file lists it; tires front and rear).
bool mod_tune_item_fits(SpecDb& db, const std::string& car, const std::string& item);
// A tune item's part type and category; false for a name not known.
bool mod_tune_item_kind(const std::string& item, int& type, int& category);

// A PNG scaled to cover w x h (cropped to its shape, centered) and written as a PNG; nullopt when it is not a PNG read here.
std::optional<Bytes> mod_event_picture(ByteSpan png, int w, int h, std::string* error = nullptr);
constexpr int kModEventPictureW = 640, kModEventPictureH = 285; // the banner, as the event's page shows it
constexpr int kModEventIconW = 296, kModEventIconH = 132;       // the ticket, as the hall's page shows it

// A prize car's paint by name in an event's file ("car:Stripes" where the shared format has "car:3"; race/car_liveries.h
// pick_named, livery_pick_name): the choice a car's name stands for (-1 none), and the name to write for a choice ("": its number).
using PaintNamed = std::function<int(const std::string& car, const std::string& name)>;
using PaintName = std::function<std::string(const std::string& car, int paint)>;
// The names `prize_cars` gives, one a car of the parsed event's ("" for a number or none).
std::vector<std::string> mod_event_prize_paints(std::string_view ini);
// The event's file (the shared format), its prize cars' paints named by `name`.
std::string mod_event_text(EventDefinition def, const PaintName& name = {});

// The event as a mod of its own, a .zip the Mods page installs: <id>/mod.ini, <id>/events/<id>.ini and its pictures
// (<id>/pictures/<id>.png, <id>_icon.png) when given.
Bytes mod_event_zip(EventDefinition def, const std::string& id, const std::optional<Bytes>& picture,
                    const std::optional<Bytes>& icon, const PaintName& name = {});

// The events of a mod's folder (<dir>/events/*.ini) that read, by title; those that do not go to *failed ("<file>: <why>").
std::vector<EventDefinition> read_mod_event_folder(const std::string& dir, std::vector<std::string>* failed = nullptr,
                                                           const PaintNamed& named = {});

} // namespace camp::gt4r::db
