// From GT4 Revisited: the helpers of src/gt4r/campaign/catalog.cpp that need no disc. MIT, see ../LICENSE.
// (Catalog::read, which does, is the catalog piece's: src/hal/campaign/catalog.cpp.)
#include "hal/campaign/core/campaign.h"

#include "hal/campaign/core/config.h"
#include "hal/campaign/core/event_db.h"

#include <cstdio>

namespace camp::gt4r::campaign {

std::string license_id(std::string_view category) {
    const auto s = gt3r::to_lower(category);
    for (const auto& [id, label] : {std::pair{"b", "l0b"}, {"a", "l0a"}, {"ib", "lib"}, {"ia", "lia"}, {"s", "l0s"}, {"coffee", "l0c"}})
        if (s == id || s == label) return id;
    return {};
}

std::string mission_label(int n) {
    char s[20];
    std::snprintf(s, sizeof s, "l0m%04d", n);
    return s;
}

std::string list_name(const std::string& hall) {
    if (hall.starts_with("dealer:")) return db::mod_event_list(hall);
    for (int i = 0; i < int(db::ModEventHall::Dealer); ++i) {
        const auto id = i == 0 ? "beginner" : db::mod_event_league(db::ModEventHall(i));
        if (hall == id) return db::mod_event_list(id);
    }
    return {};
}

std::string page_module(const std::string& page) {
    if (page == "new") return "NewCarData";
    if (page == "legendary") return "LegendCarData";
    if (page == "complete") return "CompleteCarData";
    return {};
}

const DiscEvent* Catalog::event(const std::string& code) const {
    for (const auto& e : events)
        if (e.code == code) return &e;
    return nullptr;
}

const Stock* Catalog::dealer(const std::string& id) const {
    for (const auto& s : stock)
        if (s.id() == id) return &s;
    return nullptr;
}

const Hall* Catalog::hall(const std::string& id) const {
    for (const auto& h : halls)
        if (h.id == id) return &h;
    return nullptr;
}

} // namespace camp::gt4r::campaign
