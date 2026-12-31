#pragma once
// From GT4 Revisited: campaign_event_art of src/gt4r/app/mod_car_pictures.cpp. MIT, see ../LICENSE.
// The picture a campaign event without its own gets, as a data URL. The helper has no font renderer, so it is an SVG
// whose letters the launcher draws.

#include <string>
#include <string_view>

namespace camp::gt4r {

std::string campaign_event_art_url(std::string_view name, std::string_view title, bool ticket);

} // namespace camp::gt4r
