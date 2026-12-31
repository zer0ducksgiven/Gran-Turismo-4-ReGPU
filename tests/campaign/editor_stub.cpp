// Stands in while src/hal/campaign/editor/event_creator.cpp is not there.
#include "hal/campaign/editor/shim.h"

namespace camp::gt4r {
std::unique_ptr<Screen> make_campaign_event_screen(App&, campaign::EventEdit, bool) { throw FormatError("No event creator in this build."); }
} // namespace camp::gt4r
