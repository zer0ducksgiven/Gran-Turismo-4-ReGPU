// From GT4 Revisited: src/gt4r/formats/db/event_paints.h. MIT, see ../LICENSE.
#pragma once

#include "hal/campaign/core/mod_event_def.h"
#include "hal/campaign/core/base.h"
#include "hal/campaign/core/fuel_usage.h"
#include "hal/campaign/core/tire_wear.h"

#include <optional>
#include <string>
#include <vector>

namespace camp::gt4r::db {

// A paint choice that survives a different mod order. The ordinary lineup still names
// a factory finish, so a missing livery (or an older reader) has a safe fallback.
struct EventPaint {
    std::string car, id;
    int finish = 0;
    int pick() const; // -1 if unavailable
    bool operator==(const EventPaint&) const = default;
};
std::optional<EventPaint> installed_event_paint(const std::string& car, int pick);

// Keep a livery on the opponent while editing, including when a tune, race or
// lineup is moved or copied. Only the editor uses handles in ModEventCar::color.
// On disk and in the race database the color is always an ordinary paint index.
struct EventDefinition : gt3r::data::ModEventDef {
    EventDefinition() = default;
    EventDefinition(gt3r::data::ModEventDef def) : gt3r::data::ModEventDef(std::move(def)) {}
    u32 select_paint(const std::string& car, int pick);
    const EventPaint* paint(u32 color) const;
    u32 remember(EventPaint ref);
    int pick(u32 color) const;
    std::vector<EventPaint> liveries;
    // Each race's [raceN] tire_wear_scale and fuel_usage_scale (Default past the end).
    TireWearSetting race_tire_wear(size_t race) const {
        return race < races.size() ? tire_wear_from_scale(races[race].tire_wear_scale) : TireWearSetting::Default;
    }
    FuelUsageSetting race_fuel_usage(size_t race) const {
        return race < races.size() ? fuel_usage_from_scale(races[race].fuel_usage_scale) : FuelUsageSetting::Default;
    }
};

std::optional<EventDefinition> parse_event(std::string_view text, const std::string& id, std::string* error = nullptr,
                                           std::vector<std::string>* warnings = nullptr);
std::string format_event(const EventDefinition& def);

} // namespace camp::gt4r::db
