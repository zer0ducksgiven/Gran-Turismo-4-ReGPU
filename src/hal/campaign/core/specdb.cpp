// From GT4 Revisited: the look-ups of src/gt4r/formats/db/specdb.cpp. MIT, see ../LICENSE.
#include "hal/campaign/core/specdb.h"

#include <algorithm>

namespace camp::gt4r::db {

size_t Table::rows(u32 id, size_t& first) const {
    const auto [a, b] = std::equal_range(keys.begin(), keys.end(), id);
    first = size_t(a - keys.begin());
    return size_t(b - a);
}

ByteSpan Table::row(u32 id) const {
    size_t first = 0;
    return rows(id, first) ? row_at(first) : ByteSpan();
}

void Table::add(u32 id, Bytes row) {
    const auto at = std::upper_bound(keys.begin(), keys.end(), id) - keys.begin();
    keys.insert(keys.begin() + at, id);
    bytes.insert(bytes.begin() + at, std::move(row));
}

std::optional<u32> Labels::id(std::string_view label) const {
    for (const auto& [l, i] : entries)
        if (l == label) return i;
    return std::nullopt;
}

const std::string* Labels::label(u32 id) const {
    for (const auto& e : entries)
        if (e.second == id) return &e.first;
    return nullptr;
}

const ModMakerDef* ModMakers::by_key(std::string_view key) const {
    for (const auto& m : list)
        if (m.key == key) return &m;
    return nullptr;
}

const ModCarDef* ModCars::def(std::string_view label) const {
    for (const auto& c : list)
        if (c.label == label) return &c;
    return nullptr;
}

bool ModEvents::series_of(std::string_view code) const { return std::find(series.begin(), series.end(), code) != series.end(); }
bool ModEvents::adds_opponent(std::string_view label) const { return std::find(opponents.begin(), opponents.end(), label) != opponents.end(); }

const ModMakers& SpecDb::mod_makers() {
    static const ModMakers none;
    return none;
}
const ModCars& SpecDb::mod_cars() {
    static const ModCars none;
    return none;
}
const std::vector<ModCourse>& SpecDb::mod_courses() {
    static const std::vector<ModCourse> none;
    return none;
}
const ModEvents& SpecDb::mod_events() {
    static const ModEvents none;
    return none;
}

std::string SpecDb::label_of(const std::string& table, u32 id) {
    if (const Labels* l = labels(table))
        if (const std::string* s = l->label(id)) return *s;
    return {};
}

} // namespace camp::gt4r::db
